#ifndef RADIANCE_POSE_WRITE_H
#define RADIANCE_POSE_WRITE_H
/* Round45: is the per-joint record the render actually samples?
 *
 * POSE-WRITER-ANALYSIS.md concluded "these records do not drive the visible
 * pose" from a hook on 0x93F200 that, per the round-41/44 watch, is NEVER
 * called (0 entries), so that verdict never tested anything. Rounds 6/15 wrote
 * at controller-tick time, which lands before the per-frame evaluator, and the
 * round-42 round-trip showed such a write is always back at the original value
 * by the next accessor call.
 *
 * What has never been tested is a write *at accessor time*: the slot-0x54
 * accessor is a leaf address computation ([this+0x494] + map[joint]*0xA0 + 0x10),
 * so the returned pointer is the record itself and a store performed after the
 * accessor returns is the last store the caller can see. If the consumer of that
 * pointer is the renderer, this store must move the limb; if it is only a
 * hit/attachment query, it will not.
 *
 * The store is rebased back onto the game's value whenever the record changes
 * underneath us, so a pose the game rewrote is never overwritten with a stale
 * base:
 *   - read the current translation,
 *   - if it is not what we wrote last time the game replaced the record, so take
 *     this value as the new base,
 *   - write base + ML_RADIANCE_POSE_WRITE_OFFSET (0 in the control build).
 *
 * ML_RADIANCE_POSE_WRITE_JOINT selects one joint, or 0xffffffffu for every joint
 * (1..255, never the root) - the whole-skeleton variant is the smoke test: if
 * offsetting every bone's origin by 150 GU moves nothing on screen, this channel
 * does not feed the renderer at all.
 *
 * Diagnostic only: never part of a released build. The log goes to
 * `radiance_pose_write_log` because log_event() is compiled out without
 * ML_TRACE_EVENTS; the harness reads it by symbol.
 *   [0] install entry count   [1] accessor calls seen for the target joint(s)
 *   [2] times we wrote         [3] times we rebased on a game-rewritten record
 *   [4] trampoline            [5] actor        [6] last record pointer
 *   [7] last base X (float bits)
 */
#if ML_RADIANCE_POSE_WRITE
#include "world_core.h"

#ifndef ML_RADIANCE_POSE_WRITE_JOINT
#define ML_RADIANCE_POSE_WRITE_JOINT 12u
#endif
#ifndef ML_RADIANCE_POSE_WRITE_OFFSET
#define ML_RADIANCE_POSE_WRITE_OFFSET 0.f
#endif

#define POSE_WRITE_ALL 0xffffffffu
#define POSE_WRITE_JOINTS 256

/* Map mode: no writes at all, just per-joint call counts and the first translation
 * seen for each joint of the owner. The translation tells where the bone sits in
 * the skeleton (feet low, head high, hands mid with a weapon following them), so a
 * single run identifies the joints worth driving from the plugin. */
#ifndef ML_RADIANCE_POSE_WRITE_MAP
#define ML_RADIANCE_POSE_WRITE_MAP 0
#endif
/* Slot mode: instead of the joints the game asks for, touch every record slot of
 * the owner's array (obj+0x494, count at obj+0x490, stride 0xA0, matrix at +0x10).
 * The accessor is only asked for four joints, and only the hand's record is known
 * to reach a consumer; if the skinned mesh uploads the whole array in one batch,
 * deforming all slots here must deform the model on screen. */
#ifndef ML_RADIANCE_POSE_WRITE_SLOTS
#define ML_RADIANCE_POSE_WRITE_SLOTS 0
#endif
/* Slot-mode limit: 0 = every slot in the array, otherwise the first N slots only.
 * The array holds 279 records while the skeleton proper is the 19 slots the
 * joint->slot map covers, so a limit keeps the test on real bones instead of
 * corrupting whatever else lives in the tail of the array. */
#ifndef ML_RADIANCE_POSE_WRITE_SLOT_LIMIT
#define ML_RADIANCE_POSE_WRITE_SLOT_LIMIT 0u
#endif
/* Dump mode: one read-only snapshot of the owner's whole record table plus the
 * joint->slot byte map, so the slots can be identified from their rest positions and
 * whatever small integers the records carry (parent index candidates) instead of one
 * screenshot per slot. */
#ifndef ML_RADIANCE_POSE_WRITE_DUMP
#define ML_RADIANCE_POSE_WRITE_DUMP 0
#endif
#define POSE_WRITE_MAP_BASE 8
#define POSE_WRITE_MAP_ENTRIES 24
#define POSE_WRITE_DUMP_BASE 200
#define POSE_WRITE_DUMP_SLOTS 128

volatile u32 radiance_pose_write_log[POSE_WRITE_DUMP_BASE + POSE_WRITE_DUMP_SLOTS * 8];

