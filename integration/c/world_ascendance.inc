/* Incremental Ascendance support shared by Guild and Valor. */
#include "radiance_timer.h"
#include "radiance_pose_probe.h"
#include "radiance_rebuild_watch.h"
#if ML_RADIANCE_POSE_WRITE
#include "radiance_pose_write.h"
#endif
#if ML_RADIANCE_UPPER_DRIVE
#include "radiance_upper_drive.h"
#endif
enum { PAD_BOOST=0x2, BOOST_COST=100, BOOST_CAPACITY=3*BOOST_COST, BOOST_HIT=12, BOOST_WOUND=25,
       BOOST_DURATION=25*60, BOOST_SHEATHE_WINDOW=60, RADIANCE_INPUT=ML_X|ML_A, RADIANCE_STAMINA=0x13e0 };
enum { RADIANCE_OFF,RADIANCE_HOLD,RADIANCE_RELEASE,RADIANCE_FLASH,RADIANCE_CHASE,RADIANCE_FOLLOW };
#if ML_RADIANCE_IMPACT_FX
/* Defined in world_camera.inc (included later). */
static void world_camera_impact_push(int pitch,int yaw,float seconds);
#endif
#if ML_RADIANCE_IMPACT_FX
static void world_sfx_emit(void *,const float *,unsigned);
extern volatile u32 radiance_impact_fx[8];
#endif
#if ML_RADIANCE_IMPACT_FX
/* Cue ids from world_camera.inc's enum (DRAW=0, CONTACT=1, FAN=2). */
static const float *world_bone(void *,int);
#define W_RAD_VIEW_PARRY 3u
#define W_RAD_VIEW_CUT 4u
#define W_RAD_VIEW_FINISH 5u
static void world_radiance_view_cue(void *,unsigned);
#endif
typedef enum { OFFSET_NORMAL,OFFSET_STOCK_ONLY,OFFSET_FORCE,OFFSET_BREAK } OffsetRule;
enum { DIV_INPUT_NONE, DIV_INPUT_SPIRIT_HELD, DIV_INPUT_ROUND, DIV_INPUT_SHEATHE, DIV_INPUT_ROLL, DIV_INPUT_PRIMARY, DIV_INPUT_SECONDARY, DIV_INPUT_FADE, DIV_INPUT_THRUST, DIV_INPUT_FORESIGHT, DIV_INPUT_CHARGE };
static struct {
    void *actor;
    unsigned area,sample,charge,sheathe,enhanced_iai;
    unsigned radiance,boost_toggle_pending,radiance_hit,radiance_sample;
    float remaining,ready_frames;
    unsigned musou_sheathe_r,flash_r_buffered;
    float walk_speed;
    unsigned walk_intent;
    float flash_travel;
    unsigned double_cut,double_credited,double_step;
    float double_travel_frame;
    unsigned resheathe_pending_key,resheathe_handoff;
    unsigned dividing_input,dividing_input_heading,dividing_magnitude,dividing_fade_action;
    unsigned dividing_sample;
    unsigned dividing_step_pending,dividing_step_heading,dividing_step_sample;
    float dividing_hold_ticks,dividing_travel_frame;
    unsigned flash_step_release;
    unsigned double_resheathe_step;
    unsigned quest,valor_flash,valor_flash_from_guard,valor_follow_key,valor_follow_r_press;
    void *flash_offset_owner;
    unsigned radiance_entry_sample,radiance_entry_counter;
    unsigned dividing_exit_sample;
    unsigned counter_sheathe,valor_flash_entry_sample;
    float passive_frames;
    unsigned helm_power,release_power;
    float flash_offset_due;
    OffsetRule flash_offset_rule;
    unsigned valor_musou_released;
} ascendance;

/* Pursuit follows the particular monster whose native reaction accepted
 * this flash. Keep its registry ID and status alongside the contact. */
static struct {
    void *target,*status;
    unsigned uid,region,confirmed,buffered,near,rewarded,sample;
    float age,dx,dz,speed;
    unsigned independent,brake_cancel,travel_sample;
    float wall_stall_frames,attack_turn;
    unsigned attack_turn_sample,phased;
    float first_hit_hold,first_hit_frame;
    unsigned first_hit_sample,first_hit_pose_pending,offset_credited;
    float flash_exit_frame;
    unsigned offset_queued,progress_sample;
    float offset_grace;
    float next_sheath_spark,travel_x,travel_z,blocked_progress;
    float extra_run_frames;
    unsigned flash_hit;
    float swing_until,first_hit_time;
    float brake_distance;
    unsigned bank_approach;
 } radiance_pursuit;
static unsigned pulse62;
static float contact_time67;
static float join62;
static volatile unsigned pace259[4];
static unsigned finish98_valid,finish98_heading;
static volatile unsigned trace62[32],spray258[6];
static float spot258[6][3];
static volatile unsigned contact66[60];
static const void *watch66;
static unsigned scaled66,base66;
/* FX64: Training HUD shows five ticks four 60 Hz frames apart.
 * Allow one GU tick after the cut transition. Keep the F18 cutoff. */
static unsigned sweep62(float t){
    if(t<.025f||t>=.349f)return 0;
    return 1+(t>=.092f)+(t>=.158f)+(t>=.225f)+(t>=.292f);
}
#if ML_RECOMP_RUNTIME == 1
extern unsigned fx32_paint[];
static volatile unsigned fx46_clock[24] __attribute__((used));
static void stamp46(unsigned i,float x){
    fx46_clock[i]=__atomic_load_n(fx32_paint,__ATOMIC_RELAXED);
    fx46_clock[i+1]=sample_sequence;
    fx46_clock[i+2]=(unsigned)(world_elapsed*1000.f+.5f);
    fx46_clock[i+3]=(unsigned)(x*1000.f+.5f);
}
#else
#define stamp46(i,x) ((void)0)
#endif
enum {
    RADIANCE_OFFSET_POINTS=100, RADIANCE_OFFSET_STEP=150, RADIANCE_OFFSET_CAP=601,
    PURSUIT_FIRST_HIT_HOLD=1, PURSUIT_LEGACY_RANGE=700, PURSUIT_CHASE_RANGE=1800
};
typedef struct {
    const void *target,*status;
    unsigned species,value,limit;
    unsigned pending_flash;
    float due;
    OffsetRule pending_rule;
} RadianceOffset;
static RadianceOffset radiance_offsets[256];
static unsigned radiance_offset_quest,radiance_offset_pending,radiance_flash_id;
static unsigned body_chase99;
/* Frames the hold decision may mismatch before the stance is dropped: steps and
 * ledges change the decision for a few frames only. */
static unsigned radiance_hold_grace;
/* Lantern latch for the radiance stance: set while the stance is held, cleared when
 * it genuinely ends. Terrain transitions (steps, ledges, drops) only *pause* the
 * stance - the game swaps STATE 16 -> 4/1 - so the latch lets us resume after the
 * landing instead of dropping to the ordinary drawn idle. */
static unsigned radiance_latch,radiance_latch_age,radiance_latch_hp,radiance_resume_try;
/* Diagnostic: who clears the radiance phase. [0]=rebind calls [1]=decision drop
 * [2]=tick frames [3]=terrain pauses kept by cleanup [4]=rebind dropped phase
 * [5]=cleanup calls with no move */
volatile u32 radiance_clear_log[6];

/* A ledge or a step makes the game report no move (STATE 4 fall / 1 land) while
 * the hunter drops. That is a pause in the stance, not its end, so the cleanup
 * path must not clear it while the latch is up. STATE 16 (the stance itself) is
 * included because the drop reaches the engine one frame before it changes. */
/* The special sheathe pose (R+B) is the same native clip as the radiance hold,
 * only without a phase of its own, so a ledge pauses both the same way. */
static unsigned ascendance_stance_pose(void *a)
{
    unsigned motion=u16(a,MOTION),slot=world.slot;
    return (ascendance.radiance==RADIANCE_HOLD&&radiance_latch)||
        (!ascendance.radiance&&radiance_latch&&
         (slot==RADIANCE_HOLD_SLOT||slot==ENHANCED_SHEATHE_SLOT||
          motion==0x500+RADIANCE_HOLD_SLOT||motion==0x500+ENHANCED_SHEATHE_SLOT));
}
static unsigned ascendance_radiance_terrain(void *a)
{
    unsigned st=u16(a,STATE);
    return ascendance_stance_pose(a)&&
        (int16_t)u16(a,HP)>0&&(int16_t)u16(a,HP)>=(int16_t)radiance_latch_hp&&
        (byte(a,DRAWN)&1)&&(st==0||st==1||st==2||st==4||st==16||(word(a,AIR)&0x400));
}

/* The special (boost) sheathe stance has no radiance phase of its own, but a
 * ledge drop pauses it the same way: the game reports no move for a frame, then
 * falls and lands. Keep the stance flag so the command path can re-enter it.
 * This is ours in valour as well (only the radiance phase belongs to the valour
 * controller), so a ledged 强化纳刀 survives on every style. */
static unsigned ascendance_sheathe_terrain(void *a)
{
    unsigned st=u16(a,STATE);
    return !ascendance.radiance&&ascendance.sheathe&&
        (int16_t)u16(a,HP)>0&&
        (byte(a,DRAWN)&1)&&(st==0||st==1||st==2||st==4||st==16||(word(a,AIR)&0x400));
}

static void ascendance_offset_quest(unsigned quest)
{
    if(radiance_offset_quest==quest)return;
    for(unsigned i=0;i<sizeof(radiance_offsets)/sizeof(*radiance_offsets);++i)
        radiance_offsets[i]=(RadianceOffset){0};
    radiance_offset_pending=0;
    radiance_offset_quest=quest;
}
static void *ascendance_velocity_actor;
enum { MUSOU_NONE,MUSOU_FLURRY,MUSOU_DASH,MUSOU_CUT,MUSOU_ENTRY,MUSOU_SEAT };
enum { MUSOU_LEGACY_CYCLES=5,MUSOU_MAX_HITS=8,MUSOU_SUSTAIN_FRAMES=9 };
enum { VALOR_MUSOU_DASH_SLOT=84, VALOR_MUSOU_DASH_HIT_BEGIN=28,
       VALOR_MUSOU_DASH_HIT_END=39, VALOR_MUSOU_DASH_CHAIN=48, VALOR_MUSOU_DASH_END=62 };
static const struct {unsigned char clip,group;} musou_chain[]={
    {MUSOU_FORWARD,1},{MUSOU_REVERSE,1},{MUSOU_FORWARD,1},{MUSOU_SPIN,1},
    {MUSOU_REVERSE,2},{MUSOU_FORWARD,2},{MUSOU_REVERSE,2},{MUSOU_SPIN,2},
    {MUSOU_FORWARD,3},{MUSOU_REVERSE,3},{MUSOU_FORWARD,3},{MUSOU_REVERSE,3},{MUSOU_SPIN,3},
    {MUSOU_REVERSE,4},{MUSOU_FORWARD,4},{MUSOU_REVERSE,4},{MUSOU_FORWARD,4},{MUSOU_SPIN,4},
};
#define MUSOU_STROKE_COUNT (sizeof(musou_chain)/sizeof(*musou_chain))
#define MUSOU_STROKE_RATE 1.35f
/* Long Sword Boost 1.1.0 scales the whole Musou sequence by 1.15 脳 1.30.
 * The delayed burst already inherits this from its recorded blade hit. */
static const float musou_damage_multiplier=1.15f*1.30f;
/* The reference scales the authored 4.8 m by 2.5. The return uses the
 * actual displacement after floor and wall collision. */
#define MUSOU_DASH_UNITS 1200
#define RADIANCE_WALK_UNITS_PER_TICK (650.f/60.f)
typedef struct {
    void *target,*status;
    unsigned uid,id,region,damage,motion_value;
    float offset[3];
    float local107[3];
    int joint107;
    unsigned bound107;
} MusouBurstTarget;
volatile unsigned seat107[10],window108[12];
#if ML_WORLD_PRESENTATION
static unsigned world_inverse(const float *,const float *,float *);
static void anchor107(MusouBurstTarget *mark,const void *part,const float *p){
    if(!part||!p)return;
    void *target=mark->target;
    int best=-1;float distance=1.e12f;
    for(unsigned i=0;i<(u16(part,4)==2?2u:1u);++i){
        int joint=(int16_t)u16(part,i*2);
        if(joint<0||joint==255)continue;
        const float *m=world_bone(target,joint);
        if(!m)continue;
        float d=0;
        for(unsigned k=0;k<3;++k){float x=m[12+k]-p[k];d+=x*x;}
        if(d<distance){best=joint;distance=d;}
    }
    const float *m=best>=0?world_bone(target,best):0;
    float local[3];
    if(!m||!world_inverse(m,p,local))return;
    for(unsigned k=0;k<3;++k){
        mark->local107[k]=local[k];
        mark->offset[k]=p[k]-real(target,0x40+4*k);
    }
    mark->joint107=best;mark->bound107=1;
    ++seat107[0];seat107[1]=best;seat107[2]=byte(part,8);
}
#endif
static struct {
    unsigned phase,cycles,hits,sustain_sample,last_attack,hit_seen;
    unsigned dash_heading,return_heading,stroke,opening_path,second_path,group_two_side,late_group;
    float start_x,start_z,return_dx,return_dz,travel_frame,sustain_frames,spin_x,spin_z;
    float step_x,step_z;
    float wall_root_frame;
    unsigned spin_sample,seat_input_sample,seat_key,demo_route;
    float seat_input_buffer;
    unsigned burst_level,burst_sent,burst_count;
    unsigned offset_dash_armor,valor,finish_requested;
    MusouBurstTarget burst_targets[10];
} musou;
#if ML_WILDS_MOVES
enum { MUSOU_RED_BUFFER_FRAME=37, MUSOU_RED_CANCEL_FRAME=69 };
static struct {
    unsigned hit,buffered;
} red_musou;

#endif
static void *world_monster(unsigned uid);
#if ML_WORLD_PRESENTATION
static void world_helm_impact(void *,const float *);
#endif
extern void ml_ascendance_gauge(unsigned);
extern void ml_ascendance_art(unsigned);
static unsigned ascendance_hud_clock, ascendance_hud_expiry;

static unsigned ascendance_in_town(void)
{
    const void *control=(const void *)(uptr)word((const void *)main_base,0x188ca48);
    return control&&byte(control,0x4c)!=255;
}

static unsigned ascendance_quest_data(void)
{
    const void *quest=(const void *)(uptr)word((const void *)main_base,0x188ad90);
    return quest?word(quest,0xa4):0;
}

static void ascendance_rebind(void *a,unsigned quest,unsigned area,unsigned sample,unsigned carry)
{
    ++radiance_clear_log[0];
    unsigned charge=carry?ascendance.charge:0;
    float remaining=carry?ascendance.remaining:0;
    float passive=carry?ascendance.passive_frames:0;
    /* A soft rebind (same area) must not cancel the radiance stance: dropping off a
     * ledge re-binds the actor a frame later, and rebuilding the struct from scratch
     * used to zero .radiance - which is exactly what ended the stance mid-fall. */
    unsigned keep_radiance=carry?ascendance.radiance:0;
    if(ascendance.radiance&&!keep_radiance)++radiance_clear_log[4];

    if(radiance_offset_pending){
        for(unsigned i=0;i<sizeof(radiance_offsets)/sizeof(*radiance_offsets);++i)
            radiance_offsets[i].pending_flash=0;
        radiance_offset_pending=0;
    }
    ascendance=(__typeof__(ascendance)){
        .actor=a,.quest=quest,.area=area,.sample=sample,.charge=charge,.remaining=remaining,.passive_frames=passive,
        .radiance=keep_radiance};
    musou=(__typeof__(musou)){0};
    radiance_pursuit=(__typeof__(radiance_pursuit)){0};
#if ML_WILDS_MOVES
    red_musou=(__typeof__(red_musou)){0};
#endif
}

static void ascendance_quest_poll(void)
{
    /* Input polling outlives the hunter's combat update. Clear the retained
     * HUD on a quest exit, faint, or area load even without a weapon tick. */
    if(!(ascendance.actor||radiance_offset_quest))return;
    if(ascendance_in_town()){
        ascendance_offset_quest(0);
        if(ascendance.actor)ascendance_rebind(0,0,0,0,0);
        ml_ascendance_gauge(0);
    }else if(ascendance.actor){
        void *hunter=world_local_hunter();
        unsigned quest=ascendance_quest_data();
        if(hunter!=ascendance.actor||!quest||quest!=ascendance.quest||
           (int16_t)u16(hunter,HP)<=0||byte(hunter,AREA)!=ascendance.area)
            ml_ascendance_gauge(0);
    }
}

static unsigned ascendance_style(void *a)
{
    return guild_rules(a)||hunter_style(a)==STYLE_VALOR;
}

static unsigned ascendance_owner(void *a)
{
    return a&&ascendance.actor==a&&ascendance.area&&ascendance.area!=255&&ascendance.area==byte(a,AREA)&&
        (int16_t)u16(a,HP)>0&&ascendance_style(a);
}

static float ascendance_bonus_rate(unsigned style,unsigned source)
{
    if(source==906||source==907)return 1.2f;
    if(source==109||source==917||source==W_CRIMSON_SPIN)return 1.1f;
    if(style==5&&(source==W_CRIMSON_MOVING||source==W_CRIMSON_STATIONARY||source==W_CRIMSON_RETREAT||
                  (source==904&&world.drawn_release)))return 1.1f;
    return 1.f;
}

static float ascendance_attack_rate(void *a,unsigned source)
{
    return ascendance_owner(a)&&ascendance.remaining>0?ascendance_bonus_rate(hunter_style(a),source):1.f;
}

static void ascendance_apply_attack_rate(void *a,float rate)
{
    /* The nominal speed returns after native hitstop. Preserve the lowered
     * clock during contact and only replace the ordinary playback rate. */
    set_real(a,0x14b0,rate);
    if(real(a,0x50c)>=.999f)set_real(a,0x50c,rate);
}

#if ML_WILDS_MOVES
static unsigned ascendance_red_spin(void *a)
{
    return ascendance_owner(a)&&world.move==W_CHARGE&&world.source==W_CRIMSON_SPIN&&
        world_bound&&world_bound_actor==(u32)(uptr)a&&world.epoch==byte(a,AREA)&&
        u16(a,STATE)==16&&u16(a,ACTION)==w_action(W_CHARGE)&&u16(a,MOTION)==0x500+world.slot;
}
#endif

static unsigned ascendance_owned_blade(const void *attack)
{
    return attack&&world_attack_owned&&(uptr)attack==(uptr)world_attack_actor+0x3020&&
        u16(attack,0x34)==world_attack_id;
}

static unsigned ascendance_musou_motion_value(void)
{
    if(musou.demo_route){
        if(musou.phase==MUSOU_ENTRY||musou.phase==MUSOU_FLURRY)return 18;
        if(musou.phase==MUSOU_DASH||musou.phase==MUSOU_CUT)return 32;
    }
    if(musou.phase!=MUSOU_FLURRY)return 14;
    return musou_spin_slot(world.slot)||world.slot==musou_strokes[MUSOU_SPIN].slot?6:12;
}

#if ML_WORLD_PRESENTATION && ML_RECOMP_RUNTIME == 1
static void contact35(void *,const float *,unsigned,unsigned);
#endif
static void ascendance_musou_mark(void *target,void *status,unsigned region,
                                  const float *point,unsigned damage,const void *part)
{
    if(!musou.opening_path||musou.phase<MUSOU_FLURRY||musou.phase>MUSOU_CUT)return;
    unsigned uid=byte(status,0x1b5),id=u16(status,0x1b6);
    if(world_monster(uid)!=target)return;
#if ML_WORLD_PRESENTATION && ML_RECOMP_RUNTIME == 1
    if(musou.demo_route&&damage&&point&&(musou.phase==MUSOU_DASH||musou.phase==MUSOU_CUT))
        contact35(target,point,musou.phase==MUSOU_DASH?450:451,id);
#endif
    for(unsigned n=0;n<musou.burst_count;++n){
        MusouBurstTarget *existing=musou.burst_targets+n;
        if(existing->target==target&&existing->status==status&&existing->id==id){
#if ML_WORLD_PRESENTATION
            if(musou.demo_route&&damage)anchor107(existing,part,point);
#endif
            return;
        }
    }
    if(musou.burst_count>=sizeof(musou.burst_targets)/sizeof(*musou.burst_targets))return;
    MusouBurstTarget *mark=musou.burst_targets+musou.burst_count++;
    *mark=(MusouBurstTarget){.target=target,.status=status,.uid=uid,.id=id,.region=region,
        .damage=damage,.motion_value=ascendance_musou_motion_value()};
    for(unsigned k=0;k<3;++k)mark->offset[k]=point[k]-real(target,0x40+4*k);
#if ML_WORLD_PRESENTATION
    if(musou.demo_route&&damage)anchor107(mark,part,point);
#endif
    log_event("ascendance_musou_mark",(u32)(uptr)target,musou.phase,region,damage);
}

static void ascendance_musou_burst(void *a,float frame)
{
    if(frame<58||musou.burst_sent||!musou.opening_path)return;
    musou.burst_sent=1;
    static const unsigned mv_by_level[]={0,35,65,100,150};
    unsigned level=musou.burst_level?musou.burst_level:1;
    unsigned mv=mv_by_level[level-1],hits=0;
    if(mv){
        for(unsigned i=0;i<musou.burst_count;++i){
            const MusouBurstTarget *mark=musou.burst_targets+i;
            void *target=mark->target,*status=mark->status;
            if(world_monster(mark->uid)!=target||byte(target,AREA)!=byte(a,AREA)||
               word(target,0x1428)!=(u32)(uptr)status||u16(status,0x1b6)!=mark->id||
               (int)word(status,0x370)<=0)continue;
            unsigned damage=(mark->damage*mv+mark->motion_value/2)/mark->motion_value;
            int applied=((int (*)(void *,unsigned,int,unsigned))(main_base+0x9d6f8))
                (target,mark->region,(int)damage,0);
            if(applied<=0)continue;
            ++hits;
#if ML_WORLD_PRESENTATION
            float point[3];
            for(unsigned k=0;k<3;++k)point[k]=real(target,0x40+4*k)+mark->offset[k];
            if(musou.demo_route){
                const float *m=mark->bound107?world_bone(target,mark->joint107):0;
                if(m){
                    float delta=0;
                    for(unsigned k=0;k<3;++k){
                        float x=m[12+k]+m[k]*mark->local107[0]+m[k+4]*mark->local107[1]+m[k+8]*mark->local107[2];
                        float d=x-point[k];delta+=d*d;point[k]=x;
                        seat107[5+k]=(unsigned)(int)(d*10.f);
                    }
                    ++seat107[3];seat107[8]=(unsigned)delta;
                }else ++seat107[4];
                seat107[9]=(unsigned)(frame*100.f);
            }
            world_helm_impact(a,point);
#if ML_RECOMP_RUNTIME == 1
            if(musou.demo_route)contact35(target,point,452,mark->id);
#endif
#endif
            log_event("ascendance_musou_burst_hit",(u32)(uptr)target,(u32)frame,damage,(u32)applied);
        }
    }
    log_event("ascendance_musou_burst",(u32)(uptr)a,(u32)frame,level,hits);
}

static unsigned ascendance_double_blade(void *a)
{
    return ascendance.double_cut&&ascendance_owner(a)&&world.move==W_SMALL&&world_bound&&
        world_bound_actor==(u32)(uptr)a&&u16(a,STATE)==16&&u16(a,ACTION)==w_action(W_SMALL)&&
        u16(a,MOTION)==0x500+world.slot&&double_draw_slot(world.slot);
}

/* FX53: native damage can hit bystanders. Only the tracked monster
 * may advance the independent 26 -> 28 branch or emit its success FX. */
static unsigned pursuit_target53(const void *target)
{
    if(!target||target!=radiance_pursuit.target||!radiance_pursuit.status)return 0;
    return word(target,0x1428)==(u32)(uptr)radiance_pursuit.status&&
           byte(radiance_pursuit.status,0x1b5)==radiance_pursuit.uid&&
           world_monster(radiance_pursuit.uid)==target;
}

