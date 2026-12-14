#ifndef RADIANCE_POSE_PROBE_H
#define RADIANCE_POSE_PROBE_H
/* One-shot in-game probe for the hunter pose buffer.
 *
 * Static analysis (POSE-ACCESSOR-ANALYSIS.md) shows vtable slot +0x54 is a leaf
 * address computation: [this+0x494] + map[joint]*0xA0 + 0x10, falling back to
 * this+0xB0. Round 6 confirmed in-game that joint(-1) really returns this+0xB0
 * and that the per-joint record array is stable and writable without crashing.
 * It also showed that a write performed from the controller tick does not
 * survive to the next sample and produces no visible displacement, i.e. the
 * animation evaluator runs after the tick.
 *
 * This build therefore moves the write into preview_placement(), which the game
 * calls when it places the weapon/scabbard, i.e. after the pose was evaluated.
 * If the render samples the same matrices, the hand must visibly move.
 *
 * Results go to `radiance_pose_probe_log` because log_event() is compiled out
 * unless ML_TRACE_EVENTS is enabled. A harness reads the array by symbol.
 *
 * Log layout (u32; floats stored as IEEE-754 bit patterns):
 *   [0]  phase: 1 window running, 2 finished/restored, 3 aborted
 *   [1]  root pointer returned by joint(-1)
 *   [2]  hunter + 0xB0
 *   [3]  joint POSE_PROBE_JOINT matrix pointer
 *   [4]  hunter object
 *   [5]  root == hunter + 0xB0 (1/0)
 *   [6..8]  original translation components 12..14
 *   [9]  value written (original X + POSE_PROBE_OFFSET)
 *   [10] window samples counted by the controller tick
 *   [11] readback in the placement hook before the first write
 *   [12] readback in the placement hook at POSE_PROBE_MID
 *   [13] readback after restore
 *   [14] restores performed
 *   [15] placement-hook writes performed (0 => the hook never ran)
 */
#if ML_RADIANCE_POSE_PROBE
#include "world_core.h"

#define POSE_PROBE_JOINT 12
#define POSE_PROBE_SAMPLES 90
#define POSE_PROBE_MID 45
#define POSE_PROBE_OFFSET 40.f

volatile u32 radiance_pose_probe_log[16];

static struct {
    void *actor;
    unsigned epoch,phase,samples,writes;
    float saved[16];
    float *matrix;
} radiance_pose_probe_state;

static void pose_probe_install_rebuild_hook(void);

