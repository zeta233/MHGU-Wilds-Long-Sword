#ifndef RADIANCE_REBUILD_WATCH_H
#define RADIANCE_REBUILD_WATCH_H
/* Runtime questions about the pose path (rounds 41-42).
 *
 * POSE-WRITER-ANALYSIS.md identified 0x93F200 as the per-frame joint-record rebuild.
 * Round 41 hooked it together with two controls and found it **never runs** (0 entries)
 * while the post-update step 0x950F50 fired 12294 times and the slot-0x54 pose accessor
 * 0x27C40C fired 1520 times. So guest hooks do reach the recompiled code and the
 * analysis singled out a function that is not on the frame path.
 *
 * Round 42 adds what the accessor is actually used for: which objects the game reads
 * poses from, how many times, and which joint indices 閳?i.e. whether the actor pointer
 * the mod writes to is even one of the objects being read.
 *
 * Read-only: counters and small histograms, no writes to game data.
 *
 * Log layout (u32), TAIL = 10 + RRW_MAX*3:
 *   [0]                    distinct objects listed by the rebuild hook (<= RRW_MAX)
 *   [1+3i]/[2+3i]/[3+3i]   rebuild object / node count / record array
 *   [2+RRW_MAX*3]          install calls
 *   [3+RRW_MAX*3]          rebuild entries
 *   [4+RRW_MAX*3]          rebuild trampoline (0 => install failed)
 *   [5+RRW_MAX*3]          rebuild target
 *   [6+..]/[7+..]          post-update / accessor trampolines
 *   [8+..]/[9+..]          post-update / accessor entries
 *   TAIL                   caller slots used (<= RRW_CALLERS; NOT meaningful, see below)
 *   TAIL+1+2i/+2+2i        caller address / count
 *   ACC                    accessor object slots used (<= RRW_OBJECTS)
 *   ACC+1+4i               object pointer
 *   ACC+2+4i               read count
 *   ACC+3+4i / +4+4i       lowest / highest joint index read
 *
 * The caller slots are kept but useless: the forge trampoline does not expose the
 * guest's return address to __builtin_return_address, so those addresses do not land
 * on call sites.
 */
#if ML_RADIANCE_REBUILD_WATCH
#include "world_core.h"

#define RRW_MAX 48
#define RRW_CALLERS 8
#define RRW_OBJECTS 8
#define RRW_TAIL (10 + RRW_MAX * 3)
#define RRW_CALLER_BASE RRW_TAIL
#define RRW_ACC_BASE (RRW_CALLER_BASE + 1 + RRW_CALLERS * 2)
#define RRW_PROBE_JOINT 12u
#define RRW_PROBE_ACTOR 18u        /* filled by the harness/patch below */
#define RRW_PROBE_OFFSET 40.f

#define RRW_RT (RRW_ACC_BASE + 1 + RRW_OBJECTS * 4)   /* round-trip slots */
volatile u32 radiance_rebuild_watch_log[RRW_RT + 16];
static float rrw_probe_saved;

static void (*rrw_rebuild_original)(void *);
static void (*rrw_update_original)(void *);
static const float *(*rrw_accessor_original)(void *,u32);
static void (*rrw_writer_original)(void *,void *,u32,u32);
static unsigned rrw_installed;

static void rrw_rebuild_hook(void *obj);
static void rrw_update_hook(void *obj);
static const float *rrw_accessor_hook(void *obj,u32 joint);
static void rrw_writer_hook(void *obj,void *transform,u32 joint,u32 secondary);

static void rrw_record_caller(u32 caller)
{
    volatile u32 *log=radiance_rebuild_watch_log;
    unsigned n=log[RRW_CALLER_BASE];
    for(unsigned i=0;i<n&&i<RRW_CALLERS;++i)
        if(log[RRW_CALLER_BASE+1+i*2]==caller){
            ++log[RRW_CALLER_BASE+2+i*2];
            return;
        }
    if(n<RRW_CALLERS){
        log[RRW_CALLER_BASE+1+n*2]=caller;
        log[RRW_CALLER_BASE+2+n*2]=1;
        log[RRW_CALLER_BASE]=n+1;
    }
}

static void radiance_rebuild_watch_install(void *actor)
{
    volatile u32 *log=radiance_rebuild_watch_log;
    if(actor)log[RRW_PROBE_ACTOR]=(u32)(uptr)actor;
    ++log[2+RRW_MAX*3];
    if(rrw_installed)return;
    rrw_installed=1;
    rrw_rebuild_original=0;
    forge_hook_create((void *)(main_base+0x93F200),(void *)rrw_rebuild_hook,(void **)&rrw_rebuild_original);
    log[4+RRW_MAX*3]=(u32)(uptr)rrw_rebuild_original;
    log[5+RRW_MAX*3]=(u32)(uptr)(main_base+0x93F200);
    rrw_update_original=0;
    forge_hook_create((void *)(main_base+0x950F50),(void *)rrw_update_hook,(void **)&rrw_update_original);
    log[6+RRW_MAX*3]=(u32)(uptr)rrw_update_original;
    rrw_accessor_original=0;
    forge_hook_create((void *)(main_base+0x27C40C),(void *)rrw_accessor_hook,(void **)&rrw_accessor_original);
    log[7+RRW_MAX*3]=(u32)(uptr)rrw_accessor_original;
    /* Control: the leaf matrix writer 0x948148. If this fires, the rebuild really is
     * running and only the 0x93F200 hook is being bypassed; if it stays 0 as well,
     * the records are refreshed by some other code entirely. */
    rrw_writer_original=0;
    forge_hook_create((void *)(main_base+0x948148),(void *)rrw_writer_hook,(void **)&rrw_writer_original);
    log[RRW_RT+8]=(u32)(uptr)rrw_writer_original;
}