static void ascendance_hit(void *a,const void *attack,void *target,unsigned wound,unsigned damage)
{
    if(!ascendance_owner(a))return;
#if ML_WILDS_MOVES
    if(damage&&!red_musou.hit&&ascendance.remaining>0&&ascendance_red_spin(a)&&
       ascendance_owned_blade(attack)){
        red_musou.hit=1;
        log_event("ascendance_musou_red_hit",(u32)(uptr)a,(u32)(uptr)target,(u32)real(a,FRAME),damage);
    }
#endif
    if(damage&&ascendance_double_blade(a)&&
       ascendance.double_credited!=(world_hit==65?2u:1u)&&ascendance_owned_blade(attack)){
        ascendance.double_credited=world_hit==65?2:1;
        unsigned before=word(a,0x2780);
        world_original_gauge_gain(a,10,(u32)-1,0);
        log_event("ascendance_double_hit",ascendance.double_credited,before,word(a,0x2780),damage);
    }
    if(damage&&ascendance.radiance==RADIANCE_FLASH&&world.move==W_BIG&&
       !ascendance.radiance_hit&&ascendance_owned_blade(attack)){
        ascendance.radiance_hit=1;
        contact_time67=world_elapsed;
        unsigned before=word(a,0x2780);
        ((void (*)(void *,int,int))(main_base+0x2a309c))(a,50,-1);
        log_event("ascendance_flash_hit",(u32)(uptr)a,before,word(a,0x2780),damage);
#if ML_RADIANCE_IMPACT_FX
        /* Flash slash impact: a quick downward pitch kick, shorter than the parry one. */
        world_radiance_view_cue(a,W_RAD_VIEW_CUT);
#endif
    }
    if(damage&&ascendance.radiance==RADIANCE_FOLLOW&&
       world.move==W_SMALL&&(!radiance_pursuit.independent||
       (world.slot==PURSUIT_FIRST_SLOT&&pursuit_target53(target)))&&
       !radiance_pursuit.rewarded&&ascendance_owned_blade(attack)){
        radiance_pursuit.rewarded=1;
        if(radiance_pursuit.independent){
            radiance_pursuit.first_hit_hold=PURSUIT_FIRST_HIT_HOLD;
            radiance_pursuit.first_hit_frame=real(a,FRAME);
            radiance_pursuit.first_hit_sample=sample_sequence;
            radiance_pursuit.first_hit_pose_pending=1;
            radiance_pursuit.first_hit_time=world_elapsed;
#if ML_RECOMP_RUNTIME == 1
            for(unsigned i=0;i<24;i++)fx46_clock[i]=0;
            stamp46(0,radiance_pursuit.first_hit_frame);
#endif
        }
        unsigned before=word(a,0x2780);
        ((void (*)(void *,int,int))(main_base+0x2a309c))(a,50,-1);
        log_event("ascendance_follow_hit",(u32)(uptr)a,before,word(a,0x2780),damage);
#if ML_RADIANCE_IMPACT_FX
        /* Pursuit cut impact: stronger and downward, so the chase reads as a slam. */
        world_radiance_view_cue(a,world.slot==PURSUIT_SECOND_SLOT?W_RAD_VIEW_FINISH:W_RAD_VIEW_CUT);
#if ML_RECOMP_RUNTIME == 1
        if(!radiance_pursuit.independent||!ml_radiance_embers_ready())
#endif
        /* Native fallback only: do not layer the Iai line over original pursuit embers. */
        /* Pursuit blade plume: one plume at chest height, slightly forward, so the
         * chase reads as a cut through the monster rather than a camera kick alone. */
        {
            /* 0x3f6b = effect/world/iai_line_e11_0, one of the three resources the
             * plugin registers as world_counter_core[] and rewrites per frame in
             * world_poly_update() via world_iai_stroke(). Emitting it here gives the
             * pursuit cut the same blade light line the iai moves have. */
            float fx[3]={real(a,0x40),real(a,0x44)+40.f,real(a,0x48)};
            float tip[3]={fx[0],fx[1],fx[2]};
            void *weapon=(void *)(uptr)word(a,0x23a0);
            const float *blade=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
            if(blade)for(unsigned k=0;k<3;++k)tip[k]=blade[12+k]+blade[8+k]*70.f;
            world_sfx_emit((void *)a,fx,0x3fc3);      /* white flash at the body */
            world_sfx_emit((void *)a,tip,0x3f6b);     /* iai light line at the blade */
            ++radiance_impact_fx[3];
            ++radiance_impact_fx[6];
        }
#endif
    }
    if(damage&&musou.phase&&ascendance_owned_blade(attack)){
        if(musou.phase==MUSOU_FLURRY){
            unsigned id=u16(attack,0x34);
            if(!musou.hit_seen||musou.last_attack!=id){
                musou.hit_seen=1;
                musou.last_attack=id;
                if(musou.hits<MUSOU_MAX_HITS)++musou.hits;
            }
        }
        log_event("ascendance_musou_damage",(u32)(uptr)target,musou.phase,musou.hits,damage);
    }
    if(damage&&world.move==W_BIG&&!musou.phase)
        log_event("ascendance_iai_damage",(u32)(uptr)a,world.source,damage,ascendance.enhanced_iai);
    if(wound&&ascendance.remaining>0){
        float before=ascendance.remaining;
        ascendance.remaining=BOOST_DURATION;
        log_event("ascendance_wound_refill",(u32)(uptr)a,(u32)(uptr)target,(u32)before,BOOST_DURATION);
    }
    if((!wound&&!damage)||ascendance.charge==BOOST_CAPACITY)return;
    unsigned next=ascendance.charge+(wound?BOOST_WOUND:BOOST_HIT);
    ascendance.charge=next>BOOST_CAPACITY?BOOST_CAPACITY:next;
    log_event("ascendance_charge",(u32)(uptr)a,ascendance.charge,wound,damage);
}

static unsigned flash22_active(void);
static unsigned lead52(void);
static volatile unsigned scale69[8];
static float ascendance_attack_scale(void *attack)
{
    void *a=ascendance.actor;
    if(!a||(uptr)attack!=(uptr)a+0x3020||!ascendance_owner(a))return 1.0f;
    unsigned owned=ascendance_owned_blade(attack);
    /* Demo motion 12 splits the 500/515 tracks on the same opposing
     * masks as 950/964. Use the entry route, never current stick or hit. */
    if(owned&&world.move==W_BIG&&world.slot==RADIANCE_FLASH_SLOT&&
       ascendance.radiance==RADIANCE_FLASH&&!ascendance.valor_flash){
        unsigned profile=flash22_active();
        unsigned target=profile==15?140:profile==12?(lead52()?42:140):0;
        unsigned mv=u16(attack,0x38);
        if(mv&&target){
            float scale=target*(ascendance.remaining>0?1.05f:1.f)/mv;
            scale69[0]=world_attack_id;scale69[1]=mv;scale69[2]=target;
            scale69[3]=(unsigned)(scale*10000.f+.5f);scale69[4]=!!ascendance.flash_offset_owner;
            scale69[5]=ascendance.remaining>0;scale69[6]=(unsigned)(real(a,FRAME)*1000.f+.5f);
            ++scale69[7];
            return scale;
        }
    }
    if(owned&&ascendance_double_blade(a)&&hunter_style(a)!=5){
        unsigned mv=u16(attack,0x38);
        if(mv)return 20.f*(ascendance.remaining>0?1.05f:1.f)/mv;
    }
    if(owned&&ascendance.radiance==RADIANCE_FOLLOW&&radiance_pursuit.independent){
        unsigned mv=u16(attack,0x38);
        if(mv)return (world.slot==PURSUIT_SECOND_SLOT?(pulse62?12.f:45.f):40.f)*
            (ascendance.remaining>0?1.05f:1.f)/mv;
    }
    /* Both styles use the same Musou clips and hit rows. Resolve their
     * authored damage before the general style-specific boost. */
    if(musou.phase&&owned){
        unsigned native_mv=u16(attack,0x38);
        if(!native_mv)return 1.f;
        unsigned target_mv=ascendance_musou_motion_value();
        float scale=target_mv*(musou.demo_route?(ascendance.remaining>0?1.05f:1.f):musou_damage_multiplier)/native_mv;
#if ML_TRACE_EVENTS
        static unsigned last_attack,last_generation;
        if(last_attack!=world_attack_id||last_generation!=bind_generation){
            last_attack=world_attack_id;last_generation=bind_generation;
            log_event("ascendance_musou_power",(u32)(uptr)a,musou.phase,native_mv,(u32)(scale*1000.f+.5f));
        }
#endif
        return scale;
    }
    if(hunter_style(a)==5){
        unsigned special=owned&&ascendance_bonus_rate(5,world.source)>1.f;
#if ML_TRACE_EVENTS
        if(special){
            static unsigned last_attack,last_generation;
            if(last_attack!=world_attack_id||last_generation!=bind_generation){
                last_attack=world_attack_id;last_generation=bind_generation;
                log_event("ascendance_valor_damage_scale",(u32)(uptr)a,world.source,
                    world_attack_id,ascendance.remaining>0?125:100);
            }
        }
#endif
        return ascendance.remaining>0?(special?1.25f:1.05f):1.f;
    }
    unsigned boost=ascendance.remaining>0;
    if(ascendance.enhanced_iai&&world.move==W_BIG&&world_attack_owned&&
       world_attack_actor==(u32)(uptr)a&&u16(attack,0x34)==world_attack_id)
        return boost?1.68f:1.6f;
    if(world_attack_owned&&(world.move==W_RISE||world.move==W_AIR||world.move==W_DOWN||world.move==W_LAND)&&
       ascendance.helm_power)return ascendance.helm_power*.01f;
    if(world_attack_owned&&world.move==W_RELEASE&&ascendance.release_power)return ascendance.release_power*.01f;
    unsigned round=u16(a,STATE)==16&&u16(a,ACTION)==30&&u16(a,MOTION)==0x500+127;
    if(boost&&(round||(world_attack_owned&&(world.source==906||world.source==907||world.source==109||
       world.source==917||world.source==W_CRIMSON_SPIN))))return 1.25f;
    return boost?1.05f:1.0f;
}

static void ascendance_transition(void *a,const WDecision *d)
{
    if(!ascendance_owner(a))return;
    if(d->kind==W_ENTER&&d->move==W_THRUST&&guild_rules(a))ascendance.helm_power=ascendance.remaining>0?170:120;
    if(d->kind==W_ENTER&&d->move==W_RELEASE&&guild_rules(a)){
        ascendance.release_power=ascendance.remaining>0?170:120;
        log_event("ascendance_author_release",(u32)(uptr)a,ascendance.release_power,(u32)ascendance.remaining,0);
    }
#if ML_WILDS_MOVES
    red_musou=(__typeof__(red_musou)){0};
#endif
    ascendance.resheathe_handoff=ascendance.double_cut&&d->kind==W_ENTER&&d->move==W_SHEATHE;
    if(!ascendance.resheathe_handoff)
        ascendance.resheathe_pending_key=0;
    if(d->kind==W_MOTION)return;
    ascendance.double_resheathe_step=ascendance.resheathe_handoff&&ascendance.double_step&&
        u16(a,MOTION)==0x500+DOUBLE_DRAW_RETURN;
    if(!(d->kind==W_ENTER&&d->move==W_SMALL&&double_draw_slot(d->slot)))ascendance.double_cut=0;
    ascendance.walk_speed=0;ascendance.walk_intent=0;
    if(!(d->kind==W_ENTER&&(((musou.phase==MUSOU_FLURRY||musou.phase==MUSOU_ENTRY)&&d->move==W_SMALL)||
                           (musou.phase==MUSOU_DASH&&d->move==W_BIG)||
                           ((musou.phase==MUSOU_CUT||musou.phase==MUSOU_SEAT)&&d->move==W_SMALL))))
        musou=(__typeof__(musou)){0};
    if(ascendance.radiance==RADIANCE_HOLD&&d->kind==W_ENTER&&d->move==W_SHEATHE)
        radiance_hold_grace=0;
    ++radiance_clear_log[2];
    /* Latch bookkeeping. */
    if(ascendance.radiance==RADIANCE_HOLD){
        radiance_latch=1;radiance_latch_age=0;
        radiance_latch_hp=u16(a,HP)&0xffff;
    }
    else if(ascendance.radiance==RADIANCE_RELEASE||ascendance.radiance==RADIANCE_FLASH||
            ascendance.radiance==RADIANCE_CHASE||ascendance.radiance==RADIANCE_FOLLOW||
            (int16_t)u16(a,HP)<=0)radiance_latch=0;
    /* Taking damage ends the stance; a terrain drop does not. */
    if(radiance_latch&&(int16_t)u16(a,HP)<(int16_t)radiance_latch_hp)radiance_latch=0;
    else if(radiance_latch&&(int16_t)u16(a,HP)>(int16_t)radiance_latch_hp)
        radiance_latch_hp=u16(a,HP)&0xffff;
    if(!radiance_latch)radiance_latch_age=0;
    else if(radiance_latch_age<0xffffu)++radiance_latch_age;
    /* A terrain pause keeps HOLD (see world_cleanup); the command path re-enters
     * the sheathe pose once the hunter is grounded again. */
    if(ascendance.radiance==RADIANCE_RELEASE&&d->kind==W_ENTER&&d->move==W_BIG){
        ascendance.radiance=RADIANCE_FLASH;
    }
    /* Steps and ledges make the game report a different decision (and briefly set
     * the AIR bit) while the hunter is still in the sheathe action, which used to
     * drop the hold and interrupt the radiance stance. Keep the hold as long as the
     * native action is still the sheathe stance. */
    else if(!(d->kind==W_ENTER&&
       ((ascendance.radiance==RADIANCE_HOLD&&d->move==W_SHEATHE)||
        (ascendance.radiance==RADIANCE_CHASE&&d->move==W_THRUST)||
        (ascendance.radiance==RADIANCE_FOLLOW&&d->move==W_SMALL)))&&
       /* Hold through terrain transitions: the game swaps STATE 16 -> 4 (fall) ->
        * 1 (land), which is a pause, not an end. The latch decides the real end. */
       !(ascendance.radiance==RADIANCE_HOLD&&radiance_latch&&
         (int16_t)u16(a,HP)>0)){
        ++radiance_clear_log[1];
        ascendance.radiance=RADIANCE_OFF;
        ascendance.valor_flash=0;
        ascendance.valor_follow_key=ascendance.valor_follow_r_press=0;
        radiance_pursuit.target=0;
    }
    unsigned enhanced_hold=d->kind==W_ENTER&&ascendance.sheathe&&!ascendance.radiance&&
        ascendance.ready_frames<BOOST_SHEATHE_WINDOW&&(ascendance.remaining>0||ascendance.counter_sheathe);
    unsigned enhanced=enhanced_hold&&d->move==W_BIG;
    unsigned small=enhanced_hold&&d->move==W_SMALL&&d->source==307&&!d->motion_contract;
    ascendance.enhanced_iai=enhanced||small;
    ascendance.counter_sheathe=d->kind==W_ENTER&&d->move==W_SHEATHE&&d->counter_resheathe;
    ascendance.sheathe=d->kind==W_ENTER&&d->move==W_SHEATHE&&!ascendance.radiance&&
        (ascendance.remaining>0||ascendance.counter_sheathe);
    if(ascendance.counter_sheathe)log_event("ascendance_counter_sheathe",(u32)(uptr)a,0,0,0);
    ascendance.ready_frames=0;
    if(enhanced)log_event("ascendance_iai",(u32)(uptr)a,d->source,160,0);
}

static unsigned ascendance_sheathe_resource(void *a)
{
    const void *res=(const void *)(uptr)word(a,0xf18);
    const void *bank=res?(const void *)(uptr)word(res,0x64):0;
    if(!bank||word(bank,0)!=0x00544d4c||u16(bank,6)<=ENHANCED_SHEATHE_SLOT)return 0;
    const void *clip=(const void *)(uptr)word(bank,8+4*ENHANCED_SHEATHE_SLOT);
    return clip&&word(clip,8)==w_clip(306)->length;
}

static void ascendance_sheathe_enter(void *a,WDecision *d)
{
    if(d->kind!=W_ENTER||d->move!=W_SHEATHE||d->slot==32||!ascendance.sheathe||!ascendance_sheathe_resource(a))return;
    world.slot=d->slot=ENHANCED_SHEATHE_SLOT;
    /* Arm the pose latch here, not only from a post-drop cleanup frame: the drop
     * that ends a stance reports no move on its *first* frame, so waiting for the
     * cleanup could miss it. Arming on entry costs nothing because the resume path
     * still needs .sheathe to be up and the latch expires after 120 frames. */
    radiance_latch=1;radiance_latch_age=0;radiance_resume_try=0;
    radiance_latch_hp=u16(a,HP)&0xffff;
    log_event("ascendance_sheathe_pose",(u32)(uptr)a,RADIANCE_HOLD_SLOT,world.slot,0);
}

/* A pose rebind carries the normal command and hold clocks. Declining it on
 * a frame that already chose a command keeps R, X and B live at the boundary. */
static void ascendance_sheathe_pose_tick(void *a,const WObservation *o)
{
    if(!ascendance_owner(a)||ascendance.radiance||!world_bound||
       world_bound_actor!=(u32)(uptr)a||!w_iai_ready(&world,o)||
       u16(a,MOTION)!=0x500+world.slot)return;
    unsigned previous=world.slot;
    unsigned rest=previous==32;
    if(rest&&real(a,FRAME)<176)return;
    unsigned hold=previous==MUSOU_HOLD_SLOT,relax=previous==MUSOU_RELAX_SLOT;
    if((hold&&ascendance.sheathe)||(relax&&real(a,FRAME)<116))return;
    if(!rest&&!hold&&!relax&&previous!=RADIANCE_HOLD_SLOT&&previous!=ENHANCED_SHEATHE_SLOT)return;
    unsigned target=ascendance.sheathe?ENHANCED_SHEATHE_SLOT:RADIANCE_HOLD_SLOT;
    unsigned blend=ENHANCED_SHEATHE_BLEND;
    if(rest&&ascendance.sheathe){
        const void *res=(const void *)(uptr)word(a,0xf18);
        const void *bank=res?(const void *)(uptr)word(res,0x64):0;
        if(bank&&u16(bank,6)>MUSOU_HOLD_SLOT){
            const void *h=(const void *)(uptr)word(bank,8+4*MUSOU_HOLD_SLOT);
            const void *r=(const void *)(uptr)word(bank,8+4*MUSOU_RELAX_SLOT);
            if(h&&r&&word(h,8)==225&&word(r,8)==119){target=MUSOU_HOLD_SLOT;blend=0;}
        }
    }else if(hold){target=MUSOU_RELAX_SLOT;blend=6;}
    else if(relax){target=RADIANCE_HOLD_SLOT;blend=3;}
    if(target==previous||(ascendance.sheathe&&!ascendance_sheathe_resource(a)))return;
    float frame=rest||hold||relax?80:real(a,FRAME);
    enter312(a,target,frame);
    original_layer(a,0,5000+target,0x81,blend,frame,1);
    if(u16(a,MOTION)!=0x500+target)return;
    world.slot=target;
    if(rest)world.hold_seconds=0;
#if ML_WORLD_INPUT_VM
    world.input_motion=0x500+target;
#endif
    log_event("ascendance_sheathe_pose",(u32)(uptr)a,previous,target,(u32)frame);
}
static unsigned ascendance_radiance_ready(void *a)
{
    return ascendance_owner(a)&&!ascendance.radiance&&
        !musou.phase&&!ascendance.double_cut&&guild_rules(a)&&
        ascendance.charge>=BOOST_COST&&
        !(word(a,AIR)&0x400)&&(int16_t)u16(a,HP)>0;
}

static unsigned ascendance_radiance_available(void *a)
{
    return ascendance_radiance_ready(a)&&(byte(a,DRAWN)&1);
}

static void ascendance_spend_reserve(void)
{
    ascendance.charge-=BOOST_COST;
    ascendance.remaining=BOOST_DURATION;
    ascendance.passive_frames=0;
}

static unsigned ascendance_independent_flash(void)
{
    return world.move==W_BIG&&world.slot==RADIANCE_FLASH_SLOT&&
        (ascendance.radiance==RADIANCE_RELEASE||ascendance.radiance==RADIANCE_FLASH);
}

/* FX97B: motion 12/15, 951 closes nine source frames before body 1.
 * These converted GU limits do not control the F24 pursuit fallback. */
static unsigned calibrated97(void)
{
    unsigned p=flash22_active();
    return !ascendance.valor_flash&&(p==12||p==15)&&ascendance_independent_flash();
}
static unsigned ascendance_flash_offset_window(float frame)
{
    return frame>=RADIANCE_FLASH_COUNTER_BEGIN&&frame<(calibrated97()?18.5f:RADIANCE_FLASH_COUNTER_END);
}

static struct {
    void *actor;
    unsigned area,sample,source,resheathe,roll;
    float origin,drop,age,duration,cut_frame;
} radiance_step;

static unsigned ascendance_chase_travel(void)
{
    return ascendance.radiance==RADIANCE_CHASE&&radiance_pursuit.independent&&world.move==W_THRUST&&
        (world.slot==PURSUIT_RUN_SLOT||world.slot==PURSUIT_BRAKE_SLOT);
}

static unsigned ascendance_spirit_thrust(void)
{
    return world.move==W_THRUST&&world.source==170&&world.slot==225;
}

static unsigned ascendance_wilds_step_cut(void)
{
#if ML_WILDS_MOVES
    if(world.move==W_SLIDE)
        return world.source==903||world.source==910||world.source==911||world.source==912||
               (world.source>=W_SPIRIT_TWO_FORWARD&&world.source<=W_SPIRIT_TWO_BACK);
#endif
    return world.move==W_CHIJIN&&
        (world.source==W_CRIMSON_MOVING||world.source==W_CRIMSON_RETREAT||world.source==906||world.source==907);
}

static unsigned ascendance_grounded_iai(void)
{
    if(ascendance.radiance||musou.phase)return 0;
    return (world.move==W_BIG&&world.source>=308&&world.source<=311)||
        (world.move==W_SMALL&&world.source==307&&!ascendance.double_cut);
}

static unsigned ascendance_grounded_foresight(void)
{
    return world.move==W_FORESIGHT&&world.source==140;
}

static unsigned ascendance_resheathe_slot(unsigned slot)
{
    return slot==ENHANCED_SHEATHE_SLOT||slot==RADIANCE_HOLD_SLOT;
}

static unsigned ascendance_ground_phase(void *a)
{
    return ascendance_owner(a)&&world_bound&&world_bound_actor==(u32)(uptr)a&&
        u16(a,STATE)==16&&u16(a,ACTION)==w_action(world.move)&&u16(a,MOTION)==0x500+world.slot&&
        ((ascendance.radiance==RADIANCE_HOLD&&world.move==W_SHEATHE)||ascendance_independent_flash()||
          ascendance_chase_travel()||ascendance_spirit_thrust()||
          ascendance_grounded_iai()||ascendance_grounded_foresight()||ascendance_wilds_step_cut()||
          (ascendance.double_resheathe_step&&world.move==W_SHEATHE&&ascendance_resheathe_slot(world.slot))||
          (world.move==W_SMALL&&(world.slot==DIVIDING_STEP_SLOT||
           (ascendance.double_cut&&ascendance.double_step&&double_draw_motion(0x500+world.slot)))));
}

static void ascendance_step_start(void *a,float origin,float drop)
{
    if(!ascendance_ground_phase(a)||(drop>-20&&drop<20)||
       (radiance_step.actor==a&&radiance_step.area==byte(a,AREA)))return;
    float duration=drop<0?1:8,cut_frame=0,frame=real(a,FRAME);
    if(ascendance_spirit_thrust()||ascendance_grounded_iai()||ascendance_grounded_foresight()){
        cut_frame=w_next_hit_frame(world.source,frame);
        if(cut_frame<0)return;
    }
#if ML_WILDS_MOVES
    if(ascendance_wilds_step_cut()){
        /* Let the native ground solve finish before a strike becomes active. */
        for(unsigned i=0;i<sizeof(wilds_strikes)/sizeof(*wilds_strikes);++i){
            const WildsStrike *strike=wilds_strikes+i;
            if(strike->source!=world.source||frame>=strike->end)continue;
            if(frame>=strike->begin){
                /* The retreat can start crossing an edge during its first
                 * sweep. Finish the short descent before the closing cut. */
                if(world.source!=912||strike->row!=156)return;
                duration=6;
                continue;
            }
            if(!cut_frame||strike->begin<cut_frame)cut_frame=strike->begin;
        }
    }
#endif
    if(cut_frame){
        float speed=real(a,0x50c);
        if(speed<1)speed=1;
        float remaining=(cut_frame-frame)/speed;
        /* Frame 58 can arrive a few thousandths late at the two-frame boundary. */
        if(remaining<2&&(world.source!=912||remaining<1.99f))return;
        if(remaining<duration)duration=remaining;
    }
    radiance_step=(__typeof__(radiance_step)){
        .actor=a,.area=byte(a,AREA),.sample=sample_sequence,.origin=origin,.drop=drop,
        .duration=duration,.cut_frame=cut_frame,.source=world.source,
        .resheathe=drop>0&&ascendance.double_resheathe_step&&world.move==W_SHEATHE&&ascendance_resheathe_slot(world.slot)
    };
}

/* A follow-up can bind after the floor solver has already run on its old pose. */
static unsigned ascendance_resheathe_step_follow(void *a)
{
    unsigned area=byte(a,AREA);
    if(!radiance_step.resheathe||radiance_step.actor!=a||radiance_step.area!=area||
       radiance_step.age>=radiance_step.duration||!ascendance_owner(a)||world.actor!=(u32)(uptr)a||
       world.epoch!=area||u16(a,STATE)!=16)return 0;
    if(ascendance.radiance||musou.phase)return 0;
    unsigned iai=world.move==W_SMALL&&world.source==307&&!ascendance.double_cut;
    unsigned big=world.move==W_BIG&&world.source>=308&&world.source<=311;
    unsigned double_draw=world.move==W_SMALL&&ascendance.double_cut&&double_draw_slot(world.slot);
    if(!iai&&!big&&!double_draw)return 0;
    unsigned motion=u16(a,MOTION);
    if(motion!=0x500+world.slot&&!ascendance_resheathe_slot(motion-0x500))return 0;
    float support=real(a,0x10f0)-(radiance_step.origin-radiance_step.drop);
    return support>=-24&&support<=24;
}

static void ascendance_resheathe_roll_begin(void *a)
{
    if(radiance_step.resheathe&&radiance_step.actor==a&&radiance_step.area==byte(a,AREA)&&
       u16(a,STATE)==16&&u16(a,ACTION)==w_action(W_SHEATHE)&&
       ascendance_resheathe_slot(u16(a,MOTION)-0x500))
        radiance_step.roll=1;
}

static unsigned ascendance_resheathe_roll_active(void *a)
{
    if(!radiance_step.roll||radiance_step.actor!=a||radiance_step.area!=byte(a,AREA)||
       radiance_step.age>=radiance_step.duration)return 0;
    unsigned state=u16(a,STATE),action=u16(a,ACTION);
    if(!w_native_roll(state,action)&&
       !(state==16&&action==w_action(W_SHEATHE)&&ascendance_resheathe_slot(u16(a,MOTION)-0x500)))
        return 0;
    float support=real(a,0x10f0)-(radiance_step.origin-radiance_step.drop);
    return support>=-24&&support<=24;
}

