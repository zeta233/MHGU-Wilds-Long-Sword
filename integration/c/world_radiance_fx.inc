/* The projected cut keeps its birth point as the hunter moves past it. */
enum { RADIANCE_DRAW, RADIANCE_CONTACT, RADIANCE_FAN, RADIANCE_OVERLAY_COUNT };
#if ML_RECOMP_RUNTIME == 1
enum { RADIANCE_HEAT_BASE=3,RADIANCE_HEAT_TIP=4 };
#endif
enum { RADIANCE_SHEATH_LAYER=4,RADIANCE_SHEATH_SPARKS=12 };
typedef struct {
    void *actor;
    unsigned area,shown,release500,strike24;
    float born,position[3],axis[3],sheet_origin[3]; unsigned sheet_heading,sheet_latched;
} WRadianceOverlay;
static WRadianceOverlay world_radiance_layers[RADIANCE_OVERLAY_COUNT];
#if ML_RECOMP_RUNTIME == 1
static struct {
    void *actor;
    unsigned area,active;
    float born,released,gain;
} world_radiance_heat;
#endif
extern void ml_radiance_screen(unsigned,unsigned,unsigned,unsigned);

static void world_radiance_birth(void *a,unsigned layer,const float *position,unsigned heading,float pitch)
{
    WRadianceOverlay *effect=world_radiance_layers+layer;
    *effect=(WRadianceOverlay){.actor=a,.area=byte(a,AREA),.born=world_fx_now(),
        .axis={world_sin(heading),pitch,world_sin(heading+16384)}};
    for(unsigned k=0;k<3;++k)effect->position[k]=position[k];
}

static void world_radiance_anchor(void *a,float *point,unsigned heading,float forward,float height)
{
    point[0]=real(a,0x40)+forward*world_sin(heading);
    point[1]=real(a,0x44)+height;
    point[2]=real(a,0x48)+forward*world_sin(heading+16384);
}

static void world_radiance_flash_fx(void *a,float frame)
{
    unsigned heading=world.heading;
    float position[3];
    world_radiance_anchor(a,position,heading,144,142);
    world_radiance_birth(a,RADIANCE_DRAW,position,heading+16384,.40f);
    world_radiance_layers[RADIANCE_DRAW].release500=release500_id;
#if ML_RECOMP_RUNTIME == 1
    WRadianceOverlay *contact24=world_radiance_layers+RADIANCE_CONTACT;
    if(contact24->actor==a&&contact24->strike24==radiance_flash_id&&flash24_owned())
        world_radiance_layers[RADIANCE_DRAW].strike24=radiance_flash_id;
#endif
#if !ML_SWITCH_GUARD_DIAGNOSTICS
    world_radiance_view_cue(a,W_RAD_VIEW_DRAW);
#endif
    log_event("radiance_flash_foreground_fx",(u32)(uptr)a,(u32)(1000*frame),bind_generation,0);
    log_event("radiance_flash_blur_fx",(u32)(uptr)a,(u32)(1000*frame),bind_generation,0);
}

static void world_radiance_contact_fx(void *a,const void *contact)
{
    world_radiance_birth(a,RADIANCE_CONTACT,contact,world.heading+16384,.18f);
    world_radiance_layers[RADIANCE_CONTACT].release500=release500_id;
#if ML_RECOMP_RUNTIME == 1
    if(flash24_owned()){
        world_radiance_layers[RADIANCE_CONTACT].strike24=radiance_flash_id;
        world_radiance_layers[RADIANCE_DRAW].strike24=radiance_flash_id;
        ++flash24_selector[11];
    }
#endif
#if !ML_SWITCH_GUARD_DIAGNOSTICS
    world_radiance_view_cue(a,W_RAD_VIEW_CONTACT);
#endif
    log_event("radiance_flash_contact_fx",(u32)(uptr)a,(u32)(1000*real(a,FRAME)),bind_generation,0);
}

static void world_radiance_second_fx(void *a,float frame)
{
    if(world_sfx_seen&(1u<<22))return;
    world_sfx_seen|=1u<<22;
    unsigned heading=u16(a,HEADING);
    float position[3];
    world_radiance_anchor(a,position,heading,88,90);
    world_radiance_birth(a,RADIANCE_FAN,position,heading,.32f);

    /* The posed root flash replaces the old world-fixed swing spray. */
    WRadianceOverlay *fan=world_radiance_layers+RADIANCE_FAN;
    for(unsigned k=0;k<3;++k)fan->sheet_origin[k]=real(a,0x40+4*k);
    fan->sheet_heading=heading;
#if !ML_SWITCH_GUARD_DIAGNOSTICS
    world_radiance_view_cue(a,W_RAD_VIEW_FAN);
#endif
    log_event("radiance_second_fan_fx",(u32)(uptr)a,(u32)(1000*frame),bind_generation,0);
}

static unsigned world_radiance_project(const float *point,unsigned view,unsigned blade_space)
{
    _Alignas(16) float position[4]={point[0],point[1],point[2],1.f}, screen[4];
    ((void (*)(float *,const float *,unsigned))(main_base+0x551340))(screen,position,view);
    /* Include a quarter-screen margin so a large slash clips cleanly. */
    if(!(screen[3]>0&&screen[2]>0&&screen[0]>=-320&&screen[0]<1600&&screen[1]>=-180&&screen[1]<900))return 0;
    unsigned x=1+(unsigned)((screen[0]+320)*(4093.f/1920));
    /* The native viewport uses top-origin Y. The foreground strokes keep
     * their existing composition; tracked blade effects use the native Y. */
    float y_coord=blade_space?screen[1]+180.f:900.f-screen[1];
    unsigned y=1+(unsigned)(y_coord*(4093.f/1080));
    return x|(y<<12);
}

#if ML_RECOMP_RUNTIME
#include "radiance_packet.inc"
#endif

static struct {
    void *actor;
    unsigned area,next,projected;
    struct { float position[3],velocity[3],born,life; } sparks[RADIANCE_SHEATH_SPARKS];
} radiance_sheath_fx;

#if ML_ASCENDANCE_PROTOTYPE
/* Demo 13: bring the native ignition to the F23 cue. A separate
 * mesh projection below handles the late crest and sustained glow. */
enum {
    RADIANCE_ENTRY_FX_UID=0x3f7c, RADIANCE_ENTRY_FX_FLASH=0x3f66,
    RADIANCE_ENTRY_FX_FRAME=36, RADIANCE_ENTRY_FX_EMBERS=4,
    RADIANCE_ENTRY_EMBER_FIRST=0x3f90,
    RADIANCE_ENTRY_PLUME_UID=0x3fc3,      /* iai_line_iai_white */
    RADIANCE_ENTRY_PLUME_UNTIL=67,
    RADIANCE_ENTRY_PLUME_STEP=6,
    RADIANCE_ENTRY_LOOP_UID=0x3f7d,      /* flash_3f7d, sibling of the anchor glow */
    RADIANCE_ENTRY_LOOP_UNTIL=86,        /* the stance frame */
    RADIANCE_ENTRY_LOOP_STEP=12
};
static struct { void *actor; unsigned epoch, plume, loop; } radiance_entry_fx;

static void world_radiance_entry_fx(void *a,float frame)
{
    if(ascendance.radiance!=RADIANCE_HOLD||world.move!=W_SHEATHE){
        radiance_entry_fx=(__typeof__(radiance_entry_fx)){0};
        return;
    }
    unsigned epoch=byte(a,AREA);
    unsigned walking92=entry92[2]==10;
    float ignition92=walking92?26.f:RADIANCE_ENTRY_FX_FRAME;
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *blade=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
    if(radiance_entry_fx.actor!=a||radiance_entry_fx.epoch!=epoch){
        if(!(frame>=ignition92))return;
        radiance_entry_fx=(__typeof__(radiance_entry_fx)){a,epoch,0,0};
        float base[3];
        if(blade)for(unsigned k=0;k<3;++k)base[k]=blade[12+k]+blade[8+k]*20;
        else world_radiance_anchor(a,base,world.heading,60,120);
        world_sfx_emit(a,base,RADIANCE_ENTRY_FX_UID);
        world_sfx_emit(a,base,RADIANCE_ENTRY_FX_FLASH);
        /* Embers walk up the blade so the burst reads as coming off the weapon. */
        for(unsigned i=0;i<RADIANCE_ENTRY_FX_EMBERS;++i){
            float point[3];
            float along=12.f+18.f*(float)i;
            if(blade)for(unsigned k=0;k<3;++k)point[k]=blade[12+k]+blade[8+k]*along;
            else for(unsigned k=0;k<3;++k)point[k]=base[k];
            world_sfx_emit(a,point,RADIANCE_ENTRY_EMBER_FIRST+4*i);
        }
        if(!walking92)world_audio_play(a,WILDS_SOUND_HANDLING,base);
        log_event("radiance_entry_ignition",(u32)(uptr)a,(u32)(1000*frame),RADIANCE_ENTRY_FX_UID,0);
        return;
    }
    if(walking92&&!entry92[3]&&frame>=36.f&&frame<55.f){
        float point[3];
        if(blade)for(unsigned k=0;k<3;++k)point[k]=blade[12+k]+blade[8+k]*20;
        else world_radiance_anchor(a,point,world.heading,60,120);
        entry92[3]=1;
        world_audio_play(a,WILDS_SOUND_HANDLING,point);
    }
    /* Blade plume: keep a line running up the weapon while the reference does. */
    if(frame<=RADIANCE_ENTRY_PLUME_UNTIL){
        while(ignition92+radiance_entry_fx.plume*RADIANCE_ENTRY_PLUME_STEP<=frame){
            unsigned n=radiance_entry_fx.plume++;
            float point[3];
            float along=10.f+14.f*(float)(n%5);
            if(blade)for(unsigned k=0;k<3;++k)point[k]=blade[12+k]+blade[8+k]*along;
            else world_radiance_anchor(a,point,world.heading,60,120);
            world_sfx_emit(a,point,RADIANCE_ENTRY_PLUME_UID);
            if((n&3)==3)
                log_event("radiance_entry_plume",(u32)(uptr)a,(u32)(1000*frame),RADIANCE_ENTRY_PLUME_UID,0);
        }
    }
    /* Left hand / scabbard loop: a low emit behind the hip until the stance. */
    if(frame<=RADIANCE_ENTRY_LOOP_UNTIL){
        while(ignition92+radiance_entry_fx.loop*RADIANCE_ENTRY_LOOP_STEP<=frame){
            ++radiance_entry_fx.loop;
            float point[3];
            world_radiance_anchor(a,point,world.heading,-16,44);
            world_sfx_emit(a,point,RADIANCE_ENTRY_LOOP_UID);
            if((radiance_entry_fx.loop&1)==0)
                log_event("radiance_entry_loop",(u32)(uptr)a,(u32)(1000*frame),RADIANCE_ENTRY_LOOP_UID,0);
        }
    }
}
#endif

/* Keep the ignition near the weapon's Base joint, as in the reference.
 * Once emitted, each fleck falls behind the moving hunter in world space. */
static void world_radiance_sheath_fx(void *a)
{
    if(ascendance.radiance!=RADIANCE_CHASE||!radiance_pursuit.independent||
       world.move!=W_THRUST||radiance_pursuit.brake_cancel||radiance_pursuit.age>=88.f||
       radiance_pursuit.age<radiance_pursuit.next_sheath_spark)return;
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *blade=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
    if(!blade)return;
    unsigned ignition=radiance_pursuit.next_sheath_spark==50.f;
    if(ignition||radiance_sheath_fx.actor!=a||radiance_sheath_fx.area!=byte(a,AREA))
        radiance_sheath_fx=(__typeof__(radiance_sheath_fx)){.actor=a,.area=byte(a,AREA)};
    float forward_x=world_sin(world.heading),forward_z=world_sin(world.heading+16384);
    for(unsigned i=0;i<(ignition?3u:1u);++i){
        unsigned serial=radiance_sheath_fx.next++;
        unsigned index=serial%RADIANCE_SHEATH_SPARKS;
        __typeof__(radiance_sheath_fx.sparks[0]) *spark=radiance_sheath_fx.sparks+index;
        float spread=(float)((int)(serial*29u%55u)-27);
        float trail=37.f+5.f*(serial%3)+5.f*radiance_pursuit.speed;
        float along=8.f+(float)(serial*19u%25u);
        spark->born=world_fx_now();
        spark->life=.11f+.023f*(serial%4);
        for(unsigned k=0;k<3;++k)spark->position[k]=blade[12+k]+blade[8+k]*along;
        spark->velocity[0]=spread*forward_z-trail*forward_x;
        spark->velocity[1]=35.f+7.f*(serial%5);
        spark->velocity[2]=-spread*forward_x-trail*forward_z;
    }
    radiance_pursuit.next_sheath_spark=radiance_pursuit.age+(ignition?8.f:10.f+radiance_sheath_fx.next%4);
    log_event("radiance_sheath_particles",(u32)(uptr)a,world.slot,
        (u32)(radiance_pursuit.age*1000),ignition);
}

static void world_radiance_sheath_project(void *a,unsigned view)
{
    if(radiance_sheath_fx.actor!=a||radiance_sheath_fx.area!=byte(a,AREA))return;
    for(unsigned i=0;i<RADIANCE_SHEATH_SPARKS&&i<radiance_sheath_fx.next;++i){
        const __typeof__(radiance_sheath_fx.sparks[0]) *spark=radiance_sheath_fx.sparks+i;
        float age=world_fx_now()-spark->born;
        if(age<0||age>=spark->life)continue;
        float point[3],tail[3];
        float tail_age=age>.022f?age-.022f:0.f;
        for(unsigned k=0;k<3;++k){
            float v=spark->velocity[k];
            point[k]=spark->position[k]+v*age;
            tail[k]=spark->position[k]+v*tail_age;
        }
        point[1]-=105.f*age*age;
        tail[1]-=105.f*tail_age*tail_age;
        unsigned start=world_radiance_project(point,view,1),end=world_radiance_project(tail,view,1);
        if(!start||!end)continue;
        float gain=1.f-age/spark->life;
        gain=gain*gain;
        ml_radiance_screen(RADIANCE_SHEATH_LAYER+i,start,end,(unsigned)(255.f*gain));
        if(!radiance_sheath_fx.projected){
            radiance_sheath_fx.projected=1;
            log_event("radiance_sheath_projected",(u32)(uptr)a,start,end,world.slot);
        }
    }
}

