#ifndef RADIANCE_UPPER_DRIVE_H
#define RADIANCE_UPPER_DRIVE_H
/* Round54: replay the baked radiance upper-body track over the native legs.
 *
 * History: rounds 45-53 established that a write performed inside the slot-0x54
 * accessor (0x27C40C) is seen by the renderer (+100 offset changes the character
 * box; +150 on joint 8 flings the weapon), and the baked track recomposes to the
 * captured matrices with 1e-5 error offline. Yet every attempt to drive the joints
 * tore the model apart. This build adds a self test: ML_RADIANCE_UPPER_SELFTEST
 * loads each record matrix and stores it straight back, with no composition. If the
 * self-test frame looks identical to a frame with no driving, the store path is
 * sound; if it tears too, the load/store conversion is at fault.
 */
#if ML_RADIANCE_UPPER_DRIVE
#include "world_core.h"
#include "radiance_upper_data.h"

#define UD_JOINTS 20
#define UD_MAT 12
#ifndef ML_RADIANCE_UPPER_SELFTEST
#define ML_RADIANCE_UPPER_SELFTEST 0
#endif
#ifndef ML_RADIANCE_UPPER_JOINT_MAX
#define ML_RADIANCE_UPPER_JOINT_MAX 12
#endif
#ifndef ML_RADIANCE_UPPER_OFFSET
#define ML_RADIANCE_UPPER_OFFSET 0.f
#endif
#ifndef ML_RADIANCE_UPPER_ALTERNATE
#define ML_RADIANCE_UPPER_ALTERNATE 0
#endif
#ifndef ML_RADIANCE_UPPER_ALWAYS
#define ML_RADIANCE_UPPER_ALWAYS 0
#endif

volatile u32 radiance_upper_drive_log[8];

static const float *(*ud_accessor_original)(void *,u32);
static void *ud_target;
static unsigned ud_installed,ud_on,ud_writes,ud_calls;
static float ud_pelvis[UD_MAT];
static void *ud_pelvis_obj;
static int ud_pelvis_valid;
static float ud_row_latched;
static int ud_latched;

/* Parent joint per joint number, from the record table's depth field. */
static const signed char ud_parent[UD_JOINTS+1]={
    0,0,1,2,3,3,5,6,7,3,9,10,11,0,1,1,1,1,17,18};

static void ud_compose(const float *a,const float *b,float *out)
{
    for(int i=0;i<3;++i){
        for(int j=0;j<3;++j)
            out[i*4+j]=a[i*4]*b[j]+a[i*4+1]*b[4+j]+a[i*4+2]*b[8+j];
        out[i*4+3]=a[i*4]*b[3]+a[i*4+1]*b[7]+a[i*4+2]*b[11]+a[i*4+3];
    }
}

/* Record layout: floats 0..2 / 4..6 / 8..10 are rotation rows, 12..14 translation.
 * The track packs a 3x4 (translation in slots 3/7/11), so convert both ways. */
static void ud_load_4x4(const float *src,float *out)
{
    out[0]=src[0];out[1]=src[1];out[2]=src[2];out[3]=src[12];
    out[4]=src[4];out[5]=src[5];out[6]=src[6];out[7]=src[13];
    out[8]=src[8];out[9]=src[9];out[10]=src[10];out[11]=src[14];
}

static void ud_store_4x4(const float *in,float *dst)
{
    dst[0]=in[0];dst[1]=in[1];dst[2]=in[2];dst[3]=0.f;
    dst[4]=in[4];dst[5]=in[5];dst[6]=in[6];dst[7]=0.f;
    dst[8]=in[8];dst[9]=in[9];dst[10]=in[10];dst[11]=0.f;
    dst[12]=in[3];dst[13]=in[7];dst[14]=in[11];dst[15]=1.f;
}

static float ud_frame_to_row(float frame)
{
    float row=(frame-ML_UPPER_FIRST_FRAME)*(float)(ML_UPPER_ROWS-1)/
        (ML_UPPER_LAST_FRAME-ML_UPPER_FIRST_FRAME);
    if(row<0.f)row=0.f;
    if(row>(float)(ML_UPPER_ROWS-1))row=(float)(ML_UPPER_ROWS-1);
    return row;
}

static void ud_sample(unsigned joint,float row,float *out)
{
    int r0=(int)row;
    if(r0<0)r0=0;
    if(r0>ML_UPPER_ROWS-1)r0=ML_UPPER_ROWS-1;
    int r1=r0+1<ML_UPPER_ROWS?r0+1:r0;
    float f=row-(float)r0;
    if(f<0.f)f=0.f;
    if(r1==r0)f=0.f;
    const float *a=ml_upper_track[r0][joint-1];
    const float *b=ml_upper_track[r1][joint-1];
    for(int i=0;i<ML_UPPER_STRIDE;++i)out[i]=a[i]+(b[i]-a[i])*f;
}