static void ascendance_step_floor(void *a)
{
    if(radiance_step.actor!=a)return;
    if(radiance_step.area!=byte(a,AREA)||(!ascendance_ground_phase(a)&&!ascendance_resheathe_step_follow(a)&&!ascendance_resheathe_roll_active(a))||(word(a,AIR)&0x400)){
        radiance_step.actor=0;return;
    }
    if(radiance_step.sample!=sample_sequence){
        float frames=real(a,0x1c);
        radiance_step.sample=sample_sequence;
        if(frames>0&&frames<=4)radiance_step.age+=frames;
    }
    if(radiance_step.age>=radiance_step.duration||
       (radiance_step.cut_frame&&real(a,FRAME)>=radiance_step.cut_frame)){
        radiance_step.actor=0;return;
    }
    float t=radiance_step.age/radiance_step.duration;
    /* A short window needs an even descent to settle before the next cut. */
    float progress=radiance_step.duration<8?t:t*t;
    float floor=real(a,0x10f0);
    float y=radiance_step.origin-radiance_step.drop*progress;
    if(radiance_step.drop<0){
        float support_delta=floor-(radiance_step.origin-radiance_step.drop);
        if(radiance_step.source!=world.source||support_delta < -12||support_delta>12){
            radiance_step.actor=0;
            return;
        }
        /* Take the larger part immediately to clear the stair lip.
         * Give the remaining lift back over the next simulation frame. */
        y=floor+radiance_step.drop*.40f*(1-t);
    }else if(y<=floor||y<=real(a,0x44))return;
    set_real(a,0x44,y);
    ((void (*)(void *))(main_base+0x53a9fc))(a);
}

static unsigned ascendance_flash_resource(void *a)
{
    const void *res=(const void *)(uptr)word(a,0xf18);
    const void *bank=res?(const void *)(uptr)word(res,0x64):0;
    if(!bank||word(bank,0)!=0x00544d4c||u16(bank,6)<=RADIANCE_FLASH_SLOT)return 0;
    const void *clip=(const void *)(uptr)word(bank,8+4*RADIANCE_FLASH_SLOT);
    return clip&&word(clip,8)==RADIANCE_FLASH_FRAMES;
}

/* Playback speed for the phases the reference drives with its own action-speed
 * curve. The reference writes ActionMotionSpeed every update; the port only
 * wrote it on event frames, so the flash, the enhanced entry and the flurry
 * strokes all played at a constant 1.0. */
static float ascendance_ease(float t)
{
    if(t<0)t=0;
    if(t>1)t=1;
    return t*t*t*(10+t*(-15+6*t));
}

// Only the two independent input paths own these motion profiles.
// Valor can reuse slot 93, so a slot comparison alone is insufficient.
static unsigned flash_profile_id,flash_profile;
static unsigned charge_lead52;
static unsigned lead52(void){
    return charge_lead52&&charge_lead52==radiance_flash_id&&flash_profile_id==radiance_flash_id&&flash_profile==12;
}
volatile unsigned flash22_trace[6];
static unsigned flash22_active(void)
{
    return flash_profile_id&&flash_profile_id==radiance_flash_id?flash_profile:0;
}
static unsigned release500_id;
static unsigned fx95_open_id;
static float fx95_open_time;
static void world_close_hit(void *a);

/* Only independent sheath releases, including the moving 12 exit. */
static unsigned fx95_release(void)
{
    return radiance_flash_id && release500_id==radiance_flash_id &&
           !ascendance.valor_flash && ascendance_independent_flash() && flash22_active();
}
static void fx95_open(float frame)
{
    if(frame>=RADIANCE_FLASH_HIT_BEGIN && fx95_release() && fx95_open_id!=radiance_flash_id){
        fx95_open_id=radiance_flash_id;
        fx95_open_time=world_elapsed;
    }
}
static float clock244(void){return world_elapsed;}
static unsigned contact243(void){return ascendance.radiance_hit;}
static unsigned fx95_reacted(void)
{
    return fx95_release() && radiance_pursuit.confirmed && radiance_pursuit.offset_credited &&
           radiance_pursuit.target && radiance_pursuit.target==ascendance.flash_offset_owner;
}
static unsigned fx95_branch(float frame)
{
    if(!ascendance_independent_flash() || frame>=RADIANCE_FLASH_COUNTER_END)return 1;
    /* F24 remains the fallback. Allow one host update for binding the handoff. */
    return fx95_reacted() && fx95_open_id==radiance_flash_id && frame>=12.f &&
           world_elapsed-fx95_open_time+.0001f>=(flash22_active()==15?.15f:.300f);
}
static unsigned fx95_credit_now(const RadianceOffset *r,OffsetRule rule)
{
    /* Keep the original queue for stock-only, partial and other routes. */
    return fx95_release() && rule==OFFSET_NORMAL && r->limit && r->value<r->limit &&
           r->value+RADIANCE_OFFSET_POINTS>=r->limit;
}
static float ascendance_flash_rate(float frame)
{
    /* Do not extend hit slow-down into an already confirmed pursuit. */
    if(frame>=8.6f && frame<23.f && flash22_active()==15 && fx95_reacted())return 1.f;
    /* Map the charge lead to nine 30 Hz updates before GU F8.
     * Hold releases retain the seven-update profile, including walking 12. */
    if(frame<8.f&&lead52())return .45f;
    if(frame>=8.f&&frame<8.6f&&lead52())return 1.15f;
    // One GU update normally advances two clip frames. F8 opens
    // on update 7 (about 233 ms), close to the source F14-15.
    if(frame<8.6f&&flash22_active()){
        // Resume the native swing just as the blade clears the guard.
        if(frame<=7.2f)return .575f;
        return .575f+.575f*ascendance_ease((frame-7.2f)/1.4f);
    }
    /* FX97B: align the unimpeded 12 swing with the 29 source frames.
     * A real contact can slow the swing, never a predicted overlap. */
    if(frame>=8.6f&&frame<23.f&&flash22_active()==12&&calibrated97()){
        float age=world_elapsed-contact_time67;
        if(ascendance.radiance_hit&&age>=0.f&&age<.18f)return .085f;
        return .50f;
    }
    /* Motion 15, request 950/964. GU F8..23 covers the authored
     * F13..42 interval. Only a real hit adds the short slowdown. */
    if(flash22_active()==15&&frame>=8.f&&frame<23.f){
        float age=world_elapsed-contact_time67;
        if(ascendance.radiance_hit&&age>=0.f&&age<(calibrated97()?.18f:.15f))return .085f;
        return .49f;
    }
    if(frame<29)return 1.15f;
    if(frame<31)return 1.15f+(.26f-1.15f)*ascendance_ease((frame-29)/2);
    if(frame<=35)return .26f;
    if(frame<38)return .26f+(1.6f-.26f)*ascendance_ease((frame-35)/3);
    return 1.6f;
}

/* Linear lookup in a per-frame rate table; the tables are one entry per frame. */
static float ascendance_rate_at(const float *table,unsigned count,float frame)
{
    if(!(frame>=0))return table[0];
    unsigned index=(unsigned)frame;
    if(index+1>=count)return table[count-1];
    float t=frame-index;
    return table[index]+(table[index+1]-table[index])*t;
}

/* A negative rate leaves the motion speed alone; zero holds the current pose. */
static float ascendance_pursuit_second_start(float hit_frame);
static float ascendance_walk_rate(void);
static float ascendance_frame_speed(void *a)
{
    unsigned motion=u16(a,MOTION);
    float frame=real(a,FRAME);
    if(motion==0x500+230&&ascendance.radiance==RADIANCE_HOLD&&active_radiance_grip(a)==13&&frame<86){
        // Training take 1, 520/13. Sample near the middle of a GU update.
        static const float key[][2]={{29,1.02f},{37,1.16f},{42.17f,1.37f},{46.44f,1.54f},{52.93f,1.78f},{56.47f,1.67f},{58.14f,1.43f},{59.57f,1.f}};
        float f=frame+1.1f;
        if(f<=29)return 1.02f;
        for(unsigned j=1;j<sizeof(key)/sizeof(key[0]);j++)if(f<=key[j][0]){
            const float *l=key[j-1],*r=key[j];
            return l[1]+(r[1]-l[1])*(f-l[0])/(r[0]-l[0]);
        }
        return 1.f;
    }
    if(motion==0x500+PURSUIT_FIRST_SLOT){
        if(radiance_pursuit.first_hit_hold>0)return 0;
        float rate=ascendance_rate_at(pursuit_first_rates,PURSUIT_FIRST_FRAMES,frame);
        /* FX58: Demo motion 26 opens request 954 at F26. Allow twelve
         * 30 Hz updates before GU opens its blade, then one for contact.
         * Preserve the contact pose and the existing one-update join. */
        if(radiance_pursuit.independent&&!ascendance.double_cut&&
           world.move==W_SMALL&&world.slot==PURSUIT_FIRST_SLOT&&
           frame<PURSUIT_FIRST_HIT_BEGIN){
            if(frame<=6.f)return .40f;
            return .40f+(.9091f-.40f)*ascendance_ease((frame-6.f)/4.f);
        }
        return rate;
    }
    if(motion==0x500+PURSUIT_SECOND_SLOT){
        // Motion 28 F22-34 spans 200 ms, mapped onto GU F5-9.
        // Only after five contacts. Do not change the .630 damage gate.
        if(radiance_pursuit.independent&&radiance_pursuit.rewarded&&!ascendance.double_cut&&
           trace62[19]&&trace62[20]&&trace62[21]&&trace62[22]&&trace62[23]&&
           frame<9.f&&world_elapsed-join62>=.295f){
            float t=world_elapsed-join62;
            if(frame<7.f&&t<.5f){
                float left=(.53333333f-t)*60.f;
                if(left<2.f)left=2.f;
                float rate=(7.08f-frame)/left;
                return rate>.46f?.46f:rate<.05f?.05f:rate;
            }
            return .33333333f;
        }
        // The confirmed branch enters the new pose on the next update.
        // Put the wind-up in the second clip, before the damage window.
        if(radiance_pursuit.independent&&radiance_pursuit.rewarded&&frame<PURSUIT_SECOND_HIT_BEGIN){
            float t=world_elapsed-radiance_pursuit.first_hit_time;
            float start=ascendance_pursuit_second_start(radiance_pursuit.first_hit_frame);
            float range=PURSUIT_SECOND_HIT_BEGIN-start;
            /* Ease out of hit stop and approach the existing damage gate.
             * Preserve the late-contact deadline rather than skipping the gate. */
            /* FX63: Recover only the lead-in lost to early native impacts.
             * A whiff keeps the previous curve. Never advance the pose by
             * writing a frame or activate the finishing hit from a timer. */
            float elapsed=world_elapsed-join62;
            if(elapsed>=.32f&&elapsed<.65f&&
               (trace62[19]||trace62[20]||trace62[21]||trace62[22]||trace62[23])){
                float desired=2.10f+40.f*(elapsed-.43333f);
                if(desired<2.1f)desired=2.1f;
                // After a real contact, recover only the remaining pose deficit.
                // Respect the native F7 gate, the 630 ms minimum and the original whiff path.
                if(elapsed>=.43f && elapsed<.63f){
                    float left=(.6f-elapsed)*60.f;
                    if(left<2.f)left=2.f;
                    float rate229=(PURSUIT_SECOND_HIT_BEGIN-frame)/left;
                    if(rate229>.595f){
                        if(rate229>1.f)rate229=1.f;
                        unsigned peak=(unsigned)(rate229*1000.f+.5f);
                        if(peak>trace62[31])trace62[31]=peak;
                        return rate229;
                    }
                }
                if(frame<=desired+.25f)return .595f; /* FX65: keep 0.60 s between first tick and finisher */
            }
            float cruise=range/30.5f;
            float rate=cruise*(.20f+.80f*ascendance_ease((t-.040f)/.125f));
            return rate+(.65f-rate)*ascendance_ease((t-.55f)/.15f);
        }
#if ML_WORLD_PRESENTATION && ML_RECOMP_RUNTIME == 1
        if(frame>=26.f&&frame<46.f&&radiance_pursuit.independent&&pursuit_recovery_confirmed(a)){
            // Motion 28 F92 through F131. Preserve the lift, then settle into drawn idle.
            static const float ret[20]={.225f,.39f,.495f,.495f,.495f,.495f,.495f,.495f,.495f,.495f,
                .495f,.495f,.495f,.495f,.55f,.59f,.62f,.62f,.62f,.62f};
            return ascendance_rate_at(ret,20,frame-26.f);
        }
#endif
        return ascendance_rate_at(pursuit_second_rates,PURSUIT_SECOND_FRAMES,frame);
    }
    if(ascendance_independent_flash())return ascendance_flash_rate(frame);
    if(ascendance.radiance==RADIANCE_HOLD&&motion==0x500+RADIANCE_WALK_SLOT){
        /* Before the stance opens the clip carries the sheathe entry, which
         * keeps the shipped 80/48 entry pacing regardless of walking speed. */
        if(frame<RADIANCE_HOLD_FRAME)return RADIANCE_ENTRY_SPEED;
        return ascendance_walk_rate();
    }
    if(musou.phase==MUSOU_FLURRY&&!musou_spin_slot(world.slot)){
        /* Every flurry cut is baked as 18 frames (15 authored + 3 tail); 1.2
         * plays it in the reference's 15-tick cut interval. */
        const MusouStroke *clip=musou_clip(u16(a,MOTION));
        if(clip&&clip->frames==18)return 1.2f;
    }
    return -1;
}

static const float root15_207[]={0.0000f,9.7355f,20.4837f,31.2318f,41.1941f,50.7811f,59.9729f,68.7499f,77.1254f,85.1983f,92.8990f,100.5997f,108.2657f,116.3910f,125.3331f,135.3265f,146.4205f,158.4766f,171.2189f,184.3351f,197.6218f,208.5321f,214.9367f,221.3414f,230.4083f,238.8490f,246.6376f,252.6426f,257.6539f,262.6151f,265.5911f,268.5672f,270.6291f};
volatile unsigned diag210[8];
static void ascendance_flash_floor(void *a)
{
    if(!ascendance_independent_flash()||!ascendance_owner(a)||!world_bound||
       world_bound_actor!=(u32)(uptr)a||u16(a,STATE)!=16||u16(a,ACTION)!=w_action(W_BIG)||
       u16(a,MOTION)!=0x500+RADIANCE_FLASH_SLOT||(word(a,AIR)&0x400))return;
    float f=real(a,FRAME);
    if(!(f>=0))return;
    /* LongSwordBoost 1.1.0, ls_radiance_v38 clip 1, forward root in GU
     * units. The pose and travel share this frame clock through the slow tail. */
    static const float root[]={
        0.0000f,2.5976f,4.8783f,6.8973f,8.7096f,10.1737f,
        11.4331f,12.5901f,13.7470f,15.0892f,16.6162f,18.2897f,
        20.0151f,21.6414f,22.9037f,24.2377f,25.5152f,26.6338f,
        27.5177f,28.1769f,28.8361f,29.4832f,30.0698f,30.5891f,
        31.0564f,31.4646f,31.7510f,32.0265f,32.2929f,32.4606f,
        32.5851f,32.6693f,32.6976f,32.7260f,32.7543f,32.7827f
    };
    unsigned last=sizeof(root)/sizeof(*root)-1;
    if(f>last)f=last;
    unsigned i=(unsigned)f;
    float travel=root[i];
    if(i<last)travel+=(root[i+1]-travel)*(f-i);
    // Shared until Demo F24. Only consume this forward curve while
    // slot 93 still owns the floor. No residual step into pursuit.
    unsigned profile=flash22_active();
    if(profile&&f>12.5f){
        static const float p12[]={20.828250f,21.736499f,23.546433f,25.243219f,26.694396f,27.879934f,28.487666f,29.229782f,29.980574f,30.621001f,31.167492f,31.671192f,32.090573f,32.454335f,32.690425f,32.775862f,32.782700f};
        static const float p15[]={20.828250f,21.675773f,23.060778f,24.062104f,24.659752f,25.073823f,25.438548f,25.705892f,25.925200f,26.039520f,26.109642f,26.135567f,26.161493f,26.166937f,26.172381f,26.177061f,26.180978f};
        float idx=f<13.f?(f-12.5f)*2.f:f-12.f;
        travel=ascendance_rate_at(profile==15?p15:p12,17,idx);
    }
    if(profile==15){
        // EX15: align GU F8 with Demo F14, then slow through the contact.
        static unsigned id;
        static float previous;
        if(id==radiance_flash_id&&previous==f){++diag210[1];return;}
        previous=f;id=radiance_flash_id;
        float t=f<=8.f?f*1.75f:14.f+(f-8.f)*.9f;
        travel=ascendance_rate_at(root15_207,33,t);
        diag210[0]=(unsigned)(travel*100.f);
    }
    if(profile){
        flash22_trace[3]=(unsigned)(f*1000.f+.5f);
        flash22_trace[4]=(unsigned)(travel*10000.f+.5f);
        ++flash22_trace[5];
    }
    float step=travel-ascendance.flash_travel;
    ascendance.flash_travel=travel;
    if(profile==15&&step>40.f)step=40.f;
    if(step<0||(profile!=15&&step>32))step=0;
    set_real(a,0x40,real(a,0x1000)+step*world_sin(world.heading));
    set_real(a,0x48,real(a,0x1008)+step*world_sin(world.heading+16384));
    ((void (*)(void *))(main_base+0x53a9fc))(a);
}
static unsigned ascendance_flash_attack(const void *attack)
{
    return ascendance.radiance==RADIANCE_FLASH&&world.move==W_BIG&&ascendance_owned_blade(attack);
}

static RadianceOffset *ascendance_flash_offset_record(void)
{
    const void *target=radiance_pursuit.target,*status=radiance_pursuit.status;
    if(!radiance_offset_quest||!target||!status||target!=ascendance.flash_offset_owner||
       world_monster(radiance_pursuit.uid)!=target||byte(target,AREA)!=ascendance.area||
       word(target,0x1428)!=(uptr)status||(int)word(status,0x370)<=0)return 0;
    RadianceOffset *record=&radiance_offsets[radiance_pursuit.uid];
    unsigned species=u16(status,0x1b6);
    if(record->target!=target||record->status!=status||record->species!=species){
        if(record->pending_flash)--radiance_offset_pending;
        *record=(RadianceOffset){.target=target,.status=status,.species=species,.limit=1};
    }
    return record;
}

static void ascendance_offset_stock(RadianceOffset *record,unsigned uid,unsigned flash,OffsetRule rule)
{
    if(rule!=OFFSET_STOCK_ONLY&&flash==radiance_flash_id&&radiance_pursuit.target==record->target&&
       radiance_pursuit.status==record->status&&ascendance_independent_flash())
    {
        /* FX57: A blade hit can establish the pursuit target well before
         * the native body contact. Start its reaction allowance on credit.
         * Keep the original target age for follow-up and movement logic. */
        radiance_pursuit.offset_grace=radiance_pursuit.age;
        radiance_pursuit.offset_credited=1;
    }
    unsigned next=record->value+RADIANCE_OFFSET_POINTS;
    if(rule==OFFSET_FORCE)record->value=record->limit;
    else{
        unsigned cap=record->limit-(rule==OFFSET_STOCK_ONLY);
        if(record->value<cap)record->value=next<cap?next:cap;
    }
    log_event("ascendance_offset_stock",(u32)(uptr)record->target,record->value,record->limit,uid);
}

static void ascendance_flash_offset_credit(void)
{
    if(radiance_pursuit.offset_queued)return;
    RadianceOffset *record=ascendance_flash_offset_record();
    if(!record)return;
    radiance_pursuit.offset_queued=1;
    if(record->pending_flash)return;
    OffsetRule rule=ascendance.flash_offset_rule;
    if(rule==OFFSET_STOCK_ONLY||ascendance.flash_offset_due<=world_elapsed||fx95_credit_now(record,rule)){
        ascendance_offset_stock(record,radiance_pursuit.uid,radiance_flash_id,rule);
        return;
    }
    record->pending_flash=radiance_flash_id;
    record->pending_rule=rule;
    record->due=ascendance.flash_offset_due;
    ++radiance_offset_pending;
    radiance_pursuit.offset_grace=60*(record->due-world_elapsed);
    log_event("ascendance_offset_wait",(u32)(uptr)record->target,radiance_pursuit.uid,
        (u32)(radiance_pursuit.offset_grace*1000),(u32)(world_elapsed*1000));
}

static void ascendance_offset_tick(void)
{
    if(!radiance_offset_pending)return;
    for(unsigned uid=0;uid<sizeof(radiance_offsets)/sizeof(*radiance_offsets);++uid){
        RadianceOffset *record=&radiance_offsets[uid];
        unsigned flash=record->pending_flash;
        if(!flash||world_elapsed+.00005f<record->due)continue;
        record->pending_flash=0;
        --radiance_offset_pending;
        const void *target=record->target,*status=record->status;
        if(world_monster(uid)!=target||byte(target,AREA)!=ascendance.area||
           word(target,0x1428)!=(uptr)status||u16(status,0x1b6)!=record->species||
           (int)word(status,0x370)<=0)continue;
        log_event("ascendance_offset_due",(u32)(uptr)target,uid,(u32)(world_elapsed*1000),flash);
        ascendance_offset_stock(record,uid,flash,record->pending_rule);
    }
}

static void ascendance_flash_target(void *a,void *attack,void *target,void *status,
                                    unsigned region,const void *point)
{
    if(!ascendance_owner(a)||!ascendance_flash_attack(attack)||!status)return;
    unsigned independent=ascendance_independent_flash();
    if(independent&&ascendance.flash_offset_owner&&ascendance.flash_offset_owner!=target)return;
    if(!independent&&u16(status,0x3ae))return;
    unsigned uid=byte(status,0x1b5);
    if(world_monster(uid)!=target)return;
    if(target==radiance_pursuit.target&&status==radiance_pursuit.status){
        if(radiance_pursuit.flash_hit)return;
        radiance_pursuit.region=region;
        radiance_pursuit.dx=real(point,0)-real(target,0x40);
        radiance_pursuit.dz=real(point,8)-real(target,0x48);
        radiance_pursuit.flash_hit=1;
        log_event("ascendance_flash_target",(u32)(uptr)a,(u32)(uptr)target,region,uid);
        return;
    }
    if(radiance_pursuit.confirmed)return;
    radiance_pursuit=(__typeof__(radiance_pursuit)){
        .target=target,.status=status,.uid=uid,.region=region,.flash_hit=1,
        .dx=real(point,0)-real(target,0x40),.dz=real(point,8)-real(target,0x48)
    };
    log_event("ascendance_flash_target",(u32)(uptr)a,(u32)(uptr)target,region,uid);
    if(independent)ascendance_flash_offset_credit();
}

/* Start from the accepted incoming attack, even if the player's blade
 * does not reach its owner. An existing same-target blade contact keeps
 * its more precise hit-part and pursuit point. */
static void ascendance_offset_target(void *target)
{
    if(!target||radiance_pursuit.target==target)return;
    void *status=(void *)(uptr)word(target,0x1428);
    if(!status)return;
    unsigned uid=byte(status,0x1b5);
    if(world_monster(uid)!=target||byte(target,AREA)!=ascendance.area||
       (int)word(status,0x370)<=0)return;
    radiance_pursuit=(__typeof__(radiance_pursuit)){
        .target=target,.status=status,.uid=uid
    };
    log_event("ascendance_offset_target",(u32)(uptr)target,uid,0,0);
}

static unsigned ascendance_reaction_before(void *target)
{
    if(ascendance.radiance!=RADIANCE_FLASH||target!=radiance_pursuit.target||
       radiance_pursuit.confirmed||(!ML_OFFSET_ALWAYS_STAGGER&&radiance_pursuit.age>14+radiance_pursuit.offset_grace)||
       word(target,0x1428)!=(uptr)radiance_pursuit.status)return 0;
    const void *status=radiance_pursuit.status;
    unsigned pending=u16(status,0x3ae);
    if(ascendance_independent_flash()){
        RadianceOffset *record=ascendance_flash_offset_record();
        /* A native part reaction keeps priority. The full meter remains
         * available for the next eligible contact if the request is blocked. */
        return (!pending||ML_OFFSET_ALWAYS_STAGGER)&&radiance_pursuit.offset_credited&&
            record&&record->value==record->limit?2:0;
    }
    return pending>=3&&pending<=5&&byte(status,0x3b2)==radiance_pursuit.region?pending:0;
}

static void ascendance_reaction_after(void *target,unsigned pending,unsigned before)
{
    unsigned now=u16(target,0x73e0),group=now&255;
    if(pending&&(before!=now||ML_OFFSET_ALWAYS_STAGGER)&&(group==10||group==11)){
        if(ascendance_independent_flash()){
            RadianceOffset *record=ascendance_flash_offset_record();
            if(!record||!radiance_pursuit.offset_credited||record->value!=record->limit)return;
            unsigned next=record->limit+RADIANCE_OFFSET_STEP;
            record->value=0;
            record->limit=next<RADIANCE_OFFSET_CAP?next:RADIANCE_OFFSET_CAP;
            log_event("ascendance_offset_spent",(u32)(uptr)target,record->limit,radiance_pursuit.uid,0);
        }
        radiance_pursuit.confirmed=1;
        log_event("ascendance_stagger",(u32)(uptr)target,pending,before,now);
    }
}

static unsigned ascendance_pursuit_point(void *a,unsigned independent,float *dx,float *dz)
{
    void *target=radiance_pursuit.target;
    if(!target||world_monster(radiance_pursuit.uid)!=target||byte(target,AREA)!=byte(a,AREA)||
       word(target,0x1428)!=(uptr)radiance_pursuit.status||
       (int)word(radiance_pursuit.status,0x370)<=0)return 0;
    float dy=real(target,0x44)-real(a,0x44);
    *dx=real(target,0x40)+radiance_pursuit.dx-real(a,0x40);
    *dz=real(target,0x48)+radiance_pursuit.dz-real(a,0x48);
    /* A heavy Offset can send the monster up a bank or into the air.
     * Keep following its horizontal position; the hunter stays grounded. */
    float range=independent?PURSUIT_CHASE_RANGE:PURSUIT_LEGACY_RANGE;
    return dy>=-420.f&&dy<=420.f&&(*dx)*(*dx)+(*dz)*(*dz)<=range*range;
}

static unsigned ascendance_face(float dx,float dz,unsigned fallback)
{
    float x=dx<0?-dx:dx,z=dz<0?-dz:dz;
    if(x+z<1)return fallback;
    unsigned low=0,high=16384;
    for(unsigned i=0;i<13;++i){
        unsigned yaw=(low+high)/2;
        if(x*world_sin(yaw+16384)>z*world_sin(yaw))low=yaw;
        else high=yaw;
    }
    unsigned yaw=dz<0?32768-high:high;
    return (dx<0?0-yaw:yaw)&65535;
}