#if ML_RECOMP_RUNTIME == 1
/* Refract the scene behind a short section of the blade. Sparks provide the
 * visible light; the heat itself should only be visible against scenery. */
volatile u32 pursuit_heat_shape_receipts[6]; /* mesh packets, fallback packets, mesh local tip, heat start/end local z, chase mesh packets */
volatile u32 pursuit_heat_receipts[6]; /* first before hit, first after hit, releases, release slot, frame x1000, tail draws */
static void world_radiance_heat_overlay(void *a,unsigned view)
{
    unsigned area=byte(a,AREA);
    if(world_radiance_heat.actor!=a||world_radiance_heat.area!=area)
        world_radiance_heat=(__typeof__(world_radiance_heat)){.actor=a,.area=area};
    float frame=real(a,FRAME);
    unsigned pursuit=ascendance_owner(a)&&radiance_pursuit.independent&&
        world.actor==(u32)(uptr)a&&world.epoch==area&&u16(a,STATE)==16&&u16(a,ACTION)==w_action(world.move);
    unsigned chase=pursuit&&ascendance.radiance==RADIANCE_CHASE&&world.move==W_THRUST&&
        (world.slot==PURSUIT_BRAKE_SLOT||
         radiance_pursuit_handoff_slot(world.slot)&&frame>=65.f||
         world.slot==PURSUIT_RUN_SLOT&&(radiance_pursuit.age>=65.f||!radiance_pursuit.phased&&frame>=PURSUIT_LOOP_START));
    unsigned first=pursuit&&ascendance.radiance==RADIANCE_FOLLOW&&world.move==W_SMALL&&
        world.slot==PURSUIT_FIRST_SLOT&&!radiance_pursuit.rewarded&&
        /* Match the reference's inclusive contact-window guard on a whiff;
          * no thermal fade/restart while the first strike waits for contact. */
         (u16(a,MOTION)!=0x500+PURSUIT_FIRST_SLOT||frame<=PURSUIT_FIRST_HIT_END+1.f);
    unsigned carry=pursuit&&ascendance.radiance==RADIANCE_FOLLOW&&world.move==W_SMALL&&
        radiance_pursuit.rewarded&&(world.slot==PURSUIT_FIRST_SLOT||
        (world.slot==PURSUIT_SECOND_SLOT&&frame<PURSUIT_SECOND_HIT_BEGIN));
    unsigned wanted=chase||first||carry;
    if(wanted&&!world_radiance_heat.active){
        world_radiance_heat.active=1;
        world_radiance_heat.born=world_fx_now();
        world_radiance_heat.gain=0;
        log_event("radiance_heat_start",(u32)(uptr)a,world.slot,(u32)(frame*1000),0);
    }
    if(wanted){
        float age=world_fx_now()-world_radiance_heat.born;
        /* Brief crest at ignition, settling into weaker convection. */
        float rise=age<.10f?age/.10f:1.f;
        float cool=age<.10f?0.f:age-.10f;
        world_radiance_heat.gain=rise*(.45f+.55f/(1.f+4.f*cool));
    }
    if(!wanted&&world_radiance_heat.active){
        world_radiance_heat.active=0;
        world_radiance_heat.released=world_fx_now();
         ++pursuit_heat_receipts[2];pursuit_heat_receipts[3]=world.slot;
         pursuit_heat_receipts[4]=(u32)(frame*1000.f);
        log_event("radiance_heat_release",(u32)(uptr)a,world.slot,(u32)(frame*1000),0);
    }
    float gain=world_radiance_heat.gain;
    if(!wanted){
        float fade=1.f-(world_fx_now()-world_radiance_heat.released)/.14f;
        if(!(fade>0.f))return;
        gain*=fade*fade;
    }
    if(!(gain>0))return;
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *blade=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
    if(!blade)return;
    const PursuitBladeTip *mesh=pursuit_core_blade(a);
    float base[3],tip[3];
    /* The source heat follows the weapon, not a world-space flare. Follow
     * a bounded portion of the live blade axis, ending before the tip. */
    float from=48.f,to=91.f,z=0.f;
    if(mesh){
        const float *m=(const float *)((uptr)weapon+0xb0);
        z=mesh->tip[2];
        from=.23f*z;
        to=.79f*z;
        for(unsigned k=0;k<3;++k){
            float axis=m[k]*mesh->tip[0]+m[4+k]*mesh->tip[1]+m[8+k]*z;
            base[k]=m[12+k]+axis*.23f;
            tip[k]=m[12+k]+axis*.79f;
        }
    }else for(unsigned k=0;k<3;++k){
        base[k]=blade[12+k]+blade[8+k]*from;
        tip[k]=blade[12+k]+blade[8+k]*to;
    }
    unsigned start=world_radiance_project(base,view,1),finish=world_radiance_project(tip,view,1);
    if(!start||!finish)return;
    unsigned intensity=(unsigned)(gain*76.f);
    if(!intensity)return;
    ++pursuit_heat_shape_receipts[mesh?0:1];
    pursuit_heat_shape_receipts[2]=(u32)(z*1000.f);
    pursuit_heat_shape_receipts[3]=(u32)(from*1000.f);
    pursuit_heat_shape_receipts[4]=(u32)(to*1000.f);
    if(chase&&mesh)++pursuit_heat_shape_receipts[5];
    world_radiance_packet(RADIANCE_HEAT_BASE,start,intensity);
    world_radiance_packet(RADIANCE_HEAT_TIP,finish,intensity);
     if(first&&frame>=PURSUIT_FIRST_HIT_BEGIN)++pursuit_heat_receipts[0];
     if(carry&&world.slot==PURSUIT_FIRST_SLOT)++pursuit_heat_receipts[1];
     if(!wanted)++pursuit_heat_receipts[5];
}
#endif

#if ML_RECOMP_RUNTIME == 1
extern void ml_pursuit_sheet(const u32 *,u32);
/* The authored 3D quadratic, not a history of weapon samples. Skip tiles
 * crossing the near plane; pack a generous off-screen margin for clipping. */
static void radiance_sheet(WRadianceOverlay *fx,unsigned view,unsigned clock,unsigned flash)
{
    static const float authored[3][3]={
        {11.1617155f,-.30489975f,-3.00758147f},{.34747142f,2.65293479f,7.91820383f},
        {-13.21977234f,2.68673944f,.15385091f}
    };
    static const float draw[3][3]={
        {-4.15347242f,-1.30114841f,.351982325f},{.475334585f,.00743019488f,5.43674803f},
        {6.11303616f,3.07346535f,-1.54386532f}
    };
    const float (*curve)[3]=flash?draw:authored;
    const float sn=world_sin(fx->sheet_heading),cs=world_sin(fx->sheet_heading+16384);
    u32 packed[16]={0};
    for(unsigned n=0;n<16;++n){
        float u=(float)n/15.f,t=1.f-u,q[3];
        for(unsigned j=0;j<3;++j)q[j]=100.f*(t*t*curve[0][j]+2*t*u*curve[1][j]+u*u*curve[2][j]);
        _Alignas(16) float xyz[4]={fx->sheet_origin[0]+cs*q[0]+sn*q[2],fx->sheet_origin[1]+q[1],
                                   fx->sheet_origin[2]-sn*q[0]+cs*q[2],1.f}, screen[4];
        ((void (*)(float *,const float *,unsigned))(main_base+0x551340))(screen,xyz,view);
        if(!(screen[3]>0&&screen[2]>0&&screen[0]>=-2560&&screen[0]<3840&&screen[1]>=-1440&&screen[1]<2160))continue;
        unsigned x=1+(unsigned)((screen[0]+2560)*(4093.f/6400.f));
        unsigned y=1+(unsigned)((2160-screen[1])*(4093.f/3600.f));
        packed[n]=x|(y<<12);
    }
    ml_pursuit_sheet(packed,clock|(flash?0x80000000u:0));
}

static unsigned flash_sheet_anchor(void *a,WRadianceOverlay *fx,float frame)
{
    static const float source[13][4]={
        {12.61655f,.15577f,.22211f,.42926f},
        {14.00376f,.30662f,.26998f,.46998f},
        {15.38071f,.49126f,.31356f,.45563f},
        {16.69917f,.68315f,.33939f,.37147f},
        {18.09559f,.83412f,.36953f,.22438f},
        {19.62437f,.89568f,.41135f,.01250f},
        {21.01899f,.91951f,.48406f,-.25383f},
        {22.43887f,.81405f,.52816f,-.44013f},
        {23.81731f,.68079f,.54588f,-.54823f},
        {25.24468f,.57300f,.53616f,-.59895f},
        {26.70634f,.50549f,.50705f,-.61677f},
        {28.07845f,.46867f,.47429f,-.61939f},
        {29.48484f,.45428f,.44304f,-.61701f},
    };
    if(!(frame>=14.f&&frame<40.f))return 0;
    fx->sheet_heading=u16(a,HEADING);
    if(fx->sheet_latched&&frame>24.f)return 1;
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *base=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
    if(!base)return fx->sheet_latched;
    for(unsigned k=0;k<3;++k){
        float delta=base[12+k]-real(a,0x40+4*k);
        if(!(delta>-600.f&&delta<600.f))return fx->sheet_latched;
    }
    const float sample=frame<24.f?frame:24.f;
    unsigned hi=1;
    while(hi<12&&source[hi][0]<sample)++hi;
    float t=(sample-source[hi-1][0])/(source[hi][0]-source[hi-1][0]),q[3];
    for(unsigned j=0;j<3;++j)q[j]=100.f*(source[hi-1][1+j]+t*(source[hi][1+j]-source[hi-1][1+j]));
    float sn=world_sin(fx->sheet_heading),cs=world_sin(fx->sheet_heading+16384);
    fx->sheet_origin[0]=base[12]-(cs*q[0]+sn*q[2]);
    fx->sheet_origin[1]=base[13]-q[1];
    fx->sheet_origin[2]=base[14]-(-sn*q[0]+cs*q[2]);
    return fx->sheet_latched=1;
}
#endif

#if ML_RECOMP_RUNTIME == 1
/* Two original ageing atlases; finite particles stop being born at the
 * second cut. 24 slots total, no resource allocation in a combat frame. */
static struct {
    void *actor; unsigned area,next,generation,coil,surge;
    float beat,surge_beat,contact_born,parry_born,contact[3],parry[3];
    unsigned parry_heading,contact_live,parry_live;
    struct { float p[3],v[3],born,life; unsigned kind,strand; } slot[24];
} world_pursuit_embers;
volatile u32 parry_particle_receipts[4]; /* sparks born, chips born, sparks projected, chips projected */
volatile u32 pursuit_fx_receipts[5]; /* original birth counters; projected frames */
volatile u32 pursuit_coil_receipts[7]; /* projected strokes, chase strokes, first windup strokes, retired strokes, last age ms, first windup peak alpha, last windup alpha */
volatile u32 pursuit_contact_fallback_receipts[5]; /* bursts, strands born, rendered strands, visible strand mask, last draw age ms */
volatile u32 pursuit_blade_exit_receipts[4]; /* blade flecks drawn, retired ordinary, retired surge, independently drawn contact */
volatile u32 pursuit_stage_counts[3]; /* coil, blade surge, anchored contact */
static struct {void *actor;unsigned area,live,heading;float born,p[3];} parry_smoke;
volatile u32 parry_smoke_receipts[3]; /* events, projected quads, projected smoke age in ms */
static void world_parry_smoke_start(void *a,const float *p)
{
    for(unsigned i=0;i<3;++i){
        float d=p[i]-real(a,0x40+4*i);
        if(!(d>-850.f&&d<850.f))return;
    }
    parry_smoke.actor=a;parry_smoke.area=byte(a,AREA);parry_smoke.born=world_fx_now();
    parry_smoke.live=1;parry_smoke.heading=u16(a,HEADING);
    for(unsigned i=0;i<3;++i)parry_smoke.p[i]=p[i];
    ++parry_smoke_receipts[0];
}
static void world_parry_smoke_draw(void *a,unsigned view)
{
    if(!parry_smoke.live)return;
    float age=world_fx_now()-parry_smoke.born;
    if(parry_smoke.actor!=a||parry_smoke.area!=byte(a,AREA)||age<0||age>=.425f){
        parry_smoke.live=0;return;
    }
    for(unsigned j=0;j<3;++j){
        float t=age-.038f-.012f*j;
        if(!(t>0&&t<.38f))continue;
        unsigned h=parry_smoke.heading+(j*21845u);
        float spread=(14.f+j*6.f)+t*(68.f+j*12.f);
        float p[3]={parry_smoke.p[0]+spread*world_sin(h),parry_smoke.p[1]-15.f+t*(31.f+j*8.f),parry_smoke.p[2]+spread*world_sin(h+16384u)};
        float q[3]={p[0],p[1]+96.f,p[2]};
        unsigned b=world_radiance_project(p,view,1),e=world_radiance_project(q,view,1);
        if(b&&e){
            ml_radiance_screen(41+j,b,e,(u32)(t*480.f));
            ++parry_smoke_receipts[1];parry_smoke_receipts[2]=(u32)(1000.f*age);
        }
    }
}