static void rrw_rebuild_hook(void *obj)
{
    volatile u32 *log=radiance_rebuild_watch_log;
    ++log[3+RRW_MAX*3];
    if(rrw_rebuild_original)rrw_rebuild_original(obj);
    unsigned listed=log[0];
    for(unsigned i=0;i<listed&&i<RRW_MAX;++i)
        if((void *)(uptr)log[1+i*3]==obj)return;
    if(listed<RRW_MAX){
        log[1+listed*3]=(u32)(uptr)obj;
        log[2+listed*3]=word(obj,0x490);
        log[3+listed*3]=word(obj,0x494);
        log[0]=listed+1;
    }
}

static void rrw_update_hook(void *obj)
{
    ++radiance_rebuild_watch_log[8+RRW_MAX*3];
    if(rrw_update_original)rrw_update_original(obj);
}

static const float *rrw_accessor_hook(void *obj,u32 joint)
{
    volatile u32 *log=radiance_rebuild_watch_log;
    ++log[9+RRW_MAX*3];
    rrw_record_caller((u32)(uptr)__builtin_return_address(0));
    unsigned base=RRW_ACC_BASE;
    unsigned n=log[base];
    unsigned slot=0xffffffffu;
    for(unsigned i=0;i<n&&i<RRW_OBJECTS;++i)
        if((void *)(uptr)log[base+1+i*4]==obj){slot=i;break;}
    if(slot==0xffffffffu&&n<RRW_OBJECTS){
        slot=n;
        log[base+1+n*4]=(u32)(uptr)obj;
        log[base+2+n*4]=0;
        log[base+3+n*4]=joint;
        log[base+4+n*4]=joint;
        log[base]=n+1;
    }
    if(slot!=0xffffffffu){
        ++log[base+2+slot*4];
        if(joint<log[base+3+slot*4])log[base+3+slot*4]=joint;
        if(joint>log[base+4+slot*4])log[base+4+slot*4]=joint;
    }
    /* Round 42b: does anything rewrite the record after this read? On the first
     * actor/joint-12 access remember the translation, then on every later access
     * compare what is in the record with what we last wrote into it (saved+40).
     * A readback of saved means a writer ran in between; saved+40 means our value
     * survived, i.e. the record is the last thing the consumer sees. */
    const float *result=rrw_accessor_original?rrw_accessor_original(obj,joint):0;
    if(result&&joint==RRW_PROBE_JOINT&&obj==(void *)(uptr)log[RRW_PROBE_ACTOR]){
        float *m=(float *)(uptr)result;
        /* Compare this read with what we wrote on the previous access: equal means
         * nothing rewrote the record in between (our value is what the consumer
         * sees); different means a writer replaced it after we touched it. */
        union{float f;u32 u;}v;
        v.f=m[12];
        if(log[RRW_RT+1]){
            ++log[RRW_RT+3];
            if(log[RRW_RT+0]&&v.u==log[RRW_RT+0])++log[RRW_RT+5];   /* survived */
            else ++log[RRW_RT+4];                                   /* overwritten */
        }
        log[RRW_RT+7]=v.u;
        m[12]=v.f+RRW_PROBE_OFFSET;
        union{float f;u32 u;}w;
        w.f=m[12];
        log[RRW_RT+0]=w.u;                /* what we just wrote */
        log[RRW_RT+6]=w.u;
        log[RRW_RT+1]=1;
        ++log[RRW_RT+2];                  /* writes */
    }
    return result;
}

/* Round 44 control: the leaf matrix writer 0x948148 (signature from its only caller
 * 0x93F4C4: r0=obj, r1=dest scratch matrix, r2=joint index, r3=secondary flag).
 * Counting these calls separates the two explanations for a silent rebuild:
 *   fires>0  -> the rebuild does run, only the 0x93F200 entry hook is bypassed;
 *   fires==0 -> the per-frame refresh comes from a different code path entirely. */
static void rrw_writer_hook(void *obj,void *transform,u32 joint,u32 secondary)
{
    volatile u32 *log=radiance_rebuild_watch_log;
    ++log[RRW_RT+9];
    log[RRW_RT+10]=(u32)(uptr)obj;
    log[RRW_RT+11]=joint;
    log[RRW_RT+12]=(u32)(uptr)transform;
    if(obj==(void *)(uptr)log[RRW_PROBE_ACTOR])++log[RRW_RT+13];
    if(joint==RRW_PROBE_JOINT)++log[RRW_RT+14];
    if(obj==(void *)(uptr)log[RRW_PROBE_ACTOR]&&joint==RRW_PROBE_JOINT)++log[RRW_RT+15];
    if(rrw_writer_original)rrw_writer_original(obj,transform,joint,secondary);
}
#endif
#endif