static unsigned ascendance_double_resource(void *a,unsigned slot)
{
    const void *res=(const void *)(uptr)word(a,0xf18);
    const void *bank=res?(const void *)(uptr)word(res,0x64):0;
    if(!bank||word(bank,0)!=0x00544d4c||u16(bank,6)<=slot)return 0;
    const void *clip=(const void *)(uptr)word(bank,8+4*slot);
    return clip&&word(clip,8)==DOUBLE_DRAW_END+3+double_draw_offset(slot);
}

static unsigned ascendance_pursuit_resources(void *a)
{
    const void *res=(const void *)(uptr)word(a,0xf18);
    const void *bank=res?(const void *)(uptr)word(res,0x64):0;
    if(!bank||word(bank,0)!=0x00544d4c||u16(bank,6)<=PURSUIT_SECOND_SLOT)return 0;
    const unsigned clips[][2]={{PURSUIT_RUN_SLOT,PURSUIT_RUN_FRAMES},{PURSUIT_BRAKE_SLOT,PURSUIT_BRAKE_FRAMES},
        {PURSUIT_FIRST_SLOT,PURSUIT_FIRST_FRAMES},{PURSUIT_SECOND_SLOT,PURSUIT_SECOND_FRAMES}};
    for(unsigned i=0;i<sizeof(clips)/sizeof(*clips);++i){
        const void *clip=(const void *)(uptr)word(bank,8+4*clips[i][0]);
        if(!clip||word(clip,8)!=clips[i][1])return 0;
    }
    return 1;
}

static unsigned ascendance_pursuit_handoff_ready(void *a,unsigned slot)
{
    const void *res=(const void *)(uptr)word(a,0xf18);
    const void *bank=res?(const void *)(uptr)word(res,0x64):0;
    if(!bank||word(bank,0)!=0x00544d4c||u16(bank,6)<=slot)return 0;
    const void *clip=(const void *)(uptr)word(bank,8+4*slot);
    return clip&&word(clip,8)==PURSUIT_HANDOFF_FRAMES;
}

#include "double_draw_step.h"
/* Original direct resheathe timing for the 24-tick GU action budget.
 * Integrate its eased weight over F8..16, then use the fixed 1.4 tail. */
static float double_resheathe_time(float f)
{
    float area=f;
    if(f>=16)area=12;
    else if(f>8){
        float u=(f-8)/8;
        area=8+8*(u-u*u*u+.5f*u*u*u*u);
    }
    return (5*f+4*area)/7;
}
static float double_resheathe_speed(float frame,float ticks)
{
    if(frame>=16)return 1.4f;
    if(!(ticks>0))return 0;
    float t=double_resheathe_time(frame)+ticks;
    float next;
    if(t<=double_resheathe_time(8))next=t*7/9;
    else if(t>=double_resheathe_time(16))next=(7*t-48)/5;
    else{
        float lo=8,hi=16;
        for(unsigned i=0;i<21;++i){
            float mid=(lo+hi)*.5f;
            if(double_resheathe_time(mid)<t)lo=mid;else hi=mid;
        }
        next=(hi+lo)*.5f;
    }
    return (next-frame)/ticks;
}
/* FX102: bank 520 motion 45. Map request boundaries to GU's existing
 * attack windows. Travel remains subject to floor, walls and body contact. */
static const float step102[65][2]={
    {0.0000000f,0.0000000f},
    {0.3447745f,0.1714185f},
    {0.6895489f,0.3428371f},
    {1.0465892f,0.6386708f},
    {1.4244519f,1.1762631f},
    {1.8289597f,2.0910612f},
    {2.3667531f,4.1787122f},
    {2.9096729f,6.3114729f},
    {3.5083928f,8.7160707f},
    {4.1696843f,12.2164318f},
    {4.7993907f,19.0430482f},
    {5.2251193f,30.6234336f},
    {5.6814113f,43.9820585f},
    {6.1987940f,58.3030977f},
    {6.7709404f,73.0073300f},
    {7.3430867f,87.7115623f},
    {8.0706142f,102.1148220f},
    {9.2030612f,116.1360988f},
    {10.7709573f,129.5900663f},
    {12.7168909f,142.2721159f},
    {14.8489926f,153.7393380f},
    {16.7529997f,164.5279498f},
    {18.6173382f,175.1985423f},
    {20.5328819f,185.9382256f},
    {22.5065642f,196.8240107f},
    {23.9268472f,207.8087999f},
    {24.8835568f,219.2347388f},
    {25.6049798f,231.4445389f},
    {26.0791992f,244.5674398f},
    {26.1955182f,258.5880093f},
    {25.8527583f,273.3338233f},
    {25.2977476f,287.6021075f},
    {23.9611810f,300.5181840f},
    {21.7610990f,311.4750164f},
    {19.0064562f,320.0595215f},
    {17.2527311f,328.3390233f},
    {16.0270567f,336.8875492f},
    {15.0498740f,345.9462055f},
    {14.0416236f,355.7560987f},
    {12.4420996f,367.1003907f},
    {10.5166836f,379.1867028f},
    {8.4283215f,391.6440249f},
    {6.3399594f,404.1013471f},
    {4.5844721f,415.3707024f},
    {3.2241045f,425.6430391f},
    {2.1879418f,434.8164380f},
    {1.4050696f,442.7889799f},
    {0.7013494f,449.4804996f},
    {0.2316098f,454.3492659f},
    {0.1104240f,458.2260514f},
    {0.3233311f,461.8104179f},
    {0.9136566f,465.4217287f},
    {2.0463617f,469.0483818f},
    {3.9489215f,472.6952623f},
    {6.7603969f,476.6661415f},
    {9.8267577f,480.8805195f},
    {12.6337796f,485.4464234f},
    {14.6214304f,490.2906532f},
    {15.3491320f,495.3828991f},
    {15.1526555f,500.6693901f},
    {14.4822586f,505.9816736f},
    {13.5178694f,511.0947575f},
    {12.5253937f,515.8684586f},
    {11.7399761f,520.2757703f},
    {11.3286864f,524.3617686f},
};
static void double_draw_position(void *actor,float frame,float *x,float *z)
{
    const float (*root)[2]=ascendance.double_step?double_draw_step_root:double_draw_standing_root;
    unsigned end=ascendance.double_step?64:39;
    if(ascendance.double_cut&&ascendance.double_step&&double_draw_slot(world.slot)&&
       double_draw_offset(world.slot)&&hunter_style(actor)!=5)root=step102;
    if(world.slot==DIVIDING_STEP_SLOT){root=dividing_step_root;end=DIVIDING_STEP_FRAMES-1;}
    if(world.slot==DOUBLE_DRAW_RETURN){root=double_draw_resheathe_root;end=24;}
    if(frame>end)frame=end;
    unsigned n=(unsigned)frame,next=n<end?n+1:n;
    float t=frame-n;
    const float *a=root[n],*b=root[next];
    *x=a[0]+(b[0]-a[0])*t;*z=a[1]+(b[1]-a[1])*t;
}

static const float root25_207[]={0.0000f,9.7900f,20.0366f,30.5697f,41.5142f,51.9461f,59.9423f,65.5591f,70.5409f,77.0239f,84.4055f,91.8756f,98.9478f,105.2974f,110.9618f,116.5284f,121.6419f,128.9997f,136.3576f,142.4904f,147.9044f,153.3184f,158.1369f,162.4539f,166.5608f,170.6678f,175.2958f,180.4825f,185.5458f,189.9716f,193.7478f,196.8589f,199.9699f,202.6554f,205.0766f,207.4977f,209.6541f,211.8104f,213.9510f,216.1106f,218.2703f,220.4299f,222.2636f};
static const float root26_207[]={0.0000f,12.3119f,24.6238f,35.4361f,43.9855f,50.5680f,56.1290f,60.5830f,64.5020f,68.9194f,74.4640f,81.1616f,88.5786f,95.9956f,103.5100f,110.4904f,117.6946f,126.0200f,134.5945f,141.8429f,147.5771f,152.1325f,156.2010f,160.4657f,165.0328f,169.1224f,174.6135f};
static const float root28_207[]={0.0000f,4.8161f,9.6323f,9.0707f,6.7828f,4.1005f,2.5237f,1.8068f,1.0899f,0.3730f,-0.3439f,-0.5518f,-0.7596f,-0.3672f,0.0252f,0.8873f,2.1330f,3.8958f,6.1988f,9.1556f,12.1125f,15.2722f,18.4319f,22.1190f,26.1971f,30.7254f,35.2537f,39.3451f,43.6401f,48.1955f,52.9549f,58.1261f,63.2973f,69.0321f,74.7668f,80.5016f,86.0850f,91.6683f,96.9260f,102.1838f,107.8753f,114.2014f};

static void ascendance_pursuit_approach(float *,float *);
volatile unsigned travel209[8];
static float cut207(unsigned slot,float frame){
    if(slot==100){
        // Align GU F4.8 / F10.3 to motion 26 F12 / F24. Allow F26 at contact.
        float t=frame<=4.8f?frame*2.5f:frame<=10.3f?12.f+(frame-4.8f)*(12.f/5.5f):24.f+(frame-10.3f)*2.f;
        return ascendance_rate_at(root26_207,27,t);
    }
    if(radiance_pursuit.rewarded){
        // Match the sampled 28 forward stroke to the compressed GU join.
        // Remove the early backward rock; never pull away from the contact.
        static const float map224[]={12.f,12.f,12.f,12.f,16.f,21.4f,26.7f,30.6f,
            32.4f,33.6f,34.4f,35.1f,35.8f,36.5f,37.2f,37.9f,38.6f,39.3f,40.f,40.6f,41.f};
        float phase=ascendance_rate_at(map224,21,frame);
        return ascendance_rate_at(root28_207,42,phase)-root28_207[12];
    }
    return ascendance_rate_at(root28_207,42,frame*2.5625f);
}
static float ascendance_pursuit_floor(void *a,unsigned before_wall)
{
    unsigned dividing=world.move==W_SMALL&&world.slot==DIVIDING_STEP_SLOT;
    unsigned step_double=world.move==W_SMALL&&ascendance.double_cut&&ascendance.double_step&&
        double_draw_motion(0x500+world.slot);
    unsigned chase=ascendance_chase_travel();
    unsigned chain=ascendance.radiance==RADIANCE_CHASE&&radiance_pursuit.independent&&radiance_pursuit_handoff_slot(world.slot);
    unsigned cut=ascendance.radiance==RADIANCE_FOLLOW&&radiance_pursuit.independent&&
        world.move==W_SMALL&&(world.slot==100||world.slot==109);
    unsigned wall_root=dividing||step_double||chase||chain||cut;
    if(wall_root!=before_wall)return 0;
    if((!dividing&&!radiance_pursuit.independent&&!ascendance.double_cut)||!ascendance_owner(a)||!world_bound||
       world_bound_actor!=(u32)(uptr)a||u16(a,STATE)!=16||
       u16(a,ACTION)!=w_action(world.move)||u16(a,MOTION)!=0x500+world.slot||
       (!dividing&&!radiance_pursuit_pose(u16(a,MOTION))&&!double_draw_motion(u16(a,MOTION)))||(word(a,AIR)&0x400))return 0;
    if(chase&&radiance_pursuit.travel_sample==sample_sequence)return 0;
    float step=0,side=0;
    if(dividing||ascendance.double_cut){
        if(dividing||double_draw_motion(u16(a,MOTION))){
            float *last=dividing?&ascendance.dividing_travel_frame:&ascendance.double_travel_frame;
            float frame=real(a,FRAME);
            /* Submit authored step travel once, before the wall resolver.
             * A second check on the same frame already includes contact push. */
            if(wall_root&&(!(frame>=0)||frame==*last))return 0;
            if(frame>=*last){
                float previous_x,previous_z,x,z;
                double_draw_position(a,*last<0?0:*last,&previous_x,&previous_z);
                double_draw_position(a,frame,&x,&z);
                side=x-previous_x;step=z-previous_z;
                *last=frame;
            }
        }
    }else if(radiance_pursuit.travel_sample!=sample_sequence){
        radiance_pursuit.travel_sample=sample_sequence;
        float frames=real(a,0x1c);
        if(frames>0&&frames<=4)step=frames*radiance_pursuit.speed;
        if(cut){
            static unsigned id,lastSlot;
            static float prev;
            float f=real(a,FRAME),dx,dz;
            if(id!=radiance_flash_id||lastSlot!=world.slot||prev>f){
                id=radiance_flash_id;lastSlot=world.slot;prev=f;
            }
            step=0;
            if(f>prev&&ascendance_pursuit_point(a,1,&dx,&dz)){
                if(flash22_active()==15&&!radiance_pursuit.bank_approach){
                    float cx=dx-radiance_pursuit.dx,cz=dz-radiance_pursuit.dz;
                    ascendance_pursuit_approach(&dx,&dz);
                    if(world.slot==109&&radiance_pursuit.rewarded){
                        // After contact follow the torso as the finish turns away from the old point.
                        float toward=cx*world_sin(world.heading)+cz*world_sin(world.heading+16384);
                        float front=dx*world_sin(world.heading)+dz*world_sin(world.heading+16384);
                        if(toward>front&&toward>.8f*att_sqrt(cx*cx+cz*cz)){
                            float w=.5f*ascendance_ease(f/8.f);
                            dx+=(cx-dx)*w;dz+=(cz-dz)*w;
                        }
                    }
                }
                float room=dx*world_sin(world.heading)+dz*world_sin(world.heading+16384)-95.f;
                travel209[6]=room>0?(unsigned)(room*100):0;
                float dz207=cut207(world.slot,f)-cut207(world.slot,prev);
                if(room>0&&dz207>0)step=room<dz207?room:dz207;
            }
            travel209[7]=(unsigned)(step*100.f);
            prev=f;
        }
    }
    float sine=world_sin(world.heading),cosine=world_sin(world.heading+16384);
    set_real(a,0x40,real(a,0x1000)+step*sine+side*cosine);
    set_real(a,0x48,real(a,0x1008)+step*cosine-side*sine);
    put(a,HEADING,world.heading);put(a,TARGET,world.heading);
    ((void (*)(void *))(main_base+0x53a9fc))(a);
    return chase?step:0;
}

static WDecision ascendance_pursuit_motion(unsigned slot,float frame,float blend)
{
    world.slot=slot;
    return (WDecision){.kind=W_MOTION,.move=world.move,.source=world.source,.slot=slot,.heading=world.heading,
        .motion_contract=1,.start=frame,.blend=blend,.speed=1};
}

/* FX61: one confirmed monster, never a global AI pause. */
static void recoil61_begin(void *a);
static void recoil61_finish(void);
static void recoil61_tick(void *a);
static void resume72(void *a);
static WDecision ascendance_pursuit_first(void *a,WObservation *o)
{
    unsigned heading=world.heading;
    WDecision d=ascendance.valor_flash?w_valor_radiance_enter(&world,o,PURSUIT_FIRST_SLOT):
        w_radiance_enter(&world,o,W_SMALL);
    if(d.kind==W_ENTER){
        ascendance.radiance=RADIANCE_FOLLOW;
        world.heading=d.heading=heading;
        world.slot=d.slot=PURSUIT_FIRST_SLOT;
        d.motion_contract=1;d.blend=5;d.speed=1;
        radiance_pursuit.attack_turn=0;
        radiance_pursuit.attack_turn_sample=0;
        radiance_pursuit.speed=0;
        log_event("ascendance_follow",(u32)(uptr)a,(u32)(uptr)radiance_pursuit.target,d.heading,0);
    }
    return d;
}

static void ascendance_pursuit_approach(float *dx,float *dz)
{
    float x=radiance_pursuit.dx,z=radiance_pursuit.dz;
    float length=att_sqrt(x*x+z*z);
    if(radiance_pursuit.bank_approach){*dx-=x;*dz-=z;return;}
    float fraction=length>120.f?60.f/length:.5f;
    /* A late body counter can inherit an old blade point now far outside
     * the recoiling body. Keep its bearing, but limit the remaining offset
     * to 180 so the buffered 235 approach cannot stop beyond 415. */
    if(body_chase99&&radiance_pursuit.independent&&length>240.f)
        fraction=1.f-180.f/length;
    *dx-=fraction*x;
    *dz-=fraction*z;
}

static unsigned pursuit_early_tap;
static WDecision ascendance_pursuit_run(void *a,WObservation *o,unsigned valid,float dx,float dz)
{
    float frame=o->base.animation_frame;
    if(!o->grounded){
        WDecision d=w_leave(&world);d.kind=W_ABORT;return d;
    }
    if(o->base.motion!=0x500+world.slot)return (WDecision){0};
    float center_x=valid?dx-radiance_pursuit.dx:0;
    float center_z=valid?dz-radiance_pursuit.dz:0;
    if(valid)ascendance_pursuit_approach(&dx,&dz);
    float frames=o->base.simulation_delta,dist=att_sqrt(dx*dx+dz*dz);
    if(!(frames>0&&frames<=4))frames=0;
    unsigned handoff=radiance_pursuit_handoff_slot(world.slot);
    float age=radiance_pursuit.age;
    float ready=radiance_pursuit.phased?PURSUIT_HANDOFF_READY:0;
    /* The native collision body still decides how close the hunter can land. */
    const float stop_distance=125.f;
    unsigned timed=age>=ready+(radiance_pursuit.buffered?88:62)+radiance_pursuit.extra_run_frames;
    unsigned sliding=0;
    if(world.slot==PURSUIT_RUN_SLOT&&frames>0&&radiance_pursuit.progress_sample!=o->base.sample_sequence){
        radiance_pursuit.progress_sample=o->base.sample_sequence;
        float advance_x=real(a,0x40)-radiance_pursuit.travel_x;
        float advance_z=real(a,0x48)-radiance_pursuit.travel_z;
        float expected=radiance_pursuit.speed*frames;
        if(expected>=1.5f&&advance_x*advance_x+advance_z*advance_z<expected*expected*.09f)
            radiance_pursuit.blocked_progress+=frames;
        else radiance_pursuit.blocked_progress=0;
        /* A bank can reject most forward motion toward a stale contact
         * while still letting the hunter slide toward the actual target. */
        if(valid&&pursuit_early_tap&&radiance_pursuit.buffered&&age>=ready&&
           !radiance_pursuit.brake_cancel&&radiance_pursuit.wall_stall_frames>0&&expected>=1.5f){
            float root=att_sqrt(center_x*center_x+center_z*center_z);
            float dot=advance_x*center_x+advance_z*center_z;
            if(root>0&&root<=420.f&&dot>expected*.30f*root){
                if(!radiance_pursuit.bank_approach&&dist>root+16.f&&
                   radiance_pursuit.wall_stall_frames<6.f){
                    radiance_pursuit.bank_approach=1;
                    dx=center_x;dz=center_z;dist=root;
                }
                /* FX100D: a glancing turn can lose forward velocity to
                 * terrain but still close both the body and contact gaps.
                 * Allow approach while advancing. The swing still requires dist <= 270. */
                float toward=advance_x*dx+advance_z*dz;
                sliding=radiance_pursuit.bank_approach ||
                    (root<=360.f && toward>0.f &&
                     radiance_pursuit.blocked_progress==0);
            }
        }
    }
    radiance_pursuit.travel_x=real(a,0x40);
    radiance_pursuit.travel_z=real(a,0x48);
    /* A stopped runner already inside both arrival radii can be pressed
     * against the monster. The last contact offset then swings past its
     * centre as it recoils. Use the live centre for this brake only. */
    unsigned body_stop=world.slot==PURSUIT_RUN_SLOT&&valid&&pursuit_early_tap&&
        radiance_pursuit.phased&&radiance_pursuit.buffered&&
        !radiance_pursuit.brake_cancel&&radiance_pursuit.wall_stall_frames==0&&
        radiance_pursuit.blocked_progress>=9&&dist<=205.f&&
        center_x*center_x+center_z*center_z<=205.f*205.f;
    if(body_stop){
        radiance_pursuit.bank_approach=1;
        dx=center_x;dz=center_z;dist=att_sqrt(dx*dx+dz*dz);
    }
    unsigned obstructed=(!sliding&&radiance_pursuit.wall_stall_frames>=6)||radiance_pursuit.blocked_progress>=9;
    if(!radiance_pursuit.brake_cancel&&obstructed&&dist>205.f){
        radiance_pursuit.brake_cancel=1;
        log_event("ascendance_chase_wall",(u32)(uptr)a,(u32)frame,(u32)radiance_pursuit.age,0);
    }
    if(!radiance_pursuit.brake_cancel&&!valid)
        log_event("ascendance_chase_target_lost",(u32)(uptr)a,world.slot,(u32)frame,(u32)dist);
    if(!valid||timed)radiance_pursuit.brake_cancel=1;
    if(valid&&!radiance_pursuit.brake_cancel){
        unsigned heading=ascendance_face(dx,dz,world.heading);
        if(o->base.magnitude>=50){
            int steer=ml_heading_delta(o->base.input_heading,heading)/3;
            if(steer>4096)steer=4096;
            if(steer< -4096)steer= -4096;
            heading=(heading+steer)&65535u;
        }
        int gap=ml_heading_delta(heading,world.heading);
        int turn=(int)(gap*frames/(4.2f+frames)),limit=(int)(1456.36f*frames);
        if(turn>limit)turn=limit;
        if(turn< -limit)turn= -limit;
        world.heading=(world.heading+turn)&65535;
        o->base.heading=world.heading;
        put(a,HEADING,world.heading);put(a,TARGET,world.heading);
    }
    if(handoff){
        float span=frames>0?frames:1.f;
        // When recoil opens space late, start the push-off on the first free step.
        static unsigned owner224;
        static float stride224;
        if(owner224!=radiance_flash_id||age<=span){
            owner224=radiance_flash_id;stride224=0;
        }
        float phase224=age<PURSUIT_HANDOFF_STEP?stride224:age;
        float ahead=ascendance_rate_at(root25_207,43,phase224+span)-ascendance_rate_at(root25_207,43,phase224);
        if(valid&&dist>stop_distance&&ahead>0&&!radiance_pursuit.brake_cancel)
            stride224+=span;
        float room=valid?dist-stop_distance:0;
        radiance_pursuit.speed=room>0&&ahead>0&&!radiance_pursuit.brake_cancel?(room<ahead?room:ahead)/span:0;
        if(radiance_pursuit.brake_cancel)
            return ascendance_pursuit_motion(PURSUIT_BRAKE_SLOT,PURSUIT_ARRIVAL_START,10);
        if(age>=PURSUIT_HANDOFF_STEP&&dist>stop_distance+8.f){
            log_event("ascendance_chase_run",(u32)(uptr)a,(u32)dist,(u32)age,0);
            return ascendance_pursuit_motion(PURSUIT_RUN_SLOT,0,2);
        }
        if(age>=PURSUIT_HANDOFF_READY&&radiance_pursuit.buffered)
            return ascendance_pursuit_first(a,o);
        if(age>=PURSUIT_HANDOFF_READY)
            return ascendance_pursuit_motion(PURSUIT_BRAKE_SLOT,PURSUIT_ARRIVAL_START+12,6);
        return (WDecision){0};
    }
    unsigned braking=world.slot==PURSUIT_BRAKE_SLOT;
    if(braking&&radiance_pursuit.brake_distance<=0)radiance_pursuit.brake_distance=dist;
    float stopping=stop_distance+radiance_pursuit.speed*radiance_pursuit.speed/(2.f*.752f);
    // Before the F81 unlock, preserve space for the queued EX15 cut roots.
    // Keep genuine wall/body stops and the original brake motion.
    if(!braking&&valid&&!obstructed&&!sliding&&!radiance_pursuit.brake_cancel&&
       flash22_active()==15&&radiance_pursuit.independent&&radiance_pursuit.phased&&
       radiance_pursuit.buffered&&pursuit_early_tap&&!radiance_pursuit.bank_approach&&
       !radiance_pursuit.wall_stall_frames&&!radiance_pursuit.blocked_progress&&
       age>=42.f&&age<ready&&dist>stop_distance&&dist<stopping+135.f&&
       dx*world_sin(world.heading)+dz*world_sin(world.heading+16384)>.94f*dist){
        stopping+=135.f;
        diag210[6]=radiance_flash_id;
        diag210[7]=(unsigned)dist;
    }
    if(!braking&&(radiance_pursuit.brake_cancel||dist<=stopping||obstructed)){
        log_event("ascendance_chase_brake",(u32)(uptr)a,(u32)dist,
            (u32)(radiance_pursuit.speed*100),radiance_pursuit.brake_cancel);
        radiance_pursuit.brake_distance=dist;
        /* Preserve one live explicit attack tap through the arrival clip.
         * Only on entry, never renew expired taps or a cancelled brake. */
        if(valid&&(!obstructed||body_stop)&&!radiance_pursuit.brake_cancel&&radiance_pursuit.phased&&
           radiance_pursuit.buffered&&(age<ready||pursuit_early_tap)&&
           radiance_pursuit.swing_until<age+24.f)
            radiance_pursuit.swing_until=age+24.f;
        return radiance_pursuit.brake_cancel?ascendance_pursuit_motion(PURSUIT_BRAKE_SLOT,0,5):ascendance_pursuit_motion(PURSUIT_BRAKE_SLOT,PURSUIT_ARRIVAL_START,8);
    }
    if(braking){
        /* 6.5 m/s (10.83 units per frame) over 78 cm, the authored brake clip's travel. */
        radiance_pursuit.speed-=.752f*frames;
        if(radiance_pursuit.speed<0)radiance_pursuit.speed=0;
        if(radiance_pursuit.brake_cancel){
            /* GU clamps the stop clip three frames short of the source length.
             * Wait for that settled pose before handing control back. */
            if(radiance_pursuit.speed>.1f||frame<PURSUIT_BRAKE_FRAMES-3)
                return (WDecision){0};
            WDecision d=w_leave(&world);d.kind=W_IDLE;
            log_event("ascendance_chase_end",(u32)(uptr)a,valid,(u32)frame,(u32)radiance_pursuit.age);
            return d;
        }
        if(pursuit_brake_elapsed(frame)>=12&&radiance_pursuit.speed<=.1f){
            if(radiance_pursuit.buffered&&age>=ready)
                return ascendance_pursuit_first(a,o);
            /* Don't restart into the same collision body. A receding target
             * or a real approach below the arrival radius rearms the run. */
            if(dist<radiance_pursuit.brake_distance)radiance_pursuit.brake_distance=dist;
            if(dist>(obstructed?205.f:stop_distance+55.f)&&
               dist>radiance_pursuit.brake_distance+32.f){
                radiance_pursuit.blocked_progress=radiance_pursuit.wall_stall_frames=0;
                return ascendance_pursuit_motion(PURSUIT_RUN_SLOT,PURSUIT_LOOP_START,7);
            }
        }
    }else{
        if(radiance_pursuit.buffered&&age>=ready){
            /* Early intent waits for approach, capped by the existing run timeout.
             * A fresh tap after unlock still swings immediately, even at range. */
            float entry=(radiance_pursuit.bank_approach||sliding)?270.f:235.f;
            float ahead=dx*world_sin(world.heading)+dz*world_sin(world.heading+16384);
            // Reserve 10 simulation ticks of run travel for the two cut roots.
            // Only use this on a clear, aligned EX15 chase with a live target.
            if(valid&&flash22_active()==15&&radiance_pursuit.independent&&
               !sliding&&!radiance_pursuit.bank_approach&&
               !radiance_pursuit.wall_stall_frames&&!radiance_pursuit.blocked_progress&&
               ahead>.94f*dist&&dist>235.f)entry=355.f;
            diag210[2]=body_chase99;diag210[3]=radiance_pursuit.bank_approach;
            diag210[4]=sliding;diag210[5]=(unsigned)(radiance_pursuit.blocked_progress);
            travel209[4]=(unsigned)entry;
            travel209[5]=(unsigned)dist;
            if(!pursuit_early_tap||dist<=entry)return ascendance_pursuit_first(a,o);
            radiance_pursuit.swing_until=ready+88.f+radiance_pursuit.extra_run_frames;
        }
        /* Authored gait: the pursuit run loop's root motion is 6.5 m/s, and the
         * reference ramps to chase_speed 7.2 m/s beyond 3 m of target distance.
         * Speed is GU units per frame, so 6.5 m/s = 10.83 and 7.2 m/s = 12. */
        float top=dist>=300?12.f:dist<=185?10.83f:10.83f+(dist-185)*.010174f;
        float ramp=.40f+.60f*ascendance_ease((age-PURSUIT_HANDOFF_STEP)/42.f);
        if(age>=42&&age<=96&&valid){
            float span=dist<160?160:dist>1400?1400:dist;
            float adaptive=(span-stop_distance)/(97.f-age);
            if(adaptive>top*ramp)ramp=adaptive>top?1:adaptive/top;
        }
        /* A target just inside the previous arrival radius still needs a
         * real approach. Let the brake carry the last planted step. */
        float distance_scale=(dist-stop_distance)/85.f;
        if(distance_scale<.38f)distance_scale=.38f;
        if(distance_scale>1)distance_scale=1;
        if(radiance_pursuit.phased)radiance_pursuit.speed=top*ramp*distance_scale;
        else{
            radiance_pursuit.speed+=.75f*frames;
            if(radiance_pursuit.speed>top)radiance_pursuit.speed=top;
        }
        if(frame>=PURSUIT_LOOP_START+PURSUIT_LOOP_FRAMES||o->base.motion_finished){
            /* The run tail repeats the pose 34 frames earlier (114 == 80).
             * Immediate binding replaces the old pending tick. Preserve the
             * next gait sample at the current simulation rate. */
            float resume=PURSUIT_LOOP_START;
            if(frame>=114.f&&frame<=PURSUIT_RUN_FRAMES&&frames>0&&
               !radiance_pursuit.wall_stall_frames&&!radiance_pursuit.blocked_progress)
                resume=frame+frames-34.f;
            return ascendance_pursuit_motion(PURSUIT_RUN_SLOT,resume,0);
        }
    }
    return (WDecision){0};
}