static void world_pursuit_owner(void *a)
{
    if(world_pursuit_embers.actor!=a||world_pursuit_embers.area!=byte(a,AREA))
        world_pursuit_embers=(__typeof__(world_pursuit_embers)){.actor=a,.area=byte(a,AREA)};
}
static void world_pursuit_emit(void *a,const float *p,unsigned kind)
{
    world_pursuit_owner(a);
    for(unsigned k=0;k<3;++k) {
        float d=p[k]-real(a,0x40+4*k);
        if(!(d>-850.f&&d<850.f))return;
    }
    if(kind==1){
        for(unsigned k=0;k<3;++k)world_pursuit_embers.contact[k]=p[k];
        world_pursuit_embers.contact_born=world_fx_now();world_pursuit_embers.contact_live=1;
        world_pursuit_embers.surge=1;world_pursuit_embers.surge_beat=world_fx_now()+.065f;
    }
    if(kind==3){
        for(unsigned k=0;k<3;++k)world_pursuit_embers.parry[k]=p[k];
        world_pursuit_embers.parry_born=world_fx_now();world_pursuit_embers.parry_live=1;
        world_pursuit_embers.parry_heading=u16(a,HEADING)+16384u;
    }
    static const unsigned count[7]={4,PURSUIT_CONTACT_STRANDS,11,11,8,5,4};
    unsigned heading=u16(a,HEADING), n=count[kind];
    /* Keep the existing contact anchor and surge; replace only the first
     * three compact screen-space sparks when all native resources are ready. */
    if(kind==1&&pursuit_fan.ready&&pursuit_fan.actor==a&&
       pursuit_fan.generation==bind_generation)n=0;
    if(kind==1&&n){
        ++pursuit_contact_fallback_receipts[0];
        pursuit_contact_fallback_receipts[1]+=n;
    }
    for(unsigned j=0;j<n;++j){
        unsigned serial=world_pursuit_embers.next++;
        __typeof__(world_pursuit_embers.slot[0]) *s=world_pursuit_embers.slot+serial%24;
        if(kind==1){
            for(unsigned k=0;k<3;++k)s->p[k]=p[k];
            s->born=world_fx_now();s->life=pursuit_contact_life;s->kind=1;s->strand=j;
            continue;
        }
        if(kind==4){
            /* Finite local offsets. Keep the original Base-attached lifetime
             * rather than leaving a radial ring at the launch position. */
            *s=(__typeof__(*s)){.v={(float)j,0,0},.born=world_fx_now(),.life=.62f,.kind=4};
            continue;
        }
        unsigned angle=(kind==3||kind==6)?heading+j*65536u/n:heading+16384u+(j*28167u/n)-14083u;
                static const float speed[7]={120.f,220.f,245.f,210.f,173.f,165.f,125.f};
        float velocity=speed[kind]+(serial%5)*13.f;
        float along=(kind==0||kind==2)?(float)((int)(j%4)-1)*15.f:0.f;
        for(unsigned k=0;k<3;++k)s->p[k]=p[k];
        s->p[0]+=along*world_sin(heading);
        s->p[2]+=along*world_sin(heading+16384);
        s->v[0]=velocity*world_sin(angle);
                static const float lift[7]={36.f,52.f,103.f,54.f,69.f,105.f,33.f};
        s->v[1]=lift[kind]+(serial%5)*21.f;
        s->v[2]=velocity*world_sin(angle+16384);
                static const float lifetime[7]={.36f,.235f,.46f,.25f,.26f,.24f,.17f};
        s->born=world_fx_now();s->life=lifetime[kind]+.025f*(serial%3);s->kind=kind;
        if(kind==3){
            // Independent spark and non-emissive fragment layers. Same
            // anchor, different gravity, speed, silhouettes and decay.
            unsigned chip=j>=7;
            s->kind=chip?7:3;
            s->life=(chip?.285f:.165f)+.016f*(j%3);
            if(chip){
                s->v[0]*=.56f;s->v[2]*=.56f;
                s->v[1]=65.f+15.f*(j%3);
            }else{
                s->v[0]*=1.23f;s->v[2]*=1.23f;
            }
            ++parry_particle_receipts[chip];
        }
    }
    if(kind<4)++pursuit_fx_receipts[kind];else ++pursuit_stage_counts[kind-4];
    log_event("pursuit_fx_birth",kind,(u32)(uptr)a,world.slot,n);
}
static struct {
    void *actor;
    unsigned area,live,kind,attack,slot;
    float born,p[3];
} pursuit_lens;
static void world_pursuit_lens_hit(void *a,const float *p,unsigned kind)
{
    if(pursuit_lens.actor==a&&pursuit_lens.area==byte(a,AREA)&&
       pursuit_lens.attack==world_attack_id&&pursuit_lens.slot==world.slot)return;
    for(unsigned k=0;k<3;++k){
        float d=p[k]-real(a,0x40+4*k);
        if(!(d>-850.f&&d<850.f))return;
    }
    pursuit_lens.actor=a;pursuit_lens.area=byte(a,AREA);
    pursuit_lens.born=world_fx_now();pursuit_lens.live=1;pursuit_lens.kind=kind;
    pursuit_lens.attack=world_attack_id;pursuit_lens.slot=world.slot;
    for(unsigned k=0;k<3;++k)pursuit_lens.p[k]=p[k];
}
static void world_pursuit_lens_packet(unsigned kind,unsigned point,unsigned ticks)
{
    const char *hex="0123456789ABCDEF";
    char p[14]={'R','F','X','2',hex[kind]};
    for(unsigned i=0;i<6;++i)p[5+i]=hex[(point>>(20-4*i))&15];
    for(unsigned i=0;i<3;++i)p[11+i]=hex[(ticks>>(8-4*i))&15];
    register const char *r0 __asm__("r0")=p;
    register unsigned r1 __asm__("r1")=sizeof(p);
    __asm__ volatile("svc #0x27":"+r"(r0),"+r"(r1)::"memory","cc");
}
// Use the fading part of the isolated runtime's radial shader so
// the release is softer than the separate second-cut impact. Live
// projection of the near blade drives its centre, never a held XY.
volatile unsigned release500_trace[6];
static void release500_draw(void *a,unsigned view,const WRadianceOverlay *fx,float age)
{
    if(!fx->release500||fx->release500!=radiance_flash_id||
       world.slot!=RADIANCE_FLASH_SLOT||u16(a,MOTION)!=0x500+RADIANCE_FLASH_SLOT||
       a!=(void *)(uptr)world_bound_actor||!(age>=0.f&&age<.166f))return;
    void *w=(void *)(uptr)word(a,0x23a0);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return;
    const float *bone=world_bone(w,0);
    if(!bone)return;
    float pos[3];
    for(unsigned k=0;k<3;++k)pos[k]=bone[12+k]+bone[8+k]*48.f;
    unsigned pt=world_radiance_project(pos,view,1);
    if(!pt)return;
    float u=age/.166f,envelope=4.f*u*(1.f-u);
    unsigned t=(unsigned)(99.f-14.f*envelope+.5f);
    world_pursuit_lens_packet(1,pt,t);
    ++release500_trace[0];release500_trace[1]=fx->release500;
    release500_trace[2]=pt;release500_trace[3]=t;
    release500_trace[4]=(unsigned)(real(a,FRAME)*1000.f);
    release500_trace[5]=(unsigned)(age*1000.f);
}
volatile unsigned lens113[6];
static void world_pursuit_lens_draw(void *a,unsigned view)
{
    /* Keep the existing first-hit and parry presentations. The second
     * swing uses native blade geometry and has no screen-lens fallback. */
    if(!pursuit_lens.live)return;
    float age=world_fx_now()-pursuit_lens.born;
    unsigned kind=pursuit_lens.kind;
    if(pursuit_lens.actor!=a||pursuit_lens.area!=byte(a,AREA)||
       !(age>=0&&age<(kind==2?.184f:.21f))){
        pursuit_lens.live=0;
        return;
    }
    unsigned point=world_radiance_project(pursuit_lens.p,view,1);
    if(point&&kind==2){
        // Accepted offset. The FX08b host samples the live scene only for channel 1.
        unsigned ticks=age<.045f?(unsigned)(29.f+age*510.f):(unsigned)(52.f+(age-.045f)*341.f);
        world_pursuit_lens_packet(1,point,ticks);
        ++lens113[0];lens113[1]=point;lens113[2]=ticks;lens113[3]=(unsigned)(age*1000.f);
        lens113[4]=world.slot;lens113[5]=world_attack_id;
    }else if(point)world_pursuit_lens_packet(kind,point,(unsigned)(age*480.f));
}
static void world_pursuit_coil_point(const float *base,float age,float strand,float *p)
{
    unsigned turn=(unsigned)(age*115000.f+strand*6200.f);
    float radius=8.f+9.f*age/.62f;
    float x=radius*world_sin(turn+16384u),y=radius*world_sin(turn);
    float z=18.f+strand*5.f+age*36.f;
    for(unsigned k=0;k<3;++k)p[k]=base[12+k]+base[k]*x+base[4+k]*y+base[8+k]*z;
}
static void world_pursuit_embers_draw(void *a,unsigned view)
{
    if(!ml_radiance_embers_ready())return;
    world_pursuit_owner(a);
    float t=world_fx_now(),frame=real(a,FRAME);
    unsigned pursuit=ascendance_owner(a)&&radiance_pursuit.independent&&world_bound&&
        world.actor==(u32)(uptr)a&&u16(a,STATE)==16&&u16(a,MOTION)==0x500+world.slot;
    unsigned chase=pursuit&&ascendance.radiance==RADIANCE_CHASE&&!radiance_pursuit.brake_cancel&&
        world.move==W_THRUST&&radiance_pursuit.age>=65.f;
    unsigned follow=pursuit&&ascendance.radiance==RADIANCE_FOLLOW&&world.move==W_SMALL&&
        ((world.slot==PURSUIT_FIRST_SLOT&&(radiance_pursuit.rewarded||frame<PURSUIT_FIRST_HIT_END))||
         (world.slot==PURSUIT_SECOND_SLOT&&frame<PURSUIT_SECOND_HIT_BEGIN));
    /* Cohort is bounded by the actual chase and follow windows. Fresh blade
     * heat stops at the second opening; the already-born sparks fade out. */
    /* A one-shot cue belongs to the owned pursuit, not to a particular
     * movement clip. The arrival brake and first windup share that cue,
     * including the tick when the visual and action slots trade ownership. */
    unsigned actual=u16(a,MOTION);
    unsigned approach_clip=actual==0x500+PURSUIT_RUN_SLOT||actual==0x500+PURSUIT_BRAKE_SLOT;
    unsigned windup_clip=actual==0x500+PURSUIT_FIRST_SLOT;
    unsigned coil_phase=ascendance.radiance;
    unsigned owned_coil=ascendance_owner(a)&&u16(a,STATE)==16&&
        ((coil_phase==RADIANCE_CHASE&&radiance_pursuit.independent&&!radiance_pursuit.brake_cancel)||
         (coil_phase==RADIANCE_FOLLOW&&u16(a,ACTION)==w_action(W_SMALL)));
    unsigned coil_windup=owned_coil&&ascendance.radiance==RADIANCE_FOLLOW&&
        windup_clip&&frame<PURSUIT_FIRST_HIT_BEGIN;
    unsigned coil_valid=owned_coil&&((ascendance.radiance==RADIANCE_CHASE&&approach_clip)||
        (ascendance.radiance==RADIANCE_FOLLOW&&approach_clip)||coil_windup);
    unsigned coil_wait=owned_coil&&coil_phase==RADIANCE_FOLLOW&&!approach_clip&&!windup_clip&&
        world.slot==PURSUIT_FIRST_SLOT;
    if(!coil_valid&&!coil_wait&&!chase)world_pursuit_embers.coil=0;
    if(!chase&&!follow)world_pursuit_embers.surge=0;
    void *weapon=(chase||follow||coil_valid)?(void *)(uptr)word(a,0x23a0):0;
    const float *blade=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
    if((chase||follow)&&t>=world_pursuit_embers.beat){
        if(blade){
            float p[3];
            float along=22.f+11.f*(world_pursuit_embers.generation++%4);
            for(unsigned k=0;k<3;++k)p[k]=blade[12+k]+blade[8+k]*along;
            if(chase&&!world_pursuit_embers.coil){
                world_pursuit_emit(a,p,4);
                world_pursuit_embers.coil=1;
            }
            unsigned surge=follow&&world_pursuit_embers.surge&&t>=world_pursuit_embers.surge_beat;
            if(surge){
                world_pursuit_emit(a,p,5);
                world_pursuit_emit(a,world_pursuit_embers.contact,6);
                world_pursuit_embers.surge_beat=t+.10f;
            }else if(!world_pursuit_embers.surge)world_pursuit_emit(a,p,0);
        }
        world_pursuit_embers.beat=t+.10f;
    }
    unsigned plotted=0;
    for(unsigned j=0;j<24&&j<world_pursuit_embers.next;++j){
        __typeof__(world_pursuit_embers.slot[0]) *s=world_pursuit_embers.slot+j;
        float age=t-s->born;
        if(!(age>=0&&age<s->life))continue;
        /* Base-bound blade flecks lose ownership with the move. Native
         * hit sparks and the contact cloud remain tied to the impact site. */
        if((s->kind==0||s->kind==5)&&!owned_coil){
            ++pursuit_blade_exit_receipts[s->kind==0?1:2];
            s->life=0.f;
            continue;
        }
        float p[3],q[3];
        if(s->kind==1){
            const __typeof__(*pursuit_contact_profile) *strand=pursuit_contact_profile+s->strand;
            float dx=world_sin(strand->yaw),dz=world_sin(strand->yaw+16384u);
            float progress=age/pursuit_contact_life;
            float head=8.f+age*strand->speed,tail=age*strand->speed-(19.f+30.f*(1.f-progress))*.40f;
            if(tail<0.f)tail=0.f;
            float fall=285.f*age*age;
            p[0]=s->p[0]+dx*tail;p[1]=s->p[1]+strand->rise*tail-fall;p[2]=s->p[2]+dz*tail;
            q[0]=s->p[0]+dx*head;q[1]=s->p[1]+strand->rise*head-fall;q[2]=s->p[2]+dz*head;
        }else if(s->kind==4){
            if(coil_wait)continue;
            if(!coil_valid&&!chase){
                s->life=0.f;
                ++pursuit_coil_receipts[3];
                continue;
            }
            if(!blade)continue;
            const float strand=s->v[0];
            world_pursuit_coil_point(blade,age,strand,p);
            world_pursuit_coil_point(blade,age+.024f,strand,q);
        }else{
            for(unsigned k=0;k<3;++k){
                p[k]=s->p[k]+s->v[k]*age;
                q[k]=p[k]+s->v[k]*.036f;
            }
            float gravity=s->kind==7?405.f:125.f;
            p[1]-=gravity*age*age;q[1]-=gravity*age*age;
            if(s->kind==7)q[1]-=gravity*age*.072f;
        }
        unsigned start=world_radiance_project(p,view,1),end=world_radiance_project(q,view,1);
        if(!start||!end)continue;
        unsigned life=(unsigned)(16.f*age/s->life);
        float progress=age/s->life;
        float opacity=1.f-.50f*progress;
        if((s->kind==2||s->kind>=4)&&progress>.72f){
            float x=(progress-.72f)/.28f;
            opacity*=1.f-x*x*(3.f-2.f*x);
        }
        if(s->kind==3||s->kind==7)opacity*=1.f-progress*progress;
        unsigned alpha=(unsigned)((s->kind==7?156.f:s->kind==6?155.f:240.f)*opacity);
        if(s->kind==4){
            float rise=age<.045f?age/.045f:1.f;
            float gain=1.f;
            if(coil_windup){
                float left=PURSUIT_FIRST_HIT_BEGIN-frame;
                if(left<6.f){
                    float x=left/6.f;
                    gain=x*x*(3.f-2.f*x);
                }
            }
            alpha=(unsigned)(alpha*.58f*rise*gain);
            if(coil_windup){
                if(alpha>pursuit_coil_receipts[5])pursuit_coil_receipts[5]=alpha;
                pursuit_coil_receipts[6]=alpha;
            }
            if(!alpha)continue;
            ++pursuit_coil_receipts[0];
            ++pursuit_coil_receipts[coil_windup?2:1];
            pursuit_coil_receipts[4]=(u32)(age*1000);
        }
        if(s->kind==1){
            alpha=(unsigned)(204.f*(1.f-progress*progress));
            if(!alpha)continue;
            ++pursuit_contact_fallback_receipts[2];
            pursuit_contact_fallback_receipts[3]|=1u<<s->strand;
            pursuit_contact_fallback_receipts[4]=(u32)(age*1000.f);
        }
        if(s->kind==3)++parry_particle_receipts[2];
        if(s->kind==7)++parry_particle_receipts[3];
        ml_radiance_screen(16+j,start,end,alpha|(life<<8)|((j&1u)<<12)|(s->kind<<13));
        if(s->kind==0||s->kind==5)++pursuit_blade_exit_receipts[0];
        if(s->kind==1||s->kind==6)++pursuit_blade_exit_receipts[3];
        ++plotted;
    }
    if(plotted)++pursuit_fx_receipts[4];
    if(world_pursuit_embers.contact_live){
        float age=t-world_pursuit_embers.contact_born;
        if(!(age>=0&&age<.12f))world_pursuit_embers.contact_live=0;
        else{
            unsigned p=world_radiance_project(world_pursuit_embers.contact,view,0);
            if(p)world_radiance_packet(RADIANCE_CONTACT,p,(u32)(age*480));
        }
    }
    if(world_pursuit_embers.parry_live){
        float age=t-world_pursuit_embers.parry_born;
        if(!(age>=0&&age<.105f))world_pursuit_embers.parry_live=0;
        else{
            const float *p=world_pursuit_embers.parry;
            unsigned h=world_pursuit_embers.parry_heading;
            float q[3]={p[0]+100.f*world_sin(h),p[1]+30.f,p[2]+100.f*world_sin(h+16384)};
            unsigned b=world_radiance_project(p,view,1),e=world_radiance_project(q,view,1);
            if(b&&e)ml_radiance_screen(40,b,e,(u32)(age*480));
        }
    }
}
#endif