static void radiance_upper_drive_write(void *obj)
{
    volatile u32 *log=radiance_upper_drive_log;
    if(!ud_on||!obj)return;
    unsigned records=word(obj,0x494);
    const unsigned char *map=(const unsigned char *)(uptr)word(obj,0x498);
    if(!records||!map)return;
    unsigned pelvis=map[1];
    if(pelvis==0xffu)return;
    log[4]=pelvis;

    float world[UD_JOINTS+1][UD_MAT];
    float candidate[UD_MAT];
    ud_load_4x4((const float *)(uptr)(records+pelvis*0xa0u+0x10u),candidate);
    float reach=candidate[3]+candidate[7]+candidate[11];
    float mag=(reach<0.f?-reach:reach);
    /* Round60: use THIS frame's pelvis only. A cached pelvis was the prime suspect
     * for the upper body being anchored somewhere else (round 59 saw the drive phase
     * bring huge geometry right up to the pinned camera). If the record still reads
     * as zeros, skip the frame entirely instead of reusing an old anchor. */
    if(mag<=1.f)return;
    for(int i=0;i<UD_MAT;++i)ud_pelvis[i]=candidate[i];

    float frame=real(obj,0x500);
    if(frame>=ML_UPPER_FIRST_FRAME-1.f&&frame<=ML_UPPER_LAST_FRAME+1.f){
        ud_row_latched=ud_frame_to_row(frame);
        ud_latched=1;
    }
    if(!ud_latched)return;
    float row=ud_row_latched;
    log[3]=(u32)(row*1000.f);
    {union{float f;u32 u;}v;v.f=frame;log[5]=v.u;}

    /* Round69: zero-init and track readiness. Skipping a joint (0xff in the map)
     * used to leave its slot full of stack garbage, and every child composed on that
     * garbage exploded into millions of units (measured: hand x 1067451 while the
     * pelvis read a sane 3291). */
    unsigned char ready[UD_JOINTS+1];
    for(int k=0;k<=UD_JOINTS;++k){
        ready[k]=0;
        for(int i=0;i<UD_MAT;++i)world[k][i]=0.f;
    }
    for(int i=0;i<UD_MAT;++i)world[1][i]=ud_pelvis[i];
    ready[1]=1;
    float local[ML_UPPER_STRIDE];
    for(unsigned j=2;j<=ML_RADIANCE_UPPER_JOINT_MAX;++j){
        unsigned slot=map[j];
        if(slot==0xffu)continue;
        float *dst=(float *)(uptr)(records+slot*0xa0u+0x10u);
#if ML_RADIANCE_UPPER_SELFTEST
        /* Straight round trip: read the record matrix and store it back. */
        float same[UD_MAT];
        ud_load_4x4(dst,same);
        ud_store_4x4(same,dst);
        ++ud_writes;
        log[0]=ud_writes;
#else
        if(!ready[(unsigned)ud_parent[j]])continue;
        ud_sample(j,row,local);
        float l34[UD_MAT];
        /* Round70: baked row is 9 rotation floats then 3 translation floats;
         * the composer wants a packed 3x4 (translation in slots 3/7/11). */
        l34[0]=local[0];l34[1]=local[1];l34[2]=local[2];l34[3]=local[9];
        l34[4]=local[3];l34[5]=local[4];l34[6]=local[5];l34[7]=local[10];
        l34[8]=local[6];l34[9]=local[7];l34[10]=local[8];l34[11]=local[11];
        ud_compose(world[(unsigned)ud_parent[j]],l34,world[j]);
        world[j][3]+=ML_RADIANCE_UPPER_OFFSET;
        world[j][7]+=ML_RADIANCE_UPPER_OFFSET;
        world[j][11]+=ML_RADIANCE_UPPER_OFFSET;
        ready[j]=1;
        ud_store_4x4(world[j],dst);
        if(j==8u){
            /* Round71: relative hand-to-pelvis vector in world units. This is the
             * invariant the two-clock cares about: it must stay put while the player
             * walks (the upper body keeps its stance, the lower body moves). */
            union{float f;u32 u;}v;
            v.f=world[8][3]-world[1][3];log[2]=v.u;
            v.f=world[8][7]-world[1][7];log[3]=v.u;
            v.f=world[8][11]-world[1][11];log[4]=v.u;
        }
        ++ud_writes;
        log[0]=ud_writes;
#endif
    }
}

static const float *ud_accessor_hook(void *obj,u32 joint)
{
    const float *result=ud_accessor_original?ud_accessor_original(obj,joint):0;
    if(ud_on){
        radiance_upper_drive_log[6]=(u32)(uptr)obj;
        if(!ud_target&&word(obj,0x494)&&word(obj,0x498))ud_target=obj;
        if(obj==ud_target){
            if(ML_RADIANCE_UPPER_ALTERNATE)ud_on=(((ud_calls/64u)&1u)==0u)?1u:0u;
            ++ud_calls;
            radiance_upper_drive_log[1]=ud_calls;
            radiance_upper_drive_log[7]=1;
            radiance_upper_drive_write(obj);
        }
    }
    return result;
}

static void radiance_upper_drive_install(void *actor)
{
    volatile u32 *log=radiance_upper_drive_log;
    if(ud_installed)return;
    ud_installed=1;
    ud_target=actor;
    ud_accessor_original=0;
    forge_hook_create((void *)(main_base+0x27C40C),(void *)ud_accessor_hook,
        (void **)&ud_accessor_original);
    log[2]=(u32)(uptr)ud_accessor_original;
}

static void radiance_upper_drive_set(void *actor,int on)
{
    if(ML_RADIANCE_UPPER_ALWAYS)on=1;
    if(actor&&!ud_target)ud_target=actor;
    if(on&&!ud_on){ud_latched=0;ud_row_latched=0.f;}
    ud_on=on?1u:0u;
    radiance_upper_drive_log[2]=ud_on;
}
#endif
#endif