static float ascendance_pursuit_second_start(float hit_frame)
{
    /* Both tracks cover source F28鈥?0: first F10鈥?8, second F0鈥?. */
    if(!(hit_frame>10.f))return 0;
    float start=(hit_frame-10.f)*.625f;
    return start<5.f?start:5.f;
}
static float ascendance_pursuit_weapon_sample(float frame)
{
#if ML_RECOMP_RUNTIME == 1
    if(fx46_clock[4]&&!fx46_clock[8])stamp46(8,frame);
#endif
    float hit=radiance_pursuit.first_hit_frame;
    if(!(hit>=10.f&&hit<=22.f))hit=10.f;
    float from=hit+PURSUIT_FIRST_OFFSET;
    float start=ascendance_pursuit_second_start(hit);
    float settle=start+3.f;
    if(settle<5.f)settle=5.f;
    if(frame>=settle)return frame+PURSUIT_SECOND_OFFSET;
    float t=ascendance_ease((frame-start)/(settle-start));
    /* Keep the frozen hand attachment at first contact, then join the
     * second-cut donor. Never use a fixed late first-cut grip. */
    return from+(PURSUIT_SECOND_OFFSET+frame-from)*t;
}

static float ascendance_pursuit_handoff_sample(void)
{
    return radiance_flash_sample(radiance_pursuit.flash_exit_frame);
}

static void ascendance_valor_follow_input(const WObservation *o,unsigned edge)
{
    unsigned keys=o->base.held;
    if(keys==ML_R&&(edge&PAD_R)){
        ascendance.valor_follow_key=ML_R;
        ascendance.valor_follow_r_press=valor_r_press_id;
    }else if(keys==ML_B&&(edge&PAD_B))ascendance.valor_follow_key=ML_B;
}

static WDecision ascendance_valor_finish(const WObservation *o,unsigned flash)
{
    unsigned key=ascendance.valor_follow_key;
    unsigned heading=o->base.heading;
    if(key==ML_B&&o->base.magnitude>=50)heading=o->base.input_heading;
    else if(key==ML_R&&o->has_focus_heading)heading=o->focus_camera_heading;
    WDecision d=w_leave(&world);
    d.kind=W_IDLE;
    if(o->grounded&&key==ML_B){
        d.kind=W_ROLL;d.heading=heading;
    }else if(o->grounded&&key==ML_R&&o->valor){
        unsigned resume_guard=flash&&ascendance.valor_flash_from_guard;
        if(!resume_guard||o->base.gauge>=15||o->rank==3){
            d.kind=W_NATIVE;d.heading=heading;d.native_action=resume_guard?116:130;
            if(resume_guard)d.valor_flash_second_press=ascendance.valor_follow_r_press;
        }
    }
    return d;
}

/* Share the existing second-cut handoff with Peerless. Demo HUD confirms
 * the commands, not the first eligible frame. No carry from the chase X. */
enum { PURSUIT_LINK_FRAME=20 };
static WDecision pursuit_recovery_link(const WObservation *o,unsigned edge)
{
    if(ascendance.valor_flash||o->valor_style||o->valor||ascendance.double_cut||
       !radiance_pursuit.independent||!radiance_pursuit.rewarded||
       world.slot!=PURSUIT_SECOND_SLOT||world.move!=W_SMALL||
       !o->alive||!o->drawn||!o->grounded||!o->resources_ready||
       o->base.animation_frame<PURSUIT_LINK_FRAME)return (WDecision){0};
    unsigned keys=o->base.held;
    WDecision d={0};
    if(keys==(ML_R|ML_X)&&(edge&(PAD_R|PAD_X)))
        d=w_dividing_spirit_attack(&world,o,keys);
    else if(keys==(ML_R|ML_B)&&(edge&(PAD_R|PAD_B)))
        d=w_dividing_sheathe(&world,o);
    else if(keys==ML_A&&(edge&PAD_A)){
        d=w_leave(&world);d.kind=W_NATIVE;d.native_action=25;d.heading=o->base.heading;
    }else if(keys==ML_X&&(edge&PAD_X)){
        if(o->rank==3)d=w_wilds_enter(&world,o,W_CHIJIN);
        else {d=w_leave(&world);d.kind=W_NATIVE;d.native_action=0;d.heading=o->base.heading;}
    }
    if(d.kind!=W_KEEP)recoil61_finish();
    return d;
}
static WDecision ascendance_pursuit_cuts(void *a,WObservation *o,unsigned edge)
{
    if(o->state!=16||o->base.native_action!=w_action(W_SMALL)||o->base.motion!=0x500+world.slot)
        return (WDecision){0};
    unsigned first=world.slot==PURSUIT_FIRST_SLOT;
    {float frame=o->base.animation_frame;
    // Five confirmed pulses only. Recover the authored pose during a
    // repeated native sample, never a damage event or another swing.
    if(!first&&world.slot==PURSUIT_SECOND_SLOT&&radiance_pursuit.independent&&
       radiance_pursuit.rewarded&&!ascendance.double_cut&&frame<7.f&&
       trace62[19]&&trace62[20]&&trace62[21]&&trace62[22]&&trace62[23]&&
       pace259[0]!=o->base.sample_sequence){
        pace259[0]=o->base.sample_sequence;
        float elapsed=world_elapsed-join62;
        float target=7.08f+20.f*(elapsed-.50f);
        if(target>7.08f)target=7.08f;
        if(elapsed>=.30f&&elapsed<.60f&&target>frame+.34f){
            float step=target-frame;
            if(step>.91f)step=.91f;
            original_layer(a,0,5000+PURSUIT_SECOND_SLOT,0,0,frame+step,.33333333f);
            ++pace259[1];
            pace259[2]=(unsigned)(1000.f*elapsed+.5f);
            pace259[3]=(unsigned)(1000.f*(frame+step)+.5f);
        }
    }}
#if ML_RECOMP_RUNTIME == 1
    if(world.slot==PURSUIT_SECOND_SLOT&&fx46_clock[4]&&!fx46_clock[12])stamp46(12,o->base.animation_frame);
#endif
    float frame=o->base.animation_frame;
    if(radiance_pursuit.independent&&(!first||!radiance_pursuit.rewarded)&&
       frame<(first?PURSUIT_FIRST_HIT_END:PURSUIT_SECOND_HIT_END)&&
       radiance_pursuit.attack_turn_sample!=o->base.sample_sequence){
        radiance_pursuit.attack_turn_sample=o->base.sample_sequence;
        float dt=o->base.simulation_delta;
        float dx,dz;
        unsigned aim=o->focus_camera_heading,aiming=o->has_focus_heading;
        if(!aiming&&o->base.magnitude<50&&ascendance_pursuit_point(a,1,&dx,&dz)){
            /* FX98C: the finishing arc rolls away from the initial contact.
             * Turn once toward the monster's body,
             * bounded to 32 degrees. Use the original turn integrator. */
            /* FX99B: at large right-side angles the rapid arc can leave
             * the target before pulse five. Reuse the same one-shot turn
             * budget from first real contact, without granting extra yaw. */
            unsigned finish=!first && world.slot==PURSUIT_SECOND_SLOT &&
                radiance_pursuit.rewarded && !ascendance.double_cut && trace62[19];
            if(finish&&!finish98_valid&&world_elapsed-join62<.35f){
                int gap=ml_heading_delta(ascendance_face(dx-radiance_pursuit.dx,
                    dz-radiance_pursuit.dz,world.heading),world.heading);
                /* QA230 lost pulse four at +34 degrees as the body
                 * recoiled. During reaction 1802 allow the same turn if
                 * lateral separation already exceeds the chase stop radius. */
                float lateral=(dx-radiance_pursuit.dx)*world_sin(world.heading+16384)
                             -(dz-radiance_pursuit.dz)*world_sin(world.heading);
                if(gap<=6372 && !(gap>0 && lateral>125.f &&
                    u16(radiance_pursuit.target,0x73e0)==1802))finish=0;
            }
            if(finish&&!finish98_valid){
                float x=dx-radiance_pursuit.dx,z=dz-radiance_pursuit.dz;
                int side=ml_heading_delta(ascendance_face(x,z,world.heading),world.heading);
                if(side>0&&side<16384&&x*x+z*z>100.f*100.f){
                    if(side>5825)side=5825;
                    finish98_heading=(world.heading+side)&65535;
                    finish98_valid=1;
                }
            }
            ascendance_pursuit_approach(&dx,&dz);
            if(finish&&finish98_valid){
                aim=finish98_heading;
                aiming=1;
            }else if(dx*dx+dz*dz<=320.f*320.f){
                aim=ascendance_face(dx,dz,world.heading);
                aiming=1;
            }
        }
        if(aiming&&dt>0&&dt<=4){
            int gap=ml_heading_delta(aim,world.heading);
            const float acceleration=65536.f/180.f;
            float accel=acceleration*dt;
            float goal=att_sqrt(2.f*acceleration*(gap<0?-gap:gap));
            if(goal>2730.f)goal=2730.f;
            if(gap<0)goal=-goal;
            float change=goal-radiance_pursuit.attack_turn;
            if(change>accel)change=accel;
            if(change< -accel)change= -accel;
            radiance_pursuit.attack_turn+=change;
            int turn=(int)(radiance_pursuit.attack_turn*dt);
            if((gap>=0&&turn>=gap)||(gap<=0&&turn<=gap)){
                turn=gap;radiance_pursuit.attack_turn=0;
            }
            world.heading=(world.heading+turn)&65535;
            put(a,HEADING,world.heading);put(a,TARGET,world.heading);
        }else radiance_pursuit.attack_turn=0;
    }
    if(first&&radiance_pursuit.rewarded){
        if(radiance_pursuit.first_hit_sample!=o->base.sample_sequence){
            radiance_pursuit.first_hit_sample=o->base.sample_sequence;
            float delta=o->base.simulation_delta;
            if(delta>0&&delta<30)radiance_pursuit.first_hit_hold-=delta;
        }
        if(radiance_pursuit.first_hit_hold>0){
            if(radiance_pursuit.first_hit_pose_pending){
                /* The native clock may already have advanced. Bind only
                 * this layer, at the recorded contact pose and zero speed. */
                radiance_pursuit.first_hit_pose_pending=0;
                original_layer(a,0,5000+PURSUIT_FIRST_SLOT,0,0,
                               radiance_pursuit.first_hit_frame,0);
            }
            o->base.held=0;o->contact=0;
            return (WDecision){0};
        }
        radiance_pursuit.first_hit_hold=0;
        radiance_pursuit.attack_turn=0;
        float start=ascendance_pursuit_second_start(radiance_pursuit.first_hit_frame);
        log_event("ascendance_follow_second",(u32)(uptr)a,(u32)(uptr)radiance_pursuit.target,(u32)frame,0);
        log_event("ascendance_follow_join",(u32)(uptr)a,(u32)(radiance_pursuit.first_hit_frame*1000.f),
            (u32)(start*1000.f),(u32)((world_elapsed-radiance_pursuit.first_hit_time)*1000.f+.5f));
        stamp46(4,start);
        join62=world_elapsed;
        for(unsigned j=0;j<4;j++)pace259[j]=0;
        for(unsigned j=0;j<6;j++)spray258[j]=0;
        finish98_valid=0;
        for(unsigned j=0;j<60;j++)contact66[j]=0;
        pulse62=0;
        for(unsigned i=0;i<32;i++)trace62[i]=0;
        pursuit_cut_bridge_begin(a);
        WDecision linked=ascendance_pursuit_motion(PURSUIT_SECOND_SLOT,start,2);
        linked.speed=.028f;
        return linked;
    }
#if ML_WORLD_PRESENTATION && ML_RECOMP_RUNTIME == 1
    // Anticipate the direction held into the first foot plant. Native
    // locomotion still chooses the step, and releasing the stick stops the turn.
    if(!first&&world.slot==PURSUIT_SECOND_SLOT&&radiance_pursuit.independent&&
       frame>=42.f&&frame<45.f&&o->grounded&&o->base.magnitude>=50&&
       radiance_pursuit.attack_turn_sample!=o->base.sample_sequence&&
       !o->has_focus_heading&&pursuit_recovery_confirmed(a)){
        radiance_pursuit.attack_turn_sample=o->base.sample_sequence;
        float dt=o->base.simulation_delta;
        if(dt>0.f&&dt<=4.f){
            int gap=ml_heading_delta(o->base.input_heading,world.heading);
            int limit=(int)(1274.f*dt+.5f);
            int advance=gap>limit?limit:gap< -limit?-limit:gap;
            world.heading=(world.heading+advance)&65535;
            put(a,HEADING,world.heading);
            put(a,TARGET,world.heading);
        }
    }
#endif
    if(!first){
        WDecision link=pursuit_recovery_link(o,edge);
        if(link.kind!=W_KEEP)return link;
    }
    if(ascendance.valor_flash&&!first)ascendance_valor_follow_input(o,edge);
    unsigned end=first?PURSUIT_FIRST_FRAMES-3:PURSUIT_SECOND_FRAMES-1;
    /* X requests the pursuit once. Further X presses may arrive on the
     * last active frame and must not shorten the cut or its recovery. */
    if(frame>=end||o->base.motion_finished){
        if(!first&&world.slot==PURSUIT_SECOND_SLOT&&radiance_pursuit.rewarded)
            recoil61_finish();
        if(ascendance.valor_flash&&!first&&ascendance.valor_follow_key)
            return ascendance_valor_finish(o,0);
        if(!first&&o->grounded)pursuit_settle_begin(a);
        WDecision d=w_leave(&world);d.kind=W_IDLE;
        log_event("ascendance_follow_end",(u32)(uptr)a,first,radiance_pursuit.rewarded,(u32)frame);
        return d;
    }
    o->base.held=0;o->contact=0;
    return (WDecision){0};
}
enum { FLASH_MUSOU_BRANCH=29, FLASH_MUSOU_BUFFER=27 };
static unsigned ascendance_musou_resources(void *a);
/* GU 18 clips cover the 21 motion-20 requests on the 61 route.
 * Strokes 4/8/13 carry two contacts each, the last spin carries one. */
static float flurry101_rate(unsigned i){
    if(i==4||i==8||i==13)return .70f;
    if(i==18)return 1.12f;
    return i<=3||i==9||i==16||i==17?1.10f:1.f;
}
static WDecision ascendance_musou_start(void *a,const WObservation *o);

static unsigned ascendance_flash_link(void *a,const WObservation *o)
{
    return !ascendance.valor_flash&&ascendance_owner(a)&&ascendance.remaining>0&&ascendance_independent_flash()&&
        ascendance.radiance==RADIANCE_FLASH&&
        world_bound&&world_bound_actor==(u32)(uptr)a&&o->grounded&&o->alive&&o->drawn&&
        o->resources_ready&&o->state==16&&o->base.native_action==w_action(W_BIG)&&
        o->base.motion==0x500+RADIANCE_FLASH_SLOT&&!o->base.motion_finished&&
        o->base.animation_frame<RADIANCE_FLASH_FRAMES-3;
}

static unsigned ascendance_flash_chase_target(void *a,float *dx,float *dz,unsigned *independent)
{
    if(!radiance_pursuit.confirmed||!(ascendance_independent_flash()?
       radiance_pursuit.target==ascendance.flash_offset_owner:world.counter_success))return 0;
    *independent=ascendance.valor_flash||ascendance_pursuit_resources(a);
    return ascendance_pursuit_point(a,*independent,dx,dz);
}

#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
static void chase86_cue(void *a,unsigned request);
#endif
static WDecision ascendance_pursuit_command(void *a,WObservation *o,unsigned raw,unsigned edge)
{
    float delta=o->base.simulation_delta,dx=0,dz=0,frame=o->base.animation_frame;
    if(radiance_pursuit.target&&radiance_pursuit.sample!=o->base.sample_sequence){
        radiance_pursuit.sample=o->base.sample_sequence;
        if(delta>0&&delta<30){
            float before=radiance_pursuit.age;
            radiance_pursuit.age+=delta;
#if ML_WORLD_AUDIO_PROBE || ML_WORLD_PRESENTATION
            /* Dispatch on the crossing before this update can enter brake. */
            if((world.slot==PURSUIT_RUN_SLOT||world.slot==96||radiance_pursuit_handoff_slot(world.slot))&&ascendance.radiance==RADIANCE_CHASE&&
               radiance_pursuit.independent&&radiance_pursuit.phased&&!ascendance.double_cut){
                if(before<44.f&&radiance_pursuit.age>=44.f)chase86_cue(a,151u);
                if(before<64.f&&radiance_pursuit.age>=64.f)chase86_cue(a,64u);
            }
#endif
        }
    }
    unsigned independent;
    unsigned follow_press=!(raw&PAD_BOOST)&&
        (((edge&PAD_X)&&o->base.held==ML_X)||((edge&PAD_R)&&o->base.held==ML_R));
    if(ascendance.radiance==RADIANCE_FLASH){
        if(ascendance.valor_flash){
            ascendance_valor_follow_input(o,edge);
            if(!(raw&PAD_BOOST))ascendance.valor_musou_released=1;
            else if(ascendance.valor_musou_released&&(edge&PAD_BOOST)&&!o->base.held){
                ascendance.valor_follow_key=ML_ZR;
                log_event("valor_musou_buffer",(u32)(uptr)a,(u32)frame,radiance_pursuit.confirmed,0);
            }
        }
    }
    if(ascendance.radiance==RADIANCE_FLASH&&ascendance.valor_flash&&o->valor&&
       ascendance.valor_follow_key==ML_ZR&&frame>=RADIANCE_FLASH_COUNTER_END&&o->state==16&&
       world.move==W_BIG&&o->base.native_action==w_action(W_BIG)&&o->base.motion==0x500+RADIANCE_FLASH_SLOT&&
       o->alive&&o->drawn&&o->grounded&&o->resources_ready&&
       ascendance_flash_chase_target(a,&dx,&dz,&independent)&&ascendance_musou_resources(a)){
        WDecision d=ascendance_musou_start(a,o);
        if(d.kind!=W_KEEP)log_event("valor_musou_start",(u32)(uptr)a,(u32)frame,d.slot,0);
        return d;
    }
    unsigned chase_requested=fx95_branch(frame);
    if(ascendance_independent_flash()){
        travel209[0]=flash22_active();
        travel209[1]=fx95_reacted();
        travel209[2]=chase_requested;
        travel209[3]=radiance_pursuit.confirmed;
    }
    if(chase_requested&&ascendance.radiance==RADIANCE_FLASH&&world.move==W_BIG&&o->grounded&&
       o->state==16&&o->base.native_action==w_action(W_BIG)&&o->base.motion==0x500+world.slot&&
       ascendance_flash_chase_target(a,&dx,&dz,&independent)){
        /* A confirmed reaction authorizes the chase once. Subsequent updates
         * track that target even after its native stagger animation ends. */
        unsigned early95=fx95_reacted() && frame<RADIANCE_FLASH_COUNTER_END;
        WDecision d=ascendance.valor_flash?w_radiance_enter(&world,o,W_THRUST):
            w_radiance_pursuit_enter(&world,o);
        if(d.kind==W_ENTER){
            if(early95)world_close_hit(a);
            ascendance.radiance=RADIANCE_CHASE;
            radiance_pursuit.independent=independent;
            if(independent&&radiance_pursuit.confirmed&&radiance_pursuit.offset_credited)
                recoil61_begin(a);
            float distance=att_sqrt(dx*dx+dz*dz);
            /* Allow the additional distance at the existing 7.2 m/s run speed. */
            radiance_pursuit.extra_run_frames=distance>PURSUIT_LEGACY_RANGE?
                (distance-PURSUIT_LEGACY_RANGE)/12.f:0;
            if(radiance_pursuit.independent){
                unsigned handoff=frame>=20.f?PURSUIT_HANDOFF_LATE_SLOT:PURSUIT_HANDOFF_SLOT;
                if(handoff==PURSUIT_HANDOFF_LATE_SLOT&&!ascendance_pursuit_handoff_ready(a,handoff))
                    handoff=PURSUIT_HANDOFF_SLOT;
                radiance_pursuit.phased=ascendance_pursuit_handoff_ready(a,handoff);
                radiance_pursuit.flash_exit_frame=frame>=0?frame:0;
                world.slot=d.slot=radiance_pursuit.phased?handoff:PURSUIT_RUN_SLOT;
                if(radiance_pursuit.phased)pursuit_flash_bridge_begin(a);
                d.motion_contract=1;d.blend=7;d.speed=1;
            }
            radiance_pursuit.age=0;
            /* Start every chase from rest so a cancelled one cannot leak speed. */
            radiance_pursuit.speed=0;
            radiance_pursuit.travel_sample=0;
            radiance_pursuit.travel_x=real(a,0x40);
            radiance_pursuit.travel_z=real(a,0x48);
            radiance_pursuit.next_sheath_spark=50.f;
            radiance_pursuit.buffered=0;
            pursuit_early_tap=0;
            radiance_pursuit.swing_until=0;
            ascendance.valor_follow_key=ascendance.valor_follow_r_press=0;
            world.heading=d.heading=o->base.heading;
            log_event("ascendance_chase",(u32)(uptr)a,(u32)(uptr)radiance_pursuit.target,d.heading,0);
            log_event("ascendance_chase_dispatch",(u32)(uptr)a,(u32)(frame*1000.f),d.rank_delta,d.gauge_fill);
        }
        return d;
    }
    if(ascendance_independent_flash()&&o->state==16&&o->base.native_action==w_action(W_BIG)&&
       o->base.motion==0x500+RADIANCE_FLASH_SLOT){
        if(ascendance_flash_link(a,o)){
            if(o->base.held&~ML_R)ascendance.flash_r_buffered=0;
            else if((edge&PAD_R)&&o->base.held==ML_R&&frame>=FLASH_MUSOU_BRANCH-FLASH_MUSOU_BUFFER)
                ascendance.flash_r_buffered=1;
            if(ascendance.flash_r_buffered&&frame>=FLASH_MUSOU_BRANCH&&
               (!world.counter_success||world.rank_paid)){
                WDecision d=ascendance_musou_start(a,o);
                if(d.kind==W_ENTER)
                    log_event("ascendance_musou_flash",(u32)(uptr)a,(u32)frame,ascendance.radiance_hit,d.slot);
                return d;
            }
        }
        if(ascendance.valor_flash&&(frame>=RADIANCE_FLASH_FRAMES-7||o->base.motion_finished)&&
           (ascendance.valor_follow_key==ML_R||ascendance.valor_follow_key==ML_B))
            return ascendance_valor_finish(o,1);
        if(frame>=RADIANCE_FLASH_FRAMES||o->base.motion_finished){
            WDecision d=w_leave(&world);
            d.kind=W_IDLE;
            log_event("ascendance_flash_end",(u32)(uptr)a,(u32)frame,word(a,0x40),word(a,0x48));
            return d;
        }
        o->base.held=0;
        o->base.magnitude=0;
    }
    if(ascendance.radiance!=RADIANCE_CHASE||world.move!=W_THRUST)return (WDecision){0};
    if(!o->alive||!o->resources_ready||!o->drawn||o->state!=16||
       o->base.native_action!=w_action(W_THRUST))return (WDecision){0};
    if(ascendance.valor_flash&&o->valor&&o->grounded&&ascendance.valor_musou_released&&
       (edge&PAD_BOOST)&&!o->base.held&&ascendance_musou_resources(a)){
        WDecision d=ascendance_musou_start(a,o);
        if(d.kind!=W_KEEP)log_event("valor_musou_start",(u32)(uptr)a,(u32)frame,d.slot,0);
        return d;
    }
    if(follow_press){
        radiance_pursuit.swing_until=radiance_pursuit.age+27.f;
        pursuit_early_tap=radiance_pursuit.independent&&radiance_pursuit.phased&&
            radiance_pursuit.age>=PURSUIT_HANDOFF_STEP&&radiance_pursuit.age<PURSUIT_HANDOFF_READY;
        /* FX45: once the chase has stepped out, keep an explicit tap through
         * the first legal attack update. Never convert the flash chord itself.
         * B, target loss, wall cancellation and the native hit gate still win. */
        if(radiance_pursuit.independent&&radiance_pursuit.phased&&
           radiance_pursuit.age>=PURSUIT_HANDOFF_STEP&&
           radiance_pursuit.swing_until<PURSUIT_HANDOFF_READY+4.f)
            radiance_pursuit.swing_until=PURSUIT_HANDOFF_READY+4.f;
        log_event("ascendance_chase_input",(u32)(uptr)a,o->base.held,(u32)(radiance_pursuit.age*1000.f),world.slot);
    }
    if(edge&PAD_B){pursuit_early_tap=0;radiance_pursuit.swing_until=0;}
    radiance_pursuit.buffered=radiance_pursuit.age<radiance_pursuit.swing_until;
    unsigned valid=o->grounded&&ascendance_pursuit_point(a,radiance_pursuit.independent,&dx,&dz);
    if(radiance_pursuit.independent){
        WDecision d=ascendance_pursuit_run(a,o,valid,dx,dz);
        o->base.held=0;o->base.magnitude=0;
        return d;
    }
    if(o->base.motion==0x500+world.slot&&valid){
        unsigned heading=ascendance_face(dx,dz,world.heading);
        put(a,HEADING,heading);put(a,TARGET,heading);
        o->base.heading=world.heading=heading;
        float distance=dx*dx+dz*dz;
        if(frame>=10&&radiance_pursuit.buffered&&distance<=240.f*240.f){
            WDecision d=w_radiance_enter(&world,o,W_SMALL);
            if(d.kind==W_ENTER){
                ascendance.radiance=RADIANCE_FOLLOW;
                log_event("ascendance_follow",(u32)(uptr)a,(u32)(uptr)radiance_pursuit.target,heading,0);
            }
            return d;
        }
        radiance_pursuit.near=frame>=10&&distance<=145.f*145.f;
        /* Ground collision retains ownership of the actual displacement. */
        float speed=radiance_pursuit.near?0:3.8f;
        set_real(a,0x1010,speed*world_sin(heading));
        set_real(a,0x1018,speed*world_sin(heading+16384));
        ascendance_velocity_actor=a;
    }
    if(!valid||frame>=76||radiance_pursuit.age>=88||(radiance_pursuit.near&&radiance_pursuit.age>=54)){
        WDecision d=w_leave(&world);d.kind=W_IDLE;
        log_event("ascendance_chase_end",(u32)(uptr)a,valid,(u32)frame,(u32)radiance_pursuit.age);
        return d;
    }
    o->base.held=0;
    return (WDecision){0};
}