#if ML_RECOMP_RUNTIME == 1
/* Project a cut-aligned burst at the contact. Keep the axis fixed for
 * the duration of this hit, even when the hunter turns during recovery. */
// Two deterministic, fast grains, sampled by the isolated QA fixture.
volatile u32 pursuit_spark_trace[12];
// Impact age, accepted world projections per family, sequence number.
volatile u32 pursuit_scatter_trace[11];
// One-write-per-view endpoints for the current pose. Do not retain a
// stale screen point when the blade goes away or an action is interrupted.
volatile u32 pursuit_heat_trace[10];
static unsigned pursuit_recovery_confirmed(void *a){
    return pursuit_second_drawn()&&a==(void *)(uptr)world_bound_actor&&pursuit_finisher.waves&&
        pursuit_contact_fx_active(&pursuit_finisher,a);
}
// Local playback telemetry for the late return. Never emit a draw command here.
volatile unsigned pursuit_return19[16];
static unsigned return19_float(float x){union {float f;unsigned u;} t;t.f=x;return t.u;}
static void trace_return19(void *a,unsigned view){
    if(!pursuit_second_drawn()||a!=(void *)(uptr)world_bound_actor)return;
    float f=real(a,FRAME);
    if(!(f>=20.f&&f<46.f))return;
    void *w=(void *)(uptr)word(a,0x23a0);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return;
    const PursuitBladeTip *blade=pursuit_core_blade(a);
    if(!blade)return;
    const float *m=(const float *)((uptr)w+0xb0),*root=(const float *)((uptr)a+0xb0);
    float inner[3],outer[3],delta[3];
    for(unsigned k=0;k<3;++k){
        float axial=m[8+k]*blade->tip[2];
        float lateral=m[k]*blade->tip[0]+m[4+k]*blade->tip[1];
        inner[k]=m[12+k]+.111f*axial-.28f*lateral;
        outer[k]=m[12+k]+.990f*axial+.895f*lateral;
        delta[k]=outer[k]-inner[k];
    }
    ++pursuit_return19[0];
    pursuit_return19[1]=return19_float(f);
    pursuit_return19[2]=world_radiance_project(inner,view,1);
    pursuit_return19[3]=world_radiance_project(outer,view,1);
    for(unsigned j=0;j<3;++j){
        float dot=0.f;
        for(unsigned k=0;k<3;++k)dot+=root[j*4+k]*delta[k];
        pursuit_return19[4+j]=return19_float(dot);
    }
    pursuit_return19[7]=return19_float(world_fx_now()-pursuit_finisher.birth);
    pursuit_return19[8]=pursuit_recovery_confirmed(a);
    pursuit_return19[9]=u16(a,HEADING);
    pursuit_return19[10]=world_radiance_project(m+12,view,1);
    pursuit_return19[11]=return19_float(m[13]-root[13]);
    ++pursuit_return19[0];
}
volatile unsigned pursuit_edge20[8];
static void pursuit_blade_heat(void *a,unsigned view,const void *camera)
{
    const PursuitContactFx *fx=&pursuit_finisher;
    // Keep only a short-lived permit for the first drawn step. No
    // previous screen point, target, pose, or damage callback is retained.
    static struct { void *actor; unsigned area,gen,weapon; float time; } step;
    unsigned slot=u16(a,MOTION)-0x500u;
    unsigned approved=pursuit_recovery_confirmed(a);
    float linger=world_fx_now()-step.time;
    float pose=real(a,FRAME);
    if(approved){
        if(pose>=41.f&&pose<46.f){
            step.actor=a;step.area=byte(a,AREA);step.gen=bind_generation;
            step.weapon=word(a,0x23a0);step.time=world_fx_now();
        }else step.actor=0;
    }else if(step.actor!=a||step.area!=byte(a,AREA)||step.weapon!=word(a,0x23a0)||
             (slot!=1&&slot!=4)||!(byte(a,DRAWN)&1)||
             (unsigned)(bind_generation-step.gen)>2u||
             !(linger>=0.f&&linger<(slot==1?.27f:.79f))){
        step.actor=0;
        return;
    }
    float age=world_fx_now()-fx->birth;
    // The contact heading, unlike the spinning follow-through, indicates
    // which side was facing the target. Never hold a pointer to the target.
    static struct {void *actor;unsigned gen,heading;float birth;} facing;
    if(approved&&(facing.actor!=a||facing.gen!=bind_generation||facing.birth!=fx->birth)){
        facing.actor=a;facing.gen=bind_generation;facing.birth=fx->birth;
        facing.heading=u16(a,HEADING);
    }
    // Only the recovery stroke needs a reflection. The rapid turn is
    // already covered by the native edge. Refit the inner and outer
    // blade samples in weapon coordinates as the blade rolls over.
    float phase=approved?pose:46.f+(float)slot;
    if(approved&&!(age>=.34f&&age<1.90f&&phase>=16.8f&&phase<46.f))return;
    float roll=pursuit_crescent_curve((phase-18.6f)/2.60f);
    float envelope=pursuit_crescent_curve((phase-18.50f)/1.72f)*
                   (1.f-pursuit_crescent_curve((phase-22.68f)/2.68f));
    void *w=(void *)(uptr)word(a,0x23a0);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return;
    const PursuitBladeTip *blade=pursuit_core_blade(a);
    if(!blade)return;
    const float *m=(const float *)((uptr)w+0xb0);
    float inner[3],outer[3],mid[3];
    for(unsigned k=0;k<3;++k){
        float axial=m[8+k]*blade->tip[2];
        float lateral=m[k]*blade->tip[0]+m[4+k]*blade->tip[1];
        inner[k]=m[12+k]+.111f*axial+(-.77f+.49f*roll)*lateral;
        outer[k]=m[12+k]+.990f*axial+(.04f+.855f*roll)*lateral;
        // Once locomotion takes over the attachment has rolled into
        // the drawn grip. Sample closer to the guard, inside the bevel.
        if(!approved&&slot==4){
            inner[k]=m[12+k]+.025f*axial+.04f*lateral;
            outer[k]=m[12+k]+.961f*axial+.967f*lateral;
        }
        // The camber is a displacement in the rotating weapon plane.
        mid[k]=.5f*(inner[k]+outer[k])-.197f*lateral;
    }
    unsigned start=world_radiance_project(inner,view,1);
    unsigned end=world_radiance_project(outer,view,1);
    if(!start||!end)return;
    unsigned centre=world_radiance_project(mid,view,1);
    if(!centre)return;
    // Quantize signed normal displacement relative to the chord. The
    // endpoint pair and both parameters are consumed as one atomic packet.
    float dx=((int)(end&4095)-(int)(start&4095))*1.7777778f;
    float dy=(int)(end>>12)-(int)(start>>12);
    float mx=((int)(centre&4095)-(int)(start&4095))*1.7777778f;
    float my=(int)(centre>>12)-(int)(start>>12);
    float len2=dx*dx+dy*dy;
    if(!(len2>16.f))return;
    // In the edge-on turn the projected blade sweeps through vertical
    // before the mesh settles. Retain the native light through this pose.
    float aligned=pursuit_crescent_curve((dx*dx/len2-.075f)/.275f);
    envelope*=aligned+(1.f-aligned)*pursuit_crescent_curve((phase-20.20f)/.70f);
    float bow=(dx*my-dy*mx)/len2;
    if(bow>.106f)bow=.106f;
    if(bow<-.106f)bow=-.106f;
    // Conservative foreground overlap estimate, not a scene depth test.
    // Only dim the added light if looking back through the impact AND the
    // blade root overlaps that contact horizontally in this view.
    unsigned delta=(facing.heading-word(camera,0x9dc))&65535;
    if(delta>32768)delta=65536-delta;
    unsigned impact=world_radiance_project(fx->point,view,1);
    int sep=(int)(impact&4095)-(int)(start&4095);
    if(sep<0)sep=-sep;
    float cover=impact?pursuit_crescent_curve((8192.f-(float)delta)/3823.f)*
        (1.f-pursuit_crescent_curve(((float)sep-130.f)/148.f)):0.f;
    envelope*=1.f-cover;
    unsigned packet=((unsigned)(envelope*255.f)<<8)|(unsigned)(128.5f+bow*1100.f);
    // A separate reflection only along the measured edge. Fade through
    // the end-on reversal. Resample on a normal drawn idle or first step.
    if(phase>23.4f){
        float late=pursuit_crescent_curve((phase-23.4f)/1.72f)*
                   (1.f-.22f*pursuit_crescent_curve((phase-37.f)/6.f));
        if(!approved){
            float fade=slot==4?(linger-.48f)/.31f:linger/.27f;
            late*=1.f-pursuit_crescent_curve(fade);
        }
        float depth=pursuit_crescent_curve((len2-48000.f)/172000.f);
        float side=pursuit_crescent_curve(((float)delta-9900.f)/5400.f);
        // A step seen along the blade is shorter than the held pose.
        // Suppress the stale attachment during the turn. The only
        // calibrated moving pose is the edge reappearing to the left.
        int steering=ml_heading_delta(u16(a,HEADING),facing.heading);
        if(steering<0)steering=-steering;
        if(!approved&&slot==4){
            float returned=pursuit_crescent_curve((-dx-60.f)/93.f);
            float started=pursuit_crescent_curve((pose-.20f)/3.8f);
            depth=pursuit_crescent_curve((len2-6500.f)/24900.f)*returned*started;
        }else if(!approved){
            late*=1.f-pursuit_crescent_curve(((float)steering-1000.f)/2450.f);
        }else if(phase>42.f){
            late*=1.f-pursuit_crescent_curve(((float)steering-1040.f)/1790.f);
        }
        // Avoid continuing the extra edge into the lower HUD margin.
        unsigned low=(start>>12)>(end>>12)?(start>>12):(end>>12);
        late*=1.f-pursuit_crescent_curve(((float)low-2850.f)/201.f);
        float gate=late*depth*side*(1.f-cover);
        unsigned opacity=(unsigned)(gate*232.f);
        if(opacity>2u)ml_radiance_screen(598,start,end,(opacity<<8)|(packet&255u));
        ++pursuit_edge20[0];
        pursuit_edge20[1]=start;pursuit_edge20[2]=end;
        pursuit_edge20[3]=(unsigned)(phase*1000.f);
        pursuit_edge20[4]=opacity;pursuit_edge20[5]=delta;
        pursuit_edge20[6]=(unsigned)(age*1000.f);pursuit_edge20[7]=bind_generation;
        ++pursuit_edge20[0];
    }
    if(phase>=26.5f||age>=1.24f)return;
    ml_radiance_screen(597,start,end,packet);
    ++pursuit_heat_trace[5];
    pursuit_heat_trace[0]=(u32)(age*1000.f);
    pursuit_heat_trace[1]=start;pursuit_heat_trace[2]=end;
    pursuit_heat_trace[3]=(u32)(real(a,FRAME)*1000.f);
    pursuit_heat_trace[4]=bind_generation;
    pursuit_heat_trace[6]=centre;
    pursuit_heat_trace[7]=packet;
    pursuit_heat_trace[8]=delta;
    pursuit_heat_trace[9]=(u32)(1000.f*cover);
    ++pursuit_heat_trace[5];
}
static void pursuit_gold_sparks(void *actor,unsigned view,const PursuitContactFx *fx,unsigned first)
{
    if(!fx->waves)return;
    float age=world_fx_now()-fx->birth;
    // Latch the confirmed world contact. The recovery pose can start
    // before the last grains have faded. Only an already active second
    // shower may decay outside its animation. Never restart the flash.
    static struct {void *owner; unsigned generation,area; float born;} tail;
    unsigned active=pursuit_contact_fx_active(fx,actor)&&world_bound&&
                    world.move==W_SMALL&&ascendance.radiance==RADIANCE_FOLLOW;
    if(!(age>=0.f&&age<(first?.78f:1.36f))||!actor||fx->actor!=actor||fx->area!=byte(actor,AREA)){
        if(!first)tail.owner=0;
        return;
    }
    if(!active){
        if(first||tail.owner!=actor||tail.generation!=fx->generation||
           tail.area!=fx->area||tail.born!=fx->birth||age<.29f)return;
        if(world_bound&&(world.slot==PURSUIT_FIRST_SLOT||
           (world.slot==PURSUIT_SECOND_SLOT&&bind_generation!=fx->generation))){
            tail.owner=0;
            return;
        }
    }else if(!first){
        tail.owner=actor;tail.area=fx->area;
        tail.born=fx->birth;tail.generation=fx->generation;
    }
    static struct {float birth;unsigned heading;void *actor;} axis[2];
    if(axis[first].actor!=actor||axis[first].birth!=fx->birth){
        axis[first].actor=actor;
        axis[first].birth=fx->birth;
        axis[first].heading=u16(actor,HEADING)+16384u;
    }
    float right_x=world_sin(axis[first].heading),right_z=world_sin(axis[first].heading+16384u);
    float origin[3]={fx->point[0],fx->point[1],fx->point[2]};
    float tip[3]={origin[0]+right_x*105.f-right_z*92.f,origin[1]+(first?96.f:56.f),origin[2]+right_z*105.f+right_x*92.f};
    unsigned base=world_radiance_project(origin,view,1),end=world_radiance_project(tip,view,1);
    if(!base)return;
    unsigned axial=0;
    // Pick one of two perpendicular world-space axes on the contact beat.
    // Lock it for the entire spray, even if the camera turns during recovery.
    if(!first){
        static const void *owner;
        static float birth;
        static unsigned forward;
        if(owner!=actor||birth!=fx->birth){
            float side[3]={origin[0]+right_x*142.f,origin[1]+50.f,origin[2]+right_z*142.f};
            float ahead[3]={origin[0]-right_z*142.f,origin[1]+50.f,origin[2]+right_x*142.f};
            unsigned s=world_radiance_project(side,view,1),f=world_radiance_project(ahead,view,1);
            int ds=(int)(s&4095)-(int)(base&4095),df=(int)(f&4095)-(int)(base&4095);
            // Prefer the forward cut until it becomes visibly foreshortened.
            forward=f&&(!s||25*df*df>9*ds*ds);
            owner=actor;birth=fx->birth;
        }
        if(forward){
            axial=1;
            float x=right_x;
            right_x=-right_z;
            right_z=x;
        }else{
            // Transverse cut travels toward the hunter's left as it
            // climbs. Keep the signed tangents in world space after
            // impact, including during camera and recovery turns.
            right_x=-right_x;
            right_z=-right_z;
        }
        float slash[3]={origin[0]+right_x*142.f,origin[1]+56.f,origin[2]+right_z*142.f};
        end=world_radiance_project(slash,view,1);
    }
    if(first){
        // Use a second world direction if the cut is viewed end-on.
        float cross[3]={origin[0]+right_x*92.f+right_z*105.f,origin[1]+(first?96.f:42.f),origin[2]+right_z*92.f-right_x*105.f};
        unsigned alt=world_radiance_project(cross,view,1);
        if(alt){
            int ax=(int)(alt&4095)-(int)(base&4095),ay=(int)(alt>>12)-(int)(base>>12);
            int ex=(int)(end&4095)-(int)(base&4095),ey=(int)(end>>12)-(int)(base>>12);
            if(!end||4*(ax*ax+ay*ay)>7*(ex*ex+ey*ey))end=alt;
        }
    }
    // Only the live, validated second contact may move the scene samples.
    // Use the exact screen projection of the guest flash, every draw.
    if(!first&&end&&age<.212f)world_pursuit_lens_packet(1,base,(unsigned)(age*480.f));
    if(end&&age<(first?.24f:.60f))
        ml_radiance_screen(187+first,base,end,(unsigned)(age*1000.f));
    unsigned accepted[9]={0};
    unsigned count=first?32:504;
    for(unsigned i=0;i<count;++i){
        unsigned seed=(i+157u)*2654435761u;
        seed^=seed>>16;
        seed*=2246822519u;
        float u=(seed&255)/255.f,v=((seed>>8)&255)/255.f,w=((seed>>16)&255)/255.f;
        float noise=((seed>>24)&255)/255.f;
        float delay=first?.18f*w:(i<60?.030f:i<96?.24f:.135f)*w;
        // An oblique spray follows the leading shower. In the final
        // beat, isolated embers still cross the plane of the cut.
        if(i>=156)delay=i<204?.060f+.100f*w:i<240?.166f+.121f*w:.145f+.114f*w;
        // Detached incandescent fragments start after the hot flash.
        // Two release times, both relative to the original contact.
        if(i>=300)delay=i<328?.142f+.098f*w:.221f+.091f*w;
        // Shards crossing the perimeter, then stragglers from the same
        // event. The slower subset cools separately during recovery.
        if(i>=344)delay=i<400?.147f+.080f*w:.249f+.091f*w;
        // Independent small slivers released along the outward plume.
        // No additional energy on the peak contact frame.
        if(i>=440)delay=i<480?.147f+.087f*w:.283f+.119f*w;
        float time=age-delay;
        float life=first?.21f+.24f*v:(i<60?.386f+.174f*noise:i<96?.43f+.24f*u:.29f+.255f*v);
        if(i>=156)life=i<204?.316f+.152f*noise:i<240?.312f+.102f*u:.329f+.109f*v;
        if(i>=300)life=i<328?.226f+.139f*noise:.249f+.143f*noise;
        if(i>=344)life=i<400?.468f+.079f*noise:.382f+.054f*noise;
        if(i>=240&&i<300&&i%3==1)life+=.065f;
        if(i>=440)life=i<480?.523f+.088f*noise:.790f+.146f*noise;
        // Let only the already moving late embers cool into recovery.
        if(i>=376&&i<400)life=.927f+.172f*noise;
        if(i>=400&&i<440)life=.791f+.163f*noise;
        // Let the fastest sixteen cool before the slower, closer glints.
        if(i>=424&&i<440)life=.442f+.180f*noise;
        if(i>=440&&i<472)life=.913f+.155f*noise;
        // Faster grains radiate away their heat before crossing the
        // outer edge. Leave the drifting grains near the cut alive.
        if(i>=376&&i<400&&i%6==0)life=.590f+.146f*noise;
        if(i>=400&&i<424&&(850.f+u*1005.f)*(.62f+.14f*w)>1190.f)life=.480f+.135f*noise;
        if(i>=440&&i<472&&(1120.f+u*855.f)*(.665f+.135f*w)>1220.f)life=.573f+.173f*noise;
        if(i>=480&&(920.f+u*865.f)*(.60f+.16f*w)>1200.f)life=.458f+.153f*noise;
        if(time<0.f||time>=life)continue;
        float along=(u-.5f)*760.f,depth=(noise-.5f)*860.f;
        float rise=(i%3?1.f:-1.f)*(130.f+v*510.f);
        if(!first){
            // A hot, fast leading spray, followed by slower, wider grains.
            if(i<60){
                along=(i%4?1.f:-1.f)*(655.f+u*1400.f);
                depth=(noise-.5f)*625.f;
                rise=along*.395f+(v-.48f)*(i%5?620.f:1270.f);
            }else if(i<96){
                along=(u-.43f)*1390.f;
                depth=(noise-.50f)*720.f;
                rise=along*.32f+(v-.31f)*805.f;
            }else if(i<156){
                along=(u-.39f)*2630.f;
                depth=(noise-.5f)*1120.f;
                rise=along*.406f+(v-.42f)*1590.f;
            }else if(i<204){
                // Short arcs with contrasting slopes. Do not mirror the
                // spray in screen space when the view changes.
                float side=(i%5==1||i%5==4)?-1.f:1.f;
                along=side*(410.f+u*1080.f);
                depth=(noise-.5f)*1210.f;
                rise=along*(i%3?.312f:.628f)+(v-.43f)*(i%4?865.f:1510.f);
            }else if(i<240){
                along=(u-.35f)*1530.f;
                depth=(w-.44f)*1470.f;
                rise=(v-.30f)*1440.f+along*.284f;
            }else if(i<300){
                // Three families of narrow plumes fan out around the
                // world-space cut with short, interrupted filaments.
                unsigned group=(i-240)/5u;
                float sign=group%5?1.f:-1.f;
                float spread=group%3==0?.329f:group%3==1?.503f:.666f;
                along=sign*(785.f+u*1680.f);
                depth=(noise-.5f)*980.f+((float)(group%4)-1.5f)*165.f;
                rise=along*spread+(v-.35f)*(group%4?330.f:820.f);
            }else{
                // Short asymmetric chips. Throw some back through the
                // contact plane and drop others across the rising trail.
                // No screen-space offsets or camera-attached particles.
                float bias=i<328?1.f:.84f;
                along=(u-.40f)*1620.f*bias;
                depth=(noise-.52f)*1150.f;
                rise=i%7<3?-(160.f+v*950.f):(150.f+v*1130.f);
                if(i%4==1)rise=along*-.76f+(v-.39f)*935.f;
            }
            // Only the longitudinal spray needs a little extra loft.
            // Lock the slope at emission rather than steering live streaks.
            if(axial&&i>=96&&i<300)
                rise+=along*(i>=240?.091f:i>=156?.069f:.045f);
            // Trailing fragments stay close to the cutting plane even
            // when the longitudinal cut is seen in profile.
            if(axial&&along<0.f&&i<300)rise+=along*(i<60?.080f:.100f);
            if(i>=300&&i<344&&i%3==0){along*=1.51f;rise*=1.49f;}
            if(i>=344&&i<356){
                // Unequal oblique streams rather than a circular burst.
                // Secondary arcs leave the cut in depth; the older
                // fragments are dragged down by gravity.
                unsigned j=i-344;
                float speed=1110.f+u*610.f;
                depth=(noise-.47f)*1120.f;
                switch(j%7){
                case 0:case 4:
                    along=speed;rise=speed*(-.38f+.45f*v);break;
                case 1:case 5:
                    along=-speed*(.34f+.59f*v);rise=speed*(.64f+.25f*w);break;
                case 2:
                    along=speed*(.17f+.52f*v);rise=speed*.92f;break;
                case 3:
                    along=-speed;rise=speed*(-.15f+.54f*v);break;
                default:
                    along=speed*.83f;rise=speed*(.38f+.30f*v);break;
                }
            }else if(i>=356){
                // Broken streaks shed from the leading sparks. The second
                // release trails the first and continues into recovery.
                unsigned j=i-356;
                float sign=(j%5==0||j%11==0)?-1.f:1.f;
                float slope=(j%4==1?.18f:j%4==2?.41f:j%4==3?.60f:.31f);
                along=sign*(i<400?1100.f+u*965.f:850.f+u*1005.f);
                rise=along*slope+(v-.45f)*(i<400?602.f:764.f);
                if(i>=424){
                    along=970.f+u*855.f;
                    rise=along*(.11f+.39f*v)+(noise-.4f)*440.f;
                }
                depth=(noise-.48f)*990.f;
                if(i>=440){
                    unsigned j=i-440;
                    float bias=j%6?1.f:-1.f;
                    float slope=j%3==0?.13f:j%3==1?.37f:.57f;
                    along=bias*(i<480?1120.f+u*855.f:920.f+u*865.f);
                    rise=along*slope+(v-.40f)*(i%5?488.f:930.f);
                    depth=(noise-.46f)*1080.f;
                }
            }
        }
        // Keep a slower population between the core and the fast leading
        // plume. All motion remains relative to the same world-space cut.
        if((i>=376&&i<424)||(i>=440&&i<472)||i>=480){
            float speed=i<400?.48f+.15f*w:i<424?.62f+.14f*w:
                        i<472?.665f+.135f*w:.60f+.16f*w;
            along*=speed;
            rise=rise*speed+(v-.45f)*224.f;
            depth*=.71f;
        }
        float vx=right_x*along-right_z*depth,vz=right_z*along+right_x*depth;
        float head=time+.012f,tail=head-(i>=96?.006f+.009f*w:.012f+.020f*w+(!first&&i<60?.017f+.047f*noise:0.f))*(1.f-.80f*time/life);
        if(i>=156)tail=head-(i<204?.027f+.033f*v:.008f+.020f*noise)*(1.f-.65f*time/life);
        if(i>=240)tail=head-(.036f+.055f*noise)*(1.f-.78f*time/life);
        if(i>=300)tail=head-(.007f+.015f*v)*(1.f-.67f*time/life);
        if(i>=344)tail=head-(.013f+.024f*w)*(1.f-.70f*time/life);
        if(i>=356)tail=head-(.012f+.021f*noise)*(1.f-.46f*time/life);
        if(i>=440)tail=head-(.006f+.012f*noise)*(1.f-.51f*time/life);
        if((i>=376&&i<472)||i>=480){
            float blend=pursuit_crescent_curve((time-.245f)/.154f);
            tail+=blend*(head-(.016f+.014f*noise)-tail);
        }
        if(tail<0.f)tail=0.f;
        float gravity=first?570.f:i<60?325.f:i>=356?485.f:i>=344?790.f:i>=300?1035.f:i>=240?505.f:i>=204?1040.f:750.f;
        // Retain vertical drift after the faster horizontal travel slows.
        if(i>=376&&i<424)gravity=560.f+v*290.f;
        // Aerodynamic slowdown breaks the uniform star shape after the impact.
        if(!first){
            float drag=i<60?1.20f:i>=440?1.73f:i>=356?1.57f:i>=344?1.81f:i>=300?1.04f:.97f;
            head=head/(1.f+drag*head);tail=tail/(1.f+drag*tail);
            // Continuous braking on the same trajectory, no second emission.
            if((i>=376&&i<472)||i>=480){
                float a=head-.176f,b=tail-.176f;
                if(a>0.f)head=.176f+a/(1.f+3.36f*a);
                if(b>0.f)tail=.176f+b/(1.f+3.36f*b);
            }
        }
        float start[3]={origin[0]+vx*tail,origin[1]+tail*(rise-gravity*tail),origin[2]+vz*tail};
        float finish[3]={origin[0]+vx*head,origin[1]+head*(rise-gravity*head),origin[2]+vz*head};
        unsigned from=world_radiance_project(start,view,1),to=world_radiance_project(finish,view,1);
        if(!first&&(i==33||i==20)){
            volatile u32 *t=pursuit_spark_trace+(i==33?0:6);
            t[0]=(u32)(age*1000.f);t[1]=base;t[2]=from;t[3]=to;
            t[4]=(u32)(time*1000.f);t[5]=(u32)((along<0.f?-along:along)*head*10.f);
        }
        if(from&&to){
            if(!first)++accepted[i<60?0:i<96?1:i<156?2:i<204?3:i<240?4:i<300?5:i<344?6:i<440?7:8];
            ml_radiance_screen((i>=96?189+i-96:59+(first?0:32)+i),from,to,(unsigned)(255.f*time/life));
        }
    }
    if(!first){
        pursuit_scatter_trace[0]=(u32)(age*1000.f);
        for(unsigned j=0;j<9;++j)pursuit_scatter_trace[1+j]=accepted[j];
        ++pursuit_scatter_trace[10];
    }
}