/* Upper-body capture (round 45, phase B step 1). Instead of writing an animation
 * sampler in the plugin, let the game be the sampler: while the radiance stance is
 * armed, store the world matrix of joints 1..12 once per distinct animation frame.
 * Offline these become a baked track ("relative to the pelvis" is computed in the
 * harness), which the plugin can then replay over native locomotion - the two-clock.
 * Row layout: [0] = frame bits, then 12 words per joint for joints 1..12
 * (three rows of a 3x4 matrix: rotation + world translation). */
#ifndef ML_RADIANCE_UPPER_CAPTURE
#define ML_RADIANCE_UPPER_CAPTURE 0
#endif
#if ML_RADIANCE_UPPER_CAPTURE
#define UPPER_CAPTURE_JOINTS 12
#define UPPER_CAPTURE_ROWS 96
#define UPPER_CAPTURE_WORDS 24
#define UPPER_CAPTURE_ROW_WORDS (1 + UPPER_CAPTURE_JOINTS * UPPER_CAPTURE_WORDS)
volatile u32 radiance_upper_capture[1 + UPPER_CAPTURE_ROWS * UPPER_CAPTURE_ROW_WORDS];
static void *radiance_upper_capture_actor;
static int radiance_upper_capture_armed;

static void radiance_upper_capture_arm(void *actor,int armed)
{
    if(actor)radiance_upper_capture_actor=actor;
    if(armed&&!radiance_upper_capture_armed)radiance_upper_capture[0]=0;
    radiance_upper_capture_armed=armed?1:0;
}

static void radiance_upper_capture_maybe(void *obj)
{
    volatile u32 *cap=radiance_upper_capture;
    unsigned rows=cap[0];
    if(!radiance_upper_capture_armed||rows>=UPPER_CAPTURE_ROWS)return;
    void *actor=radiance_upper_capture_actor;
    if(!actor)return;
    unsigned frame_bits=word(actor?actor:obj,0x500);
    if(rows&&cap[1+(rows-1)*UPPER_CAPTURE_ROW_WORDS]==frame_bits)return;
    unsigned records=word(obj,0x494);
    const unsigned char *map=(const unsigned char *)(uptr)word(obj,0x498);
    if(!records||!map)return;
    unsigned base=1+rows*UPPER_CAPTURE_ROW_WORDS;
    cap[base]=frame_bits;
    radiance_pose_write_log[10]=records;
    radiance_pose_write_log[11]=(u32)(uptr)map;
    radiance_pose_write_log[12]=(u32)map[0]|((u32)map[1]<<8)|((u32)map[2]<<16)|((u32)map[3]<<24);
    for(unsigned j=1;j<=UPPER_CAPTURE_JOINTS;++j){
        unsigned slot=map[j];
        unsigned o=base+1+(j-1)*UPPER_CAPTURE_WORDS;
        if(slot==0xffu){
            for(unsigned k=0;k<UPPER_CAPTURE_WORDS;++k)cap[o+k]=0;
            continue;
        }
        const volatile u32 *r=(const volatile u32 *)(uptr)(records+slot*0xa0u+0x10u);
        for(unsigned k=0;k<UPPER_CAPTURE_WORDS;++k)cap[o+k]=r[k];
    }
    cap[0]=rows+1;
}
#endif

static struct {
    void *actor;
    unsigned valid,written,rebased,installed;
    const float *record;
    unsigned char seen[POSE_WRITE_JOINTS];
    float base[POSE_WRITE_JOINTS][3];
    u32 last[POSE_WRITE_JOINTS];
} radiance_pose_write_state;

static const float *(*radiance_pose_write_original)(void *,u32);

static const float *radiance_pose_write_hook(void *obj,u32 joint);

static void radiance_pose_write_install(void *actor)
{
    volatile u32 *log=radiance_pose_write_log;
    if(actor)log[5]=(u32)(uptr)actor;
    ++log[0];
    if(radiance_pose_write_state.installed)return;
    radiance_pose_write_state.installed=1;
    radiance_pose_write_original=0;
    forge_hook_create((void *)(main_base+0x27C40C),(void *)radiance_pose_write_hook,
        (void **)&radiance_pose_write_original);
    log[4]=(u32)(uptr)radiance_pose_write_original;
}

static int radiance_pose_write_target(u32 joint)
{
    if(joint==0||joint>=0x100u)return 0;
    if(ML_RADIANCE_POSE_WRITE_JOINT==POSE_WRITE_ALL)return 1;
    return joint==ML_RADIANCE_POSE_WRITE_JOINT;
}