static float *world_pose_matrix(void *a,u32 joint)
{
    return (float *)(uintptr_t)((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,joint);
}

static void pose_probe_float(unsigned slot,float value)
{
    union{float f;u32 u;}v;
    v.f=value;
    radiance_pose_probe_log[slot]=v.u;
}

static void pose_probe_restore(void)
{
    float *m=radiance_pose_probe_state.matrix;
    if(!m)return;
    for(unsigned i=0;i<16;++i)m[i]=radiance_pose_probe_state.saved[i];
    ++radiance_pose_probe_log[14];
    radiance_pose_probe_state.phase=2;
    radiance_pose_probe_log[0]=2;
    pose_probe_float(13,m[12]);
}

/* Controller tick: only opens and closes the window. */
static void radiance_pose_probe(void *a,int holding)
{
    volatile u32 *log=radiance_pose_probe_log;
    if(radiance_pose_probe_state.phase>=2)return;
    if(!holding){
        pose_probe_restore();
        return;
    }
    if(radiance_pose_probe_state.actor!=a||radiance_pose_probe_state.epoch!=byte(a,AREA)){
        radiance_pose_probe_state=(__typeof__(radiance_pose_probe_state)){0};
        radiance_pose_probe_state.actor=a;
        radiance_pose_probe_state.epoch=byte(a,AREA);
        log[0]=0;
    }
    if(radiance_pose_probe_state.phase==0){
        float *root=world_pose_matrix(a,0xffffffffu);
        float *m=world_pose_matrix(a,POSE_PROBE_JOINT);
        log[1]=(u32)(uptr)root;
        log[2]=(u32)(uptr)((char *)a+0xb0);
        log[3]=(u32)(uptr)m;
        log[4]=(u32)(uptr)a;
        log[5]=root&&log[1]==log[2];
        if(!m){
            log[0]=3;
            radiance_pose_probe_state.phase=2;
            return;
        }
        for(unsigned i=0;i<16;++i)radiance_pose_probe_state.saved[i]=m[i];
        for(unsigned i=0;i<3;++i)pose_probe_float(6+i,radiance_pose_probe_state.saved[12+i]);
        radiance_pose_probe_state.matrix=m;
        radiance_pose_probe_state.phase=1;
        log[0]=1;
        pose_probe_install_rebuild_hook();
    }
    if(radiance_pose_probe_state.samples>=POSE_PROBE_SAMPLES){
        pose_probe_restore();
        return;
    }
    log[10]=++radiance_pose_probe_state.samples;
}

/* Quat-source probe (round 15). POSE-WRITER-ANALYSIS.md found that record+0x10
 * is a per-frame derived cache rebuilt from the quaternion at record+0x60 by
 * 0x93F200, which runs late in the frame. That is why round 6's matrix write
 * never survived. The quat source is written earlier, so writing record+0x60
 * from the controller tick should be picked up by the rebuild. */
#define POSE_PROBE_QUAT_OFFSET 0x60
#define POSE_PROBE_QUAT_INDEX 12
#define POSE_PROBE_ANGLE_DEGREES 40.f

static struct { void *actor; unsigned epoch,writes; float saved[4]; float *record; } radiance_quat_probe_state;

static void radiance_pose_probe_quat(void *a,int holding)
{
    volatile u32 *log=radiance_pose_probe_log;
    if(!holding){
        if(radiance_quat_probe_state.record){
            for(unsigned i=0;i<4;++i)radiance_quat_probe_state.record[i]=radiance_quat_probe_state.saved[i];
            radiance_quat_probe_state.record=0;
            log[0]=2;
        }
        return;
    }
    if(radiance_quat_probe_state.actor!=a||radiance_quat_probe_state.epoch!=byte(a,AREA)){
        radiance_quat_probe_state=(__typeof__(radiance_quat_probe_state)){0};
        radiance_quat_probe_state.actor=a;
        radiance_quat_probe_state.epoch=byte(a,AREA);
        void *records=(void *)(uptr)word(a,0x494);
        const unsigned char *map=(const unsigned char *)(uptr)word(a,0x498);
        unsigned slot=map?map[POSE_PROBE_QUAT_INDEX]:0xff;
        log[1]=(u32)(uptr)records;log[2]=(u32)slot;log[3]=0;log[4]=(u32)(uptr)a;log[5]=0;
        if(!records||slot==0xff){
            log[0]=3;
            radiance_quat_probe_state.epoch=0xffffffffu;
            return;
        }
        float *record=(float *)((uptr)records+slot*0xa0);
        radiance_quat_probe_state.record=record+POSE_PROBE_QUAT_OFFSET/4;
        for(unsigned i=0;i<4;++i)radiance_quat_probe_state.saved[i]=radiance_quat_probe_state.record[i];
        for(unsigned i=0;i<4;++i)pose_probe_float(6+i,radiance_quat_probe_state.saved[i]);
        log[0]=1;
    }
    float *q=radiance_quat_probe_state.record;
    if(!q)return;
    /* Post-multiply by a rotation about the local Z axis: visible on the hand
     * and its weapon without breaking the quaternion's unit length.
     * sin/cos of 20 degrees, i.e. half of POSE_PROBE_ANGLE_DEGREES. */
    const float sr=0.3420201433f,cr=0.9396926208f;
    float x=q[0],y=q[1],z=q[2],w=q[3];
    q[0]=x*cr+y*sr;
    q[1]=y*cr-x*sr;
    q[2]=z*cr+w*sr;
    q[3]=w*cr-z*sr;
    ++radiance_quat_probe_state.writes;
    log[15]=radiance_quat_probe_state.writes;
    log[10]=radiance_quat_probe_state.writes;
}

/* Late-write probe (round 15b). POSE-WRITER-ANALYSIS.md located the per-frame
 * joint-record rebuild at image 0x93F200 (takes the object in r0; stride 0xA0;
 * matrix cache at record+0x10 derived from the quaternion at record+0x60). The
 * round-6 write never survived because that rebuild runs after the controller
 * tick. Hooking the rebuild, calling the original, then writing means our value
 * is the last thing stored before the frame is drawn. */
static void (*radiance_rebuild_original)(void *);
static unsigned radiance_rebuild_installed;

static void radiance_pose_probe_after_rebuild(void *obj);

static void radiance_rebuild_hook(void *obj)
{
    radiance_rebuild_original(obj);
    radiance_pose_probe_after_rebuild(obj);
}

static void pose_probe_install_rebuild_hook(void)
{
    if(radiance_rebuild_installed)return;
    radiance_rebuild_installed=1;
    forge_hook_create((void *)(main_base+0x93F200),(void *)radiance_rebuild_hook,
        (void **)&radiance_rebuild_original);
}

static void radiance_pose_probe_after_rebuild(void *obj)
{
    volatile u32 *log=radiance_pose_probe_log;
    if(radiance_pose_probe_state.phase!=1)return;
    if(radiance_pose_probe_state.actor!=obj)return;
    float *m=radiance_pose_probe_state.matrix;
    if(!m)return;
    unsigned writes=radiance_pose_probe_state.writes;
    if(writes==0)pose_probe_float(11,m[12]);
    else if(writes==POSE_PROBE_MID)pose_probe_float(12,m[12]);
    m[12]=radiance_pose_probe_state.saved[12]+POSE_PROBE_OFFSET;
    m[13]=radiance_pose_probe_state.saved[13];
    m[14]=radiance_pose_probe_state.saved[14];
    if(writes==0)pose_probe_float(9,m[12]);
    ++radiance_pose_probe_state.writes;
    log[15]=radiance_pose_probe_state.writes;
}

/* Placement hook: runs after the animation evaluator, so a write here survives
 * until the attachment placement and (if the render shares the buffer) the
 * draw itself. */
static void radiance_pose_probe_late(void *a)
{
    volatile u32 *log=radiance_pose_probe_log;
    if(radiance_pose_probe_state.phase!=1)return;
    if(radiance_pose_probe_state.actor!=a)return;
    float *m=radiance_pose_probe_state.matrix;
    if(!m)return;
    unsigned writes=radiance_pose_probe_state.writes;
    if(writes==0)pose_probe_float(11,m[12]);
    else if(writes==POSE_PROBE_MID)pose_probe_float(12,m[12]);
    m[12]=radiance_pose_probe_state.saved[12]+POSE_PROBE_OFFSET;
    m[13]=radiance_pose_probe_state.saved[13];
    m[14]=radiance_pose_probe_state.saved[14];
    if(writes==0)pose_probe_float(9,m[12]);
    ++radiance_pose_probe_state.writes;
    log[15]=radiance_pose_probe_state.writes;
}
#endif
#endif