volatile u32 pursuit_tip_trace[14];
static void world_pursuit_tip_trace(void *a,unsigned view)
{
    if(!pursuit_native_trail()||u16(a,MOTION)!=0x500+PURSUIT_SECOND_SLOT||
       !(real(a,FRAME)>=0.f&&real(a,FRAME)<=24.f))return;
    void *w=(void *)(uptr)word(a,0x23a0);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return;
    const float *m=(const float *)((uptr)w+0xb0);
    const float *pose=world_bone(w,0);
    const float *palm=world_bone(w,1);
    const float *front=pose?pose:m;
    const float *tip=palm?palm:front;
    const float steps[9]={0.f,110.f,169.f,220.f,278.f,341.f,0.f,169.f,220.f};
    float vertices[12][3];
    for(unsigned j=0;j<12;++j){
       for(unsigned k=0;k<3;++k){
          if(j<9){const float *axis=j<6?m:front;vertices[j][k]=axis[12+k]+axis[8+k]*steps[j];}
          else if(j==9)vertices[j][k]=tip[12+k];
          else if(j==10)vertices[j][k]=world_white_anchor[k];
          else vertices[j][k]=real(a,0x40+4*k);
       }
    }
    const PursuitBladeTip *blade=pursuit_core_blade(a);
    if(blade){
        pursuit_mesh_point(blade,m,0.f,vertices[9]);
        pursuit_mesh_point(blade,m,-8.f,vertices[2]);
        pursuit_mesh_point(blade,m,33.f,vertices[3]);
        pursuit_mesh_point(blade,m,75.f,vertices[4]);
        pursuit_mesh_point(blade,m,121.f,vertices[5]);
    }
    pursuit_tip_trace[0]++;
    pursuit_tip_trace[1]=(u32)(real(a,FRAME)*1000.f);
    for(unsigned i=0;i<12;++i){
       unsigned q=world_radiance_project(vertices[i],view,1);
       pursuit_tip_trace[2+i]=q;
       
    }
}
#endif
#if ML_RECOMP_RUNTIME == 1
// One generation spans the static stance, the walk loop and its release.
// Profile 12 can also be a charge attack. Only accept actual sheath exits.
volatile unsigned radiance23_trace[18];
static struct {
    unsigned id,area,stage,release,last_valid;
    void *actor;
    float lit,prev_f,near[3],far[3],prev_near[3],prev_far[3];
} glow23;
// Anchor the fan to the recorded collision, recomputing the projection
// for each view. The warm plume only follows real damage callbacks.
// At the impact point, a hot cluster opens first. The luminous edge
// overtakes it later. Keep all paths in world space through the fade.
volatile u32 contact24_trace[12];
// Slots 1209..1444: compact shower, tumbling flakes and long throw.
// launch / end in ms, local origin xy, displacement xyz, fall.
// Generated by trajectory28b.py. 236 x 16 bytes in read-only memory.
static void contact28_flecks(const WRadianceOverlay *fx,unsigned view,float age)
{
    if(age<=.146f||age>=.480f)return;
    static const short path[236][8]={
        {171,483,-6,-84,-41,-70,-12,19},
        {158,394,-8,-104,66,-44,-18,18},
        {153,409,13,-88,68,59,17,23},
        {198,380,-7,-91,28,16,-3,12},
        {142,449,-9,-102,-64,22,-32,13},
        {137,429,0,-90,36,4,12,26},
        {149,415,7,-103,75,-49,18,13},
        {141,447,-1,-107,68,-27,-9,21},
        {202,469,-7,-105,38,-7,-8,16},
        {169,392,16,-102,30,-12,32,25},
        {151,408,16,-80,71,-24,11,12},
        {149,396,6,-83,22,16,-25,22},
        {174,390,5,-77,-21,25,-12,11},
        {137,485,-5,-102,66,72,26,15},
        {199,444,-1,-106,27,53,15,11},
        {205,397,-5,-109,17,-10,27,20},
        {198,472,-12,-89,2,61,6,14},
        {137,435,15,-109,32,19,-18,21},
        {151,463,-1,-101,49,-4,-9,24},
        {186,463,0,-98,53,21,9,19},
        {149,400,13,-79,-52,0,-22,19},
        {146,448,12,-91,56,50,30,15},
        {162,488,1,-112,85,-14,-9,20},
        {172,383,5,-107,91,44,-30,12},
        {146,392,11,-78,3,-25,-9,25},
        {146,395,14,-109,66,37,-14,14},
        {191,485,4,-81,85,10,32,26},
        {168,433,18,-81,86,-22,13,10},
        {166,407,10,-106,16,13,19,18},
        {162,487,-3,-97,31,5,-27,21},
        {165,394,8,-82,60,9,33,20},
        {141,403,17,-85,43,-33,-31,24},
        {166,473,14,-83,52,16,-32,25},
        {136,429,15,-101,60,-21,25,17},
        {150,465,6,-113,7,17,29,17},
        {180,457,8,-78,18,-5,-13,21},
        {156,413,5,-86,56,44,31,23},
        {154,409,5,-99,11,33,10,16},
        {180,430,-7,-85,40,-14,-19,16},
        {137,432,-10,-89,47,14,5,14},
        {170,484,16,-99,-13,-86,25,13},
        {140,398,-3,-97,32,14,-22,10},
        {202,419,10,-82,15,32,-22,24},
        {142,410,-10,-85,44,-39,-17,21},
        {169,394,14,-80,18,-95,-31,25},
        {188,420,12,-99,40,-18,10,12},
        {150,439,-11,-95,47,63,31,23},
        {196,434,4,-90,23,5,21,25},
        {145,480,9,-83,-56,-20,-33,12},
        {175,411,9,-78,56,25,-27,19},
        {164,474,1,-89,17,45,-8,11},
        {138,392,-1,-92,45,-25,16,22},
        {194,384,19,-94,-63,15,22,10},
        {189,472,13,-88,31,26,11,16},
        {167,402,-5,-110,60,1,-11,22},
        {148,488,6,-77,81,-17,17,20},
        {190,480,-10,-84,-19,6,23,15},
        {160,414,14,-82,44,9,27,26},
        {180,479,4,-88,24,-18,13,25},
        {137,406,4,-106,73,6,-31,12},
        {161,463,-3,-89,-14,15,-20,14},
        {137,484,16,-85,24,18,-25,25},
        {154,398,6,-109,42,-2,13,10},
        {156,419,0,-112,10,26,26,19},
        {187,386,-11,-103,-27,41,7,14},
        {189,383,1,-103,70,-27,-6,15},
        {171,441,0,-103,41,20,14,13},
        {151,404,-10,-110,12,39,-7,13},
        {166,450,-9,-91,2,21,17,14},
        {184,397,-10,-79,23,25,19,18},
        {170,408,-12,-94,50,-40,6,21},
        {200,488,8,-102,13,-13,-20,11},
        {189,396,-6,-108,83,-29,-16,20},
        {150,397,-8,-78,38,51,27,23},
        {146,482,6,-100,25,44,-16,9},
        {184,400,9,-85,9,23,12,9},
        {192,464,-11,-107,-35,-33,-21,22},
        {182,385,-12,-101,34,51,-31,23},
        {138,439,-5,-107,14,17,-7,11},
        {158,384,1,-87,52,-34,-7,22},
        {200,392,17,-91,-44,-22,30,24},
        {179,385,19,-81,96,-8,-24,18},
        {179,478,3,-97,22,-5,9,17},
        {172,478,6,-101,26,41,-18,24},
        {186,396,13,-79,-18,-29,-15,21},
        {136,475,15,-79,22,-8,3,9},
        {197,384,15,-110,35,19,31,9},
        {140,380,-8,-95,12,14,11,15},
        {199,433,-8,-102,-8,-59,26,13},
        {159,465,4,-95,10,21,-31,14},
        {136,418,-1,-97,26,1,-18,9},
        {139,487,5,-113,38,-5,-6,20},
        {188,418,16,-80,2,18,-27,25},
        {151,478,6,-84,16,-11,6,17},
        {183,463,7,-90,67,-30,19,23},
        {176,388,-3,-100,22,26,-7,25},
        {167,445,8,-106,42,22,14,22},
        {173,392,-12,-111,33,34,16,22},
        {154,472,1,-106,10,21,-15,19},
        {167,415,-12,-96,41,7,-4,22},
        {197,383,-11,-95,61,23,-18,20},
        {146,454,12,-98,80,-23,16,22},
        {153,427,5,-112,68,-43,4,23},
        {147,406,4,-94,39,49,-18,24},
        {171,394,8,-89,-12,-16,-29,17},
        {163,450,1,-90,75,8,2,13},
        {191,395,14,-85,59,-18,-30,11},
        {194,385,2,-86,27,26,-11,19},
        {174,409,5,-81,-12,40,17,15},
        {187,453,9,-109,12,26,-18,17},
        {183,389,11,-103,34,27,-19,10},
        {185,484,16,-87,19,22,-13,22},
        {144,462,4,-79,11,-20,24,19},
        {179,417,2,-112,50,63,0,11},
        {186,418,19,-102,86,2,27,19},
        {183,388,15,-108,32,-11,13,17},
        {158,402,0,-104,38,-21,13,20},
        {192,458,-4,-84,36,-19,21,24},
        {140,443,20,-86,42,28,-20,25},
        {136,439,16,-80,22,50,28,14},
        {153,433,19,-107,15,-11,-33,11},
        {145,445,-10,-104,82,15,-22,14},
        {170,439,11,-99,78,26,23,21},
        {160,453,-2,-107,32,-9,-19,13},
        {158,482,5,-108,11,38,-29,23},
        {205,457,-12,-109,8,23,14,25},
        {154,489,0,-101,73,-12,-22,10},
        {137,394,18,-109,57,76,18,17},
        {178,412,8,-82,24,6,-21,12},
        {167,447,-1,-102,57,15,-17,12},
        {140,430,8,-102,85,-24,22,20},
        {178,408,-9,-93,32,2,-6,25},
        {194,472,7,-76,-36,2,4,20},
        {143,480,16,-77,47,80,-15,12},
        {144,388,16,-101,14,45,-32,24},
        {172,425,14,-99,25,78,-9,15},
        {193,466,8,-84,-8,27,-7,18},
        {178,431,11,-84,85,-7,33,11},
        {164,441,-10,-93,55,41,-17,9},
        {142,438,-8,-98,31,-21,16,12},
        {199,391,13,-84,28,49,-5,23},
        {141,455,-10,-103,62,21,29,19},
        {167,445,13,-82,28,87,21,20},
        {151,427,8,-109,27,21,15,13},
        {198,409,3,-77,-10,20,9,16},
        {135,399,19,-105,13,31,16,17},
        {159,428,0,-110,36,90,27,9},
        {199,478,15,-82,57,43,18,17},
        {184,414,-40,19,280,161,-67,40},
        {131,459,13,-13,238,92,-63,32},
        {169,409,-28,12,323,105,57,41},
        {141,434,-2,-6,300,50,-13,19},
        {177,385,18,-9,176,207,-39,44},
        {168,406,-4,18,218,-94,18,28},
        {121,433,-15,11,266,-62,6,19},
        {179,393,-26,37,170,56,-36,30},
        {125,387,-4,-5,160,124,45,22},
        {177,412,12,16,151,6,46,15},
        {175,379,-40,40,215,7,-64,32},
        {159,381,5,-4,237,84,52,25},
        {151,409,25,-10,74,285,-18,35},
        {125,422,-40,36,197,-8,-16,24},
        {139,442,1,9,305,55,-24,26},
        {149,422,33,-9,341,-4,15,28},
        {141,420,15,12,235,224,40,30},
        {177,427,15,2,271,73,14,25},
        {175,411,19,-5,182,-44,-1,40},
        {166,445,35,-7,182,36,-46,15},
        {183,418,-6,19,121,111,-47,46},
        {128,380,-4,2,241,75,-49,33},
        {133,431,-15,2,249,62,-62,28},
        {135,375,32,2,282,-14,-38,15},
        {191,456,5,-10,67,336,35,24},
        {145,410,-5,2,242,13,54,39},
        {144,432,-11,26,254,-4,36,31},
        {151,410,32,1,308,-41,6,27},
        {165,397,35,-23,160,189,39,13},
        {161,400,-36,44,211,-80,9,33},
        {147,456,15,11,161,29,-25,42},
        {195,437,-4,-3,340,-55,53,38},
        {164,425,6,9,197,115,10,45},
        {191,372,22,4,249,17,7,15},
        {184,457,-12,3,238,43,9,18},
        {173,456,-41,38,265,-95,25,37},
        {168,401,5,-9,151,194,21,21},
        {193,402,-20,19,236,27,-47,27},
        {151,433,-15,21,266,114,-2,23},
        {171,431,-6,11,302,99,-55,39},
        {132,435,34,-11,126,144,46,27},
        {179,426,-11,24,345,67,2,29},
        {199,384,-37,13,192,-33,-28,40},
        {151,403,-12,15,317,-22,-5,22},
        {142,420,0,18,114,321,-14,38},
        {140,423,9,-9,210,-14,-63,37},
        {186,424,-5,-5,272,98,-22,28},
        {155,433,-24,16,284,-15,61,20},
        {165,378,-25,24,149,193,-24,41},
        {143,392,-4,1,171,-39,15,33},
        {181,448,24,-12,205,78,25,18},
        {186,454,-19,11,239,-43,35,45},
        {150,455,-42,26,160,221,14,31},
        {170,423,-7,27,151,5,-45,41},
        {152,411,22,-13,164,3,-23,36},
        {197,434,-34,32,194,65,16,16},
        {161,466,-49,65,169,196,49,39},
        {212,426,30,-5,340,-83,54,42},
        {162,428,29,6,407,-82,-11,38},
        {164,452,38,-11,-171,288,105,21},
        {177,438,-41,67,358,126,-27,39},
        {217,409,-63,60,356,-68,-64,36},
        {155,511,-57,73,0,467,-36,45},
        {208,411,36,12,430,-64,-45,36},
        {166,435,25,3,323,-18,96,26},
        {190,411,18,24,177,423,-69,31},
        {170,506,30,18,416,120,40,36},
        {213,427,8,-2,324,-54,-24,22},
        {150,477,-53,71,-34,330,-40,27},
        {152,448,23,23,393,113,19,20},
        {196,465,-34,48,300,97,7,24},
        {170,461,4,20,232,394,40,18},
        {199,457,-60,80,379,127,37,41},
        {208,424,-25,30,401,-26,53,39},
        {200,423,-54,62,147,341,55,23},
        {192,401,-57,53,367,130,29,37},
        {195,451,13,12,321,-12,-60,36},
        {152,449,-41,41,189,416,78,23},
        {190,461,-48,63,370,89,94,40},
        {219,432,4,22,404,-119,30,46},
        {219,448,-58,77,156,284,-51,33},
        {166,397,-61,68,310,111,20,39},
        {188,435,2,23,331,66,-75,38},
        {205,430,-9,10,196,269,83,45},
        {205,454,-6,41,296,56,-89,43},
        {150,480,-39,63,318,-52,-28,32},
        {159,467,35,3,101,356,-53,37},
        {156,439,-56,64,360,23,-77,38}
    };
    float sx=-fx->axis[0],sz=-fx->axis[2];
    for(unsigned i=0;i<236;++i){
        const short *r=path[i];
        // Same deterministic broad-face selector as the draw pass. Ease
        // toward the tail of the existing flight without changing its direction.
        float clock28=age;
        if(i>=148 && age>.327f){
            unsigned seed=(i+92u)*0x9e3779b9u;
            unsigned bits=(seed^(seed>>16))*0x7feb352du;
            unsigned size=bits&1023u,phase=(bits>>10)&1023u;
            if(size>=829u || (i>=204 && size>=410u && phase<328u)){
                float dt=age-.327f;
                clock28-=.34f*dt*dt/(dt+.030f);
            }
        }
        float t=(clock28*1000.f-r[0])/(float)(r[1]-r[0]);
        if(t<=0.f||t>=1.f)continue;
        float fly=t*(1.51f-.51f*t);
        float old=fly-(i<148?.076f:.032f)*(1.f-.41f*t);
        if(old<0.f)old=0.f;
        float p[3],q[3];
        for(unsigned k=0;k<3;++k){
            float along=k==0?sx:sz;
            float base=fx->position[k]+(k==1?r[3]:along*r[2]);
            float speed=k==1?r[5]:along*r[4]+(k==0?sz:-sx)*r[6];
            float g=k==1?r[7]:0.f;
            p[k]=base+old*(speed-old*g);
            q[k]=base+fly*(speed-fly*g);
        }
        unsigned a=world_radiance_project(p,view,1),b=world_radiance_project(q,view,1);
        if(a&&b)ml_radiance_screen(1209+i,a,b,1u+(unsigned)(t*254.f));
    }
}
// A later shower released from points along the cut. Project both ends
// of each chip so it keeps its bearing during hitstop and camera motion.
// Slots 1001..1208 belong to this contact only.
static void contact27_scatter(const WRadianceOverlay *fx,unsigned view,float age)
{
    if(age<=.268f||age>=.515f)return;
    float sx=-fx->axis[0],sz=-fx->axis[2];
    for(unsigned i=0;i<208;++i){
        unsigned h=(i+237u)*0x9e3779b9u;
        h=(h^(h>>16))*0x7feb352du;
        h=(h^(h>>15))*0x846ca68bu;h^=h>>16;
        unsigned seed=(h^(h>>11))*0x85ebca6bu;
        float speed=(float)(h&1023u)/1023.f;
        float angle=(float)((h>>10)&1023u)/1023.f;
        float phase=(float)((h>>20)&1023u)/1023.f;
        float depth=(float)((seed>>10)&1023u)/1023.f;
        float offset=(float)(seed&1023u)/1023.f;
        float lifetime=(float)((seed>>20)&1023u)/1023.f;
        int low=(i>=120&&i<172),edge=(i>=172);
        float launch=(edge?.243f:low?.258f:.190f)+phase*(edge?.096f:.122f);
        float finish=(edge?.469f:.465f)+lifetime*.112f;
        float t=(age-launch)/(finish-launch);
        if(t<=0.f||t>=1.f)continue;
        // Bright flakes follow the far upward fan, smaller fragments
        // fall below it. The last group separates from the sloping edge.
        float theta=low?6.28318f*angle:(i%3==0?(.44f+1.76f*angle):(-.19f+1.10f*angle));
        int bearing=(int)(10430.378f*theta);
        float lateral=world_sin((bearing+16384)&65535);
        float vertical=world_sin(bearing&65535);
        float along=(offset-.47f)*(low?102.f:143.f);
        float extent=low?24.f+121.f*speed:136.f+258.f*speed;
        if(edge){
            float side=(i%2)?1.f:-1.f;
            along=side*(55.f+170.f*offset);
            lateral=side;
            vertical=-.61f*side+1.03f*(angle-.5f);
            extent=48.f+77.f*speed;
        }
        float z=(depth-.5f)*(low?.83f:.54f);
        float fly=t*(1.59f-.59f*t);
        float old=fly-(.020f+.041f*offset)*(1.f-.5f*t);
        if(old<0.f)old=0.f;
        float p[3],q[3];
        for(unsigned k=0;k<3;++k){
            float axis=k==0?sx:k==1?-.61f:sz;
            float start=fx->position[k]+axis*along;
            if(k==1&&low)start-=53.f;
            float vel=extent*(k==1?vertical:lateral*axis+z*(k==0?sz:-sx));
            float gravity=k==1?(edge?11.f:low?28.f:extent*.136f):0.f;
            p[k]=start+vel*old-gravity*old*old;
            q[k]=start+vel*fly-gravity*fly*fly;
        }
        unsigned a=world_radiance_project(p,view,1),b=world_radiance_project(q,view,1);
        if(a&&b)ml_radiance_screen(1001+i,a,b,1u+(unsigned)(t*254.f));
    }
}
// The host uses 1/480-s shader times. Use its falling slope to place
// the zoom at the bright cut, independent of release500 on the blade.
static float flash25_smooth(float x)
{
    if(x<=0.f)return 0.f;
    if(x>=1.f)return 1.f;
    return x*x*(3.f-2.f*x);
}
static void contact25_lens(const WRadianceOverlay *fx,unsigned mid,float age)
{
    if(!mid||fx->strike24!=radiance_flash_id||fx->release500!=fx->strike24||
       age<.078f||age>.383f)return;
    float up=flash25_smooth((age-.080f)/.127f);
    float down=flash25_smooth((age-.253f)/.113f);
    unsigned control=(unsigned)(88.5f-10.f*up+21.f*down);
    world_pursuit_lens_packet(1,mid,control);
    ++contact24_trace[8];
    if(!contact24_trace[9]||control<contact24_trace[9])contact24_trace[9]=control;
    contact24_trace[10]=control;
}
// Both accents are projected afresh, even after the player starts pursuit.
// The actor can counter before their own cut lands: retain the real counter
// point in that case, and never borrow an earlier attack's projection.
static void cut_ray316(const WRadianceOverlay *fx,float *ray) {
    ray[0]=fx->position[0]-124.f*fx->axis[0];
    ray[1]=fx->position[1]-124.f*.61f;
    ray[2]=fx->position[2]-124.f*fx->axis[2];
}
static unsigned match316(void *actor,Spark35 *s) {
    const WRadianceOverlay *fx=world_radiance_layers+RADIANCE_CONTACT;
    if(!fx->strike24||fx->strike24!=radiance_flash_id||fx->actor!=actor||
       fx->area!=s->area||world.slot!=RADIANCE_FLASH_SLOT)return 0;
    float age=world_fx_now()-fx->born;
    if(!(age>=0.f&&age<.52f))return 0;
    for(unsigned k=0;k<3;k++)s->x[k]=fx->position[k];
    cut_ray316(fx,s->axis);
    return 1;
}
static void contact24_draw(const WRadianceOverlay *fx,unsigned view,float age)
{
    if(!fx->strike24||age<0.f||age>=.52f)return;
    float sn=fx->axis[0],cs=fx->axis[2];
    float axis[3]={-sn,-.61f,-cs};
    float ray[3];
    cut_ray316(fx,ray);
    unsigned mid=world_radiance_project(fx->position,view,1),end=world_radiance_project(ray,view,1);
    if(!mid)return;
    if(contact24_trace[0]!=fx->strike24){
        for(unsigned j=0;j<12;++j)contact24_trace[j]=0;
        contact24_trace[0]=fx->strike24;
    }
    unsigned tick=(unsigned)(age*480.f+.5f);
    contact25_lens(fx,mid,age);
    if(!end)return;
    contact27_scatter(fx,view,age);
    contact28_flecks(fx,view,age);
    ml_radiance_screen(636,mid,end,tick);
    ++contact24_trace[1];contact24_trace[2]=tick;
    if(tick>=96&&tick<178){
        ++contact24_trace[3];contact24_trace[4]=mid;contact24_trace[5]=end;
    }
    for(unsigned i=0;i<364;++i){
        unsigned hash=(i+41u)*0x9e3779b9u;
        hash^=hash>>16;hash*=0x85ebca6bu;hash^=hash>>13;
        float u=(float)(hash&1023)/1023.f;
        float v=(float)((hash>>10)&1023)/1023.f;
        float w=(float)((hash>>20)&1023)/1023.f;
        int late=i>=47;
        float start=late?.083f+.102f*v:.0001f+.044f*v;
        // Lifetime and speed must be independent or the particles
        // collect along a hard arc at the edge of the spray.
        float life_rand=(float)(((hash*0x27d4eb2du)>>16)&1023)/1023.f;
        float length=late?.215f+.110f*life_rand:.129f+.087f*w;
        // Additional pale flecks in two depth bands. Each has its own
        // launch time, speed and lifetime; the lower group stays near impact.
        int mist=i>=172,low=i>=316;
        unsigned rnd=hash*0x7feb352du;
        rnd=(rnd^(rnd>>15))*0x846ca68bu;
        float jitter=(float)(rnd&1023)/1023.f;
        float depth=(float)((rnd>>10)&1023)/1023.f;
        if(mist){
            start=low?.128f+.092f*v:.058f+.113f*v;
            length=low?.179f+.101f*life_rand:.212f+.097f*life_rand;
        }
        float t=(age-start)/length;
        if(t<0.f||t>=1.f)continue;
        // A loose cone above the cut, plus shorter particles behind it.
        float theta=(late&&i%5!=0)?(-.22f+2.28f*w):6.28318f*w;
        if(mist)theta=low?6.28318f*w:(i%3==0?.07f+1.32f*w:.78f+1.38f*w);
        int ang=(int)(theta*10430.378f);
        float horizontal=world_sin((ang+16384)&65535);
        float vertical=world_sin(ang&65535);
        float reach=late?64.f+324.f*u:44.f+116.f*u;
        float trail=(late?.045f:.088f)+.085f*v;
        if(mist){
            reach=low?21.f+85.f*u:117.f+309.f*u;
            trail=low?.051f+.039f*jitter:.022f+.058f*jitter;
        }
        float p[3],q[3];
        float fly=t*(1.68f-.68f*t);
        float begin=(fly-trail*(1.f-.64f*t));
        if(begin<0.f)begin=0.f;
        float forward=(float)((int)(hash>>26)-32)*.016f;
        float scatter=(v-.5f)*(late?102.f:23.f);
        if(mist){
            forward=(depth-.5f)*.77f;
            scatter=low?29.f+31.f*(jitter-.5f):88.f*(jitter-.55f);
        }
        for(unsigned k=0;k<3;++k){
            float speed=reach*(k==1?vertical:(-horizontal*fx->axis[k]+forward*(k==0?cs:-sn)));
            float grav=k==1?reach*(late?.173f:.11f):0.f;
            float base=fx->position[k]+scatter*axis[k];
            if(low&&k==1)base-=54.f;
            p[k]=base+speed*(.052f+begin)-grav*begin*begin;
            q[k]=base+speed*(.052f+fly)-grav*fly*fly;
        }
        unsigned x=world_radiance_project(p,view,1),y=world_radiance_project(q,view,1);
        if(x&&y){
            ml_radiance_screen(637+i,x,y,1u+(unsigned)(t*254.f));
            ++contact24_trace[mist?11:(late?7:6)];
        }
    }
}