static void radiance_pose_write_store(float *m,unsigned idx)
{
    union{float f;u32 u;}cur;
    cur.f=m[12];
    if(!radiance_pose_write_state.seen[idx]||cur.u!=radiance_pose_write_state.last[idx]){
        /* The game replaced the record since our last store: rebase on it. */
        radiance_pose_write_state.base[idx][0]=m[12];
        radiance_pose_write_state.base[idx][1]=m[13];
        radiance_pose_write_state.base[idx][2]=m[14];
        if(radiance_pose_write_state.seen[idx])++radiance_pose_write_state.rebased;
        radiance_pose_write_state.seen[idx]=1;
    }
    m[12]=radiance_pose_write_state.base[idx][0]+ML_RADIANCE_POSE_WRITE_OFFSET;
    m[13]=radiance_pose_write_state.base[idx][1];
    m[14]=radiance_pose_write_state.base[idx][2];
    cur.f=m[12];
    radiance_pose_write_state.last[idx]=cur.u;
    ++radiance_pose_write_state.written;
}

static const float *radiance_pose_write_hook(void *obj,u32 joint)
{
    volatile u32 *log=radiance_pose_write_log;
    const float *result=radiance_pose_write_original?radiance_pose_write_original(obj,joint):0;
    if(!result)return result;
    if((void *)obj!=(void *)(uptr)log[5])return result;
#if ML_RADIANCE_UPPER_CAPTURE
    radiance_upper_capture_maybe(obj);
#endif
    float *m=(float *)(uptr)result;
    union{float f;u32 u;}cur;
#if ML_RADIANCE_POSE_WRITE_DUMP
    /* One read-only snapshot of the whole table: count, base pointer, the
     * joint->slot byte map, and eight words per slot (the four words before the
     * matrix, the world translation at +0x40..+0x48, and the quaternion at +0x60). */
    if(!log[2]){
        unsigned records=word(obj,0x494);
        unsigned count=word(obj,0x490)&0xffu;
        log[2]=1u;
        log[0]=count;
        log[1]=records;
        const unsigned char *map=(const unsigned char *)(uptr)word(obj,0x498);
        for(unsigned i=0;map&&i<64u;++i)
            log[POSE_WRITE_MAP_BASE+i/4u]|=(u32)map[i]<<((i%4u)*8u);
        for(unsigned s=0;s<count&&s<POSE_WRITE_DUMP_SLOTS;++s){
            const volatile u32 *r=(const volatile u32 *)(uptr)(records+s*0xa0u);
            unsigned o=POSE_WRITE_DUMP_BASE+s*8u;
            log[o+0]=r[0];
            log[o+1]=r[1];
            log[o+2]=r[2];
            log[o+3]=r[3];
            log[o+4]=r[16];   /* matrix translation X, byte +0x40 */
            log[o+5]=r[17];
            log[o+6]=r[18];
            log[o+7]=r[24];   /* quaternion X, byte +0x60 */
        }
    }
#endif
    unsigned j=joint;
#if ML_RADIANCE_POSE_WRITE_SLOTS
    /* Whole-array pass: the accessor call is the last point before the consumer
     * reads the records, so deform every slot here and see whether the skinned
     * mesh follows. Joint index is irrelevant in this mode. */
    {
        unsigned records=word(obj,0x494);
        unsigned count=word(obj,0x490)&0xffu;
        if(records&&count>1u){
            unsigned limit=count;
            if(ML_RADIANCE_POSE_WRITE_SLOT_LIMIT&&ML_RADIANCE_POSE_WRITE_SLOT_LIMIT<count)
                limit=ML_RADIANCE_POSE_WRITE_SLOT_LIMIT;
            for(unsigned slot=1u;slot<limit;++slot)
                radiance_pose_write_store((float *)(uptr)(records+slot*0xa0u+0x10u),slot);
            ++log[1];
            log[2]=radiance_pose_write_state.written;
            log[3]=radiance_pose_write_state.rebased;
            return result;
        }
    }
#endif
#if ML_RADIANCE_POSE_WRITE_MAP
    /* Mapping pass: count and remember where each bone sits, write nothing. */
    if(joint>=1u&&joint<0x100u){
        unsigned slot=POSE_WRITE_MAP_BASE;
        for(unsigned i=0;i<POSE_WRITE_MAP_ENTRIES;++i){
            u32 key=log[POSE_WRITE_MAP_BASE+i*5];
            if(key==0u){
                log[POSE_WRITE_MAP_BASE+i*5]=joint+1u;
                log[POSE_WRITE_MAP_BASE+i*5+1]=1;
                for(unsigned k=0;k<3;++k){union{float f;u32 u;}t;t.f=m[12+k];
                    log[POSE_WRITE_MAP_BASE+i*5+2+k]=t.u;}
                ++log[1];
                return result;
            }
            if(key==joint+1u){
                ++log[POSE_WRITE_MAP_BASE+i*5+1];
                ++log[1];
                return result;
            }
        }
        ++log[1];
        return result;
    }
#endif
    if(!radiance_pose_write_target(joint))return result;
    ++log[1];
    radiance_pose_write_store(m,j);
    log[2]=radiance_pose_write_state.written;
    log[3]=radiance_pose_write_state.rebased;
    log[6]=(u32)(uptr)result;
    cur.f=radiance_pose_write_state.base[j][0];
    log[7]=cur.u;
    return result;
}
#endif
#endif