static WDecision ascendance_musou_motion(const WObservation *o,unsigned phase,unsigned move)
{
    unsigned same=world.move==move;
    WDecision d=musou.valor?w_valor_musou_enter(&world,o,move):w_radiance_enter(&world,o,move);
    if(d.kind!=W_ENTER)return d;
    musou.phase=phase;
    musou.wall_root_frame=-1;
    if(same)d.kind=W_MOTION;
    d.motion_contract=1;d.blend=5;d.start=0;d.speed=1;
    if(phase==MUSOU_FLURRY&&musou.stroke==0){
        ++musou.cycles;
        musou.hit_seen=0;
    }
    if(phase==MUSOU_FLURRY&&musou.stroke){
        unsigned index=musou.stroke-1;
        unsigned extra=index>=MUSOU_STROKE_COUNT;
        unsigned slot=extra?0:musou_strokes[musou_chain[index].clip].slot;
        if(musou.opening_path){
            if(index==0)slot=musou_strokes[musou.opening_path].slot;
            if(index==1){
                unsigned first=musou.opening_path-MUSOU_PATH_FIRST;
                /* Four of eight groups include a horizontal stroke.
                 * The original draws from all groups 35% of the time. */
                unsigned draw=(o->base.sample_sequence*2654435761u)>>8;
                unsigned horizontal=draw%40<7;
                musou.second_path=2*(first&1)+((draw/40)&1)+(horizontal?4:0);
                static const unsigned char second_slots[]={57,58,59,60,64,65,66,67};
                slot=second_slots[musou.second_path];
            }
            if(index==2){
                static const unsigned char third_slots[]={62,59,63,57,68,69,68,69};
                slot=third_slots[musou.second_path];
            }
            if(index==3){
                static const unsigned char spin_slots[]={71,71,70,70,71,70,71,70};
                slot=spin_slots[musou.second_path];
            }
            if(index>=4&&index<=7){
                /* Legal level-two triples are A-H-B and B-J-A. */
                if(index==4)musou.group_two_side=(o->base.sample_sequence>>2)&1;
                static const unsigned char slots[2][4]={{46,48,68,71},{47,49,69,70}};
                slot=slots[musou.group_two_side][index-4];
            }
            if(index>=8){
                unsigned step=extra?(index-MUSOU_STROKE_COUNT)%4:(index-8)%5;
                unsigned follows_rapid=extra&&index>MUSOU_STROKE_COUNT;
                if(step==0){
                    unsigned draw=(o->base.sample_sequence*2654435761u)>>8;
                    unsigned pool=draw%60;
                    /* A group starting with A ends with B and vice versa.
                     * Across a spinless join, keep the previous group's side. */
                    unsigned side=follows_rapid?musou.late_group/3:((draw/60)&1);
                    musou.late_group=3*side+(pool<46?0:pool<53?1:2);
                }
                /* ACDB, ACHB, AHDB, BDCA, BDJA, BJCA. Only levels 3/4 use column 5. */
                static const unsigned char slots[6][5]={
                    {46,44,58,59,71},{46,44,64,68,71},{46,48,42,59,71},
                    {47,45,60,57,70},{47,45,67,69,70},{47,49,43,57,70}
                };
                slot=slots[musou.late_group][step];
                if(follows_rapid&&step==0)slot=musou.late_group<3?63:62;
            }
        }
        world.slot=d.slot=slot;
        musou.cycles=extra?5:musou_chain[index].group;
        musou.hit_seen=0;
        musou.travel_frame=0;d.speed=MUSOU_STROKE_RATE;
        if(musou_path_slot(d.slot)){d.speed=1;d.blend=0;}
        if(musou_spin_slot(d.slot)){d.speed=.66f;d.blend=0;musou.spin_x=0;musou.spin_z=0;}
        if(musou.demo_route)d.speed=flurry101_rate(musou.stroke);
        log_event("ascendance_musou_stroke",(u32)(uptr)ascendance.actor,musou.cycles,index+1,d.slot);
    }
    log_event("ascendance_musou",(u32)(uptr)ascendance.actor,phase,musou.cycles,musou.hits);
    return d;
}

static WDecision ascendance_musou_dash(void *a,const WObservation *o)
{
    unsigned yaw=o->base.magnitude>=50?o->base.input_heading:o->base.heading;
    unsigned outgoing=0;
    if(musou.opening_path){
        /* Select the authored join by the stroke that just ended. */
        switch(world.slot){
        case 46:case 57:case 63:case 69:outgoing=33;break; /* A */
        case 47:case 59:case 62:case 68:outgoing=34;break; /* B */
        case 43:case 44:case 53:case 55:case 60:outgoing=35;break; /* C */
        case 42:case 45:case 54:case 56:case 58:outgoing=36;break; /* D */
        case 70:case 71:outgoing=37;break;
        case 48:case 64:case 66:outgoing=38;break; /* H */
        case 49:case 65:case 67:outgoing=39;break; /* J */
        }
    }
    WDecision d=ascendance_musou_motion(o,MUSOU_DASH,W_BIG);
    if(d.kind!=W_ENTER)return d;
    musou.start_x=real(a,0x40);musou.start_z=real(a,0x48);
    musou.dash_heading=yaw;musou.travel_frame=12;
    if(musou.valor){
        /* Fallback for a bank without the authored sprint join. */
        world.slot=d.slot=VALOR_MUSOU_DASH_SLOT;
        musou.travel_frame=0;
    }
    if(outgoing){
        const void *resource=(const void *)(uptr)word(a,0xf18);
        const void *bank=resource?(const void *)(uptr)word(resource,0x64):0;
        const void *desc=bank&&outgoing<u16(bank,6)?(const void *)(uptr)word(bank,8+4*outgoing):0;
        if(desc&&word(desc,8)==35){
            world.slot=d.slot=outgoing;d.blend=0;d.speed=1;musou.travel_frame=0;
        }
    }
    world.heading=d.heading=yaw;
    log_event("ascendance_dash_out",(u32)(uptr)a,word(a,0x40),word(a,0x48),yaw);
    return d;
}

static WDecision ascendance_musou_return(void *a,const WObservation *o)
{
    unsigned original_out=world.slot>=33&&world.slot<=39;
    WDecision d=ascendance_musou_motion(o,MUSOU_CUT,W_SMALL);
    if(d.kind!=W_ENTER)return d;
    float x=real(a,0x40),z=real(a,0x48);
    musou.return_heading=ascendance_face(musou.start_x-x,musou.start_z-z,
        (musou.dash_heading+32768)&65535);
    d.blend=9;musou.travel_frame=5;
    world.heading=d.heading=musou.return_heading;
    if(original_out){
        const void *resource=(const void *)(uptr)word(a,0xf18);
        const void *bank=resource?(const void *)(uptr)word(resource,0x64):0;
        const void *desc=bank&&40<u16(bank,6)?(const void *)(uptr)word(bank,8+4*40):0;
        if(desc&&word(desc,8)==35){
            world.slot=d.slot=40;d.blend=6;d.speed=1;
            musou.travel_frame=0;
            musou.return_dx=musou.start_x-x;musou.return_dz=musou.start_z-z;
            world.heading=d.heading=musou.dash_heading;
        }
    }
    log_event("ascendance_dash_return",(u32)(uptr)a,word(a,0x40),word(a,0x48),d.heading);
    return d;
}

static unsigned ascendance_dash_floor(void *a,unsigned before_wall)
{
    unsigned finishing=musou.phase==MUSOU_DASH||musou.phase==MUSOU_CUT||musou.phase==MUSOU_SEAT;
    unsigned spinning=musou.phase==MUSOU_FLURRY&&musou_spin_slot(world.slot);
    unsigned valor_step=musou.valor&&(musou.phase==MUSOU_ENTRY||
        (musou.phase==MUSOU_FLURRY&&!spinning));
    unsigned wall_root=finishing||spinning||valor_step;
    if(wall_root!=before_wall||!musou.phase||!ascendance_owner(a)||
       !world_bound||world_bound_actor!=(u32)(uptr)a||u16(a,STATE)!=16||
       u16(a,ACTION)!=w_action(world.move)||u16(a,MOTION)!=0x500+world.slot||
       (word(a,AIR)&0x400))return 0;
    /* Replace the native root proposal before ground and wall resolution.
     * GU stores the settled position from the previous update at 0x1000. */
    enum { POS_X=0x40,POS_Z=0x48,PREV_X=0x1000,PREV_Z=0x1008 };
    float x=real(a,PREV_X),z=real(a,PREV_Z);
    float frame=real(a,FRAME);
    /* The pair solver can re-enter the wall check on the same animation frame.
     * Leave its modified position intact after submitting the root step. */
    if(wall_root){
        if(!(frame>=0)||musou.wall_root_frame==frame)return 0;
        musou.wall_root_frame=frame;
    }
    if(musou.phase==MUSOU_SEAT){
        float t=frame<28?frame/28:1;t=t*t*(3-2*t);
        int delta=(int16_t)(musou.dash_heading-musou.return_heading);
        world.heading=(musou.return_heading+(int)(delta*t))&65535;
        put(a,HEADING,world.heading);put(a,TARGET,world.heading);
        set_real(a,POS_X,x);set_real(a,POS_Z,z);return 1;
    }
    if(spinning){
        if(frame>25)frame=25;
        unsigned n=(unsigned)frame;
        float along=musou_spin_travel[n];
        if(n<25)along+=(musou_spin_travel[n+1]-along)*(frame-n);
        float advance=along-musou.travel_frame;
        musou.travel_frame=along;
        float scale=musou.valor?1.55f:1.f;
        set_real(a,POS_X,x+advance*musou.spin_x*scale);
        set_real(a,POS_Z,z+advance*musou.spin_z*scale);
        return 1;
    }
    if(musou.phase==MUSOU_ENTRY||(musou.phase==MUSOU_FLURRY&&musou_path_slot(world.slot))){
        set_real(a,POS_X,x+musou.step_x);set_real(a,POS_Z,z+musou.step_z);return 1;
    }
    if(musou.phase==MUSOU_FLURRY){
        const MusouStroke *clip=musou_clip(0x500+world.slot);
        if(!clip||!(frame>=0))return 0;
        unsigned offset=0;
        for(const MusouStroke *it=musou_strokes;it<clip;++it)offset+=it->frames;
        unsigned current=(unsigned)frame,previous=(unsigned)musou.travel_frame;
        if(current>=clip->frames)current=clip->frames-1;
        musou.travel_frame=(float)current;
        float dx=0,dz=0;
        if(current>previous&&current-previous<=4){
            dx=musou_root_steps[offset+current][0]-musou_root_steps[offset+previous][0];
            dz=musou_root_steps[offset+current][1]-musou_root_steps[offset+previous][1];
        }
        float sine=world_sin(world.heading),cosine=world_sin(world.heading+16384);
        set_real(a,POS_X,x+dx*cosine+dz*sine+musou.step_x);
        set_real(a,POS_Z,z+dz*cosine-dx*sine+musou.step_z);
        return 1;
    }
    unsigned returning=musou.phase==MUSOU_CUT&&world.slot==40;
    if(returning||(musou.phase==MUSOU_DASH&&(musou.valor||(world.slot>=33&&world.slot<=39)))){
        if(!(frame>=0))return 0;
        if(frame>32)frame=32;
        unsigned n=(unsigned)frame;
        float progress=musou_out_progress[n];
        if(n<32)progress+=(musou_out_progress[n+1]-progress)*(frame-n);
        float fraction=progress-musou.travel_frame;
        float step=(world.slot==VALOR_MUSOU_DASH_SLOT?420.f:MUSOU_DASH_UNITS)*fraction;
        musou.travel_frame=progress;
        if(returning){
            float t=frame<14?frame/14:1;
            t=t*t*(3-2*t);
            int delta=(int16_t)(musou.return_heading-musou.dash_heading);
            world.heading=(musou.dash_heading+(int)(delta*t))&65535;
            put(a,HEADING,world.heading);put(a,TARGET,world.heading);
            set_real(a,POS_X,x+musou.return_dx*fraction);
            set_real(a,POS_Z,z+musou.return_dz*fraction);
            return 1;
        }
        set_real(a,POS_X,x+step*world_sin(musou.dash_heading));
        set_real(a,POS_Z,z+step*world_sin(musou.dash_heading+16384));
        return 1;
    }
    float end=musou.phase==MUSOU_DASH?36:35;
    if(frame>end)frame=end;
    float advance=frame-musou.travel_frame;
    float step=0;
    if(advance>0){
        musou.travel_frame=frame;
        if(advance<=4)step=8*advance;
    }
    unsigned yaw=musou.dash_heading;
    float remaining=(float)MUSOU_DASH_UNITS;
    if(musou.phase==MUSOU_CUT){
        float dx=musou.start_x-x,dz=musou.start_z-z;
        yaw=ascendance_face(dx,dz,musou.return_heading);
        remaining=dx*world_sin(yaw)+dz*world_sin(yaw+16384);
    }else{
        remaining-=(x-musou.start_x)*world_sin(yaw)+(z-musou.start_z)*world_sin(yaw+16384);
    }
    if(remaining<step)step=remaining>0?remaining:0;
    set_real(a,POS_X,x+step*world_sin(yaw));
    set_real(a,POS_Z,z+step*world_sin(yaw+16384));
    return 1;
}

static unsigned ascendance_musou_resources(void *a)
{
    const void *resource=(const void *)(uptr)word(a,0xf04+5*4);
    const void *bank=resource?(const void *)(uptr)word(resource,0x64):0;
    if(!bank||word(bank,0)!=0x00544d4c)return 0;
    for(unsigned i=0;i<sizeof(musou_strokes)/sizeof(*musou_strokes);++i){
        const MusouStroke *clip=musou_strokes+i;
        if(u16(bank,6)<=clip->slot)return 0;
        const void *desc=(const void *)(uptr)word(bank,8+4*clip->slot);
        if(!desc||word(desc,8)!=clip->frames)return 0;
    }
    return 1;
}
static WDecision ascendance_musou_start(void *a,const WObservation *o)
{
    unsigned offset_route=(ascendance.radiance==RADIANCE_FLASH&&
        (ascendance.flash_offset_owner||world.counter_success))||
        ((ascendance.radiance==RADIANCE_CHASE||ascendance.radiance==RADIANCE_FOLLOW)&&radiance_pursuit.confirmed);
    unsigned valor=o->valor_style&&ascendance.valor_flash;
    musou=(__typeof__(musou)){.offset_dash_armor=offset_route,.valor=valor};
    ascendance.radiance=RADIANCE_OFF;
    radiance_pursuit.target=0;
    musou.stroke=ascendance_musou_resources(a);
    if(musou.stroke){
        unsigned slot=(o->base.sample_sequence&1)?MUSOU_ENTRY_LEFT:MUSOU_ENTRY_RIGHT;
        const void *res=(const void *)(uptr)word(a,0xf18);
        const void *bank=res?(const void *)(uptr)word(res,0x64):0;
        const void *desc=bank&&slot<u16(bank,6)?(const void *)(uptr)word(bank,8+4*slot):0;
        if(desc&&word(desc,8)==MUSOU_ENTRY_SAMPLES){
            WDecision d=ascendance_musou_motion(o,MUSOU_ENTRY,W_SMALL);
            if(d.kind==W_ENTER||d.kind==W_MOTION){
                world.slot=d.slot=slot;d.blend=3;
                musou.demo_route=valor?0:o->base.motion==0x500+PURSUIT_SECOND_SLOT?1:
                    o->base.motion==0x500+RADIANCE_FLASH_SLOT?2:0;
                /* Direct flash enters motion 20 at F18 after the first window. */
                if(musou.demo_route==2)musou.stroke=2;
                musou.opening_path=MUSOU_PATH_FIRST+2*(slot-MUSOU_ENTRY_LEFT)+((o->base.sample_sequence>>1)&1);
                if(musou.demo_route)d.speed=.49f;
                log_event("ascendance_musou_entry",(u32)(uptr)a,slot,MUSOU_ENTRY_END,0);
            }
            return d;
        }
    }
    return ascendance_musou_motion(o,MUSOU_FLURRY,W_SMALL);
}

#if ML_WILDS_MOVES
static WDecision ascendance_red_musou_command(void *a,const WObservation *o,unsigned edge)
{
    if(!ascendance_red_spin(a)||ascendance.remaining<=0||o->rank!=3||!o->alive||
       !o->drawn||!o->grounded||!o->resources_ready)return (WDecision){0};
    float frame=o->base.animation_frame;
    const WildsClip *clip=wilds_clip(W_CRIMSON_SPIN);
    if(!clip||!(frame>=0&&frame<clip->recovery)||o->base.motion_finished)return (WDecision){0};
    if(o->base.held&~ML_R)red_musou.buffered=0;
    else if((edge&PAD_R)&&o->base.held==ML_R&&frame>=MUSOU_RED_BUFFER_FRAME)
        red_musou.buffered=1;
    if(!red_musou.hit||!red_musou.buffered||frame<MUSOU_RED_CANCEL_FRAME||!world.rank_paid)
        return (WDecision){0};
    WDecision d=ascendance_musou_start(a,o);
    if(d.kind==W_ENTER){
        if(!musou_entry_slot(d.slot))d.blend=7;
        log_event("ascendance_musou_red",(u32)(uptr)a,(u32)frame,o->base.held,d.slot);
    }
    return d;
}
#endif
static WDecision ascendance_double_start(void *a,const WObservation *o,unsigned enhanced)
{
    /* The source accepts a camera-relative direction strictly above 0.2. */
    unsigned step=o->valor_style?o->base.magnitude>=50:o->base.magnitude*5>128;
    unsigned slot=DOUBLE_DRAW_BASE+enhanced+2*step;
    if(!ascendance_double_resource(a,slot))return (WDecision){0};
    WDecision d=o->valor_style?w_valor_musou_enter(&world,o,W_SMALL):w_radiance_enter(&world,o,W_SMALL);
    if(d.kind==W_ENTER){
        ascendance.double_cut=1;ascendance.double_credited=0;
        ascendance.double_travel_frame=step?-1:0;ascendance.double_step=step;
        if(step)world.heading=d.heading=o->base.magnitude>=50?o->base.input_heading:stick_world_heading(a);
        world.slot=d.slot=slot;
        d.motion_contract=1;d.start=0;d.speed=step&&!o->valor_style?1.50f:1.f;d.blend=3;
        log_event("ascendance_double_start",(u32)(uptr)a,enhanced,step,d.heading);
    }
    return d;
}