static void contact23_sparks(const WRadianceOverlay *fx,unsigned view,float age)
{
    if(!fx->release500||fx->release500!=radiance_flash_id||age<0.f||age>=.39f)return;
    for(unsigned i=0;i<34;++i){
        unsigned seed=(i+1u)*0x9e3779b9u;
        float duration=.19f+.19f*(float)((seed>>8)&255)/255.f;
        float t=age/duration;
        if(!(t>=0.f&&t<1.f))continue;
        float speed=68.f+127.f*(float)(seed&255)/255.f;
        float lateral=((float)((seed>>16)&255)/127.5f-1.f);
        float up=((float)((seed>>24)&255)/127.5f-.55f);
        float depth=.55f*world_sin(seed>>7);
        if(i%3==0){lateral=.40f+.65f*lateral;up=.83f+.4f*up;}
        float p[3],q[3],progress=t*(1.55f-.55f*t);
        float span=(.07f+.09f*((float)(seed&15)/15.f))*(1.f-.70f*t);
        for(unsigned k=0;k<3;++k){
            float v=k==1?up:lateral*fx->axis[k]+depth*(k==0?fx->axis[2]:-fx->axis[0]);
            float g=k==1?30.f:0.f;
            q[k]=fx->position[k]+speed*(.09f+progress)*v-g*t*t;
            p[k]=q[k]-span*(speed*v-g*t);
        }
        unsigned x=world_radiance_project(p,view,1),y=world_radiance_project(q,view,1);
        if(x&&y)ml_radiance_screen(602+i,x,y,1u+(unsigned)(t*254.f));
    }
}

// Shared by the coat and the ignition. Keep the unprojected points
// for the moving trail, and the actual camera for grip and trail reprojection.
typedef struct { unsigned valid,screen[3],adj,saya319;float points[3][3],b[3][3],r[3][3]; } Rail315;
static unsigned socket315(const float *p,unsigned view,Rail315 *rail);
static void radiance23_project(void *a,unsigned view,Rail315 *rail)
{
    if(!world_bound||world_bound_actor!=(u32)(uptr)a||!ascendance_owner(a)||
       u16(a,STATE)!=16||u16(a,MOTION)!=0x500+world.slot||!stance23_id)return;
    unsigned hold=ascendance.radiance==RADIANCE_HOLD&&world.move==W_SHEATHE&&
      (world.slot==RADIANCE_HOLD_SLOT||world.slot==RADIANCE_WALK_SLOT);
    unsigned cut=ascendance_independent_flash()&&flash22_active()&&
        ((release500_id&&release500_id==radiance_flash_id)||lead52());
    if(!hold&&!cut)return;
    float f=real(a,FRAME);
    unsigned left319=cut&&world.slot==93&&support312.actor==a&&support312.slot==93;
    if(!(f>=0.f)||(cut&&f>=(left319?34.f:19.f)))return;
    /* Approximate the motion 60 blade cue at source F7-9. No hit event. */
    if(cut&&lead52()&&f<3.1f)return;
    unsigned area=byte(a,AREA);
    if(glow23.id!=stance23_id||glow23.actor!=a||glow23.area!=area){
        glow23=(__typeof__(glow23)){.actor=a,.area=area,.id=stance23_id};
        for(unsigned i=0;i<18;++i)radiance23_trace[i]=0;
        radiance23_trace[0]=stance23_id;
    }
    unsigned mobile92=hold&&entry92[2]==10,active313=hold&&holds235(a)==13;
    if(hold&&f<(mobile92?26.f:36.4f)&&!glow23.stage)return;
    void *w=(void *)(uptr)word(a,0x23a0);
    const PursuitBladeTip *blade=pursuit_core_blade(a);
    if(!w||!blade||word(w,0x30)!=(u32)(uptr)a)return;
    if(!rail->valid){glow23.last_valid=0;return;}
    const float *m=(const float *)((uptr)w+0xb0);
    const float *root=rail->points[0],*edge=rail->points[2];
    unsigned fm=(unsigned)(f*100.f+.5f);
    if(hold&&!glow23.stage){glow23.stage=1;radiance23_trace[1]=fm;}
    // GU F70 and F73.33 are consecutive updates. Do not repeat the
    // crest on a walk/stop rebind, or synthesize it on a short release.
    if(hold&&f>=(mobile92?56.f:active313?53.5f:69.9f)&&f<(mobile92?71.f:83.f)&&glow23.stage==1){
        glow23.stage=2;glow23.lit=world_fx_now();radiance23_trace[2]=fm;
    }
    if((cut||f>=(mobile92?63.f:active313?61.f:73.1f))&&glow23.stage<3){
        if(glow23.stage!=2)glow23.lit=world_fx_now();
        glow23.stage=3;radiance23_trace[3]=fm+1;radiance23_trace[4]=cut?2:1;
    }
    if(cut&&glow23.release!=radiance_flash_id){
        glow23.release=radiance_flash_id;glow23.last_valid=0;
        radiance23_trace[16]=radiance_flash_id;
    }
    unsigned phase=hold?glow23.stage:(f<8.f?4:5);
    float age=world_fx_now()-glow23.lit;
    unsigned flare=glow23.stage>=2&&age>=0.f&&age<.255f?(unsigned)(255.f-age*1000.f):0;
    // Store physical endpoints across the cut. Reproject the previous
    // pose with this frame's view instead of carrying an old screen XY.
    static unsigned lastSaya319;
    if(left319){
        if(lastSaya319!=rail->saya319||f<glow23.prev_f-.05f||f>glow23.prev_f+2.6f)
            glow23.last_valid=0;
        lastSaya319=rail->saya319;
    }
    if(cut&&(!glow23.last_valid||f>glow23.prev_f+.05f)){
        for(unsigned k=0;k<3;++k){
            glow23.prev_near[k]=glow23.near[k];glow23.prev_far[k]=glow23.far[k];
            glow23.near[k]=root[k];glow23.far[k]=edge[k];
        }
        glow23.prev_f=f;if(glow23.last_valid<2)++glow23.last_valid;
    }
    unsigned start=rail->screen[0],end=rail->screen[2],mid=rail->screen[1];
    if(!start||!end||!mid){++radiance23_trace[11];return;}
    unsigned clock=(unsigned)(world_fx_now()*60.f)&65535u;
    unsigned mask=(phase<<12)|((fm/10u)&4095u);
    if(phase==5&&glow23.last_valid==2&&f<=15.f){
        unsigned p=socket315(glow23.prev_near,view,rail);
        unsigned q=socket315(glow23.prev_far,view,rail);
        if(p&&q){ml_radiance_screen(601,p,q,clock);++radiance23_trace[10];}
    }
    // Guard socket and negative local Z extent in the very same camera sample.
    float heel279[3],hz=blade->heel279;
    if(hz< -12.f && hz> -.68f*blade->tip[2]){
        for(unsigned k=0;k<3;++k)heel279[k]=m[12+k]+m[k+8]*hz;
        unsigned ga=socket315(m+12,view,rail),gb=socket315(heel279,view,rail);
        if(ga&&gb)ml_radiance_screen(1496,ga,gb,clock);
    }
    ml_radiance_screen(600,mid,1u+flare+(active313?512u:0u)+(left319?1024u:0u),clock);
    ml_radiance_screen(599,start,end,mask);
    ++radiance23_trace[phase+4];
    radiance23_trace[12]=fm;radiance23_trace[13]=start;radiance23_trace[14]=end;
    radiance23_trace[15]=world.slot;radiance23_trace[17]=phase;
}