static WDecision ascendance_musou_command(void *a,WObservation *o,unsigned raw,unsigned edge)
{
    if(!o->alive||!o->drawn||!o->resources_ready||o->state!=16||
       o->base.native_action!=w_action(world.move))return (WDecision){0};
    unsigned bound=o->base.motion==0x500+world.slot;
    float frame=o->base.animation_frame;
    if(!musou.phase){
        if(ascendance.remaining<=0||ascendance.radiance!=RADIANCE_FOLLOW||!radiance_pursuit.rewarded||
           world.move!=W_SMALL||!bound||!o->grounded||
           (radiance_pursuit.independent?(world.slot!=PURSUIT_SECOND_SLOT||frame<PURSUIT_LINK_FRAME):(frame<37||frame>=70))||
           o->base.held!=ML_R)return (WDecision){0};
        unsigned from_second=radiance_pursuit.independent;
        WDecision d=ascendance_musou_start(a,o);
        if(from_second&&(d.kind==W_ENTER||d.kind==W_MOTION)&&musou_entry_slot(d.slot))
            pursuit_musou_bridge_begin(a);
        return d;
    }
    if(!o->grounded){
        WDecision d=w_leave(&world);d.kind=W_ABORT;
        return d;
    }
    if(musou.phase==MUSOU_SEAT&&bound){
        ascendance_musou_burst(a,frame);
        /* Original insertion marker is 58. Its input grace is .12 seconds. */
        const float grace=.12f*60;
        if(musou.seat_input_sample!=o->base.sample_sequence){
            musou.seat_input_sample=o->base.sample_sequence;
            if(o->base.simulation_delta>0)musou.seat_input_buffer-=o->base.simulation_delta;
            if(musou.seat_input_buffer<0)musou.seat_input_buffer=0;
        }
        unsigned keys=o->base.held;
        if(musou.demo_route){
            if(!window108[0]||frame+1.f<(float)window108[0]*.01f)
                for(unsigned n=0;n<12;++n)window108[n]=0;
            window108[0]=(unsigned)(frame*100.f+.5f);
            window108[11]=(unsigned)(o->base.simulation_delta*10000.f+.5f);
            if(edge&(PAD_X|PAD_R|0x6000)){
                window108[1]=window108[0];window108[2]=keys;window108[3]=edge;
            }
            if(frame>=58){window108[4]=keys;window108[5]=(unsigned)(musou.seat_input_buffer*100.f);}
        }
        /* Dodge requires a new press at or after insertion; it never uses
         * the attack buffer. A prior held dodge is consumed across the handoff. */
        if(frame>=58&&keys==ML_B&&(edge&0x4000)&&!(raw&PAD_BOOST)){
            WDecision d=w_leave(&world);d.kind=W_ROLL;d.sheathed_roll=1;
            d.heading=o->base.magnitude>=50?o->base.input_heading:o->base.heading;
            window108[8]=4;window108[9]=window108[0];
            log_event("ascendance_musou_seat_b",(u32)(uptr)a,(u32)frame,d.heading,0);
            log_event("ascendance_musou_end",(u32)(uptr)a,musou.cycles,musou.hits,0);
            musou=(__typeof__(musou)){0};
            return d;
        }
        unsigned fresh_x=keys==ML_X&&(edge&PAD_X);
        unsigned fresh_r=keys==ML_R&&(edge&PAD_R);
        unsigned fresh_a=keys==ML_A&&(edge&0x2000);
        if((keys&&keys!=ML_X&&keys!=ML_R&&keys!=ML_A)||(raw&PAD_BOOST)){
            musou.seat_input_buffer=0;
        }else if((fresh_x||fresh_r||fresh_a)&&frame>=58-grace*(musou.demo_route?1.46f:1.f)){
            window108[6]=window108[0];window108[7]=keys;
            musou.seat_key=keys;
            musou.seat_input_buffer=grace;
        }
        if(frame>=58&&musou.seat_input_buffer>0){
            unsigned spirit=musou.seat_key==ML_R;
            unsigned secondary=musou.seat_key==ML_A;
            WDecision d=secondary?ascendance_double_start(a,o,0):w_radiance_enter(&world,o,spirit?W_BIG:W_SMALL);
            if(d.kind==W_ENTER){
                if(!secondary){d.motion_contract=1;d.start=0;d.speed=1;d.blend=spirit?6:7;}
                if(spirit){
                    /* The insertion has completed, just as for a fresh stance Iai. */
                    ascendance.sheathe=ascendance.remaining>0;
                    ascendance.ready_frames=0;
                }
                window108[8]=secondary?3:spirit?2:1;window108[9]=window108[0];window108[10]=d.slot;
                log_event(secondary?"ascendance_musou_seat_a":spirit?"ascendance_musou_seat_r":"ascendance_musou_seat_x",(u32)(uptr)a,(u32)frame,d.slot,0);
                log_event("ascendance_musou_end",(u32)(uptr)a,musou.cycles,musou.hits,0);
                musou=(__typeof__(musou)){0};
            }
            if(d.kind!=W_KEEP)return d;
            musou.seat_input_buffer=0;
        }
    }
    if(musou.valor&&(musou.phase==MUSOU_ENTRY||musou.phase==MUSOU_FLURRY)){
        float dt=o->base.simulation_delta;
        float step=dt>0&&dt<=4&&o->base.magnitude>=50?
            o->base.magnitude*(6.f/128.f)*dt:0.f;
        unsigned yaw=o->base.input_heading;
        musou.step_x=step*world_sin(yaw);
        musou.step_z=step*world_sin(yaw+16384);
    }
    if(musou.phase==MUSOU_ENTRY){
        if(bound&&(frame>=MUSOU_ENTRY_END||o->base.motion_finished))
            return ascendance_musou_motion(o,MUSOU_FLURRY,W_SMALL);
    }else if(musou.phase==MUSOU_FLURRY){
        if(bound&&musou_spin_slot(world.slot)&&frame>=11&&musou.cycles<5&&musou.burst_level<=musou.cycles)
            musou.burst_level=musou.cycles+1;
        if(musou_spin_slot(world.slot)&&musou.spin_sample!=o->base.sample_sequence){
            musou.spin_sample=o->base.sample_sequence;
            float dt=o->base.simulation_delta;
            if(dt>6)dt=6;
            if(dt>0){
                /* Approximate the original 55 ms exponential input filter. */
                float t=dt/(60*.055f);
                float ease=1-1/(1+t*(1+t*(.5f+t*(1.f/6+t/24))));
                float strength=o->base.magnitude>=50?w_scale_integer(o->base.magnitude,1.f/128.f):0;
                unsigned yaw=o->base.input_heading;
                musou.spin_x+=(strength*world_sin(yaw)-musou.spin_x)*ease;
                musou.spin_z+=(strength*world_sin(yaw+16384)-musou.spin_z)*ease;
            }
        }
        /* Only the active flurry takes either attack. A fresh evade
         * commits the next normal stroke exit even if attack stays held. */
        if(!musou.valor&&bound&&(edge&PAD_B)&&(o->base.held&ML_B))
            musou.finish_requested=1;
        if(o->base.held&(musou.valor?ML_R:(ML_R|ML_X))){
            musou.sustain_frames=MUSOU_SUSTAIN_FRAMES;
        }else if(musou.sustain_sample!=o->base.sample_sequence&&o->base.simulation_delta>0){
            musou.sustain_frames-=o->base.simulation_delta;
            if(musou.sustain_frames<0)musou.sustain_frames=0;
        }
        musou.sustain_sample=o->base.sample_sequence;
        const MusouStroke *clip=musou_clip(0x500+world.slot);
        float end=clip?(float)(clip->frames-3):38;
        /* Cut one recovery sample on short joins, never trim a hit. */
        if(musou.demo_route&&clip&&musou_path_slot(world.slot)&&musou.stroke!=9&&musou.stroke!=12)
            end=14.f;
        if(bound&&(frame>=end||(clip&&o->base.motion_finished))){
            unsigned limit=MUSOU_STROKE_COUNT+(musou.opening_path&&!musou.demo_route?12:0);
            unsigned capped=clip?musou.stroke>=limit:musou.cycles>=MUSOU_LEGACY_CYCLES;
            if(musou.finish_requested||ascendance.remaining<=0||musou.sustain_frames<=0||capped)return ascendance_musou_dash(a,o);
            if(clip){
                ++musou.stroke;
                if((musou.stroke==3||musou.stroke==7||musou.stroke==12||musou.stroke==17)&&!musou.opening_path)++musou.stroke;
            }
            return ascendance_musou_motion(o,MUSOU_FLURRY,W_SMALL);
        }
    }else if(musou.phase==MUSOU_DASH&&musou.valor&&bound&&world.slot==VALOR_MUSOU_DASH_SLOT){
        if(frame>=VALOR_MUSOU_DASH_CHAIN&&o->base.held==ML_R&&(edge&PAD_R))
            ascendance.valor_follow_key=ML_R;
        if(frame>=VALOR_MUSOU_DASH_END||o->base.motion_finished){
            log_event("valor_musou_end",(u32)(uptr)a,musou.stroke,ascendance.valor_follow_key,(u32)frame);
            return ascendance_valor_finish(o,0);
        }
    }else if(musou.phase==MUSOU_DASH&&bound&&(frame>=(world.slot>=33&&world.slot<=39?32:43)||o->base.motion_finished))
        return ascendance_musou_return(a,o);
    else if(bound&&((musou.phase==MUSOU_CUT&&(frame>=(world.slot==40?32:39)||o->base.motion_finished))||
                    (musou.phase==MUSOU_SEAT&&(frame>=59||o->base.motion_finished)))){
        if(musou.valor){
            ascendance_musou_burst(a,58);
            log_event("valor_musou_end",(u32)(uptr)a,musou.stroke,ascendance.valor_follow_key,(u32)frame);
            return ascendance_valor_finish(o,0);
        }
        unsigned seated=musou.phase==MUSOU_SEAT;
        if(!seated&&world.slot==40){
            const void *res=(const void *)(uptr)word(a,0xf18);
            const void *bank=res?(const void *)(uptr)word(res,0x64):0;
            const void *desc=bank&&41<u16(bank,6)?(const void *)(uptr)word(bank,8+4*41):0;
            if(desc&&word(desc,8)==62){
                WDecision seat=ascendance_musou_motion(o,MUSOU_SEAT,W_SMALL);
                if(seat.kind==W_MOTION||seat.kind==W_ENTER){
                    world.slot=seat.slot=41;seat.blend=0;
                    if(musou.demo_route)seat.speed=1.46f;
                    world.heading=seat.heading=musou.return_heading;
                    log_event("ascendance_dash_home",(u32)(uptr)a,word(a,0x40),word(a,0x48),seat.heading);
                }
                return seat;
            }
        }
        WDecision d=w_radiance_enter(&world,o,W_SHEATHE);
        if(d.kind==W_ENTER){
            ascendance.musou_sheathe_r=o->base.held&ML_R;
            if(seated)world.consumed|=o->base.held&ML_B;
            d.motion_contract=1;d.blend=seated?6:9;d.start=seated?80:0;d.speed=1;
            if(seated){
                const void *res=(const void *)(uptr)word(a,0xf18);
                const void *bank=res?(const void *)(uptr)word(res,0x64):0;
                const void *desc=bank&&32<u16(bank,6)?(const void *)(uptr)word(bank,8+4*32):0;
                if(desc&&word(desc,8)==179){world.slot=d.slot=32;d.blend=0;}
            }
            world.heading=d.heading=seated?musou.dash_heading:musou.return_heading;
            if(!seated)log_event("ascendance_dash_home",(u32)(uptr)a,word(a,0x40),word(a,0x48),d.heading);
            log_event("ascendance_musou_end",(u32)(uptr)ascendance.actor,musou.cycles,musou.hits,0);
        }
        return d;
    }
    if(musou.valor&&musou.phase==MUSOU_CUT&&frame>=24&&o->base.held==ML_R&&(edge&PAD_R))
        ascendance.valor_follow_key=ML_R;
    /* The reused Iai actions supply animation and collision. Do not
     * consume ordinary Iai follow-ups or award their spirit regeneration. */
    o->base.held=0;o->contact=0;
    return (WDecision){0};
}

static unsigned ascendance_walk_available(void *a)
{
    const void *resource=(const void *)(uptr)word(a,0xf04+5*4);
    const void *bank=resource?(const void *)(uptr)word(resource,0x64):0;
    return bank&&word(bank,0)==0x00544d4c&&u16(bank,6)>RADIANCE_WALK_SLOT&&
        word(bank,8+4*RADIANCE_WALK_SLOT);
}

static float ascendance_walk_rate(void)
{
    float rate=1.35f*ascendance.walk_speed/RADIANCE_WALK_UNITS_PER_TICK;
    return rate>.45f?rate:.45f;
}

static void ascendance_walk_bind(void *a,WObservation *o,unsigned slot,float start,float blend)
{
    float rate=1;
    if(start<RADIANCE_HOLD_FRAME)rate=RADIANCE_ENTRY_SPEED;
    else if(slot==RADIANCE_WALK_SLOT)rate=ascendance_walk_rate();
    unsigned previous=world.slot;
    if((start<3.f&&slot==79&&active_radiance_grip(a)==10)||(start>=80.f&&(slot==79||slot==230)&&(active_radiance_grip(a)==10||active_radiance_grip(a)==13)))
        entry140(a,slot,blend>0?blend+2.f:0,start,rate);
    else original_layer(a,0,5000+slot,blend>0?0x81:0,blend,start,rate);
    if(u16(a,MOTION)!=0x500+slot)return;
    world.slot=slot;
    o->base.motion=u16(a,MOTION);
    o->base.animation_frame=real(a,FRAME);
    o->base.motion_finished=0;
    if(previous!=slot)log_event("ascendance_walk", (u32)(uptr)a,slot,world.heading,(u32)(ascendance.walk_speed*100));
}

static unsigned stop93;
static void ascendance_walk_tick(void *a,WObservation *o,float frames,float stance_frame)
{
    unsigned walking=world.slot==RADIANCE_WALK_SLOT;
    /* The composite walk clip mirrors the sheathe entry up to the stance frame,
     * so an entry rebind must continue at the current entry frame instead of
     * jumping to the finished stance. */
    if(!(stance_frame>=0))stance_frame=RADIANCE_HOLD_FRAME;
    if(stance_frame>RADIANCE_HOLD_FRAME)stance_frame=RADIANCE_HOLD_FRAME;
    unsigned magnitude=o->base.magnitude;
    ascendance.walk_intent=magnitude>=(ascendance.walk_intent?43:50);
    /* cBoostAction keeps IsStop until the next entry. A later direction
     * still steers the actor but cannot restore a walking release. */
    if(!ascendance.walk_intent)stop93=1;
    float target=0;
    if(ascendance.walk_intent){
        int delta=ml_heading_delta(o->base.input_heading,world.heading);
        int limit=(int)(1390.f*frames);
        if(delta>limit)delta=limit;
        if(delta< -limit)delta= -limit;
        world.heading=(world.heading+delta)&65535;
        put(a,HEADING,world.heading);
        put(a,TARGET,world.heading);
        o->base.heading=world.heading;

        int gap=ml_heading_delta(o->base.input_heading,world.heading);
        unsigned turn=gap<0?-gap:gap;
        /* Ease from a shuffle to a full stride as the hips face the new direction. */
        float aligned=(16384.f-turn)/10923.f;
        if(aligned<0)aligned=0;
        if(aligned>1)aligned=1;
        aligned=aligned*aligned*(3-2*aligned);
        target=RADIANCE_WALK_UNITS_PER_TICK*w_scale_integer(magnitude,1.f/128.f)*(.24f+.76f*aligned);
    }
    float speed=ascendance.walk_speed, change=.7523f*frames;
    if(target>speed+change)speed+=change;
    else if(target<speed-change)speed-=change;
    else speed=target;
    ascendance.walk_speed=speed;
    if(!walking&&speed>0)
        ascendance_walk_bind(a,o,RADIANCE_WALK_SLOT,stance_frame,8);
    else if(walking&&speed<=0)
        ascendance_walk_bind(a,o,RADIANCE_HOLD_SLOT,stance_frame,8);
    else if(walking&&o->base.animation_frame>=RADIANCE_HOLD_FRAME+RADIANCE_STRIDE_FRAMES){
        float phase=o->base.animation_frame-RADIANCE_STRIDE_FRAMES;
        ascendance_walk_bind(a,o,RADIANCE_WALK_SLOT,phase,0);
    }
}

static void ascendance_walk_floor(void *a)
{
    if(ascendance.radiance!=RADIANCE_HOLD||!ascendance_owner(a)||
       !world_bound||world_bound_actor!=(u32)(uptr)a||world.move!=W_SHEATHE||
       u16(a,STATE)!=16||u16(a,ACTION)!=w_action(W_SHEATHE)||
       u16(a,MOTION)!=0x500+world.slot||(word(a,AIR)&0x400))return;
    if(world.slot!=RADIANCE_WALK_SLOT&&
       (world.slot!=RADIANCE_HOLD_SLOT||real(a,FRAME)<RADIANCE_HOLD_FRAME))return;
    float frames=real(a,0x1c);
    if(!(frames>0&&frames<=4))return;
    /* Drop the old pose's root contribution when the walk blend finishes. */
    float step=world.slot==RADIANCE_WALK_SLOT?frames*ascendance.walk_speed:0;
    float side=0.f;
    float f=real(a,FRAME);
    if(actor140==a&&id140==10&&active_radiance_grip(a)==10&&world.slot==79&&ascendance.walk_intent&&f>=0.f&&f<78.f){
        float last=f-frames*RADIANCE_ENTRY_SPEED;
        if(last<0)last=0;
        unsigned i=(unsigned)f,j=(unsigned)last;
        float weight=1.f-enhanced_sheathe_ease(f,64,78);
        for(unsigned k=0;k<2;k++){
            float v=path140[0][i][k]+(f-i)*(path140[0][i+1][k]-path140[0][i][k]);
            float u=path140[0][j][k]+(last-j)*(path140[0][j+1][k]-path140[0][j][k]);
            if(k)step+=weight*(v-u-step);
            else side=weight*(v-u);
        }
        diag140[5]++;
    }
    set_real(a,0x40,real(a,0x1000)+step*world_sin(world.heading)+side*world_sin(world.heading+16384));
    set_real(a,0x48,real(a,0x1008)+step*world_sin(world.heading+16384)-side*world_sin(world.heading));
    ((void (*)(void *))(main_base+0x53a9fc))(a);
}

#if ML_WILDS_MOVES
static struct {
    unsigned actor,epoch,last_sample,applied,brake_sample,loop_seen;
    float vx,vz,brake_age;
} release_run_join;

enum { RELEASE_RUN_NONE, RELEASE_RUN_START, RELEASE_RUN_JOIN,
       RELEASE_RUN_STEADY, RELEASE_RUN_BRAKE, RELEASE_RUN_SETTLE };

static unsigned release_run_stage(void *a)
{
    if(release_run_join.actor!=(u32)(uptr)a)return RELEASE_RUN_NONE;
    if(release_run_join.epoch!=byte(a,AREA)||u16(a,STATE)!=2||
       (word(a,AIR)&0x400)){
        release_run_join.actor=0;return RELEASE_RUN_NONE;
    }
    unsigned action=u16(a,ACTION),motion=u16(a,MOTION),stick=u16(a,0x1410);
    unsigned moving=stick>=50&&stick<=128;
    if(action==4&&motion==42&&moving)return RELEASE_RUN_START;
    if(action==5&&motion==4){
        if(real(a,FRAME)<13.f&&moving&&release_run_join.last_sample)
            return RELEASE_RUN_JOIN;
        release_run_join.loop_seen=1;
        return RELEASE_RUN_STEADY;
    }
    if(action==3&&motion==30&&!moving&&release_run_join.loop_seen){
        if(real(a,FRAME)<.05f&&sample_sequence-release_run_join.last_sample<=4&&
           (!release_run_join.brake_sample||release_run_join.brake_sample==sample_sequence))
            return RELEASE_RUN_BRAKE;
        if(release_run_join.brake_sample&&release_run_join.brake_age<11.f)
            return RELEASE_RUN_SETTLE;
    }
    release_run_join.actor=0;
    return RELEASE_RUN_NONE;
}
static void release_run_before_wall(void *a)
{
    float frame=real(a,FRAME),dt=real(a,0x1c);
    if(!(frame>=8.f&&frame<13.f&&dt>0&&dt<=2)||release_run_join.applied==sample_sequence)return;
    release_run_join.applied=sample_sequence;
    unsigned yaw=u16(a,HEADING);
    float sx=world_sin(yaw),sz=world_sin(yaw+16384);
    float carry=(release_run_join.vx*sx+release_run_join.vz*sz)*dt;
    if(!(carry>0&&carry<12.f))return;
    float x=real(a,0x1000),z=real(a,0x1008);
    float dx=real(a,0x40)-x,dz=real(a,0x48)-z;
    if(frame>8.05f&&dx*sx+dz*sz<=0)return;
    /* The loop bind contributes no root delta. Carry the last accepted
     * start step into the new clip and rejoin the native stride by F13. */
    float t=(frame-8.f)/5.f;
    t=t*t*(3.f-2.f*t);
    set_real(a,0x40,x+(1.f-t)*carry*sx+t*dx);
    set_real(a,0x48,z+(1.f-t)*carry*sz+t*dz);
    ((void (*)(void *))(main_base+0x53a9fc))(a);
}
static void release_brake_before_wall(void *a)
{
    release_run_join.brake_sample=sample_sequence;
    release_run_join.applied=sample_sequence;
    float dt=real(a,0x1c);
    if(!(dt>0&&dt<=2))return;
    float x=real(a,0x1000),z=real(a,0x1008);
    float dx=real(a,0x40)-x,dz=real(a,0x48)-z;
    float length=att_sqrt(dx*dx+dz*dz);
    if(!(length>.01f))return;
    /* Bound the first brake request by the last accepted running pace.
     * Project that pace onto the native brake direction before wall contact. */
    float limit=(release_run_join.vx*dx+release_run_join.vz*dz)*dt/length;
    if(limit<0)limit=0;
    if(length<=limit)return;
    float weight=limit/length;
    set_real(a,0x40,x+weight*dx);
    set_real(a,0x48,z+weight*dz);
    ((void (*)(void *))(main_base+0x53a9fc))(a);
}
static void release_brake_settle(void *a)
{
    float dt=real(a,0x1c);
    if(!(dt>0&&dt<=2)||release_run_join.applied==sample_sequence)return;
    release_run_join.applied=sample_sequence;
    release_run_join.brake_age+=dt;
    float age=release_run_join.brake_age;
    if(!(age>4.f&&age<11.f))return;
    /* Redistribute the movement around the final frozen F0 sample.
     * At unit updates these offsets sum to zero. Native frames still advance normally. */
    static const float offsets[]={0,.10f,1.45f,.25f,-.75f,-.75f,-.30f,0};
    unsigned index=(unsigned)(age-4.f);
    float fraction=age-4.f-index;
    float adjustment=(offsets[index]+(offsets[index+1]-offsets[index])*fraction)*dt;
    float x=real(a,0x1000),z=real(a,0x1008);
    float dx=real(a,0x40)-x,dz=real(a,0x48)-z;
    float length=att_sqrt(dx*dx+dz*dz),direction_length=length;
    if(length<.01f){
        if(adjustment<=0)return;
        dx=release_run_join.vx;dz=release_run_join.vz;
        direction_length=att_sqrt(dx*dx+dz*dz);
        if(direction_length<.01f)return;
    }
    float next=length+adjustment;
    if(next<0)next=0;
    set_real(a,0x40,x+dx*next/direction_length);
    set_real(a,0x48,z+dz*next/direction_length);
    ((void (*)(void *))(main_base+0x53a9fc))(a);
}
static void release_run_after_wall(void *a)
{
    float dt=real(a,0x1c);
    if(!(dt>0&&dt<=2)||release_run_join.last_sample==sample_sequence)return;
    release_run_join.last_sample=sample_sequence;
    release_run_join.vx=(real(a,0x40)-real(a,0x1000))/dt;
    release_run_join.vz=(real(a,0x48)-real(a,0x1008))/dt;
}
#endif

#if ML_WILDS_MOVES
static struct {
    void *actor;
    unsigned area,entry_sample,last_sample;
    float age,carry_x,carry_z;
} slide_third;

static float slide_third_carry_fraction(float age)
{
    static const float fractions[]={0,.32f,.62f,.84f,1};
    if(age>=4)return 1;
    unsigned index=(unsigned)age;
    return fractions[index]+(age-index)*(fractions[index+1]-fractions[index]);
}

static void slide_third_before_wall(void *a)
{
    if(slide_third.actor!=a)return;
    if(slide_third.area!=byte(a,AREA)||(word(a,AIR)&0x400)){
        slide_third.actor=0;
        return;
    }
    unsigned motion=u16(a,MOTION);
    if(!slide_third.last_sample&&sample_sequence-slide_third.entry_sample<=4&&
       (motion==0x555||motion==0x556))return;
    if(u16(a,STATE)!=16||u16(a,ACTION)!=26||motion!=0x56c||real(a,FRAME)>.05f){
        slide_third.actor=0;
        return;
    }
    float dt=real(a,0x1c);
    if(!(dt>0&&dt<=2)||slide_third.last_sample==sample_sequence)return;
    float x=real(a,0x40),z=real(a,0x48),dx,dz;
    if(!slide_third.last_sample){
        float vx=x-real(a,0x1000),vz=z-real(a,0x1008);
        if(vx*vx+vz*vz<4){
            slide_third.actor=0;
            return;
        }
        /* The bind update submits the last sliding step at full size.
         * Ease part of it into the following frozen startup samples. */
        slide_third.carry_x=.43f*vx;
        slide_third.carry_z=.43f*vz;
        dx=-slide_third.carry_x;
        dz=-slide_third.carry_z;
    }else{
        float end=slide_third.age+dt;
        float delta=slide_third_carry_fraction(end)-slide_third_carry_fraction(slide_third.age);
        dx=delta*slide_third.carry_x;
        dz=delta*slide_third.carry_z;
        slide_third.age=end;
        if(end>=4)slide_third.actor=0;
    }
    slide_third.last_sample=sample_sequence;
    set_real(a,0x40,x+dx);
    set_real(a,0x48,z+dz);
    ((void (*)(void *))(main_base+0x53a9fc))(a);
    log_event("slide_third_carry",sample_sequence,word(&slide_third.age,0),word(&dx,0),word(&dz,0));
}
#endif

#if ML_WILDS_MOVES
static struct {
    void *actor;
    unsigned area,sample,active,last_sample;
    float vx,vz;
} round_walk;

static unsigned round_walk_before_wall(void *a)
{
    if(round_walk.actor!=a||!round_walk.active)return 0;
    unsigned stick=u16(a,0x1410);
    if(round_walk.area!=byte(a,AREA)||u16(a,STATE)!=2||u16(a,ACTION)!=1||
       u16(a,MOTION)!=3||real(a,FRAME)>.05f||stick<50||stick>128||(word(a,AIR)&0x400)){
        round_walk.actor=0;
        return 0;
    }
    float dt=real(a,0x1c);
    if(!(dt>0&&dt<=2)||round_walk.last_sample==sample_sequence)return 0;
    float x=real(a,0x1000),z=real(a,0x1008);
    float dx=real(a,0x40)-x,dz=real(a,0x48)-z;
    if(real(a,0x4f4)<=.01f&&real(a,0x4fc)>.05f&&dx*dx+dz*dz<.01f){
        /* The frozen walk clock starts advancing one update after the
         * stock blend runs out. Carry the last accepted walking velocity
         * through that update before native wall and floor resolution. */
        if(round_walk.vx*round_walk.vx+round_walk.vz*round_walk.vz>=1){
            set_real(a,0x40,x+dt*round_walk.vx);
            set_real(a,0x48,z+dt*round_walk.vz);
            ((void (*)(void *))(main_base+0x53a9fc))(a);
            log_event("round_walk_carry",sample_sequence,word(&round_walk.vx,0),word(&round_walk.vz,0),0);
        }
        round_walk.actor=0;
        return 0;
    }
    return 1;
}

static void round_walk_after_wall(void *a)
{
    float dt=real(a,0x1c);
    round_walk.last_sample=sample_sequence;
    round_walk.vx=(real(a,0x40)-real(a,0x1000))/dt;
    round_walk.vz=(real(a,0x48)-real(a,0x1008))/dt;
}
#endif

/* Submit controlled root travel before the native wall and floor solvers. */
static void leftStep199(void *);
static NativeCall ascendance_original_wall;
static u32 ascendance_wall(void *a,u32 b,u32 c,u32 d)
{
    if(ascendance_dash_floor(a,1))
        ((void (*)(void *))(main_base+0x53a9fc))(a);
    float chase_step=ascendance_pursuit_floor(a,1);
    ascendance_walk_floor(a);
    ascendance_flash_floor(a);
#if ML_WILDS_MOVES
    leftStep199(a);
    slide_third_before_wall(a);
    unsigned round_walking=round_walk_before_wall(a);
    unsigned release_stage=release_run_stage(a);
    if(release_stage==RELEASE_RUN_JOIN)release_run_before_wall(a);
    if(release_stage==RELEASE_RUN_BRAKE)release_brake_before_wall(a);
    if(release_stage==RELEASE_RUN_SETTLE)release_brake_settle(a);
#endif
    float x=real(a,0x40),z=real(a,0x48);
    u32 result=ascendance_original_wall(a,b,c,d);
#if ML_WILDS_MOVES
    if(round_walking)round_walk_after_wall(a);
    if(release_stage==RELEASE_RUN_START||release_stage==RELEASE_RUN_STEADY)
        release_run_after_wall(a);
#endif
    if(chase_step>0&&world.slot==PURSUIT_RUN_SLOT){
        /* Only count progress lost in the wall solver, before body contact. */
        float advance=(x-real(a,0x40))*world_sin(world.heading)+
            (z-real(a,0x48))*world_sin(world.heading+16384);
        if(radiance_pursuit.speed>=2&&advance>=.75f*chase_step)
            radiance_pursuit.wall_stall_frames+=real(a,0x1c);
        else radiance_pursuit.wall_stall_frames=0;
    }
    return result;
}