#endif
#if ML_WORLD_PRESENTATION && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE && ML_RECOMP_RUNTIME == 1
#include "blade33.inc"
static unsigned socket315(const float *src,unsigned view,Rail315 *rail){
    float v[3]={src[0],src[1],src[2]};
    if(rail->adj)project218(v,rail->b,rail->r);
    return world_radiance_project(v,view,1);
}
/* The native knockdown state can bypass world_follow_tick for seconds.
 * Count only missing simulation steps for this particle. Neither gameplay
 * time nor hit deduplication should advance from a camera callback. */
static float spark35_age(Spark35 *s,unsigned state,float step,unsigned sample,float now){
    if(sample!=s->last_sample){
        if(state==64&&now==s->last_clock&&step>0.f&&step<30.f)
            s->hurt_time+=step/60.f;
        s->last_sample=sample;
    }
    s->last_clock=now;
    return (now-s->born)+s->hurt_time;
}

static void project35(void *a,unsigned view){
    for(unsigned j=0;j<8;++j){
        Spark35 *s=impacts35+j;
        if(!s->owner)continue;
        float dt=spark35_age(s,u16(a,STATE),real(a,0x1c),sample_sequence,world_elapsed);
        if(s->owner!=(u32)(uptr)a||s->area!=byte(a,AREA)||!(dt>=0.f&&dt<(s->src==440?(s->held115?.54f:1.04f):s->src==452?.56f:(s->src==450||s->src==451)?.41f:(s->src==4||s->src==1000)?.15f:.30f))){
            s->owner=0;continue;
        }
        unsigned x=world_radiance_project(s->x,view,1),y=world_radiance_project(s->axis,view,1);
        if(s->src==4)++fx38_diag[x?11:12];
        if(x){
            if(s->src>=450&&s->src<=452){
                unsigned k=s->src-450,m=(unsigned)(dt*1000+.5f);
                ++finish105[k+3];if(m>finish105[6+k])finish105[6+k]=m;
                finish105[k+9]=x;
            }
            ml_radiance_screen(1455+j*2,x,y,(unsigned)(dt*1000+.5f));
            ml_radiance_screen(1456+j*2,s->src,s->serial&0xffffff,s->src==440?(s->held115|(s->linked316<<1)):s->id&65535);
        }
    }
}


#endif
static void world_radiance_overlay(void *a,void *camera)
{
    static const float lifetime[]={2.f,.70f,32.f/60.f};
    int view=world_screen_view(camera);
    if(view<0||!(real(a,0x1c)>0))return;
#if ML_RECOMP_RUNTIME == 1
    world_pursuit_tip_trace(a,(unsigned)view);
    trace_return19(a,(unsigned)view);
    pursuit_blade_heat(a,(unsigned)view,camera);
    if(pursuit_lens.kind!=2)world_pursuit_lens_draw(a,(unsigned)view);
    world_radiance_heat_overlay(a,(unsigned)view);
#if ML_WORLD_PRESENTATION && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE && ML_RECOMP_RUNTIME == 1
    Rail315 rail={0};
    wrap_project266(a,(unsigned)view,camera,&rail);
    radiance23_project(a,(unsigned)view,&rail);
    ly33_project(a,(unsigned)view);
    project35(a,(unsigned)view);
#endif
    world_parry_smoke_draw(a,(unsigned)view);
    world_pursuit_embers_draw(a,(unsigned)view);
    if(world_bound&&world.move==W_SMALL&&ascendance.radiance==RADIANCE_FOLLOW){
        pursuit_gold_sparks(a,(unsigned)view,&pursuit_fan,1);
    }
    pursuit_gold_sparks(a,(unsigned)view,&pursuit_finisher,0);
#endif
#if ML_RECOMP_RUNTIME == 1
    if(!ml_radiance_embers_ready())
#endif
        world_radiance_sheath_project(a,(unsigned)view);
    for(unsigned layer=0;layer<RADIANCE_OVERLAY_COUNT;++layer){
        WRadianceOverlay *effect=world_radiance_layers+layer;
        float age=world_fx_now()-effect->born;
        if(effect->actor!=a||effect->area!=byte(a,AREA)||age<0||age>=lifetime[layer]){
            effect->actor=0;
            continue;
        }
        /* The pursuit sheet keeps its launch position; the artist follows
         * the facing only while the first 90 ms of the sheet unfolds. */
        if(layer==RADIANCE_FAN&&age<.09f&&world.slot==PURSUIT_SECOND_SLOT){
            unsigned facing=u16(a,HEADING);
            effect->axis[0]=world_sin(facing);
            effect->axis[2]=world_sin(facing+16384); effect->sheet_heading=facing;
        }
#if ML_RECOMP_RUNTIME == 1
        /* The approved second-strike event owns this bounded world-space
         * sheet, not the active animation slot. Preserve its native fade
         * if the hunter buffers a normal move before the last texel fades. */
        if(layer==RADIANCE_FAN)
            radiance_sheet(effect,(unsigned)view,(u32)(age*480),0);
        if(layer==RADIANCE_CONTACT){
            if(effect->strike24)contact24_draw(effect,(unsigned)view,age);
            else contact23_sparks(effect,(unsigned)view,age);
        }
        if(layer==RADIANCE_DRAW)release500_draw(a,(unsigned)view,effect,age);
        if(layer==RADIANCE_DRAW&&!effect->strike24&&world.slot==RADIANCE_FLASH_SLOT&&
           flash_sheet_anchor(a,effect,real(a,FRAME)))
            radiance_sheet(effect,(unsigned)view,(u32)(real(a,FRAME)*8),1);
#endif
        float end[3];
        for(unsigned k=0;k<3;++k)end[k]=effect->position[k]+130*effect->axis[k];
        unsigned start=world_radiance_project(effect->position,(unsigned)view,0);
        if(!start)continue;
        unsigned finish=world_radiance_project(end,(unsigned)view,0);
#if ML_RECOMP_RUNTIME
        /* Keep the post-process pulse brief as the foreground fan fades. */
        if(age<(layer==RADIANCE_CONTACT?.36f:.215f))
            world_radiance_packet(layer,start,(u32)(age*480));
#endif
        if(layer==RADIANCE_DRAW){
            /* Foreground strip follows the release pose, not wall time.
             * Keep the earlier open-window postprocess cue unchanged. */
            float frame=real(a,FRAME);
            if(world.slot!=RADIANCE_FLASH_SLOT || frame>=40.f){
                effect->actor=0;
                continue;
            }
            if(frame>=14.f&&!effect->strike24)ml_radiance_screen(layer,start,finish,(u32)(frame*8));
        }else if(layer!=RADIANCE_CONTACT||age<.24f)
            ml_radiance_screen(layer,start,finish,(u32)(age*480));
        if(!effect->shown){
            effect->shown=1;
            log_event("radiance_foreground_projected",layer,start,finish,(u32)(age*1000));
        }
    }
#if ML_RECOMP_RUNTIME == 1
    if(pursuit_lens.kind==2)world_pursuit_lens_draw(a,(unsigned)view);
#endif
}