static unsigned stance23_id;
/* Entry intent is independent of later locomotion and flash selection. */
volatile unsigned entry92[4];
static unsigned active_radiance_grip(void *a)
{
    if(ascendance.radiance!=RADIANCE_HOLD||world.move!=W_SHEATHE||
       !ascendance_owner(a)||!stance23_id||entry92[0]!=stance23_id)return 0;
    return entry92[2];
}
static WDecision ascendance_radiance_begin(void *a,const WObservation *o)
{
    WDecision d=w_radiance_enter(&world,o,W_SHEATHE);
    if(d.kind==W_ENTER){
        if(o->state==16||o->state==0x4000){
            d.motion_contract=1;d.blend=8;d.speed=1;
        }
        if(ascendance.remaining<=0){
            log_event("ascendance_start",(u32)(uptr)a,25,0,1);
        }
        ascendance_spend_reserve();
        ascendance.radiance=RADIANCE_HOLD;
        if(!++stance23_id)++stance23_id;
        stop93=o->base.magnitude<50;
        entry92[0]=stance23_id;entry92[1]=o->base.magnitude;
        entry92[2]=o->base.magnitude>=50?10u:13u;entry92[3]=0;
        radiance_latch=1;radiance_latch_age=0;radiance_resume_try=0;
        radiance_latch_hp=u16(a,HP)&0xffff;
        ascendance.radiance_entry_sample=o->base.sample_sequence;
        ascendance.radiance_entry_counter=0;
        ascendance.boost_toggle_pending=0;
        ascendance.flash_step_release=0;
        ascendance.radiance_hit=0;
        ascendance.flash_r_buffered=0;
        radiance_pursuit=(__typeof__(radiance_pursuit)){0};
        log_event("ascendance_radiance",(u32)(uptr)a,RADIANCE_INPUT,
            (o->state<<16)|o->base.native_action,(u32)(o->base.animation_frame*1000));
    }
    return d;
}

// Keep the input route, independent of the shared slot. The charge
// entry uses 515 in the reference. Both sampled sheath exits use 500.

static WDecision ascendance_flash_enter(void *a,const WObservation *o,unsigned stepping,unsigned from_hold)
{
    WDecision d=w_radiance_enter(&world,o,W_BIG);
    if(d.kind!=W_ENTER)return d;
    if(stepping){d.motion_contract=1;d.blend=9;d.start=0;d.speed=1;}
    if(ascendance_flash_resource(a)){
        world.slot=d.slot=RADIANCE_FLASH_SLOT;
        world.iai_focus_locked=1;
        d.motion_contract=1;d.blend=stepping?8:6;d.start=0;d.speed=1;
        ascendance.flash_travel=0;
        log_event("ascendance_flash_step",(u32)(uptr)a,word(a,0x40),word(a,0x48),world.heading);
    }
    world.counter_success=ascendance.radiance_entry_counter;
    ascendance.radiance_entry_counter=0;
    ascendance.flash_offset_owner=0;
    ++radiance_flash_id;
    body_chase99=0;
    fx95_open_id=0;
    release500_id=from_hold?radiance_flash_id:0;
    charge_lead52=!from_hold&&world.slot==RADIANCE_FLASH_SLOT?radiance_flash_id:0;
    if(charge_lead52&&!++stance23_id)++stance23_id;
    // The charge lead is independent of the stance stop flag.
    flash_profile_id=world.slot==RADIANCE_FLASH_SLOT?radiance_flash_id:0;
    flash_profile=from_hold&&stop93?15:12;
    flash22_trace[0]=flash_profile_id;
    flash22_trace[1]=flash_profile;
    flash22_trace[2]=from_hold?(stepping?2:1):3;
    flash22_trace[3]=flash22_trace[4]=flash22_trace[5]=0;
    ascendance.radiance=RADIANCE_RELEASE;
    return d;
}

static WDecision ascendance_radiance_command(void *a,WObservation *o,unsigned raw,unsigned edge,unsigned start)
{


    if(ascendance.musou_sheathe_r){
        if(world.move==W_SHEATHE&&(o->base.held&ML_R))o->base.held&=~ML_R;
        else ascendance.musou_sheathe_r=0;
    }
    if(ascendance_owner(a)&&ascendance.double_cut&&world.move==W_SMALL){
        if(o->state!=16||o->base.native_action!=w_action(W_SMALL)||o->base.motion!=0x500+world.slot)
            return (WDecision){0};
        if(!o->grounded||!o->alive||!o->resources_ready){
            WDecision d=w_leave(&world);d.kind=W_ABORT;return d;
        }
        unsigned keys=o->base.held;
        o->contact=0;
        o->base.held=0;
        if(world.slot==DOUBLE_DRAW_RETURN){
            /* Only a fresh single-key attack can replace a pending request.
             * Releasing the button keeps it until the stance accepts input. */
            if((keys&&keys!=ML_A&&keys!=ML_X&&keys!=ML_R)||(raw&PAD_BOOST))
                ascendance.resheathe_pending_key=0;
            else if((keys==ML_A&&(edge&0x2000))||(keys==ML_X&&(edge&PAD_X))||(keys==ML_R&&(edge&PAD_R)))
                ascendance.resheathe_pending_key=keys;
            /* The requested hold binds on the following update. The outgoing
             * layer still evaluates once, including its final insertion pose. */
            float evaluated=o->base.animation_frame;
            float delta=o->base.simulation_delta*real(a,0x50c);
            if(delta>0)evaluated+=delta;
            if(evaluated>=24.f-.0001f||o->base.motion_finished){
                WDecision d=w_radiance_enter(&world,o,W_SHEATHE);
                if(d.kind==W_ENTER){
                    d.motion_contract=1;d.start=80;d.blend=7;d.speed=1;
                    log_event("ascendance_double_seated",(u32)(uptr)a,(u32)(evaluated+.0001f),0,0);
                }
                return d;
            }
            return (WDecision){0};
        }
        if(o->base.animation_frame>=DOUBLE_DRAW_END+double_draw_offset(world.slot)||o->base.motion_finished){
            log_event("ascendance_double_home",world.slot,(u32)o->base.animation_frame,0,0);
            ascendance.double_travel_frame=ascendance.double_step?-1:0;
            WDecision d=ascendance_pursuit_motion(DOUBLE_DRAW_RETURN,0,3);
            d.speed=7.f/9.f;
            return d;
        }
        return (WDecision){0};
    }
    /* A press sampled on the displayed final return pose reaches the
     * command driver as the hold binds. Offer it once through the hold gate. */
    if(ascendance.resheathe_handoff&&w_iai_ready(&world,o)){
        ascendance.resheathe_handoff=0;
        /* Entry-period dodge presses expire on release. Only a new, single
         * dodge on the handoff sample belongs to the native hold. */
        if((o->base.held&ML_B)&&(!(edge&0x4000)||o->base.held!=ML_B||(raw&PAD_BOOST)))
            world.consumed|=ML_B;
        if(!(raw&PAD_BOOST)&&o->base.animation_frame<81&&
           ((o->base.held==ML_X&&(edge&PAD_X))||(o->base.held==ML_R&&(edge&PAD_R))))
            ascendance.resheathe_pending_key=o->base.held;
    }
    if(ascendance.resheathe_pending_key&&
       (world.move!=W_SHEATHE||(o->base.held&~ascendance.resheathe_pending_key)||(raw&PAD_BOOST)||
        !o->alive||!o->grounded||!o->resources_ready||
        (o->base.motion==0x500+world.slot&&o->base.animation_frame>92)))
        ascendance.resheathe_pending_key=0;
    unsigned fresh_a=(edge&0x2000)&&o->base.held==ML_A;
    if(ascendance_owner(a)&&!ascendance.radiance&&!musou.phase&&!(raw&PAD_BOOST)&&
       (ascendance.resheathe_pending_key||fresh_a)&&w_iai_ready(&world,o)){
        unsigned key=fresh_a?ML_A:ascendance.resheathe_pending_key;
        ascendance.resheathe_pending_key=0;
        if(key==ML_X||key==ML_R)return w_iai_attack(&world,o,key);
        WDecision d=ascendance_double_start(a,o,world.slot==MUSOU_RELAX_SLOT||(world.slot!=32&&ascendance.sheathe));
        if(d.kind!=W_KEEP)return d;
    }
    if(ascendance_owner(a)&&(musou.phase||ascendance.radiance==RADIANCE_FOLLOW)){
        WDecision d=ascendance_musou_command(a,o,raw,edge);
        if(d.kind!=W_KEEP||musou.phase||!radiance_pursuit.independent)return d;
        return ascendance_pursuit_cuts(a,o,edge);
    }
    if(ascendance_owner(a)&&(ascendance.radiance==RADIANCE_FLASH||ascendance.radiance==RADIANCE_CHASE))
        return ascendance_pursuit_command(a,o,raw,edge);
#if ML_WILDS_MOVES
    WDecision red=ascendance_red_musou_command(a,o,edge);
    if(red.kind!=W_KEEP)return red;
#endif
    unsigned keys=o->base.held;
    if(start==2){
        WDecision d=ascendance_flash_enter(a,o,0,0);
        if(d.kind==W_ENTER){
            unsigned reused=ascendance.remaining>0;
            if(!reused)ascendance_spend_reserve();
            ascendance.radiance_hit=ascendance.flash_r_buffered=ascendance.boost_toggle_pending=0;
            radiance_pursuit=(__typeof__(radiance_pursuit)){0};
            log_event("ascendance_charge_flash",(u32)(uptr)a,reused,ascendance.charge,(u32)ascendance.remaining);
        }
        return d;
    }
    if(start)return ascendance_radiance_begin(a,o);
    /* Terrain resume: a ledge or stair drop paused the native stance. Once the
     * hunter is back on the ground, re-enter the sheathe pose instead of
     * falling back to the ordinary drawn idle. */
    if(ascendance.radiance==RADIANCE_HOLD&&ascendance_owner(a)&&radiance_latch&&
       !o->valor_style&&world.move!=W_SHEATHE&&radiance_latch_age<120u&&
       (int16_t)u16(a,HP)>0&&o->alive&&o->grounded&&o->drawn&&o->resources_ready&&
       (o->state==1||o->state==2||o->state==16)&&o->base.native_action<=5&&
       o->base.simulation_delta>0&&radiance_resume_try<24u){
        ++radiance_resume_try;
        WDecision d=w_radiance_enter(&world,o,W_SHEATHE);
        if(d.kind==W_ENTER){
            radiance_resume_try=0;
            world.slot=d.slot=RADIANCE_HOLD_SLOT;
            d.motion_contract=1;d.start=RADIANCE_HOLD_FRAME;d.blend=8;d.speed=1;
            ascendance.flash_step_release=0;
            ascendance.radiance_entry_sample=o->base.sample_sequence;
            ascendance.radiance_entry_counter=0;
            log_event("ascendance_radiance_terrain",(u32)(uptr)a,o->state,
                o->base.native_action,(u32)radiance_latch_age);
        }
        return d;
    }
    /* Same resume for the special (boost) sheathe stance. Valour is included:
     * the boosted sheathe pose is this controller's on every style (only the
     * radiance phase belongs to the valour controller), so a ledged 强化纳刀
     * must come back instead of dropping to the drawn idle. */
    if(!ascendance.radiance&&ascendance.sheathe&&ascendance_owner(a)&&
       world.move!=W_SHEATHE&&radiance_latch_age<120u&&
       (int16_t)u16(a,HP)>0&&o->alive&&o->grounded&&o->drawn&&o->resources_ready&&
       (o->state==1||o->state==2||o->state==16)&&o->base.native_action<=5&&
       o->base.simulation_delta>0&&radiance_resume_try<24u&&ascendance_sheathe_resource(a)){
        ++radiance_resume_try;
        WDecision d=w_radiance_enter(&world,o,W_SHEATHE);
        if(d.kind==W_ENTER){
            radiance_resume_try=0;
            world.slot=d.slot=ENHANCED_SHEATHE_SLOT;
            d.motion_contract=1;d.start=ENHANCED_SHEATHE_FRAME;
            d.blend=ENHANCED_SHEATHE_BLEND;d.speed=1;
            log_event("ascendance_sheathe_terrain",(u32)(uptr)a,o->state,
                o->base.native_action,(u32)radiance_latch_age);
        }
        return d;
    }
    /* Plain special sheathe (R+B, no boost): same pose, no phase of its own. */
    if(!ascendance.radiance&&!ascendance.sheathe&&radiance_latch&&ascendance_owner(a)&&
       !o->valor_style&&world.move!=W_SHEATHE&&radiance_resume_try<24u&&
       (int16_t)u16(a,HP)>0&&o->alive&&o->grounded&&o->drawn&&o->resources_ready&&
       (o->state==1||o->state==2||o->state==16)&&o->base.native_action<=5&&
       o->base.simulation_delta>0){
        ++radiance_resume_try;
        WDecision d=w_radiance_enter(&world,o,W_SHEATHE);
        if(d.kind==W_ENTER){
            radiance_resume_try=0;
            world.slot=d.slot=RADIANCE_HOLD_SLOT;
            d.motion_contract=1;d.start=RADIANCE_HOLD_FRAME;d.blend=8;d.speed=1;
            log_event("ascendance_sheathe_resume",(u32)(uptr)a,o->state,
                o->base.native_action,0);
        }
        return d;
    }
    if(ascendance.radiance!=RADIANCE_HOLD||!ascendance_owner(a)||world.move!=W_SHEATHE)
        return (WDecision){0};
    if(!o->grounded||!o->alive||!o->resources_ready)return (WDecision){0};
    unsigned holding=raw&(PAD_X|PAD_A);
    unsigned ready=w_iai_ready(&world,o);
    if(ready&&ascendance.radiance_sample!=o->base.sample_sequence){
        ascendance.radiance_sample=o->base.sample_sequence;
        float frames=o->base.simulation_delta;
        if(!ascendance.flash_step_release&&holding&&frames>0&&frames<30){
            typedef void *(__attribute__((pcs("aapcs-vfp"))) *StaminaDelta)(void *,int,float);
            ((StaminaDelta)(main_base+0x2a3e50))(a,1,-2.5f*frames);
            if(ascendance.remaining>0&&real(a,RADIANCE_STAMINA)>0&&ascendance_walk_available(a))
                ascendance_walk_tick(a,o,frames<=4?frames:4,RADIANCE_HOLD_FRAME);
            else if(o->base.magnitude>=50){
                int limit=(int)(728.f*frames);
                int delta=ml_heading_delta(o->base.input_heading,world.heading);
                if(delta>limit)delta=limit;
                if(delta< -limit)delta= -limit;
                world.heading=(world.heading+delta)&65535;
                put(a,HEADING,world.heading);
                put(a,TARGET,world.heading);
                o->base.heading=world.heading;
            }
        }
    }
    /* Entry locomotion. The reference walks the hunter while the upper body
     * finishes the sheathe; the composite walk clip mirrors the entry poses up
     * to the stance frame, so the same gait controller can run during it. The
     * entry keeps the shipped 80/48 pacing (ascendance_frame_speed) so the upper
     * body still completes on its own timeline. */
    if(!ready&&o->base.animation_frame<RADIANCE_HOLD_FRAME&&
       ascendance.radiance_sample!=o->base.sample_sequence){
        ascendance.radiance_sample=o->base.sample_sequence;
        float frames=o->base.simulation_delta;
        if(!ascendance.flash_step_release&&holding&&frames>0&&frames<30&&
           ascendance_walk_available(a))
            ascendance_walk_tick(a,o,frames<=4?frames:4,o->base.animation_frame);
    }
    float stamina=real(a,RADIANCE_STAMINA);
    // Bank 520: a short press can leave 13 before its late crest.
    // Only change the stationary, grounded release. Retain the normal
    // stance guard for walking, terrain transitions and other actions.
    if(!ready&&!holding&&world.slot==RADIANCE_HOLD_SLOT&&!o->valor_style&&
       o->state==16&&o->drawn&&o->base.native_action==w_action(W_SHEATHE)&&
       o->base.motion==0x500+RADIANCE_HOLD_SLOT&&o->base.animation_frame>=56.5f&&
       o->base.animation_frame<RADIANCE_HOLD_FRAME&&o->base.simulation_delta>0&&
       !ascendance.flash_step_release&&radiance_step.actor!=a)
        ready=1;
    if(ready&&(!holding||ascendance.remaining<=0||stamina<=0||
               ascendance.flash_step_release)){
        /* Keep the bound stance through the last floor update of a short drop. */
        if(radiance_step.actor==a&&radiance_step.area==byte(a,AREA)){
            ascendance.flash_step_release=1;
            world.hold_seconds=0;
            o->base.held=0;
            return (WDecision){0};
        }
        ascendance.flash_step_release=0;
        unsigned stepping=world.slot==RADIANCE_WALK_SLOT;
        o->base.heading=world.heading;
        WDecision d=ascendance_flash_enter(a,o,stepping,1);
        if(d.kind==W_ENTER)
            log_event("ascendance_flash",(u32)(uptr)a,keys,stamina>0?(unsigned)stamina:0,world.heading);
        return d;
    }
    world.hold_seconds=0;
    o->base.held=0;
    return (WDecision){0};
}

static void ascendance_tick(void *a,const WObservation *o,unsigned raw,unsigned edge)
{
    const MLObservation *b=&o->base;
    unsigned area=byte(a,AREA);
    unsigned quest=ascendance_quest_data();
    unsigned town=ascendance_in_town();
    if(quest&&!town)ascendance_offset_quest(quest);
    if(!o->alive||!ascendance_style(a)||town){
        if(ascendance.actor==a)ascendance_rebind(0,0,0,0,0);
        ml_ascendance_gauge(0);
        return;
    }
    unsigned owned=ascendance.actor==a;
    if(!quest||!area||(!o->resources_ready&&
       !(owned&&quest==ascendance.quest&&area==ascendance.area)))area=255;
    if(!quest&&owned)quest=ascendance.quest;
    /* Loading and camp suspend the meter. A new combat area only resets move
     * state and target references, while the same quest keeps its progress. */
    if(!owned||ascendance.quest!=quest||ascendance.area!=area){
        ascendance_rebind(a,quest,area,b->sample_sequence,owned&&quest==ascendance.quest);
    }
    if(area==255){
        ml_ascendance_gauge(0);
        return;
    }
    resume72(a);
    recoil61_tick(a);
    ascendance_offset_tick();
    if(ascendance.sample!=b->sample_sequence){
        ascendance.sample=b->sample_sequence;
        if(b->simulation_delta>0&&b->simulation_delta<30) ascendance_hud_clock+=(unsigned)(b->simulation_delta*2.f+.5f);
        if(b->simulation_delta>0&&b->simulation_delta<30){
            unsigned hold=ascendance.radiance==RADIANCE_HOLD&&world.move==W_SHEATHE;
            unsigned chase=ascendance.radiance==RADIANCE_CHASE&&world.move==W_THRUST;
            /* The reference drains Boost during the entry and during the
             * planted brake, freezing only the completed stance and the
             * handoff/run approach. */
            unsigned froze=w_radiance_stance_timer_frozen(hold,w_iai_ready(&world,o))||
                w_radiance_chase_timer_frozen(chase,world.slot==PURSUIT_BRAKE_SLOT);
            unsigned paused=froze&&o->state==16&&b->native_action==w_action(world.move);
            paused|=ascendance_owner(a)&&w_radiance_follow_timer_frozen(&world,o,
                ascendance.radiance==RADIANCE_FOLLOW,radiance_pursuit.independent,ascendance.valor_flash);
            if(ascendance.remaining>0&&!paused){
                ascendance.remaining-=b->simulation_delta;
                if(ascendance.remaining<=0){
                    ascendance.remaining=0;
                    ++ascendance_hud_expiry;
                    if(!ascendance.counter_sheathe)ascendance.sheathe=0;
                    log_event("ascendance_end",(u32)(uptr)a,0,0,0);
                }
            }
            if(ascendance.remaining<=0&&ascendance.charge<BOOST_CAPACITY){
                ascendance.passive_frames+=b->simulation_delta;
                if(ascendance.passive_frames>=60){
                    ascendance.passive_frames-=60;
                    ++ascendance.charge;
                }
            }else ascendance.passive_frames=0;
            if(ascendance.sheathe&&world.slot!=32&&w_iai_ready(&world,o)){
                /* Keep the full opening frame available to the Iai input. */
                if(ascendance.ready_frames==0)ascendance.ready_frames=.001f;
                else ascendance.ready_frames+=b->simulation_delta;
                if(ascendance.ready_frames>=BOOST_SHEATHE_WINDOW){
                    ascendance.sheathe=0;
                    log_event("ascendance_sheathe_expire",(u32)(uptr)a,0,0,0);
                }
            }
        }
    }
    unsigned idle=!world.move&&(o->state==1||o->state==2)&&b->native_action<=5;
    unsigned sheathed=w_iai_ready(&world,o);
    /* Ignition during a native ordinary sheathe pays for Boost only.
     * Accept the entry phase as well as the ready phase. */
    unsigned ordinary_sheathe=world.move==W_SHEATHE&&world.slot==RADIANCE_HOLD_SLOT&&
        !ascendance.radiance&&world_bound&&world_bound_actor==(u32)(uptr)a&&
        o->state==16&&b->native_action==w_action(W_SHEATHE)&&
        b->motion==0x500+RADIANCE_HOLD_SLOT&&o->alive&&o->drawn;
    unsigned toggle_available=o->resources_ready&&o->grounded&&!b->held&&(!o->valor_style||(o->valor&&!o->drawn))&&
        (idle||(ordinary_sheathe&&ascendance.remaining<=0));
#if ML_SWAP_R_ZR
    /* A physical R hold used for sheathed movement must not ignite or end
     * Ascendance on release, even when the stick returns at the same time. */
    if(original_quest_input&&!o->drawn&&(b->magnitude>=50||w_uphill_run(o->state,b->native_action)))
        toggle_available=0;
#endif
    /* The boost key can lead the Radiance chord by several frames. Spend a
     * reserve for standalone ignition only after an unaccompanied release. */
    if(!toggle_available){
        ascendance.boost_toggle_pending=0;
    }else if(b->simulation_delta>0){
        if(edge&PAD_BOOST)ascendance.boost_toggle_pending=1;
        if(ascendance.boost_toggle_pending&&!(raw&PAD_BOOST)){
            ascendance.boost_toggle_pending=0;
            if(ascendance.remaining>0){
                unsigned refund=(unsigned)(ascendance.remaining*BOOST_COST/BOOST_DURATION+.5f);
                unsigned free=BOOST_CAPACITY-ascendance.charge;
                if(refund>free)refund=free;
                ascendance.charge+=refund;
                ascendance.remaining=0;
                log_event("ascendance_end",(u32)(uptr)a,1,refund,ascendance.charge);
            }else if(ascendance.charge>=BOOST_COST){
                ascendance_spend_reserve();
                log_event("ascendance_start",(u32)(uptr)a,25,ordinary_sheathe,ordinary_sheathe?(u32)b->animation_frame:0);
            }
        }
    }
    unsigned active=ascendance.remaining>0;
    unsigned remaining=active?(unsigned)((ascendance.remaining*100.f+BOOST_DURATION-1)/BOOST_DURATION):0;
    unsigned enhanced=ascendance.sheathe&&sheathed;
    unsigned radiance=ascendance.radiance==RADIANCE_HOLD;
    unsigned pursue=ascendance.radiance==RADIANCE_CHASE;
    unsigned ready=!o->valor_style&&active&&ascendance.radiance==RADIANCE_FOLLOW&&radiance_pursuit.rewarded;
#if ML_WILDS_MOVES
    ready|=!o->valor_style&&active&&o->rank==3&&o->grounded&&red_musou.hit&&ascendance_red_spin(a);
#endif
    float dx,dz;
    unsigned independent;
    ready|=ascendance_flash_link(a,o)&&o->base.animation_frame>=FLASH_MUSOU_BRANCH&&
        !ascendance_flash_chase_target(a,&dx,&dz,&independent);
    unsigned musou_hint=(musou.phase==MUSOU_FLURRY&&!musou.valor&&!musou.finish_requested)?3u:musou.phase?2u:ready;
    unsigned rt_prompt=(!o->valor_style||o->valor)&&ascendance.charge>=BOOST_COST&&ascendance_uses_trigger(a);
    ml_ascendance_art((active?(unsigned)(ascendance.remaining+.5f):0u)|((ascendance_hud_clock&0x1ffffu)<<11)|((ascendance_hud_expiry&15u)<<28));
    ml_ascendance_gauge(1|(active<<1)|(enhanced<<2)|(radiance<<3)|(pursue<<4)|
        (musou_hint<<5)|(rt_prompt<<7)|(remaining<<8)|(ascendance.charge<<16));
#if ML_RADIANCE_POSE_PROBE
    /* Probe mode 5: open the window here; the actual write happens from the
     * 0x93F200 post-rebuild hook so it is the last store before drawing. */
    radiance_pose_probe(a,radiance&&sheathed&&o->state==16&&!o->valor_style);
#endif
#if ML_RADIANCE_REBUILD_WATCH
    /* Read-only watch of the pose path; the probe also round-trips joint 12 of the
     * owner to see whether anything rewrites the record after the accessor read. */
    radiance_rebuild_watch_install(a);
#endif
#if ML_RADIANCE_POSE_WRITE
    /* Round45: store at accessor time to test whether the records feed the render. */
    radiance_pose_write_install(a);
#if ML_RADIANCE_UPPER_CAPTURE
    /* Phase B: let the game sample the clip; capture upper-body matrices while the
     * radiance stance is up so they can be baked into a replayable track. */
    radiance_upper_capture_arm(a,radiance&&sheathed&&o->state==16&&!o->valor_style);
#endif
#endif
#if ML_RADIANCE_UPPER_DRIVE
    radiance_upper_drive_install(a);
    radiance_upper_drive_set(a,radiance&&!o->valor_style);
#endif
}



