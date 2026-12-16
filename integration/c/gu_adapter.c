#include "moveset.h"
#if ML_ASCENDANCE_PROTOTYPE
#include "radiance_walk_data.h"
#include "enhanced_sheathe_data.h"
#include "radiance_flash_data.h"
#include "radiance_pursuit_data.h"
static float ascendance_pursuit_weapon_sample(float frame);
#if ML_WORLD_PRESENTATION && ML_RECOMP_RUNTIME == 1
static unsigned pursuit_recovery_confirmed(void *a);
#endif
static float ascendance_pursuit_handoff_sample(void);
#include "radiance_pursuit_rates.h"
#include "double_draw_data.h"
#include "double_draw_grips.h"
#include "dividing_stand_data.h"
#include "dividing_step_data.h"
#include "musou_flurry_data.h"
#if ML_ASCENDANCE_PROTOTYPE
#include "musou_entry_data.h"
#include "musou_path_data.h"
#include "musou_second_data.h"
#include "musou_third_data.h"
#include "musou_horizontal_data.h"
#include "musou_spin_data.h"
#include "musou_out_data.h"
#include "musou_return_data.h"
#include "musou_seat_data.h"
#include "musou_rest_data.h"
#include "musou_hold_data.h"
#include "musou_relax_data.h"
enum { MUSOU_RELAX_SLOT=30, MUSOU_HOLD_SLOT=31 };
static unsigned musou_stance_motion(unsigned motion){return motion==0x500+MUSOU_RELAX_SLOT||motion==0x500+MUSOU_HOLD_SLOT;}
#include "musou_group_two_data.h"
#include "musou_late_data.h"
#endif
#endif
#if ML_WORLD_COMBAT
#include "world_core.h"
#endif
#if ML_SWAP_R_ZR
#include "shoulder_swap.h"
static unsigned (*original_quest_input)(void *);
unsigned ml_shoulder_swap_installed(void){return original_quest_input!=0;}
#endif
typedef uint32_t u32;
typedef uintptr_t uptr;
typedef u32 (*NativeCall)(void *,u32,u32,u32);
typedef uptr (__attribute__((pcs("aapcs-vfp"))) *NativeLayer)(void *,u32,u32,u32,float,float,float);
typedef struct {void *address;u32 length;const void *bytes,*original;unsigned char enabled,pad[3];} PublicPatch;
typedef struct {void *target,*detour,*original,*context;void **cell;unsigned char has_context;} PublicHook;
_Static_assert(sizeof(PublicPatch)==20,"Forge ARM32 Patch ABI");
_Static_assert(sizeof(PublicHook)==24,"Forge ARM32 Hook ABI");
extern PublicPatch forge_patch_create(void *,const void *,u32,u32);
extern void forge_patch_enable(PublicPatch *);
extern void forge_patch_disable(PublicPatch *);
extern void forge_patch_destroy(PublicPatch *);
extern PublicHook forge_hook_create(void *,void *,void **);
extern void ml_startup_guard(u32,u32,u32);

static unsigned native_guard(u32 offset,u32 observed,u32 expected)
{
    if(observed==expected)return 1;
    ml_startup_guard(offset,observed,expected);
    return 0;
}

enum {VT=0x174cf64,STATE=0x2506,ACTION=0x250a,HEADING=0xfec,TARGET=0x14a0,
      FRAME=0x500,MOTION=0x4b4,AREA=0x1054,HP=0x13d6,DRAWN=0x2749,AIR=0x2514};
static uptr main_base;
static NativeCall original_weapon,original_common1,original_common2,original_request,virtual_request;
static NativeLayer original_layer;
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
static PublicPatch patches[6];
static NativeCall original_equipment;
#else
static PublicPatch patches[4];
#endif
static u32 patch_count,installed,submitting,update_depth,held,sample_sequence,pad_valid;
#if ML_WILDS_MOVES
static unsigned hunter_art_x_held;
enum { HUNTER_ART_CONTROL_TYPE=2, HUNTER_ART_INPUT_MASK=0xff00u };
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
static u32 valor_r_press_id,valor_r_down;
#endif
static u32 bind_generation;static void *bind_actor;
static MLState controller;
static u32 seen_actor;
static u32 seen_native=0xffffffffu,seen_motion=0xffffffffu;
static uint16_t u16(const void *p,u32 off){return *(const uint16_t *)((uptr)p+off);}
static u32 word(const void *p,u32 off){return *(const u32 *)((uptr)p+off);}
static float real(const void *p,u32 off){return *(const float *)((uptr)p+off);}
static void put(void *p,u32 off,u32 v){*(u32 *)((uptr)p+off)=v;}
static unsigned byte(const void *p,u32 off){return *(const unsigned char *)((uptr)p+off);}

static unsigned world_resource_path(const char *a,const char *b)
{
    for(unsigned i=0;i<64;++i){char c=a[i]=='\\'?'/':a[i];if(c!=b[i])return 0;if(!c)return 1;}
    return 0;
}
#if ML_TRACE_EVENTS
static u32 logs;
static void log_event(const char *name,u32 a,u32 x,u32 y,u32 z)
{
    if(logs>=12000)return;
    ++logs;
    char b[160];u32 n=0;const char *prefix="ML_REBUILD: ",*hex="0123456789ABCDEF";
    for(u32 i=0;prefix[i];++i)b[n++]=prefix[i];
    for(u32 i=0;name[i]&&n<100;++i)b[n++]=name[i];
    u32 values[]={a,x,y,z};
    for(u32 j=0;j<4;++j){b[n++]=' ';for(int bit=28;bit>=0;bit-=4)b[n++]=hex[(values[j]>>bit)&15];}
    b[n++]='\n';
    register const char *r0 __asm__("r0")=b;register u32 r1 __asm__("r1")=n;
    __asm__ volatile("svc #0x27":"+r"(r0),"+r"(r1)::"memory","cc");
}
#else
#define log_event(...) ((void)0)
#endif
#if ML_WILDS_MOVES
static unsigned hunter_art_x_chord(u32 raw)
{
    unsigned buttons=raw&HUNTER_ART_INPUT_MASK;
    if(buttons!=0x1400u&&buttons!=0x1100u)return 0;
    const void *options=(const void *)(uptr)word((const void *)main_base,0x1897f78);
    if(!options||byte(options,0x446c)!=HUNTER_ART_CONTROL_TYPE)return 0;
    /* Control Type 2 uses ZL+X, or L+X with shoulder roles swapped.
     * The other types leave Focus (ZL) and the attack button independent. */
    return buttons==(byte(options,0x446e)?0x1100u:0x1400u);
}
#endif
#if ML_SWAP_R_ZR
static u32 ml_combat_pad_bits(u32 bits)
{
    if(original_quest_input)return ml_swap_shoulders(bits,PAD_PHYSICAL_R,PAD_PHYSICAL_ZR);
    return bits;
}
#else
#define ml_combat_pad_bits(bits) (bits)
#endif
static void ml_pad_read(void)
{
    if(!installed)return;
    held=0;pad_valid=0;
    uptr pad=*(uptr *)(main_base+0x2126888);if(!pad||(pad&3))return;
    int index=*(int *)(pad+0x6b60);if(index<0||index>8)return;
    u32 raw=ml_combat_pad_bits(*(u32 *)(pad+(u32)index*0xb50+0x1d0));
    held=((raw&0x1000)?ML_X:0)|((raw&0x2000)?ML_A:0)|((raw&0x200)?ML_R:0)|
         ((raw&0x4000)?ML_B:0)|((raw&0x8000)?ML_Y:0)|((raw&0x800)?ML_ZR:0);
#if ML_WILDS_MOVES
    /* Keep the native shortcut's X out of the combo controller until release. */
    if(!(raw&0x1000u))hunter_art_x_held=0;
    else if(hunter_art_x_chord(raw))hunter_art_x_held=1;
    if(hunter_art_x_held)held&=~ML_X;
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
    if((held&ML_R)&&!valor_r_down)++valor_r_press_id;
    valor_r_down=held&ML_R;
#endif
    pad_valid=1;
}
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
static void world_art_poll(void);
static void world_aerial_pad_poll(void);
#endif
#if ML_WORLD_COMBAT && ML_ASCENDANCE_PROTOTYPE
static void ascendance_quest_poll(void);
#endif
void ml_pad_refresh(void)
{
    ++sample_sequence;
    ml_pad_read();
#if ML_TRACE_EVENTS
    static u32 last_trace;
    if(held!=last_trace){
        log_event("android_combat_pad",sample_sequence,last_trace,held,0);
        last_trace=held;
    }
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
    world_art_poll();
    world_aerial_pad_poll();
#endif
#if ML_WORLD_COMBAT && ML_ASCENDANCE_PROTOTYPE
    ascendance_quest_poll();
#endif
}
u32 ml_pad_raw_bits(void)
{
    uptr pad=*(uptr *)(main_base+0x2126888);
    if(!pad||(pad&3))return 0;
    int index=*(int *)(pad+0x6b60);
    if(index<0||index>8)return 0;
    return ml_combat_pad_bits(*(u32 *)(pad+(u32)index*0xb50+0x1d0));
}
static unsigned hunter_style(void *a)
{
    return ((unsigned (*)(void *))(main_base+0x268818))(a);
}
enum { STYLE_GUILD=0,STYLE_STRIKER=1,STYLE_AERIAL=2,STYLE_ADEPT=3,STYLE_ALCHEMY=4,STYLE_VALOR=5 };
static unsigned aerial_style(void *a){return hunter_style(a)==STYLE_AERIAL;}
static unsigned adept_style(void *a){return hunter_style(a)==STYLE_ADEPT;}
static unsigned alchemy_style(void *a){return hunter_style(a)==STYLE_ALCHEMY;}
static unsigned guild_rules(void *a)
{
    unsigned style=hunter_style(a);
    return style==STYLE_GUILD||style==STYLE_STRIKER||style==STYLE_AERIAL||
        style==STYLE_ADEPT||style==STYLE_ALCHEMY;
}
static unsigned valor_active(void *a)
{
    return hunter_style(a)==5&&(word(a,10056)&0x400000u);
}
static unsigned local_supported(void *a)
{
    if(!a||word(a,0)!=main_base+VT||!(word(a,0x13cc)&1))return 0;
#if ML_TEST_ANY_STYLE
    /* test builds: the automation save is not a Guild-style hunter */
    return 1;
#else
    unsigned style=hunter_style(a);
    return style==STYLE_GUILD ||
        (ML_WILDS_MOVES&&(style==STYLE_STRIKER||style==STYLE_AERIAL||style==STYLE_ADEPT||
                          style==STYLE_ALCHEMY||style==STYLE_VALOR));
#endif
}
#if ML_SWAP_R_ZR
/* Quest players consume the translated pad at sPad+0x6b98. Limit the
 * replacement to this hunter's native command generation and restore it
 * before menus, cameras or other players can read the same pad object. */
static unsigned quest_input(void *a)
{
    uptr pad=word((const void *)main_base,0x188c670);
    if(!installed||!local_supported(a)||!pad)return original_quest_input(a);
    u32 *buttons=(u32 *)(pad+0x6b98);
    u32 held=buttons[1],previous=buttons[2],pressed=buttons[3],released=buttons[4];
    unsigned state=u16(a,STATE),action=u16(a,ACTION);
    unsigned locomotion=((state==1||state==2)&&action<=5)||w_uphill_run(state,action);
    unsigned can_sprint=!(byte(a,DRAWN)&1)&&locomotion&&!(word(a,AIR)&0x400u);
    unsigned sprint=((unsigned (*)(void))(main_base+0x65f93c))();
    buttons[1]=ml_gu_shoulders(held,can_sprint,sprint);
    buttons[2]=ml_gu_shoulders(previous,can_sprint,sprint);
    buttons[3]=(pressed&~(GU_BUTTON_R|GU_BUTTON_ZR))|((buttons[1]&~buttons[2])&(GU_BUTTON_R|GU_BUTTON_ZR));
    buttons[4]=(released&~(GU_BUTTON_R|GU_BUTTON_ZR))|((buttons[2]&~buttons[1])&(GU_BUTTON_R|GU_BUTTON_ZR));
    unsigned result=original_quest_input(a);
    buttons[1]=held;buttons[2]=previous;buttons[3]=pressed;buttons[4]=released;
    return result;
}
#endif
#if ML_ASCENDANCE_PROTOTYPE
static unsigned solo_ascendance_rt(void *a)
{
    if(!local_supported(a)||!guild_rules(a)||!byte(a,AREA)||byte(a,AREA)==255)return 0;
    const void *quest=(const void *)(uptr)word((const void *)main_base,0x188ad90);
    const void *players=(const void *)(uptr)word((const void *)main_base,0x1885b58);
    if(!quest||!word(quest,0xa4)||!players)return 0;
    /* sPlayer stores four hunters here. Palicoes use separate slots. */
    unsigned found=0;
    for(unsigned i=0;i<4;++i){
        u32 player=word(players,0x1c+4*i);
        if(!player)continue;
        if(player!=(u32)(uptr)a)return 0;
        found=1;
    }
    return found;
}

static unsigned ascendance_uses_trigger(void *a)
{
    return hunter_style(a)==5||solo_ascendance_rt(a);
}

static unsigned ascendance_pad_bits(void *a)
{
    unsigned raw=ml_pad_raw_bits();
    if(ascendance_uses_trigger(a))raw=(raw&~2u)|((raw&0x800u)?2u:0u);
    return raw;
}
#endif
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
#include "attachment_data.h"
#if ML_WILDS_MOVES
#include "wilds_root_data.h"
#if ML_ANDROID_RECOMP
#include "charge_pose_grips_android.h"
#else
#include "charge_pose_grips.h"
#endif
#include "focus_walk_data.h"
static const WildsClip *focus_walk_clip(unsigned motion)
{
    for(unsigned i=0;i<sizeof(focus_walk_clips)/sizeof(*focus_walk_clips);++i)
        if(motion==0x500+focus_walk_clips[i].slot)return focus_walk_clips+i;
    return 0;
}
#endif
static NativeCall original_placement,original_equipment_motion;
/* Native3078b8 only rewrites the local pose when its placement-table pointer
 * changes, and writes nothing when that pointer is null. Preserve its input
 * state across our temporary source attachment, including the cache pointer.
 * Otherwise source312 frame34 reparents the last hand offset onto the back. */
static struct {u32 object,owner,active,pose[12],previous,joint,kind,cache;} attachment_native[2];
static unsigned attachment_clip_pose(u32 motion,float frame,u32 role,float *out,u32 *joint,u32 *closed)
{
    const MLAttachmentClip *clip=0;
    for(u32 i=0;i<sizeof(ml_attachment_clips)/sizeof(*clip);++i)
        if(ml_attachment_clips[i].slot==motion-0x500){clip=&ml_attachment_clips[i];break;}
    if(!clip)return 0;
    u32 n=(u32)frame;if(n>=clip->frames)n=clip->frames-1;
    *closed=ml_attachment_weapon_motion[clip->offset+n]==0;
    u32 selected=ml_attachment_selection[clip->offset+n][role-9];
    if(!selected)return 0;
    u32 next=n+1<clip->frames?n+1:n;
    const float *x=ml_attachment_samples[clip->offset+n]+(selected-1)*7;
    const float *y=ml_attachment_samples[clip->offset+next]+(selected-1)*7;
    float frac=frame-(float)n;if(frac>1)frac=1;
    for(u32 i=0;i<3;++i)out[i]=x[i]+(y[i]-x[i])*frac;
    out[3]=0;float dot=0;
    for(u32 i=3;i<7;++i)dot+=x[i]*y[i];
    float sign=dot<0?-1:1,len2=0,len;
    for(u32 i=3;i<7;++i){out[i+1]=x[i]+(sign*y[i]-x[i])*frac;len2+=out[i+1]*out[i+1];}
    __asm__("vsqrt.f32 %0, %1":"=t"(len):"t"(len2));
    if(!(len>0.00001f))return 0;
    for(u32 i=4;i<8;++i)out[i]/=len;
    out[8]=out[9]=out[10]=1;out[11]=0;*joint=selected==1?8:12;
    return 1;
}
static void attachment_multiply(const float *a,const float *b,float *out);
static void attachment_rotate(const float *q,const float *v,float *out);
static float att_sqrt(float);
#if ML_ASCENDANCE_PROTOTYPE
#include "support312.inc"
#include "mount319.h"
static unsigned fit319(void *a);
static void guide310(void *a,float *pose,unsigned joint,float frame);
#endif
static unsigned attachment_pose(void *a,u32 role,float *out,u32 *joint,u32 *closed)
{
    u32 motion=u16(a,MOTION);float frame=real(a,FRAME);
#if ML_ASCENDANCE_PROTOTYPE
    unsigned index=motion-(0x500+DOUBLE_DRAW_BASE);
    unsigned entry=musou_entry_slot(motion-0x500)&&role==9;
    unsigned path=musou_path_slot(motion-0x500)&&role==9;
    unsigned spin=musou_spin_slot(motion-0x500)&&role==9;
    unsigned out_dash=motion>=0x500+33&&motion<=0x500+40&&role==9;
    unsigned rest=motion==0x500+32;
    unsigned hold=motion==0x500+MUSOU_HOLD_SLOT,relax=motion==0x500+MUSOU_RELAX_SLOT;
    unsigned seat=(motion==0x500+41||rest||hold||relax)&&(role==9||role==10);
    unsigned dividing=dividing_slot(motion-0x500)&&role==9;
    if(dividing||index<5||entry||path||spin||out_dash||seat){
        if(!(frame>=0&&frame<10000))return 0;
        unsigned count=dividing?(motion==0x500+DIVIDING_STEP_SLOT?DIVIDING_STEP_FRAMES:DIVIDING_STAND_FRAMES):entry?MUSOU_ENTRY_SAMPLES:path?18:spin?26:out_dash?35:seat?(hold?225:relax?119:rest?179:62):double_draw_spans[index][1],n=(unsigned)frame;
        if(n>=count)n=count-1;
        unsigned next=n+(n+1<count);
        const float *x,*y;
        if(dividing){
            const float (*grip)[7]=motion==0x500+DIVIDING_STEP_SLOT?dividing_step_grip:dividing_grip;
            x=grip[n];y=grip[next];
        }else if(entry){
            unsigned side=motion-0x500-MUSOU_ENTRY_LEFT;
            x=musou_entry_grips[side][n];y=musou_entry_grips[side][next];
        }else if(seat){
            const float (*grips)[2][7]=hold?musou_hold_grips[0]:relax?musou_relax_grips[0]:rest?musou_rest_grips[0]:musou_seat_grips[0];
            x=grips[n][role-9];y=grips[next][role-9];
        }else if(out_dash){
            const float (*grip)[7]=motion==0x500+40?musou_return_grips[0]:musou_out_grips[motion-0x500-33];
            x=grip[n];y=grip[next];
        }else if(spin){
            const float (*grip)[7]=musou_spin_grips[motion-0x500-70];
            x=grip[n];y=grip[next];
        }else if(path&&motion-0x500<=49){
            unsigned slot=motion-0x500;
            const float (*grip)[7]=slot<46?musou_late_grips[slot-42]:musou_group_two_grips[slot-46];
            x=grip[n];y=grip[next];
        }else if(path){
            unsigned i=motion-0x500-53;
            const float (*grip)[7]=i<4?musou_path_grips[i]:i<8?musou_second_grips[i-4]:i<11?musou_third_grips[i-9]:musou_horizontal_grips[i-11];
            x=grip[n];y=grip[next];
        }else{
            unsigned first=double_draw_spans[index][0];
            x=double_draw_grips[first+n][role-9];y=double_draw_grips[first+next][role-9];
        }
        float t=frame-n;if(t>1)t=1;
        float dot=0,length=0;
        for(unsigned k=3;k<7;++k)dot+=x[k]*y[k];
        for(unsigned k=0;k<3;++k)out[k]=x[k]+t*(y[k]-x[k]);
        for(unsigned k=0;k<4;++k){
            out[4+k]=(1-t)*x[3+k]+(dot<0?-t:t)*y[3+k];
            length+=out[4+k]*out[4+k];
        }
        float norm;__asm__("vsqrt.f32 %0, %1":"=t"(norm):"t"(length));
        if(!(norm>.00001f))return 0;
        for(unsigned k=4;k<8;++k)out[k]/=norm;
        out[3]=out[11]=0;out[8]=out[9]=out[10]=1;
        *joint=role==9?12:8;
        *closed=role==9&&((index==4&&frame>=18)||(seat&&frame>=58));
        if(seat&&role==10)offset312(a,out);
        /* Resolve both the visible sheath and the seated blade from the
         * same wrist pair, including the six frames of socket handoff. */
        if((motion==0x500+41 && frame>=20.f) || (rest && frame>=80.f && frame<99.f))
            guide310(a,out,*joint,frame);
        return 1;
    }
    if(motion==0x500+RADIANCE_WALK_SLOT){
        /* Frames below the stance carry the sheathe entry, so the attachment
         * must follow the entry instead of snapping to the finished stance. */
        motion=0x500+RADIANCE_HOLD_SLOT;
        if(frame>=RADIANCE_HOLD_FRAME||!(frame>=0))frame=RADIANCE_HOLD_FRAME;
    }
    else if(motion==0x500+ENHANCED_SHEATHE_SLOT)motion=0x500+RADIANCE_HOLD_SLOT;
    else if(motion==0x500+RADIANCE_FLASH_SLOT){motion=0x500+RADIANCE_FLASH_DONOR;frame=radiance_flash_sample(frame);}
#endif
    if((motion>>8)!=5||!(frame>=0&&frame<10000))return 0;
#if ML_WILDS_MOVES
#if ML_ASCENDANCE_PROTOTYPE
    float handoff=-1.f;
    unsigned id214=motion-0x500;
    float frame214=frame;
    if(radiance_pursuit_pose(motion)){
        unsigned slot=motion-0x500;
        if(radiance_pursuit_handoff_slot(slot))handoff=frame;
        motion=0x500+PURSUIT_WEAPON_SLOT;
        if(slot==PURSUIT_FIRST_SLOT)frame+=PURSUIT_FIRST_OFFSET;
        else if(slot==PURSUIT_SECOND_SLOT)frame=ascendance_pursuit_weapon_sample(frame);
        else frame=PURSUIT_WEAPON_FRAME;
    }
    const MusouStroke *stroke=musou_clip(motion);
    if(stroke){motion=0x500+stroke->donor;frame+=stroke->begin;}
#endif
    const WildsClip *wc=0;
    for(unsigned i=0;i<sizeof(wilds_clips)/sizeof(*wilds_clips);++i)
        if(wilds_clips[i].slot==motion-0x500){wc=wilds_clips+i;break;}
    const float (*weapon_samples)[7]=wilds_weapon_samples;
    if(!wc){wc=focus_walk_clip(motion);weapon_samples=focus_walk_weapon_samples;}
    if(role==9&&wc){
        /* Once HunterBasic turns the weapon OFF, native placement owns the
         * closed blade on its scabbard. Do not reattach it to the hand. */
        if(wc->source==904&&frame>=W_RELEASE_SHEATHE_FRAME)return 0;
        unsigned n=(unsigned)frame;if(n>=wc->frames)n=wc->frames-1;
        unsigned next=n+1<wc->frames?n+1:n;float t=frame-(float)n;if(t>1)t=1;
        unsigned offset=wc->offset;
        if(wc->source==908||wc->source==915||wc->source==909){
            weapon_samples=charge_pose_grips;
            offset=wc->source==908?CHARGE_GRIP_STANDING:
                wc->source==915?CHARGE_GRIP_MOVING:CHARGE_GRIP_FULL;
        }
        const float *x=weapon_samples[offset+n],*y=weapon_samples[offset+next];
#if ML_ASCENDANCE_PROTOTYPE
        float handoff_grip[7];
        if(handoff>=0&&handoff<PURSUIT_HANDOFF_STEP){
            float flash_pose[12];
            u32 flash_joint,flash_closed;
            if(attachment_clip_pose(0x500+RADIANCE_FLASH_DONOR,ascendance_pursuit_handoff_sample(),
                                    role,flash_pose,&flash_joint,&flash_closed)&&flash_joint==12&&!flash_closed){
                for(unsigned k=0;k<7;++k)handoff_grip[k]=flash_pose[k+(k>=3)];
                y=x;
                x=handoff_grip;
                float progress=handoff/PURSUIT_HANDOFF_STEP;
                t=progress*progress*(3.f-2.f*progress);
            }
        }
#endif
#if ML_ASCENDANCE_PROTOTYPE
static const float att214_94[][8]={
{-35.1592018f,-47.4051702f,-8.7896901f,0.6212638f,-0.2389784f,-0.4234340f,0.6145114f,0.0000000f},
{-32.9599293f,-33.7440418f,12.8122129f,0.4992565f,-0.1723499f,-0.5511905f,0.6459315f,0.0000000f},
{-28.1948388f,-16.0533721f,22.5966043f,0.3253339f,-0.2256237f,-0.5708571f,0.7192871f,0.0000000f},
{-24.4377482f,-5.2424072f,22.7236743f,0.2033266f,-0.2370914f,-0.5182604f,0.7961483f,0.0000000f},
{-18.3897487f,-5.2424072f,22.4695343f,0.1348532f,-0.1933981f,-0.4339533f,0.8695380f,0.0000000f},
{-15.2741126f,-8.1908522f,22.4695343f,0.1454354f,-0.1350436f,-0.4449300f,0.8732978f,0.0740741f},
{-13.7162946f,-7.8960077f,19.5469239f,0.1499173f,-0.1141406f,-0.4395941f,0.8782105f,0.2592593f},
{-12.4333856f,-6.7166297f,15.2265433f,0.1463069f,-0.1174792f,-0.3985839f,0.8977326f,0.5000000f},
{-11.1962948f,-5.5863925f,10.3978826f,0.1326122f,-0.1407049f,-0.3331811f,0.9228253f,0.7407407f},
{-9.9592040f,-4.4561553f,5.5692219f,0.1115722f,-0.1767047f,-0.2757059f,0.9382502f,0.9259259f},
{-8.8595677f,-3.9647478f,2.1383315f,0.0907811f,-0.2090754f,-0.2342384f,0.9450813f,1.0000000f},
{-8.4930223f,-4.1613108f,0.7405613f,0.0811949f,-0.2230108f,-0.2182307f,0.9465986f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3593512f,0.0872952f,-0.2186560f,-0.2194503f,0.9467897f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3640575f,0.0872122f,-0.2187141f,-0.2194300f,0.9467886f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3687638f,0.0871292f,-0.2187722f,-0.2194097f,0.9467875f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3734701f,0.0870462f,-0.2188302f,-0.2193894f,0.9467865f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3781764f,0.0869633f,-0.2188883f,-0.2193691f,0.9467854f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3828827f,0.0868803f,-0.2189464f,-0.2193487f,0.9467843f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3875890f,0.0867973f,-0.2190044f,-0.2193284f,0.9467832f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3922953f,0.0867143f,-0.2190625f,-0.2193081f,0.9467820f,1.0000000f},
{-8.5846587f,-4.2595923f,0.3970016f,0.0866313f,-0.2191206f,-0.2192878f,0.9467809f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4017079f,0.0865483f,-0.2191786f,-0.2192674f,0.9467798f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4064142f,0.0864653f,-0.2192367f,-0.2192471f,0.9467786f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4111205f,0.0863823f,-0.2192948f,-0.2192268f,0.9467775f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4158268f,0.0862993f,-0.2193528f,-0.2192064f,0.9467763f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4205331f,0.0862163f,-0.2194109f,-0.2191861f,0.9467751f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4252394f,0.0861333f,-0.2194689f,-0.2191657f,0.9467739f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4299457f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4346520f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4393583f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4440646f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4487709f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4534772f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4581835f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4628897f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4675960f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4723023f,0.0860503f,-0.2195270f,-0.2191454f,0.9467727f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4770086f,0.0846808f,-0.2201076f,-0.2130472f,0.9481522f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4817149f,0.0785804f,-0.2222850f,-0.1872825f,0.9535931f,1.0000000f},
{-8.5846587f,-4.2595923f,0.4864212f,0.0684961f,-0.2256237f,-0.1438331f,0.9611006f,1.0000000f},
{-8.4013860f,-3.7681848f,0.6134913f,0.0269141f,-0.1555113f,-0.0517508f,0.9861104f,1.0000000f},
{-8.5846587f,-3.5716218f,0.9947013f,-0.0145435f,-0.0119477f,0.0476493f,0.9986868f,1.0000000f},
{-8.8595677f,-4.1613108f,1.1217713f,-0.0241298f,0.0683260f,0.1132046f,0.9909258f,1.0000000f},
{-9.0428404f,-5.0458442f,-0.7842789f,-0.0227603f,0.0687615f,0.1318040f,0.9886261f,1.0000000f},
{-8.8595677f,-4.2595923f,0.9947013f,-0.0234461f,0.0685468f,0.1225097f,0.9898197f,1.0000000f},
{-8.8595677f,-4.0630293f,1.2488413f,-0.0241298f,0.0683260f,0.1132046f,0.9909258f,1.0000000f},
{-8.6457496f,-4.1285503f,0.8252746f,-0.0185274f,0.0208586f,0.1272304f,0.9914808f,1.0000000f},
{-8.4319314f,-4.1940713f,0.4017079f,-0.0104351f,-0.0843827f,0.1536050f,0.9844675f,1.0000000f},
{-8.2181132f,-4.2595923f,-0.0218588f,-0.0081941f,-0.1888981f,0.1728142f,0.9666362f,1.0000000f},
{-8.1133860f,-4.2315118f,-0.2578460f,-0.0091901f,-0.2356398f,0.1790648f,0.9551572f,1.0000000f},
{-8.0086587f,-4.2034314f,-0.4938332f,-0.0084431f,-0.2356398f,0.1760157f,0.9557307f,1.0000000f},
{-7.9039315f,-4.1753510f,-0.7298204f,0.0005207f,-0.2357849f,0.1392743f,0.9617733f,1.0000000f},
{-7.7992042f,-4.1472705f,-0.9658075f,0.0157093f,-0.2353494f,0.0767681f,0.9687469f,1.0000000f},
{-7.6944769f,-4.1191901f,-1.2017947f,0.0345576f,-0.2332712f,-0.0012161f,0.9717967f,1.0000000f},
{-7.5897497f,-4.0911097f,-1.4377819f,0.0531830f,-0.2296882f,-0.0791925f,0.9685781f,1.0000000f},
{-7.4850224f,-4.0630293f,-1.6737691f,0.0675002f,-0.2259140f,-0.1395643f,0.9617320f,1.0000000f},
{-7.3017497f,-4.0433730f,-2.0295651f,0.0769620f,-0.2228656f,-0.1799647f,0.9549976f,1.0000000f},
{-7.1184770f,-4.0237167f,-2.3853612f,0.0835603f,-0.2205431f,-0.2086261f,0.9491331f,1.0000000f},
{-6.9352043f,-4.0040604f,-2.7411572f,0.0876687f,-0.2189463f,-0.2260058f,0.9451445f,1.0000000f},
{-6.7519316f,-3.9844041f,-3.0969533f,0.0890382f,-0.2183657f,-0.2324089f,0.9435967f,1.0000000f},
{-6.5686588f,-3.9647478f,-3.4527493f,0.0880422f,-0.2188012f,-0.2278353f,0.9447040f,1.0000000f},
{-6.4770225f,-3.8664663f,-3.4527493f,0.0859258f,-0.2215592f,-0.2121325f,0.9479072f,1.0000000f},
{-6.5686588f,-3.8664663f,-2.9444692f,0.0838093f,-0.2276559f,-0.1848432f,0.9523559f,1.0000000f},
{-6.9352043f,-3.7681848f,-2.0549791f,0.0815684f,-0.2362204f,-0.1491690f,0.9567106f,1.0000000f},
{-6.5686588f,-3.6699033f,-2.2773517f,0.0714841f,-0.2492848f,-0.1058720f,0.9599678f,1.0000000f},
{-6.2021134f,-3.5716218f,-2.4997242f,0.0579139f,-0.2674299f,-0.0535802f,0.9603418f,1.0000000f},
{-5.8355680f,-3.4733403f,-2.7220967f,0.0424154f,-0.2859314f,-0.0044967f,0.9573004f,1.0000000f},
{-5.4690226f,-3.3750588f,-2.9444692f,0.0267896f,-0.3035748f,0.0446003f,0.9513861f,1.0000000f},
{-5.1482953f,-3.3504884f,-3.2939118f,0.0087375f,-0.3209940f,0.0918610f,0.9425752f,1.0000000f},
{-4.8275681f,-3.3259180f,-3.6433543f,-0.0094391f,-0.3368165f,0.1343958f,0.9318816f,1.0000000f},
{-4.5068408f,-3.3013476f,-3.9927969f,-0.0262462f,-0.3501713f,0.1699176f,0.9207710f,1.0000000f},
{-4.1861136f,-3.2767773f,-4.3422394f,-0.0400654f,-0.3606228f,0.1965970f,0.9108763f,1.0000000f},
{-4.1677863f,-3.2964336f,-4.3676534f,-0.0490292f,-0.3674453f,0.2122998f,0.9041620f,1.0000000f},
{-4.1494591f,-3.3160899f,-4.3930674f,-0.0511457f,-0.3704937f,0.2141293f,0.9023675f,1.0000000f},
{-4.1311318f,-3.3357462f,-4.4184815f,-0.0495277f,-0.3708599f,0.2103198f,0.9032029f,1.0000000f},
{-4.1128045f,-3.3554025f,-4.4438955f,-0.0479087f,-0.3712195f,0.2065066f,0.9040220f,1.0000000f},
{-4.0944772f,-3.3750588f,-4.4693095f,-0.0481578f,-0.3712196f,0.2071927f,0.9038518f,1.0000000f},
{-4.0944772f,-3.3750588f,-4.4693095f,-0.0484067f,-0.3712195f,0.2078787f,0.9036810f,1.0000000f},
{-4.0944772f,-3.3750588f,-4.4693095f,-0.0495531f,-0.3710524f,0.2106573f,0.9030438f,1.0000000f},
{-4.0944772f,-3.3750588f,-4.4693095f,-0.0506989f,-0.3708817f,0.2134340f,0.9023981f,1.0000000f},
{-4.0944772f,-3.3750588f,-4.4693095f,-0.0518443f,-0.3707075f,0.2162088f,0.9017438f,1.0000000f},
{-4.0944772f,-3.3750588f,-4.4693095f,-0.0529892f,-0.3705298f,0.2189815f,0.9010810f,1.0000000f},
{-4.0944772f,-3.3750588f,-4.4693095f,-0.0541336f,-0.3703486f,0.2217520f,0.9004097f,1.0000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05413361f,-0.37034856f,0.22159952f,0.90044719f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05239122f,-0.37064290f,0.21740939f,0.90145003f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05064769f,-0.37092920f,0.21321455f,0.90243332f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.04853124f,-0.37121952f,0.20818356f,0.90360411f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.47536041f,-0.04828226f,-0.37121964f,0.20742136f,0.90379266f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.48141136f,-0.04803325f,-0.37121952f,0.20665902f,0.90398060f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.48746232f,-0.04920451f,-0.37108183f,0.20952938f,0.90331314f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.49351327f,-0.05037532f,-0.37094041f,0.21239771f,0.90263656f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.49956422f,-0.05154563f,-0.37079524f,0.21526394f,0.90195087f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.50561518f,-0.05271540f,-0.37064635f,0.21812796f,0.90125610f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.51166613f,-0.05388462f,-0.37049372f,0.22098971f,0.90055228f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.51771708f,-0.05388462f,-0.37049372f,0.22091348f,0.90057098f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.52376804f,-0.05388462f,-0.37049372f,0.22083725f,0.90058967f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.52981899f,-0.05214280f,-0.37074377f,0.21662410f,0.90161199f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.53586994f,-0.05039980f,-0.37098571f,0.21240611f,0.90261460f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.54192090f,-0.04865573f,-0.37121952f,0.20818356f,0.90359742f,1.00000000f},
{-4.12133008f,-3.37756312f,-4.52187566f,-0.04769507f,-0.37004567f,0.20594935f,0.90464150f,1.00000000f},
{-4.17908135f,-3.37983452f,-4.46500476f,-0.04500839f,-0.36748698f,0.20003382f,0.90714609f,1.00000000f},
{-4.23742995f,-3.37505877f,-4.39205089f,-0.04271441f,-0.36458892f,0.19615075f,0.90927184f,1.00000000f},
{-4.27932474f,-3.37074894f,-4.34296914f,-0.04139663f,-0.36258738f,0.19494184f,0.91039244f,1.00000000f},
{-4.28453783f,-3.36231857f,-4.33137013f,-0.04194605f,-0.36215491f,0.19773727f,0.90993644f,1.00000000f},
{-4.23962923f,-3.34911245f,-4.37215535f,-0.04361075f,-0.36355032f,0.20181857f,0.90840439f,1.00000000f},
{-4.13572039f,-3.33082481f,-4.47534248f,-0.04705362f,-0.36616855f,0.20860739f,0.90564315f,1.00000000f},
{-4.13479180f,-3.33182073f,-4.46787372f,-0.04978614f,-0.36898412f,0.21278211f,0.90338023f,1.00000000f},
{-4.13010545f,-3.33684692f,-4.46463328f,-0.05026946f,-0.37069986f,0.21209105f,0.90281337f,1.00000000f},
{-4.11484087f,-3.34593832f,-4.46930946f,-0.04928549f,-0.37093457f,0.20974632f,0.90331886f,1.00000000f},
{-4.10040480f,-3.35885033f,-4.47701057f,-0.04801795f,-0.37121958f,0.20674727f,0.90396121f,1.00000000f},
{-4.08630851f,-3.37505877f,-4.48818843f,-0.04832296f,-0.37120168f,0.20757768f,0.90376198f,1.00000000f},
{-4.08938827f,-3.37505877f,-4.47901250f,-0.04853086f,-0.37120267f,0.20817172f,0.90361378f,1.00000000f},
{-4.09280936f,-3.37505877f,-4.47208483f,-0.04958645f,-0.37104774f,0.21073710f,0.90302527f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05069893f,-0.37088167f,0.21343404f,0.90239809f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05184433f,-0.37070747f,0.21620879f,0.90174381f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05298924f,-0.37052977f,0.21898146f,0.90108099f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05413361f,-0.37034856f,0.22175198f,0.90040966f,1.00000000f},
{-4.09447724f,-3.37505877f,-4.46930946f,-0.05413361f,-0.37034856f,0.22159952f,0.90044719f,1.00000000f},
};
static const float att214_100[][8]={
{-3.9682883f,-3.3522986f,-4.5962276f,-0.0534992f,-0.3704537f,0.2193805f,0.9009851f,1.0000000f},
{-4.1497281f,-3.3738951f,-4.4135458f,-0.0430174f,-0.3718714f,0.1940804f,0.9067491f,1.0000000f},
{-4.3311679f,-3.3954916f,-4.2308641f,-0.0216598f,-0.3736774f,0.1415500f,0.9164386f,1.0000000f},
{-4.5126077f,-3.4170881f,-4.0481823f,0.0017668f,-0.3742616f,0.0844070f,0.9234720f,1.0000000f},
{-4.6940474f,-3.4386847f,-3.8655006f,0.0174276f,-0.3739577f,0.0457585f,0.9261523f,1.0000000f},
{-4.6813593f,-3.4386847f,-3.8655006f,0.0029320f,-0.3742906f,0.0814196f,0.9237255f,1.0000000f},
{-4.6686712f,-3.4386847f,-3.8655006f,-0.0317552f,-0.3729766f,0.1665863f,0.9122111f,1.0000000f},
{-4.6534455f,-3.4386847f,-3.8655006f,-0.0340850f,-0.3728364f,0.1725733f,0.9110706f,1.0000000f},
{-4.6382198f,-3.4386847f,-3.8655006f,0.0026727f,-0.3742380f,0.0822246f,0.9236763f,1.0000000f},
{-4.6280693f,-3.4386847f,-3.8655006f,0.0241578f,-0.3735372f,0.0288862f,0.9268505f,1.0000000f},
{-4.7600255f,-3.4308314f,-3.7326411f,0.0254521f,-0.3733971f,0.0261648f,0.9269532f,1.0000000f},
{-4.3641569f,-3.3778217f,-4.0813972f,0.0004725f,-0.3743155f,0.0874133f,0.9231720f,1.0000000f},
{-4.1662226f,-3.3522986f,-4.1976492f,-0.0048341f,-0.3736774f,0.1001855f,0.9221197f,1.0000000f},
{-17.3036265f,-4.6268400f,9.4868746f,0.0799506f,-0.3656858f,-0.1107471f,0.9206611f,1.0000000f},
{-20.1406848f,-5.2218415f,11.8275456f,0.1390397f,-0.3524212f,-0.2140253f,0.9003668f,1.0000000f},
{-18.6037832f,-5.0869499f,10.2019711f,0.1667749f,-0.3377349f,-0.2359200f,0.8958030f,1.0000000f},
{-14.9943931f,-4.6129812f,7.2478020f,0.1641635f,-0.3216435f,-0.2333054f,0.9028646f,1.0000000f},
{-12.3630312f,-4.2618934f,5.1337737f,0.1529486f,-0.3081686f,-0.2232733f,0.9120241f,1.0000000f},
{-11.3572647f,-4.1215126f,4.3036319f,0.1468537f,-0.3034672f,-0.2182121f,0.9158194f,1.0000000f},
{-11.3536119f,-4.1189039f,4.2925986f,0.1468389f,-0.3035311f,-0.2182121f,0.9158006f,1.0000000f},
{-11.3499592f,-4.1162952f,4.2815653f,0.1468242f,-0.3035951f,-0.2182121f,0.9157817f,0.9720000f},
{-11.3463064f,-4.1136865f,4.2705320f,0.1468094f,-0.3036591f,-0.2182121f,0.9157629f,0.8960000f},
{-11.3426536f,-4.1110777f,4.2594987f,0.1467946f,-0.3037230f,-0.2182121f,0.9157440f,0.7840000f},
{-11.3390009f,-4.1084690f,4.2484654f,0.1467799f,-0.3037870f,-0.2182121f,0.9157252f,0.6480000f},
{-11.3353481f,-4.1058603f,4.2374321f,0.1467651f,-0.3038510f,-0.2182121f,0.9157063f,0.5000000f},
{-11.3316953f,-4.1032516f,4.2263988f,0.1467503f,-0.3039149f,-0.2182121f,0.9156875f,0.3520000f},
{-11.3280426f,-4.1006429f,4.2153654f,0.1467356f,-0.3039789f,-0.2182121f,0.9156686f,0.2160000f},
{-11.3243898f,-4.0980342f,4.2043321f,0.1467208f,-0.3040428f,-0.2182121f,0.9156497f,0.1040000f},
{-11.3207370f,-4.0954255f,4.1932988f,0.1467061f,-0.3041068f,-0.2182121f,0.9156308f,0.0280000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
{-11.3170843f,-4.0928168f,4.1822655f,0.1466913f,-0.3041708f,-0.2182121f,0.9156120f,0.0000000f},
};
static const float att214_109[][8]={
{-4.1843436f,-3.3528061f,-4.1981918f,-0.0047916f,-0.3735770f,0.1004582f,0.9221309f,0.0000000f},
{-4.1843436f,-3.3528061f,-4.1981918f,-0.0047916f,-0.3735770f,0.1004582f,0.9221309f,0.0000000f},
{-3.8200769f,-3.3586528f,-4.6473395f,0.0407176f,-0.3731922f,-0.0120280f,0.9267821f,0.1562500f},
{-3.8531920f,-3.3591843f,-4.6065079f,0.0352293f,-0.3726534f,0.0014535f,0.9273005f,0.5000000f},
{-4.4327072f,-3.5840184f,-3.7490440f,0.0352464f,-0.3726162f,0.0015588f,0.9273146f,0.8437500f},
{-3.8531920f,-3.3639681f,-4.6881711f,0.0414335f,-0.3720376f,-0.0139238f,0.9271879f,1.0000000f},
{-3.8531920f,-3.3675558f,-4.6881711f,0.0512512f,-0.3708060f,-0.0385697f,0.9264926f,1.0000000f},
{-3.8531920f,-3.3711436f,-4.6881711f,0.0619126f,-0.3691879f,-0.0651382f,0.9249995f,1.0000000f},
{-3.8531920f,-3.3747314f,-4.6881711f,0.0725230f,-0.3672654f,-0.0916531f,0.9227439f,1.0000000f},
{-3.8531920f,-3.3783192f,-4.6881711f,0.0804999f,-0.3655720f,-0.1118753f,0.9205220f,1.0000000f},
{-4.2174587f,-3.4133997f,-4.3206866f,0.0812674f,-0.3653819f,-0.1137719f,0.9202976f,1.0000000f},
{-4.5817254f,-3.4484801f,-3.9532021f,0.0820346f,-0.3651903f,-0.1156680f,0.9200692f,1.0000000f},
{-5.1998750f,-3.5080107f,-3.2998962f,0.0825459f,-0.3650616f,-0.1169318f,0.9199147f,1.0000000f},
{-5.8180245f,-3.5675412f,-2.6465904f,0.0830570f,-0.3649323f,-0.1181953f,0.9197586f,1.0000000f},
{-6.4361741f,-3.6270717f,-1.9932845f,0.0835679f,-0.3648023f,-0.1194587f,0.9196006f,1.0000000f},
{-7.3413216f,-3.7142414f,-1.0677679f,0.0836589f,-0.3647853f,-0.1197396f,0.9195626f,1.0000000f},
{-8.2464692f,-3.8014111f,-0.1422513f,0.0837498f,-0.3647683f,-0.1200205f,0.9195244f,1.0000000f},
{-9.1516167f,-3.8885809f,0.7832653f,0.0838407f,-0.3647513f,-0.1203014f,0.9194862f,1.0000000f},
{-13.9698717f,-4.3478164f,5.8055540f,0.0842498f,-0.3646742f,-0.1215652f,0.9193131f,1.0000000f},
{-18.1589387f,-4.6986213f,10.3378634f,0.0911358f,-0.3629550f,-0.1390490f,0.9168551f,1.0000000f},
{-19.1855085f,-4.7879171f,11.3994854f,0.1473832f,-0.3440202f,-0.2818686f,0.8834469f,1.0000000f},
{-12.03263518f,-4.14690083f,3.87013547f,0.11806195f,-0.35517792f,-0.20687284f,0.90394339f,1.00000000f},
{-12.50783764f,-4.20470391f,4.36317722f,0.11011964f,-0.35772098f,-0.18644485f,0.90837640f,1.00000000f},
{-11.93991274f,-3.61112606f,4.20087155f,0.11388617f,-0.34065136f,-0.20604597f,0.91023714f,1.00000000f},
{-7.99920937f,-4.32613025f,0.96292444f,0.09825654f,-0.23454382f,-0.24825642f,0.93472113f,1.00000000f},
{-8.37672213f,-4.19792700f,0.08912787f,0.08598543f,-0.21958387f,-0.21918970f,0.94675515f,1.00000000f},
{-8.52543928f,-4.22662922f,0.41949276f,0.03108460f,-0.23380178f,0.01319313f,0.97169770f,1.00000000f},
{-8.49533459f,-4.22662922f,0.38237311f,-0.01645019f,-0.23533738f,0.20788890f,0.94927757f,1.00000000f},
{-8.22439242f,-4.18410741f,-0.16947236f,-0.03915370f,-0.23256643f,0.29888900f,0.92468655f,1.00000000f},
{-7.79389542f,-4.11926166f,-1.02693629f,-0.04426710f,-0.23164278f,0.31974319f,0.91768532f,1.00000000f},
{-7.19782264f,-4.03209195f,-2.19744260f,-0.04426710f,-0.23164278f,0.31970106f,0.91769999f,1.00000000f},
{-6.60174986f,-3.94492225f,-3.36794891f,-0.04426710f,-0.23164278f,0.31965894f,0.91771467f,1.00000000f},
{-6.02554617f,-3.85924080f,-4.50851204f,-0.04426710f,-0.23164279f,0.31961681f,0.91772934f,1.00000000f},
{-5.46921158f,-3.77504763f,-5.61913198f,-0.04426710f,-0.23164279f,0.31957468f,0.91774401f,1.00000000f},
{-4.91287698f,-3.69085445f,-6.72975192f,-0.04426710f,-0.23164279f,0.31953255f,0.91775868f,1.00000000f},
{-4.60380221f,-3.64408046f,-7.32861562f,-0.04426710f,-0.23164279f,0.31949043f,0.91777334f,1.00000000f},
{-4.44536892f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164279f,0.31944830f,0.91778801f,1.00000000f},
{-4.43757712f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164279f,0.31940617f,0.91780267f,1.00000000f},
{-4.42978532f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164279f,0.31936404f,0.91781733f,1.00000000f},
{-4.42199352f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164279f,0.31932191f,0.91783199f,1.00000000f},
{-4.41420172f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164279f,0.31927977f,0.91784665f,1.00000000f},
{-4.40640992f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164279f,0.31923764f,0.91786130f,1.00000000f},
{-4.39861812f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164278f,0.31919551f,0.91787596f,1.00000000f},
{-4.39082631f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164278f,0.31915338f,0.91789061f,1.00000000f},
{-4.38693041f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164278f,0.31913231f,0.91789793f,1.00000000f},
{-4.38303451f,-3.62069346f,-7.62804747f,-0.04426710f,-0.23164278f,0.31911124f,0.91790526f,1.00000000f},
};

        float grip214[7];
        const float (*src214)[8]=id214==94?att214_94:id214==100?att214_100:id214==109?att214_109:0;
        if(src214 && radiance_pursuit_pose(0x500+id214)){
            unsigned last=id214==94?117:id214==100?57:45;
            unsigned j=frame214<last?(unsigned)frame214:last;
            const float *p=src214[j],*q=src214[j<last?j+1:j];
            float u=j<last?frame214-j:0.f,d=0.f;
            for(unsigned k=3;k<7;++k)d+=p[k]*q[k];
            for(unsigned k=0;k<7;++k)grip214[k]=p[k]+u*((k>=3&&d<0?-q[k]:q[k])-p[k]);
            float w=p[7]+u*(q[7]-p[7]);
            if(w>0.f){
                float old214[7];d=0.f;
                for(unsigned k=3;k<7;++k)d+=x[k]*y[k];
                for(unsigned k=0;k<7;++k)old214[k]=x[k]+t*((k>=3&&d<0?-y[k]:y[k])-x[k]);
                d=0.f;for(unsigned k=3;k<7;++k)d+=old214[k]*grip214[k];
                for(unsigned k=0;k<7;++k)grip214[k]=old214[k]+w*((k>=3&&d<0?-grip214[k]:grip214[k])-old214[k]);
                x=y=grip214;t=0.f;
            }
        }
#endif
        for(unsigned i=0;i<3;++i)out[i]=x[i]+(y[i]-x[i])*t;out[3]=0;
        float dot=0,length=0;for(unsigned i=3;i<7;++i)dot+=x[i]*y[i];
        for(unsigned i=0;i<4;++i){out[4+i]=x[3+i]+((dot<0?-1:1)*y[3+i]-x[3+i])*t;length+=out[4+i]*out[4+i];}
        float norm;__asm__("vsqrt.f32 %0, %1":"=t"(norm):"t"(length));
        if(!(norm>.00001f))return 0;for(unsigned i=0;i<4;++i)out[4+i]/=norm;
        out[8]=out[9]=out[10]=1;out[11]=0;*joint=12;*closed=0;return 1;
    }
#endif
    unsigned ok=attachment_clip_pose(motion,frame,role,out,joint,closed);
#if ML_ASCENDANCE_PROTOTYPE
    /* The body bank now contains the wrist turn. Apply its inverse to
     * the attachment in the new wrist space, including the sheath mouth. */
    unsigned blade=role==9&&u16(a,MOTION)==0x500+ENHANCED_SHEATHE_SLOT;
    unsigned sheath=role==10&&(motion==0x500+239||motion==0x500+240||
                               motion==0x500+241||motion==0x500+245);
    if(ok&&((blade&&*joint==12&&frame>12.f&&frame<38.f)||
            (sheath&&*joint==8&&frame>4.f&&frame<15.f))){
        static const float right[][4]={{-0.000000000f,0.000000000f,-0.000000000f,1.000000000f},{0.001603696f,-0.000377232f,-0.000119787f,0.999998636f},{0.002992863f,0.001865463f,-0.002025460f,0.999991730f},{-0.414011869f,-0.048754569f,0.077345985f,0.905668131f},{-0.166005356f,-0.105174348f,-0.097703283f,0.975620135f},{0.180650712f,0.020500758f,-0.009006534f,0.983292389f},{0.046236445f,-0.082435176f,0.051659600f,0.994182035f},{0.037786070f,-0.085217816f,0.047649888f,0.994504713f},{0.031310325f,-0.084435813f,0.042177991f,0.995043353f},{0.029355339f,-0.085031093f,0.040470979f,0.995123147f},{0.028249243f,-0.084302809f,0.037371798f,0.995338317f},{0.028094284f,-0.080135222f,0.034155858f,0.995802407f},{0.025327781f,-0.078423004f,0.031944989f,0.996086268f},{0.025473634f,-0.077340950f,0.030477514f,0.996213126f},{0.024126445f,-0.074475262f,0.028927852f,0.996511179f},{0.019781397f,-0.069958361f,0.027901438f,0.996963406f},{0.017974051f,-0.065064129f,0.023375062f,0.997445336f},{0.014121685f,-0.055818113f,0.018905636f,0.998162058f},{0.010596065f,-0.045971126f,0.014657498f,0.998779023f},{0.008162363f,-0.036600852f,0.011276663f,0.999233001f},{0.005203483f,-0.027712241f,0.008269505f,0.999568192f},{0.004031294f,-0.019502662f,0.005155037f,0.999788388f},{0.001905979f,-0.012467998f,0.003094835f,0.999915666f},{0.000733275f,-0.007115316f,0.001646585f,0.999973061f},{0.000285683f,-0.002969504f,0.000592803f,0.999995374f},{0.000045734f,-0.000719640f,0.000146476f,0.999999729f},{-0.000000000f,-0.000000000f,-0.000000000f,1.000000000f}};
        static const float left[][4]={{0.000000000f,-0.000000000f,-0.000000000f,1.000000000f},{-0.000099561f,-0.000541758f,0.000077529f,0.999999845f},{-0.062764280f,-0.024103459f,0.005690290f,0.997721048f},{-0.128069510f,-0.168191118f,0.008278561f,0.977364525f},{0.020575439f,-0.297697828f,-0.022622250f,0.954170262f},{0.166161419f,-0.163120133f,-0.059176816f,0.970711239f},{0.094612517f,-0.019853724f,-0.060570522f,0.993471446f},{0.029950693f,0.003175904f,-0.055568449f,0.998000510f},{0.024992035f,0.001471604f,-0.046461162f,0.998606325f},{0.015491737f,0.001225307f,-0.027681336f,0.999495997f},{0.004769618f,0.000206016f,-0.008723682f,0.999950552f},{-0.000000000f,-0.000000000f,-0.000000000f,1.000000000f}};
        float pos=frame-(blade?12.f:4.f);
        unsigned n=(unsigned)pos;
        const float (*keys)[4]=blade?right:left;
        const float *x=keys[n],*y=keys[n+1];
        float t=pos-n,d=0,q[4],norm=0,pt[3],ori[4];
        for(unsigned j=0;j<4;++j)d+=x[j]*y[j];
        for(unsigned j=0;j<4;++j){
            q[j]=x[j]*(1.f-t)+y[j]*(d<0?-t:t);
            norm+=q[j]*q[j];
        }
        if(norm>.0001f){
            norm=att_sqrt(norm);
            for(unsigned j=0;j<4;++j)q[j]/=norm;
            attachment_rotate(q,out,pt);
            attachment_multiply(q,out+4,ori);
            for(unsigned j=0;j<3;++j)out[j]=pt[j];
            for(unsigned j=0;j<4;++j)out[4+j]=ori[j];
        }
    }
#endif
    return ok;
}
/* During 312 the authored hand selector disappears at frame 34. Preserve
 * the evaluated equipment transform when crossing to the native back joint.
 * Work in the new joint's local space so turning cannot leave the sword behind. */
static struct {void *object,*owner;u32 epoch;float pose[7],last;} holster[2];
static float att_sqrt(float v){float x;__asm__("vsqrt.f32 %0, %1":"=t"(x):"t"(v));return x;}
/* The scabbard retains the weapon model's actual back placement while
 * drawn. The private timeout has no GU placement-table row of its own. */
static struct {void *owner;unsigned epoch,model;float pose[12];} back_rest[2];
#if ML_WILDS_MOVES
static unsigned ported_round_motion(unsigned motion)
{
    return motion==0x500+148;
}
static unsigned shortened_round(void *a,unsigned motion)
{
    void *resource=(void *)(uptr)word(a,0xf18);
    const void *bank=resource?(void *)(uptr)word(resource,0x64):0;
    unsigned slot=motion-0x500;
    if(!bank||word(bank,0)!=0x00544d4c||slot>=u16(bank,6))return 0;
    const void *descriptor=(const void *)(uptr)word(bank,8+slot*4);
    return descriptor&&word(descriptor,8)==W_ROUND_FRAMES;
}
typedef u32 (__attribute__((pcs("aapcs-vfp"))) *NativeFrameCrossing)(void *,float);
static NativeFrameCrossing original_frame_crossing;
static u32 __attribute__((pcs("aapcs-vfp"))) round_frame_crossing(void *a,float frame)
{
    /* GU's action 30 uses this call site to enter its sheathing phase. */
    if((uptr)__builtin_return_address(0)==main_base+0x119b7f4&&u16(a,MOTION)==0x500+127&&
       shortened_round(a,0x500+127))frame=W_ROUND_SHEATHE_FRAME;
    return original_frame_crossing(a,frame);
}
static void attachment_multiply(const float *a,const float *b,float *out)
{
    for(unsigned i=0;i<3;++i){
        unsigned j=(i+1)%3,k=(i+2)%3;
        out[i]=a[3]*b[i]+b[3]*a[i]+a[j]*b[k]-a[k]*b[j];
    }
    out[3]=a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2];
}
#if ML_ASCENDANCE_PROTOTYPE
static unsigned enhanced_scabbard_pose(void *a,float *pose,u32 *joint,u32 *closed);
static unsigned active_radiance_grip(void *a);
static float world_sin(unsigned angle);
static float enhanced_sheathe_ease(float,float,float);
static unsigned fx95_release(void);
static void flash238(void *,float *,u32,float);
static volatile unsigned probe312;
static volatile float hands310[8], bones312[132];
static volatile float palm238[6],stride253[12];
static const float sway253[][4]={
{0.00000000f,0.00000000f,0.00000000f,1.00000000f},
{0.00035878f,0.00003013f,0.00164910f,0.99999858f},
{0.00357466f,0.00233055f,0.00978533f,0.99994302f},
{0.00911727f,0.01477749f,0.01044986f,0.99979463f},
{0.01263516f,0.03473325f,-0.00034684f,0.99931668f},
{0.01586031f,0.04884403f,-0.01428727f,0.99857828f},
{0.02058842f,0.05661015f,-0.01820693f,0.99801799f},
{0.01758596f,0.05761007f,-0.01355990f,0.99809215f},
{0.00821965f,0.04711765f,-0.00882179f,0.99881657f},
{0.00134732f,0.03179688f,-0.00444646f,0.99948355f},
{-0.00217459f,0.02295439f,0.00199919f,0.99973215f},
{-0.00532309f,0.02119236f,0.00450015f,0.99975112f},
{-0.00736057f,0.02276018f,0.00261184f,0.99971045f},
{-0.00472927f,0.03221869f,-0.00104142f,0.99946911f},
{-0.00057278f,0.05619588f,-0.01174324f,0.99835054f},
{0.00076271f,0.06041996f,-0.01732917f,0.99802232f},
{0.00067724f,0.04427789f,-0.01546622f,0.99889930f},
{-0.00285434f,0.03654628f,-0.01517230f,0.99921270f},
{-0.00634175f,0.02714392f,-0.01197098f,0.99953974f},
{-0.00706610f,0.01552634f,-0.00691936f,0.99983055f},
{-0.00528116f,0.00531073f,-0.00131208f,0.99997109f},
{-0.00237085f,-0.00345433f,0.00477685f,0.99997981f},
{-0.00001056f,-0.01134987f,0.01050706f,0.99988038f},
{0.00158862f,-0.01724339f,0.01446512f,0.99974542f},
{0.00267848f,-0.02009924f,0.01739268f,0.99964311f},
{0.00165639f,-0.02134761f,0.01984489f,0.99957377f},
{-0.00036668f,-0.02295795f,0.02112627f,0.99951312f},
{-0.00164156f,-0.02455173f,0.02119151f,0.99947258f},
{-0.00106189f,-0.02668231f,0.02097021f,0.99942342f},
{0.00277923f,-0.02952470f,0.02067809f,0.99934628f},
{0.00827602f,-0.03446708f,0.01875821f,0.99919551f},
{0.01223826f,-0.04227963f,0.01353299f,0.99893920f},
{0.01412604f,-0.05138777f,0.00665123f,0.99855671f},
{0.01341771f,-0.06002401f,0.00216172f,0.99810441f},
{0.00800633f,-0.06539615f,0.00013221f,0.99782725f},
{0.00078049f,-0.06585445f,-0.00146687f,0.99782786f},
{-0.00468560f,-0.06560862f,-0.00369170f,0.99782760f},
{-0.00471999f,-0.06112790f,-0.00503691f,0.99810607f},
{-0.00396813f,-0.06564732f,0.00418983f,0.99782620f},
{-0.00592727f,-0.06409023f,0.01382863f,0.99783069f},
{-0.00604143f,-0.06317327f,0.01769256f,0.99782745f},
{-0.00812152f,-0.03761815f,0.01100359f,0.99919860f},
{-0.01519300f,-0.01659263f,0.00428633f,0.99973771f},
{-0.01722321f,-0.00778233f,0.00639395f,0.99980094f},
{-0.01506857f,0.00122636f,0.00603187f,0.99986752f},
{-0.01540255f,0.01430088f,-0.00086778f,0.99977872f},
{-0.01654178f,0.02415006f,-0.00551031f,0.99955629f},
{-0.01503355f,0.02934391f,-0.01196333f,0.99938471f},
{-0.01290035f,0.02984683f,-0.02169382f,0.99923577f},
{-0.01008558f,0.03003694f,-0.03149123f,0.99900168f},
{-0.00412610f,0.03133993f,-0.03760606f,0.99879256f},
{0.00610557f,0.02723513f,-0.03388231f,0.99903601f},
{0.01283657f,0.01833626f,-0.02439316f,0.99945184f},
{0.01188711f,0.01439294f,-0.01734886f,0.99967523f},
{0.00818617f,0.01622136f,-0.01357500f,0.99974275f},
{0.00552322f,0.02090201f,-0.01544785f,0.99964692f},
{0.00444758f,0.02293750f,-0.02189867f,0.99948714f},
{0.00097009f,0.01802533f,-0.02537365f,0.99951504f},
{-0.00233334f,0.00831781f,-0.02304033f,0.99969721f},
{0.00452349f,-0.00272942f,-0.02376205f,0.99970368f},
{0.01181481f,-0.01318190f,-0.02298072f,0.99957918f},
{0.00484071f,-0.02226187f,-0.01948165f,0.99955062f},
{0.00359717f,-0.02107161f,-0.02113815f,0.99954801f},
{0.00832680f,-0.01712965f,-0.02414154f,0.99952710f},
{0.00581036f,-0.01698424f,-0.02693374f,0.99947604f},
{0.00379020f,-0.01345445f,-0.02621962f,0.99955847f},
{0.00311625f,-0.00643990f,-0.02112175f,0.99975131f},
{0.00524488f,0.00107776f,-0.01210108f,0.99991244f},
{0.01058554f,0.00572117f,-0.00296503f,0.99992321f},
{0.01748388f,0.01045803f,0.00022802f,0.99979242f},
{0.02050898f,0.01330863f,-0.00011938f,0.99970108f},
{0.01647193f,0.01281871f,0.00305230f,0.99977750f},
{0.00859376f,0.01139264f,0.00709244f,0.99987302f},
{0.00111079f,0.00948743f,0.00992856f,0.99990508f},
{-0.00425898f,0.00680412f,0.01362387f,0.99987497f},
{-0.00820689f,0.00554257f,0.01627818f,0.99981846f},
{-0.01013926f,0.00918423f,0.01483960f,0.99979630f},
{-0.00944202f,0.01413602f,0.01013203f,0.99980416f},
{-0.00976826f,0.01249793f,0.00687582f,0.99985054f},
{-0.01382952f,0.00229611f,0.00697092f,0.99987743f},
{-0.01841182f,-0.01081828f,0.01054414f,0.99971636f},
{-0.01863387f,-0.01619256f,0.01472229f,0.99958683f},
{-0.01255873f,-0.00741770f,0.01158113f,0.99982655f},
{-0.00586030f,0.00480087f,0.00537049f,0.99995688f},
{-0.00085377f,0.01111768f,0.00038360f,0.99993776f},
{0.00260052f,0.01007842f,-0.00236377f,0.99994304f},
{0.00395442f,0.00386189f,-0.00148440f,0.99998362f},
{0.00574696f,-0.00229187f,-0.00162891f,0.99997953f},
{0.00863095f,-0.00415345f,-0.00425170f,0.99994509f},
{0.00827357f,-0.00145414f,-0.00527196f,0.99995082f},
{0.00764883f,0.00336509f,-0.00460651f,0.99995447f},
{0.00864003f,0.00783586f,-0.00454056f,0.99992166f},
{0.00620780f,0.00835889f,-0.00374119f,0.99993880f},
{0.00316649f,0.00557226f,-0.00251983f,0.99997629f},
{0.00140452f,0.00212811f,-0.00040267f,0.99999667f},
{0.00040863f,0.00004725f,0.00011526f,0.99999991f},
{0.00035701f,0.00146363f,-0.00290429f,0.99999465f},
{0.00056316f,0.00479014f,-0.00703133f,0.99996365f},
{0.00117369f,0.00847188f,-0.00933587f,0.99991984f},
{0.00191469f,0.01243162f,-0.01024798f,0.99986838f},
{0.00063646f,0.01348040f,-0.01145485f,0.99984332f},
{-0.00083703f,0.00885729f,-0.01140434f,0.99989539f},
{0.00020308f,0.00281957f,-0.01112125f,0.99993416f},
{0.00347788f,-0.00050541f,-0.01140943f,0.99992873f},
{0.00795624f,-0.00215549f,-0.01148043f,0.99990012f},
{0.01095090f,-0.00547286f,-0.00868023f,0.99988738f},
{0.00962741f,-0.01131546f,-0.00217839f,0.99988726f},
{0.00527578f,-0.01538606f,0.00445807f,0.99985777f},
{0.00020306f,-0.01622164f,0.01049506f,0.99981332f},
{-0.00541875f,-0.01414358f,0.01495608f,0.99977343f},
{-0.00991972f,-0.00780753f,0.01565845f,0.99979771f},
{-0.01100135f,0.00104013f,0.01289842f,0.99985575f},
{-0.01148378f,0.00421245f,0.00993058f,0.99987587f},
{-0.01484667f,-0.00140762f,0.00885597f,0.99984957f},
{-0.01880563f,-0.01161266f,0.01115023f,0.99969354f},
{-0.01863387f,-0.01619256f,0.01472229f,0.99958683f},
{-0.01255873f,-0.00741770f,0.01158113f,0.99982655f},
{-0.00586030f,0.00480087f,0.00537049f,0.99995688f},
};
static const float start323[][4]={
{-0.163762417f,-0.005711558f,0.968478839f,-0.187611266f},
{0.095785880f,-0.019197959f,0.987808658f,-0.121204612f},
{0.319652252f,-0.018634627f,0.941857794f,-0.101877789f},
{0.490938272f,-0.024660426f,0.859812851f,-0.138178648f},
{0.642711178f,-0.047176832f,0.726550514f,-0.238371639f},
{0.772285944f,-0.051977311f,0.557984517f,-0.299209054f},
{0.879241063f,-0.040795005f,0.351393857f,-0.319050589f},
{0.946436123f,-0.017138145f,0.152857365f,-0.283900642f},
{0.961135651f,-0.049349644f,0.070293211f,-0.262377089f},
{0.964979553f,-0.056248574f,-0.044833495f,-0.252270724f},
{0.964656764f,-0.016825986f,-0.124156197f,-0.231817715f},
{0.965927542f,0.080745652f,-0.148046505f,-0.196332257f},
{0.972384211f,0.110532336f,-0.114466105f,-0.170730959f},
{0.978501954f,-0.033637777f,-0.083835181f,-0.185402504f},
{0.946528476f,-0.228868691f,-0.085119470f,-0.210849809f},
{0.966877917f,-0.051567840f,-0.128024648f,-0.214703379f},
{0.963817887f,0.057575505f,-0.112331262f,-0.234780385f},
{0.962452683f,-0.028152360f,-0.137600212f,-0.232289601f},
{0.954103585f,-0.128030030f,-0.157684475f,-0.220068778f},
{0.928002774f,-0.242253236f,-0.181032833f,-0.217603618f},
{0.881613645f,-0.358845530f,-0.234251865f,-0.197770905f},
{0.815398778f,-0.480734480f,-0.274915878f,-0.168642973f},
{0.727230560f,-0.595142018f,-0.317198269f,-0.127776951f},
{0.628909432f,-0.693459238f,-0.345888792f,-0.062834354f},
{0.515245374f,-0.767715342f,-0.380958109f,-0.002505559f},
{0.414690782f,-0.819455296f,-0.386833726f,0.082971328f},
{0.316495976f,-0.862995333f,-0.371735371f,0.129931387f},
{0.234611500f,-0.890063037f,-0.343858251f,0.185759890f},
{0.161364101f,-0.917535877f,-0.297072148f,0.209374499f},
{0.194440732f,-0.923978516f,-0.259244971f,0.203097387f},
{0.214847553f,-0.935517040f,-0.209275913f,0.186686875f},
{0.238816309f,-0.944241985f,-0.158374038f,0.162146562f},
{0.252277818f,-0.951449931f,-0.118865368f,0.130268780f},
{0.268425518f,-0.950943044f,-0.083407056f,0.129222020f},
{0.289522769f,-0.950534985f,-0.040722752f,0.104887872f},
{0.291431761f,-0.951644259f,0.000272771f,0.097163048f}};


static struct {void *actor; unsigned area,stamp,id;} last238;
#include "tail313.h"
static unsigned holds235(void *a){
    unsigned m=u16(a,MOTION),id=active_radiance_grip(a);
    /* The release clears the stance before GU samples its last pose. */
    if(!id&&last238.actor==a&&last238.area==byte(a,AREA)&&
       sample_sequence-last238.stamp<=4u&&real(a,FRAME)>=52.f)
        id=last238.id;
    return (id==13||id==10)&&(m==0x500+230||m==0x500+79)?id:0;
}
#endif
static unsigned seat_special_sheathe(void *a,float *pose,u32 *joint)
{
    for(unsigned i=0;i<2;++i)
        if(back_rest[i].owner!=a||back_rest[i].epoch!=byte(a,AREA)||
           back_rest[i].model!=word(a,0x23a0+4*i))return 0;
    float sheath[12];u32 parent,closed;
#if ML_ASCENDANCE_PROTOTYPE
    if(u16(a,MOTION)==0x500+ENHANCED_SHEATHE_SLOT||holds235(a)){
        if(!enhanced_scabbard_pose(a,sheath,&parent,&closed))return 0;
    }else
#endif
    if(!attachment_pose(a,10,sheath,&parent,&closed))return 0;
    if(u16(a,MOTION)==0x500+RADIANCE_FLASH_SLOT&&fx95_release())
        flash238(a,sheath,parent,real(a,FRAME));
    const float *blade=back_rest[0].pose,*rest=back_rest[1].pose;
    float inv[4]={-rest[4],-rest[5],-rest[6],rest[7]};
    if(!(rest[8]>.01f&&rest[9]>.01f&&rest[10]>.01f))return 0;
    float scale=sheath[8]/rest[8];
    float rotation[4],inverse[4],delta[4],step[4],placed[4];
    attachment_multiply(sheath+4,inv,rotation);
    for(unsigned i=0;i<3;++i){delta[i]=(blade[i]-rest[i])*scale;inverse[i]=-rotation[i];}
    delta[3]=0;inverse[3]=rotation[3];
    attachment_multiply(rotation,delta,step);
    attachment_multiply(step,inverse,placed);
    for(unsigned i=0;i<3;++i)pose[i]=sheath[i]+placed[i];
    pose[3]=0.f;
    attachment_multiply(rotation,blade+4,pose+4);
    for(unsigned i=8;i<11;++i)pose[i]=blade[i]*sheath[i]/rest[i];
    pose[11]=blade[11];
    *joint=parent;
    return 1;
}
#endif
static unsigned attachment_relative_pose(const float *p,const float *m,float *v)
{
    if(!p||!m)return 0;
    float rot[9];
    for(unsigned i=0;i<3;++i){
        float x=p[i*4],y=p[i*4+1],z=p[i*4+2],nn=x*x+y*y+z*z;
        if(!(nn>.01f&&nn<100))return 0;
        v[i]=(x*(m[12]-p[12])+y*(m[13]-p[13])+z*(m[14]-p[14]))/nn;
        for(unsigned j=0;j<3;++j)rot[i*3+j]=(x*m[j*4]+y*m[j*4+1]+z*m[j*4+2])/nn;
    }
    float *q=v+3,diag=rot[0]+rot[4]+rot[8];
    if(diag>0){float t=2*att_sqrt(1+diag);q[3]=t*.25f;q[0]=(rot[7]-rot[5])/t;q[1]=(rot[2]-rot[6])/t;q[2]=(rot[3]-rot[1])/t;}
    else {unsigned i=rot[0]>rot[4]?0:1;if(rot[8]>rot[i*3+i])i=2;unsigned j=(i+1)%3,k=(i+2)%3;
        float t=2*att_sqrt(1+rot[3*i+i]-rot[3*j+j]-rot[3*k+k]);if(!(t>.01f))return 0;
        q[i]=t*.25f;q[j]=(rot[3*i+j]+rot[3*j+i])/t;q[k]=(rot[3*i+k]+rot[3*k+i])/t;q[3]=(rot[3*k+j]-rot[3*j+k])/t;}
    return 1;
}
static unsigned equipment_joint_pose(void *a,void *o,unsigned joint,float *v)
{
    const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,joint);
    return attachment_relative_pose(parent,(const float *)((uptr)o+0xb0),v);
}
#if ML_WILDS_MOVES
static void attachment_rotate(const float *q,const float *v,float *out)
{
    float point[4]={v[0],v[1],v[2],0},step[4],result[4],inverse[4]={-q[0],-q[1],-q[2],q[3]};
    attachment_multiply(q,point,step);
    attachment_multiply(step,inverse,result);
    for(unsigned i=0;i<3;++i)out[i]=result[i];
}
#if ML_ASCENDANCE_PROTOTYPE
/* Take the scabbard from this weapon's native back mount. Both mounts
 * move with the body while the hand takes over the grip. */
static const float guide235[2][81][4]={{
{-0.351894714f,-0.916911518f,-0.053271295f,0.180570065f},
{-0.619287882f,-0.641487383f,-0.062347708f,0.448429727f},
{-0.773528212f,0.102710415f,0.353855444f,0.515646197f},
{-0.515527392f,0.498410915f,0.679203265f,0.156527928f},
{-0.306530506f,0.504437134f,0.794268017f,-0.143946323f},
{-0.234339809f,0.364856942f,0.825336829f,-0.361639855f},
{-0.248384999f,0.182740991f,0.783882192f,-0.538924236f},
{-0.308959626f,0.045409302f,0.617673995f,-0.721776129f},
{-0.407361689f,-0.085795879f,0.497882739f,-0.760794518f},
{-0.531771649f,-0.307004087f,0.391495640f,-0.685345583f},
{-0.592673348f,-0.517861594f,0.339961648f,-0.514765723f},
{-0.525936965f,-0.729804543f,0.331872716f,-0.283965030f},
{-0.435439032f,-0.863063514f,0.227575951f,-0.117146947f},
{-0.404995952f,-0.901102851f,0.147799721f,-0.046337599f},
{-0.386361865f,-0.917694217f,0.092223201f,0.007530950f},
{-0.347399229f,-0.919795627f,0.020434423f,0.181306963f},
{-0.250844255f,-0.846497890f,-0.062029754f,0.465479099f},
{-0.203379612f,-0.612679619f,-0.090924532f,0.758283026f},
{-0.132531844f,-0.306070482f,-0.041251654f,0.941835692f},
{-0.078849882f,-0.163818656f,-0.048269750f,0.982148754f},
{-0.066735225f,-0.130024124f,-0.022227093f,0.989012686f},
{-0.060663953f,-0.108825559f,0.043386449f,0.991259047f},
{-0.056924848f,-0.087347119f,0.127106783f,0.986394398f},
{-0.054579819f,-0.092650544f,0.213221672f,0.971068195f},
{-0.044370376f,-0.118725275f,0.272982587f,0.953633098f},
{-0.052642425f,-0.197763529f,0.281852605f,0.937377976f},
{-0.099712282f,-0.287138563f,0.296254196f,0.905451466f},
{-0.178457758f,-0.387779914f,0.305688733f,0.851078119f},
{-0.282786393f,-0.514394475f,0.290376454f,0.755719323f},
{-0.421067810f,-0.622696862f,0.241326732f,0.613768625f},
{-0.538226222f,-0.712179973f,0.166512605f,0.418790845f},
{-0.609823449f,-0.767316469f,0.074142086f,0.183966706f},
{-0.620370240f,-0.780702222f,-0.028264180f,-0.069612794f},
{-0.568539885f,-0.750644739f,-0.126703963f,-0.311834860f},
{-0.468615597f,-0.684756995f,-0.208959005f,-0.517535906f},
{-0.354574133f,-0.551240566f,-0.282766101f,-0.700324464f},
{-0.234539976f,-0.398723948f,-0.317453358f,-0.827788365f},
{-0.130853886f,-0.242243401f,-0.321167428f,-0.906116371f},
{-0.080245675f,-0.046361529f,-0.302382136f,-0.948670799f},
{-0.074502490f,0.136686618f,-0.278215945f,-0.947819622f},
{-0.068355591f,0.318671495f,-0.240750949f,-0.914229168f},
{-0.040783423f,0.404431900f,-0.271191275f,-0.872483147f},
{0.029395725f,0.501851910f,-0.314389143f,-0.805257734f},
{0.048260782f,0.523366644f,-0.315767872f,-0.789967660f},
{0.067096058f,0.543716029f,-0.312845513f,-0.775885742f},
{0.086774694f,0.565759677f,-0.303209454f,-0.761872803f},
{0.099694382f,0.586024934f,-0.286665712f,-0.751304583f},
{0.094720349f,0.600694322f,-0.260619237f,-0.749847985f},
{0.089223387f,0.608371398f,-0.248689679f,-0.748382838f},
{0.084152487f,0.609379248f,-0.247459734f,-0.748557928f},
{0.080084782f,0.607900450f,-0.252397737f,-0.748557849f},
{0.077054322f,0.610175765f,-0.265541467f,-0.742452623f},
{0.071214958f,0.618260111f,-0.278773249f,-0.731415300f},
{0.064325028f,0.632969259f,-0.292194145f,-0.714027163f},
{0.062430877f,0.649689498f,-0.301172594f,-0.695198540f},
{0.064901603f,0.666672439f,-0.303759274f,-0.677544053f},
{0.065074830f,0.681142850f,-0.298359034f,-0.665425858f},
{0.060633504f,0.695134478f,-0.288692916f,-0.655566958f},
{0.053102400f,0.706419523f,-0.273387031f,-0.650700487f},
{0.040751711f,0.715790539f,-0.257707425f,-0.647742298f},
{0.031382793f,0.723340392f,-0.242364620f,-0.645796554f},
{0.021942768f,0.726397736f,-0.228908159f,-0.647661871f},
{0.014352972f,0.726522314f,-0.218138170f,-0.651440755f},
{0.007826869f,0.726237460f,-0.206606469f,-0.655615481f},
{0.008845469f,0.722102097f,-0.197651590f,-0.662890766f},
{0.007540568f,0.717340373f,-0.186499222f,-0.671255518f},
{0.007379576f,0.713179782f,-0.175138716f,-0.678709489f},
{0.008512399f,0.703050174f,-0.160849543f,-0.692658225f},
{0.009532060f,0.697967371f,-0.157099472f,-0.698620387f},
{0.014285196f,0.692865280f,-0.162902614f,-0.702279414f},
{0.022642450f,0.687304160f,-0.169988637f,-0.705835798f},
{0.029212527f,0.679682746f,-0.179166263f,-0.710688007f},
{0.033171127f,0.668823210f,-0.190149081f,-0.717926540f},
{0.039221793f,0.656894266f,-0.202361779f,-0.725259461f},
{0.046830844f,0.640341104f,-0.218143592f,-0.734971779f},
{0.057181672f,0.624622034f,-0.235415875f,-0.742399445f},
{0.064409802f,0.605638989f,-0.253682606f,-0.751463857f},
{0.072913518f,0.589081919f,-0.269146938f,-0.758436575f},
{0.076888103f,0.572309804f,-0.285045688f,-0.765048145f},
{0.076888103f,0.572309804f,-0.285045688f,-0.765048145f},
{0.076888103f,0.572309804f,-0.285045688f,-0.765048145f}},
{
{-0.419325999f,-0.880413498f,-0.197682778f,-0.099796283f},
{-0.656747794f,-0.615014943f,-0.362784614f,0.242541292f},
{-0.820898220f,0.179809586f,0.044438276f,0.540203540f},
{-0.515280344f,0.560531194f,0.607997317f,0.225011577f},
{-0.402780151f,0.495486763f,0.769401911f,-0.016784425f},
{-0.362516239f,0.372350312f,0.831643644f,-0.195719370f},
{-0.326776393f,0.223655557f,0.797863142f,-0.454543494f},
{-0.350112595f,0.046579273f,0.707899833f,-0.611661155f},
{-0.387833688f,-0.144030937f,0.665040870f,-0.621740107f},
{-0.469118292f,-0.360581293f,0.552195519f,-0.587357870f},
{-0.542284907f,-0.580066065f,0.395333954f,-0.461694168f},
{-0.515299653f,-0.711445299f,0.320807184f,-0.354111005f},
{-0.431290213f,-0.828044549f,0.262002362f,-0.244306650f},
{-0.355730012f,-0.909821863f,0.161631076f,-0.139841809f},
{-0.340899111f,-0.939401159f,0.033219345f,-0.014482146f},
{-0.333284087f,-0.930474548f,-0.056911625f,0.141067005f},
{-0.288317686f,-0.895295325f,-0.074012427f,0.331423225f},
{-0.225649832f,-0.769773207f,-0.040437302f,0.595731640f},
{-0.207025436f,-0.536194100f,0.023505895f,0.817975445f},
{-0.188270519f,-0.489688258f,0.045032776f,0.850136266f},
{-0.150068068f,-0.366493694f,0.077881501f,0.914929734f},
{-0.109673084f,-0.296281677f,0.099691535f,0.943530911f},
{-0.074154296f,-0.275712891f,0.115380302f,0.951404713f},
{-0.042330949f,-0.266669099f,0.128324953f,0.954268510f},
{-0.014228640f,-0.269381107f,0.134429330f,0.953498883f},
{0.005455912f,-0.280362875f,0.137525027f,0.949975662f},
{0.024640867f,-0.299369840f,0.134100145f,0.944345105f},
{0.043741245f,-0.326028092f,0.122874470f,0.936319524f},
{0.056776940f,-0.359006113f,0.113640123f,0.924649616f},
{0.070915576f,-0.401391918f,0.098612658f,0.907816640f},
{0.100156483f,-0.477514977f,0.058941889f,0.870904116f},
{0.128179055f,-0.566995982f,0.029468679f,0.813152681f},
{0.130050012f,-0.636709505f,0.025551884f,0.759628266f},
{0.109472167f,-0.703493400f,0.016663903f,0.702022218f},
{0.069616423f,-0.766926207f,-0.001861603f,0.637945359f},
{0.001041642f,-0.797862087f,-0.026045993f,0.602276192f},
{-0.083862993f,-0.827931001f,-0.059894447f,0.551280247f},
{-0.186256803f,-0.851800626f,-0.111541065f,0.476762715f},
{-0.292341355f,-0.864366345f,-0.170571168f,0.371904328f},
{-0.384591762f,-0.862787561f,-0.241097465f,0.222618088f},
{-0.454039312f,-0.833445326f,-0.311961468f,0.043557235f},
{-0.488189998f,-0.772970489f,-0.375112753f,-0.153223925f},
{-0.481826619f,-0.683023537f,-0.423571766f,-0.349154572f},
{-0.435404434f,-0.572318552f,-0.453133643f,-0.526824785f},
{-0.359941121f,-0.452479586f,-0.462270776f,-0.672317144f},
{-0.268532157f,-0.333516838f,-0.454253418f,-0.781223932f},
{-0.173433997f,-0.222043272f,-0.434038998f,-0.855702975f},
{-0.084814502f,-0.079112865f,-0.416263692f,-0.901816053f},
{-0.011192313f,0.053798784f,-0.388245802f,-0.919916094f},
{0.036426901f,0.157875843f,-0.357079652f,-0.919914355f},
{0.064443951f,0.250442570f,-0.332271213f,-0.907039876f},
{0.073093843f,0.332143215f,-0.320255331f,-0.884180240f},
{0.057926101f,0.424541006f,-0.334683337f,-0.839283364f},
{0.057289996f,0.532857973f,-0.354320513f,-0.766314042f},
{0.040704817f,0.615091176f,-0.360666838f,-0.699946709f},
{0.028474253f,0.667204385f,-0.365864302f,-0.648205861f},
{0.019024620f,0.702037122f,-0.367262030f,-0.609836489f},
{0.011832627f,0.717729272f,-0.369584554f,-0.590027065f},
{0.012099226f,0.721099656f,-0.374811682f,-0.582567677f},
{0.009497759f,0.719724279f,-0.378422493f,-0.581982106f},
{0.010338691f,0.716588466f,-0.384357639f,-0.581947840f},
{0.009474669f,0.713565844f,-0.388607234f,-0.582853699f},
{0.014618413f,0.707978570f,-0.390555106f,-0.588234099f},
{0.021271312f,0.703930427f,-0.388324225f,-0.594334739f},
{0.027013870f,0.699925026f,-0.386286352f,-0.600131704f},
{0.034063367f,0.693351069f,-0.385783683f,-0.607679959f},
{0.041691091f,0.687436835f,-0.384957286f,-0.614410562f},
{0.049604510f,0.681481736f,-0.386549197f,-0.619436643f},
{0.056903299f,0.676295072f,-0.386542746f,-0.624477138f},
{0.063362907f,0.671319868f,-0.389270224f,-0.627521689f},
{0.070885778f,0.662982206f,-0.394052566f,-0.632575985f},
{0.073539578f,0.652945971f,-0.398339244f,-0.639983856f},
{0.057213266f,0.643215062f,-0.385297964f,-0.659201415f},
{0.083242631f,0.627357606f,-0.405805754f,-0.659404875f},
{0.087984325f,0.615111114f,-0.409223286f,-0.668156702f},
{0.089999048f,0.601191525f,-0.412048514f,-0.678737757f},
{0.092993561f,0.586269114f,-0.413509146f,-0.690399095f},
{0.082806236f,0.577263359f,-0.401357700f,-0.706273416f},
{0.101036459f,0.563174932f,-0.406841015f,-0.712113768f},
{0.099690763f,0.555010336f,-0.393875927f,-0.725869845f},
{0.115438569f,0.545089079f,-0.393097008f,-0.731455108f}}};
/* Distance to the handle axis in attachment-parent coordinates. */
static float center238(void *a,float *pose,u32 joint,float weight,float limit){
    const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
    float rel[7],p[3],v[3],z[]={0,0,1},palm[]={-5.790964f,-2.860127f,-.117639f};
    if(!attachment_relative_pose(matrix(a,joint),matrix(a,12),rel))return -1;
    attachment_rotate(rel+3,palm,p);
    attachment_rotate(pose+4,z,v);
    float dot=0,r=0;
    for(int j=0;j<3;j++){p[j]+=rel[j]-pose[j];dot+=p[j]*v[j];}
    for(int j=0;j<3;j++){p[j]-=dot*v[j];r+=p[j]*p[j];}
    r=att_sqrt(r);
    if(r>limit)weight*=limit/r;
    for(int j=0;j<3;j++)pose[j]+=weight*p[j];
    return r;
}
static const float turn309[][3]={
{-0.981806811f,0.098506384f,-0.162332616f},
{-0.895687329f,0.244874841f,-0.371187986f},
{-0.731924018f,0.455131299f,-0.507092430f},
{-0.410116650f,0.637670227f,-0.652059058f},
{-0.033152742f,0.772646711f,-0.633969996f},
{0.334452758f,0.773039059f,-0.539028725f}};
static const float join309[][3]={
{-0.160130402f,-0.097541059f,-0.982264728f},
{0.737989915f,-0.139014041f,-0.660337778f},
{0.994982517f,-0.062679427f,0.077981282f},
{0.564280573f,0.151113318f,0.811635510f},
{-0.150266771f,0.318228334f,0.936029180f},
{-0.547458455f,0.488966619f,0.679117725f},
{-0.758706467f,0.560624035f,0.331760741f}};
static const float seat309[][3]={
{-0.845750800f,0.480505664f,-0.231991145f},
{-0.800114466f,0.439634523f,-0.408091078f},
{-0.725133626f,0.394233002f,-0.564589732f},
{-0.632377964f,0.342929844f,-0.694620208f},
{-0.531849363f,0.286027419f,-0.797072500f},
{-0.406889851f,0.214835619f,-0.887854890f},
{-0.249450559f,0.133068042f,-0.959201394f},
{-0.072278633f,0.047559033f,-0.996249937f},
{0.111676308f,-0.040218650f,-0.992930442f},
{0.289479402f,-0.121750856f,-0.949409503f},
{0.446631066f,-0.193641687f,-0.873512214f},
{0.583938437f,-0.259278211f,-0.769279345f},
{0.694582402f,-0.305756759f,-0.651205107f},
{0.777024533f,-0.340449161f,-0.529459388f},
{0.833947291f,-0.374350468f,-0.405454859f},
{0.877138576f,-0.398112762f,-0.268578008f},
{0.902867544f,-0.410950648f,-0.126292367f},
{0.909269232f,-0.415884663f,0.016413723f},
{0.897772309f,-0.413213578f,0.152510390f},
{0.872608341f,-0.403400643f,0.275359046f},
{0.842271994f,-0.386809325f,0.375441652f}
};
static const float finish309[2][28][3]={
{
{0.21493957f,0.18785500f,0.95839005f},
{0.24161050f,0.27640664f,0.93017404f},
{0.30897062f,0.41077802f,0.85778702f},
{0.29247009f,0.44745217f,0.84513183f},
{0.24956413f,0.50990733f,0.82323281f},
{0.22792630f,0.51732891f,0.82487599f},
{0.21835322f,0.50151836f,0.83713870f},
{0.20900074f,0.48987076f,0.84637186f},
{0.20126924f,0.48416836f,0.85151142f},
{0.19431045f,0.48479331f,0.85277130f},
{0.19093905f,0.48732352f,0.85209041f},
{0.18768173f,0.48712100f,0.85292948f},
{0.18675399f,0.48694500f,0.85323356f},
{0.18593091f,0.48602384f,0.85393824f},
{0.18454578f,0.48581552f,0.85435715f},
{0.18212424f,0.48501306f,0.85533215f},
{0.18124758f,0.48433915f,0.85590006f},
{0.17675238f,0.48118852f,0.85861296f},
{0.17383351f,0.48258054f,0.85842759f},
{0.17063234f,0.48032690f,0.86033173f},
{0.16719168f,0.47786075f,0.86237813f},
{0.16620243f,0.47592209f,0.86364050f},
{0.15760071f,0.47607355f,0.86516819f},
{0.15324324f,0.47173328f,0.86832265f},
{0.14393381f,0.46604505f,0.87297484f},
{0.13830689f,0.46345478f,0.87526046f},
{0.12432653f,0.46468425f,0.87670489f},
{0.11101579f,0.46578149f,0.87790836f}},
{
{0.29235593f,0.44740099f,0.84519842f},
{0.24428450f,0.51534665f,0.82142736f},
{0.22673678f,0.51147603f,0.82884420f},
{0.21358448f,0.49601770f,0.84163419f},
{0.20384866f,0.48625312f,0.84970796f},
{0.19741699f,0.48486949f,0.85201415f},
{0.19021917f,0.48574032f,0.85315474f},
{0.18811542f,0.48714111f,0.85282245f},
{0.18500475f,0.48642882f,0.85390880f},
{0.18341823f,0.48505003f,0.85503463f},
{0.17769984f,0.48179241f,0.85807858f},
{0.17338287f,0.48267169f,0.85846749f},
{0.16973454f,0.48021502f,0.86057174f},
{0.16645214f,0.47757271f,0.86268070f},
{0.16378872f,0.47725693f,0.86336497f},
{0.15651560f,0.47578091f,0.86552608f},
{0.15391639f,0.47379274f,0.86708142f},
{0.14929328f,0.46786030f,0.87110175f},
{0.13898288f,0.46231943f,0.87575367f},
{0.12240886f,0.46414280f,0.87726138f},
{0.10450593f,0.46818083f,0.87743104f},
{0.08716134f,0.47964075f,0.87312522f},
{0.05923599f,0.49782148f,0.86525422f},
{0.02190718f,0.52730366f,0.84939445f},
{-0.02802326f,0.56721155f,0.82309523f},
{-0.07656475f,0.61270972f,0.78659051f},
{-0.14903924f,0.65078091f,0.74449413f},
{-0.23059416f,0.66862823f,0.70693891f}}};
static const float stop309[21][3]={
{-0.29506681f,-0.37542501f,-0.87863055f},
{-0.28978104f,-0.37746680f,-0.87951450f},
{-0.28733769f,-0.37392423f,-0.88182635f},
{-0.28176927f,-0.37144837f,-0.88466501f},
{-0.27248870f,-0.36418084f,-0.89057410f},
{-0.25947574f,-0.35567506f,-0.89786836f},
{-0.24184126f,-0.34898159f,-0.90538647f},
{-0.22255856f,-0.33992161f,-0.91374011f},
{-0.20202449f,-0.33164459f,-0.92151938f},
{-0.17915809f,-0.32134826f,-0.92985895f},
{-0.15469050f,-0.30976849f,-0.93814409f},
{-0.12860659f,-0.29544626f,-0.94666354f},
{-0.10272938f,-0.28427911f,-0.95322194f},
{-0.07664136f,-0.26732196f,-0.96055456f},
{-0.04989096f,-0.25621393f,-0.96533171f},
{-0.02161230f,-0.24618127f,-0.96898281f},
{0.00419667f,-0.23767264f,-0.97133625f},
{0.03257042f,-0.22739922f,-0.97325678f},
{0.05960880f,-0.21926971f,-0.97384166f},
{0.06957530f,-0.21482349f,-0.97417152f},
{0.06957530f,-0.21482349f,-0.97417152f}};

static unsigned release309(void);
static unsigned arrival309(void);
static unsigned finish_musou309(unsigned slot);
/* Follow the cut axis without changing wrist roll. Rotate the offset around
   the right palm as well, so a curved hilt does not orbit the fingers. */
static void align309(void *a,float *pose,const float (*curve)[3],unsigned last,float t,float weight)
{
    if(!(weight>0.f && t>=0.f))return;
    if(t>last)t=(float)last;
    unsigned lo=(unsigned)t,hi=lo<last?lo+1:lo;
    float dir[3],r=0;
    for(unsigned k=0;k<3;k++){
        dir[k]=curve[lo][k]+(t-lo)*(curve[hi][k]-curve[lo][k]);
        r+=dir[k]*dir[k];
    }
    if(!(r>.01f))return;
    r=att_sqrt(r);
    for(unsigned k=0;k<3;k++)dir[k]/=r;
    const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,12);
    const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    float rel[7],local[4],want[3],axis[3]={0,0,1},v[3];
    if(!parent||!attachment_relative_pose(parent,identity,rel))return;
    unsigned half=u16(a,HEADING)>>1;
    float yaw[4]={0,world_sin(half),0,world_sin(half+16384)};
    attachment_multiply(rel+3,yaw,local);
    attachment_rotate(local,dir,want);
    attachment_rotate(pose+4,axis,v);
    float step[4]={v[1]*want[2]-v[2]*want[1],v[2]*want[0]-v[0]*want[2],
                   v[0]*want[1]-v[1]*want[0],1.f+v[0]*want[0]+v[1]*want[1]+v[2]*want[2]};
    if(!(step[3]>.01f))return;
    float inv=weight/att_sqrt(2.f*step[3]);
    r=0;
    for(unsigned k=0;k<4;k++){
        step[k]=step[k]*inv+(k==3?1.f-weight:0.f);
        r+=step[k]*step[k];
    }
    if(!(r>.01f))return;
    r=att_sqrt(r);
    for(unsigned k=0;k<4;k++)step[k]/=r;
    float palm[3]={-5.790964f,-2.860127f,-.117639f},before[3],after[3],out[4];
    for(unsigned k=0;k<3;k++)before[k]=pose[k]-palm[k];
    attachment_rotate(step,before,after);
    attachment_multiply(step,pose+4,out);
    for(unsigned k=0;k<3;k++)pose[k]=palm[k]+after[k];
    for(unsigned k=0;k<4;k++)pose[4+k]=out[k];
}
/* Musou insertion: use the line through the two current hands.
 * Continue through the socket handoff and release during the rest pose. */
static void guide310(void *a,float *pose,unsigned joint,float frame)
{
    float w=enhanced_sheathe_ease(frame,17.f,20.f)*(1.f-enhanced_sheathe_ease(frame,90.f,99.f));
    if(!(w>0.f))return;
    const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
    int left=joint==8;
    float rel[7],other[3],dir[3],v[3],z[3]={0,0,1};
    float palm[3]={left?5.790964f:-5.790964f,-2.860127f,-.117639f};
    float opposite[3]={-palm[0],palm[1],palm[2]};
    offset312(a,left?palm:opposite);
    if(!attachment_relative_pose(matrix(a,joint),matrix(a,left?12:8),rel))return;
    attachment_rotate(rel+3,opposite,other);
    float len=0.f;
    for(unsigned i=0;i<3;i++){
        dir[i]=(left?-1.f:1.f)*(rel[i]+other[i]-palm[i]);
        len+=dir[i]*dir[i];
    }
    if(!(len>2500.f&&len<19600.f))return;
    len=att_sqrt(len);
    attachment_rotate(pose+4,z,v);
    float d=0.f;
    for(unsigned i=0;i<3;i++){dir[i]/=len;d+=dir[i]*v[i];}
    if(!(d>.85f))return;
    float step[4]={v[1]*dir[2]-v[2]*dir[1],v[2]*dir[0]-v[0]*dir[2],v[0]*dir[1]-v[1]*dir[0],1.f+d};
    float inv=w/att_sqrt(2.f*(1.f+d)),sum=0.f,q[4],before[3],after[3];
    for(unsigned i=0;i<4;i++){step[i]=step[i]*inv+(i==3?1.f-w:0.f);sum+=step[i]*step[i];}
    sum=att_sqrt(sum);
    for(unsigned i=0;i<4;i++)step[i]/=sum;
    for(unsigned i=0;i<3;i++)before[i]=pose[i]-palm[i];
    attachment_rotate(step,before,after);
    attachment_multiply(step,pose+4,q);
    for(unsigned i=0;i<3;i++)pose[i]=palm[i]+after[i];
    for(unsigned i=0;i<4;i++)pose[i+4]=q[i];
}
static float clock244(void);
static unsigned contact243(void);
static struct {void *actor;unsigned area,stamp;float f,zero;unsigned ready;} flow244;
static unsigned alive244(void *a,float f){
    if(fx95_release()&&last238.actor==a&&last238.area==byte(a,AREA)&&sample_sequence-last238.stamp<=65u){
        if(flow244.actor!=a||flow244.area!=byte(a,AREA)||sample_sequence-flow244.stamp>6||f+.5f<flow244.f){
            flow244.ready=0;
        }
        flow244.actor=a;flow244.area=byte(a,AREA);flow244.stamp=sample_sequence;flow244.f=f;
        if(!flow244.ready&&f>=8.f){
            flow244.zero=clock244()-f/34.5f;
            flow244.ready=1;
        }
        return 1;
    }
    return flow244.actor==a&&flow244.area==byte(a,AREA)&&sample_sequence-flow244.stamp<=5u&&
           f>=11.f&&f>=flow244.f-.1f&&f<24.f;
}
static float phase243(float f){
    if(f<=9.2f)return f*1.74f;
    if(!contact243()||!flow244.ready){
        if(f>=14.6f)return 25.f;
        if(f>=12.52f)return 21.f+(f-12.52f)*(4.f/2.08f);
        return 16.008f+(f-9.2f)*(4.992f/3.32f);
    }
    /* Elapsed simulation seconds, relative to flash onset, include hit stop. */
    float t=(clock244()-flow244.zero)*30.f-8.f;
    static const float knots[]={16.008f,16.01f,16.09f,16.25f,16.6f,17.4f,18.8f,21.0f,22.9f,25.f};
    if(!(t>0))return knots[0];
    if(t>=9)return knots[9];
    unsigned k=(unsigned)t;return knots[k]+(t-k)*(knots[k+1]-knots[k]);
}
static void flash238(void *a,float *pose,u32 joint,float f){
    if((joint!=8&&joint!=12&&joint!=2)||!(f>=0&&f<=24.f)||last238.actor!=a||last238.area!=byte(a,AREA)||sample_sequence-last238.stamp>65u)return;
    static const float blade239[27][4]={{-0.073644029f,-0.548155239f,0.298993223f,0.777628088f},
{-0.060305953f,-0.561538081f,0.275281642f,0.777983415f},
{-0.016614842f,-0.567316875f,0.239894385f,0.787607894f},
{0.001322684f,-0.569080208f,0.241850227f,0.785909941f},
{0.021517547f,-0.572623194f,0.255115319f,0.778816953f},
{0.037994474f,-0.596177113f,0.270128079f,0.755089459f},
{0.018079062f,-0.641874501f,0.296541173f,0.706918386f},
{-0.031689469f,-0.699120798f,0.330910192f,0.633027908f},
{-0.099674242f,-0.760330672f,0.346594276f,0.540217292f},
{-0.141261463f,-0.788783073f,0.335552222f,0.495248593f},
{-0.180229414f,-0.784908066f,0.329890052f,0.492553794f},
{-0.119872947f,-0.757757149f,0.279122780f,0.577516280f},
{-0.056436447f,-0.666897358f,0.211378823f,0.712307402f},
{0.090716369f,-0.536353600f,0.170211973f,0.821658835f},
{0.071377496f,-0.396484494f,0.179261756f,0.897535805f},
{0.062203748f,-0.215199854f,0.236904270f,0.945355004f},
{0.029680892f,-0.024214377f,0.337923717f,0.940393678f},
{-0.006690131f,0.095609236f,0.447165797f,0.889301336f},
{-0.018387851f,0.142933895f,0.551339186f,0.821740160f},
{-0.022574490f,0.185453440f,0.656246844f,0.731052319f},
{-0.019426631f,0.234805879f,0.741189148f,0.628591642f},
{0.008057637f,0.266646625f,0.787154590f,0.556077605f},
{0.030209484f,0.278512837f,0.818899823f,0.500920220f},
{0.025489414f,0.277039852f,0.848827798f,0.449544859f},
{0.018071484f,0.285134797f,0.863730988f,0.415138951f},
{0.009225944f,0.297235039f,0.870143787f,0.392958018f},
{0.002914136f,0.301493558f,0.874862482f,0.379089410f}};
    static const float keys[27][4]={{-0.065178317f,-0.549869073f,0.289306175f,0.780831433f},
{-0.051584447f,-0.563031035f,0.265619621f,0.780884957f},
{-0.007086562f,-0.570015956f,0.229494248f,0.788900488f},
{0.009585509f,-0.569859268f,0.232270271f,0.788174507f},
{0.029135799f,-0.573728590f,0.244519557f,0.781150943f},
{0.046991301f,-0.596541177f,0.260761342f,0.757584295f},
{0.027835706f,-0.642590790f,0.287732091f,0.709586143f},
{-0.021416958f,-0.699945816f,0.323488154f,0.636374562f},
{-0.088673812f,-0.761980626f,0.340552034f,0.543642155f},
{-0.130147935f,-0.791024883f,0.329491359f,0.498775094f},
{-0.169535152f,-0.787030019f,0.324577642f,0.496478535f},
{-0.109217685f,-0.759727199f,0.272587326f,0.580157074f},
{-0.039786410f,-0.650381048f,0.252521872f,0.715300103f},
{0.022307274f,-0.383730547f,0.256094368f,0.886943588f},
{0.001973229f,-0.073776502f,0.276445633f,0.958191498f},
{-0.046205750f,0.206978184f,0.323459832f,0.922170699f},
{-0.093395811f,0.424842946f,0.172716279f,0.883716460f},
{-0.148048440f,0.638151600f,0.018620208f,0.755312838f},
{-0.153813703f,0.820975258f,-0.033828847f,0.548813793f},
{-0.112714565f,0.950221127f,-0.050034501f,0.286132460f},
{-0.068901647f,0.995155910f,-0.068781977f,-0.013649811f},
{-0.025702900f,0.957430732f,-0.082424916f,-0.275448521f},
{-0.049748706f,0.883410211f,-0.089160312f,-0.457342218f},
{-0.139003837f,0.774076881f,-0.097573873f,-0.609887083f},
{-0.304184831f,0.602239700f,0.002548177f,-0.738087013f},
{-0.356543934f,0.400931490f,0.068250043f,-0.841113723f},
{-0.327330285f,0.159069597f,0.135678652f,-0.921489583f}};
    const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
    const float unit[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    float rel[7],q[4],w[4],l[4],r=0,d=0;
    if(!attachment_relative_pose(matrix(a,joint),unit,rel))return;
    unsigned half=u16(a,HEADING)>>1;
    float yaw[4]={0,world_sin(half),0,world_sin(half+16384)};
    const float (*track)[4]=joint==12?blade239:keys;
    float at=phase243(f),t=enhanced_sheathe_ease(f,0,3.5f);
    unsigned i=(unsigned)at;
    const float *prev=guide235[last238.id==13][80];
    for(int j=0;j<4;j++){q[j]=track[i][j]+(track[i+1][j]-track[i][j])*(at-i);d+=q[j]*prev[j];}
    for(int j=0;j<4;j++){q[j]=q[j]*t+(1-t)*(d<0?-prev[j]:prev[j]);r+=q[j]*q[j];}
    if(r<.01f)return;
    r=att_sqrt(r);
    for(int j=0;j<4;j++)q[j]/=r;
    attachment_multiply(yaw,q,w);
    attachment_multiply(rel+3,w,l);
    for(int j=0;j<4;j++)pose[j+4]=l[j];
}
static unsigned enhanced_scabbard_pose(void *a,float *pose,u32 *joint,u32 *closed)
{
    if(!attachment_pose(a,10,pose,joint,closed))return 0;
    if(back_rest[1].owner!=a||back_rest[1].epoch!=byte(a,AREA)||
       back_rest[1].model!=word(a,0x23a4))return 1;
    const float *back=back_rest[1].pose;
    if(!(back[8]>.01f&&back[9]>.01f&&back[10]>.01f))return 1;
    float frame=real(a,FRAME);
    if(frame<=5.f){
        for(unsigned i=0;i<12;++i)pose[i]=back[i];
        *joint=2;
    }else if(frame<23.f){
        const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
        float rel[7],origin[3],rotation[4];
        if(!attachment_relative_pose(matrix(a,*joint),matrix(a,2),rel))return 1;
        attachment_rotate(rel+3,back,origin);
        attachment_multiply(rel+3,back+4,rotation);
        float t=(frame-5.f)/18.f;
        t=t*t*(3.f-2.f*t);
        for(unsigned i=0;i<3;++i){
            origin[i]+=rel[i];
            pose[i]=origin[i]+(pose[i]-origin[i])*t;
        }
        for(unsigned i=8;i<11;++i)pose[i]=back[i]+t*(pose[i]-back[i]);
        float dot=0,norm=0;
        for(unsigned i=0;i<4;++i)dot+=rotation[i]*pose[4+i];
        for(unsigned i=0;i<4;++i){
            pose[4+i]=rotation[i]*(1.f-t)+pose[4+i]*(dot<0?-t:t);
            norm+=pose[4+i]*pose[4+i];
        }
        if(norm>.00001f){
            float inverse=1.f/att_sqrt(norm);
            for(unsigned i=4;i<8;++i)pose[i]*=inverse;
        }
    }
    unsigned id=holds235(a);
    if(id&&frame>12.f&&*joint==8){
        offset312(a,pose);
        if(active_radiance_grip(a)==id){last238.actor=a;last238.area=byte(a,AREA);last238.id=id;last238.stamp=sample_sequence;}
        const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
        const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        float rel[7];
        if(!attachment_relative_pose(matrix(a,*joint),identity,rel))return 1;
        float at=frame<80.f?frame:80.f;unsigned j=at<80.f?(unsigned)at:79,half=u16(a,HEADING)>>1;
        float yaw[4]={0,world_sin(half),0,world_sin(half+16384)};
        const float *l=guide235[id==13][j],*r=guide235[id==13][j+1];
        if(id==13&&frame>80.f){
            at=frame<118.f?frame:118.f;j=at<118.f?(unsigned)at:117;
            l=guide313[j-80];r=guide313[j-79];
        }
        float q[4],world235[4],local[4],norm=0,dot=0,t=at-j;
        for(unsigned k=0;k<4;k++)q[k]=l[k]+(r[k]-l[k])*t;
        attachment_multiply(yaw,q,world235);
        attachment_multiply(rel+3,world235,local);
        float w=enhanced_sheathe_ease(frame,12.f,24.f);
        for(unsigned k=0;k<4;k++)dot+=local[k]*pose[4+k];
        for(unsigned k=0;k<4;k++){
            q[k]=(1.f-w)*pose[4+k]+(dot<0?-w:w)*local[k];norm+=q[k]*q[k];
        }
        if(norm>.01f){
            norm=att_sqrt(norm);
            for(unsigned k=0;k<4;k++)pose[4+k]=q[k]/norm;
        }
        if(frame>52.f)center238(a,pose,*joint,enhanced_sheathe_ease(frame,52.f,62.f),5.f);
    }
    return 1;
}

static struct {void *actor,*scabbard;unsigned area;float start[7];} radiance_scabbard_transfer;
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
static unsigned fx95_release(void);
#endif
static unsigned radiance_scabbard_pose(void *a,void *object,const float *back,float *pose,u32 *joint,u32 *closed)
{
    float frame=real(a,FRAME);
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
    /* Slot 93 also runs directly from charge with the blade out. */
    if(!alive244(a,frame)){
        radiance_scabbard_transfer.actor=0;
        for(unsigned i=0;i<12;++i)pose[i]=back[i];
        *joint=2;*closed=1;
        return 1;
    }
#endif
    if(frame<RADIANCE_FLASH_HIT_BEGIN){
        radiance_scabbard_transfer.actor=0;
        if(!attachment_pose(a,10,pose,joint,closed))return 0;
        flash238(a,pose,*joint,frame);
        return 1;
    }
    if(!(frame>=0&&frame<10000&&back[8]>.01f&&back[9]>.01f&&back[10]>.01f))return 0;
    /* The flash donor stops driving the left attachment at donor F20.
     * Freeze the release in back-joint space so the rotating left hand
     * cannot change the quaternion path after the item leaves the grip. */
    float progress=(frame-RADIANCE_FLASH_HIT_BEGIN)/9.f;
    if(progress<1.f&&(radiance_scabbard_transfer.actor!=a||radiance_scabbard_transfer.scabbard!=object||
                      radiance_scabbard_transfer.area!=byte(a,AREA))){
        float sample=radiance_flash_sample(frame);
        if(sample>19.f)sample=19.f;
        if(!attachment_clip_pose(0x500+RADIANCE_FLASH_DONOR,sample,10,pose,joint,closed)||*joint!=8)return 0;
        const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
        float relative[7],point[3];
        flash238(a,pose,*joint,8.f);
        if(!attachment_relative_pose(matrix(a,2),matrix(a,8),relative))return 0;
        attachment_rotate(relative+3,pose,point);
        attachment_multiply(relative+3,pose+4,radiance_scabbard_transfer.start+3);
        for(unsigned i=0;i<3;++i)radiance_scabbard_transfer.start[i]=relative[i]+point[i];
        radiance_scabbard_transfer.actor=a;
        radiance_scabbard_transfer.scabbard=object;
        radiance_scabbard_transfer.area=byte(a,AREA);
    }
    for(unsigned i=0;i<12;++i)pose[i]=back[i];
    if(progress<1.f){
        const float *start=radiance_scabbard_transfer.start;
        float t=progress*progress*(3.f-2.f*progress),dot=0,norm=0;
        for(unsigned i=0;i<3;++i)pose[i]=(1.f-t)*start[i]+t*back[i];
        for(unsigned i=0;i<4;++i)dot+=start[3+i]*back[4+i];
        for(unsigned i=0;i<4;++i){
            pose[4+i]=(1.f-t)*start[3+i]+(dot<0?-t:t)*back[4+i];
            norm+=pose[4+i]*pose[4+i];
        }
        if(!(norm>.00001f))return 0;
        norm=att_sqrt(norm);
        for(unsigned i=4;i<8;++i)pose[i]/=norm;
    }
    /* Keep the original transfer position. After detaching, express
       the same reference orientation in the back joint for both clocks. */
    if(frame>=8.f&&frame<24.f){
        float orig[4],dot=0,norm=0,t=enhanced_sheathe_ease(frame,15.f,24.f);
        for(unsigned j=0;j<4;j++)orig[j]=pose[j+4];
        flash238(a,pose,2,frame);
        for(unsigned j=0;j<4;j++)dot+=orig[j]*pose[j+4];
        for(unsigned j=0;j<4;j++){
            pose[j+4]=pose[j+4]*(1.f-t)+(dot<0?-t:t)*orig[j];
            norm+=pose[j+4]*pose[j+4];
        }
        if(norm>.01f){norm=att_sqrt(norm);for(unsigned j=0;j<4;j++)pose[j+4]/=norm;}
    }
    *joint=2;*closed=1;
    return 1;
}

static float enhanced_sheathe_ease(float frame,float start,float end)
{
    if(frame<=start)return 0.f;
    if(frame>=end)return 1.f;
    float t=(frame-start)/(end-start);
    return t*t*(3.f-2.f*t);
}

/* Turn the blade while the hands approach. Once aligned, guide the tip
 * onto the sheath axis and keep that direction through insertion. */
/* Right-weapon orientation correction in the common 249 grip basis.
 * Do not replace the wrist translation or the final sheath constraint. */
static unsigned active_radiance_grip(void *a);

static const unsigned long long upper237[2][19][81]={{{0x0107d3ee100ecfd6ULL,0x01073ff2fffe8fdfULL,0x0107e3fe0ff9cfe0ULL,0x010a280cffffcfc6ULL,0x010d2c1cd0134f8cULL,0x010ff024202a4f50ULL,0x0110142ea0440f2bULL,0x010f3c38a056cf11ULL,0x010ef04540670edaULL,0x010f1852007f0e8aULL,0x010ec05ae08cce53ULL,0x01108c66809c8dd9ULL,0x0112086e10978d84ULL,0x011334709083cd62ULL,0x011394714063cd65ULL,0x01137c73d0634d51ULL,0x0112ac77c04d4d4aULL,0x0111b47990430d52ULL,0x0111047720420d77ULL,0x01116c70b0484da4ULL,0x0112c06650568dd4ULL,0x0114605da0538deeULL,0x0114c85060730e28ULL,0x0114b03fa0934e6cULL,0x01146c2b3098cebaULL,0x0114501340758f02ULL,0x01139c03403a8f33ULL,0x011297e58feb0f37ULL,0x0112b3c5df9c8ec7ULL,0x01142ba88f644df4ULL,0x0115f7900f34cce9ULL,0x0115b37d2f0b0c0aULL,0x0116976deedecaf6ULL,0x0116b7679ebb4a5aULL,0x01165f683eb04a59ULL,0x0115576b2ec14ac6ULL,0x0114136cbed68b27ULL,0x0113076b2ee5cb48ULL,0x01112766aee54b3bULL,0x010f5f5e2ed44acfULL,0x010dff558ebd0a3aULL,0x010cfb4eeeab09b8ULL,0x010ba3441eb6891bULL,0x010a4b3fdeb788dfULL,0x0109bb3caeb6089eULL,0x010a833a8e9b0819ULL,0x010c3f398e80c789ULL,0x010d83354e79c6d6ULL,0x010f7f355e8b06d1ULL,0x0111eb368ea6c6f0ULL,0x011453377ec9c709ULL,0x0115cb364efc8720ULL,0x01171f367f1b4723ULL,0x01182f367f52474dULL,0x0119bb38bf6d075aULL,0x011ac739df684737ULL,0x011be33aaf61c700ULL,0x011c273a6f5ec6e4ULL,0x011b13390f648708ULL,0x011a07375f68471eULL,0x011837362f72476eULL,0x01164b364f7987d6ULL,0x01143736df7dc841ULL,0x01138f37af7e886eULL,0x01118b383f72c8b5ULL,0x010f7f36cf61c8c0ULL,0x010dc7342f4cc898ULL,0x010c73300f3cc83eULL,0x010bf72f1f410837ULL,0x010aaf292f3a47abULL,0x0109ab213f37c6cfULL,0x0109231b0f3305f6ULL,0x01097b1d3f23061dULL,0x0109b3263f134724ULL,0x010b332c5f2907dbULL,0x010c832ddf39c7ffULL,0x010d2b303f4b8846ULL,0x010db7343f5b08acULL,0x010d7337ef674914ULL,0x010dab397f674932ULL,0x010cab39ef6e4959ULL},
{0x010c28526fc2ceceULL,0x010bfc4e2fd20eebULL,0x010afc401fd14f39ULL,0x0109682b2fc3cf90ULL,0x010828135fb8cfc8ULL,0x01074005ffb6cfd9ULL,0x01084bfd2fc64fd6ULL,0x01096bfbefd4cfceULL,0x010927fb1fe10fd2ULL,0x010827fcbfe28fdcULL,0x010813ffffe74fddULL,0x01060ffc2fda0fe9ULL,0x010403fd7fd4cff3ULL,0x0101bc053fd38ff9ULL,0x01fff8104fdb8ff4ULL,0x01ffb416afce8feaULL,0x01001c19ffe14fe8ULL,0x0101b019afee0fe8ULL,0x0103c01a1febcfe2ULL,0x01053c1c4fd64fd5ULL,0x010618203fac0fbeULL,0x0105d423df8f0facULL,0x010798299f5f4f78ULL,0x0109ac348f358f24ULL,0x010b3c452f1fcebbULL,0x010bec573f224e54ULL,0x010bac5fdf4cce45ULL,0x010a1c756f6ccdccULL,0x01073889af888d3cULL,0x01034c987f974cb7ULL,0x01ffa49c9fb7cc9bULL,0x01ff5499ffe8ccc6ULL,0x01fe289820198cdaULL,0x01ff148e8045cd3eULL,0x0101647b8059cdf0ULL,0x01047c6020484ebdULL,0x0106f449c02b8f34ULL,0x01083442e0154f4dULL,0x010a344220050f3eULL,0x010be0485ffacf0eULL,0x010d24506ff68ed4ULL,0x010df0562ff00ea7ULL,0x010e005b9fc98e7fULL,0x010efc5cbfb40e62ULL,0x010fac5e9fa74e45ULL,0x011074633fbd0e20ULL,0x011090692fdc8df9ULL,0x010f5473afe50dbdULL,0x010e2474dfe2cdc8ULL,0x010d146fafde0e02ULL,0x010b8066bfd7ce5bULL,0x0109e85d8fb74ea4ULL,0x0108d0577fa70eceULL,0x01072c4d8f864f05ULL,0x0105d846ff830f2dULL,0x010554465f8d0f38ULL,0x01048c474f984f3cULL,0x010428474f9d0f40ULL,0x010478450f8d0f42ULL,0x0104a8431f810f44ULL,0x0105343e4f6d0f4aULL,0x0105ac3a4f5c8f4dULL,0x010688380f4acf43ULL,0x010664387f474f40ULL,0x0107ec39ff3bcf26ULL,0x01097c3f3f318efaULL,0x010ab446bf284ec3ULL,0x010b484faf1e0e84ULL,0x010b78507f104e6fULL,0x010b605baeff4e1aULL,0x010a1c6a4ef00db0ULL,0x01082876eef0cd5dULL,0x010788751f108d98ULL,0x010968676f400e21ULL,0x0108305ecf514e76ULL,0x0106785d1f5a0e95ULL,0x0105805a4f57ceacULL,0x0104f454bf518ecbULL,0x0105344fcf408ed8ULL,0x0105384dbf410ee4ULL,0x0105ec4c3f30cedaULL},
{0x0109782d7ffe8f90ULL,0x010924280ffa4fa2ULL,0x0108041d4ff50fc4ULL,0x01064c0c3ff28fe6ULL,0x010463f7dff40ff3ULL,0x0102a7e74ff3cfe8ULL,0x0101ebdf3ff00fdbULL,0x01026fde2feccfd7ULL,0x010347df0fed8fd7ULL,0x01047fe58febcfdeULL,0x01055becefe90fe4ULL,0x010617f3dfeb8fe7ULL,0x0106f7fc2ff0cfe6ULL,0x010824030ff78fddULL,0x010944080fffcfd2ULL,0x010a0409f006cfc9ULL,0x010a5008e00e0fc7ULL,0x010a540610154fc7ULL,0x010a6c02b0170fc7ULL,0x010ad3fe70124fc3ULL,0x010b4bfaf00a8fbeULL,0x010baff90ffe4fb9ULL,0x010bcff84fee0fb6ULL,0x010bb7f50fdd8fb4ULL,0x010b77efbfcd4fafULL,0x010ac3eaffc40fb0ULL,0x0109a7e93fd34fbcULL,0x010857ebffe2cfceULL,0x0106ffeeffef8fddULL,0x01058bf2cff98feaULL,0x01051bf1e0088fecULL,0x010573ee80160fe6ULL,0x0105cbeb501d4fdfULL,0x01065fe870224fd7ULL,0x010733e63025cfcdULL,0x0108dbe2c02c4fb9ULL,0x010a67df10368fa0ULL,0x010aa3de50440f99ULL,0x010adbdcd04f8f90ULL,0x010b1bdbf05acf87ULL,0x010b57dc20660f80ULL,0x010babdcc0710f79ULL,0x010c23dc60818f6aULL,0x010c67da60914f59ULL,0x010c6bd850a18f4aULL,0x010c9bd500aecf35ULL,0x010c7fd2e0b38f2dULL,0x010c4bd140aa8f31ULL,0x010b7bd000a1cf3eULL,0x010a77d2a0910f5cULL,0x0109d7d6307c4f78ULL,0x01091bd9d069cf91ULL,0x0108b3da20540f9dULL,0x0108dbd9703c0fa1ULL,0x010917d7e0288f9fULL,0x010987d6701b0f99ULL,0x010a17d5300dcf91ULL,0x010aa7d340024f86ULL,0x010b53d13ff90f78ULL,0x010c17d03ff60f6cULL,0x010cc3cfbff6cf62ULL,0x010cffcf0ff98f5cULL,0x010cfbcea0040f5bULL,0x010ca3cd700ecf5cULL,0x010c33cc601a8f5dULL,0x010bbbcb5026cf5dULL,0x010b73caa0310f5dULL,0x010b03ca903c8f5fULL,0x010a8fcb30470f64ULL,0x010a53cb0051cf62ULL,0x010a8fcad05bcf5bULL,0x010b67cc505b8f57ULL,0x010cbfd140564f58ULL,0x010da3d52043cf5dULL,0x010e3fd550400f55ULL,0x010e53d7803b0f5bULL,0x010e57da20360f63ULL,0x010e27dd7030cf6eULL,0x010dc7e1702f4f7dULL,0x010de3e170344f7aULL,0x010df3e18036cf79ULL},
{0x010633c8805e4f78ULL,0x01063bc7d0694f71ULL,0x010607c76070cf6dULL,0x0105c7c7c06f8f71ULL,0x010563cb50650f84ULL,0x010503d140548f9fULL,0x0104a7d5504dcfafULL,0x0103ffd4e04c8fb1ULL,0x010423d2c0494fabULL,0x01048bcec0458f9eULL,0x01045fcb30408f95ULL,0x010337c8503ccf90ULL,0x0101fbc570394f8aULL,0x01009fc260398f80ULL,0x01ff37be304b0f6aULL,0x01fe03ba406d4f4aULL,0x01fcfbba10960f31ULL,0x01fbffbd60bd4f20ULL,0x01fb33c130ea8f05ULL,0x01faffc531170ee5ULL,0x01fb97ca91348ed8ULL,0x01fcbfd031468ed7ULL,0x01fe9fd6514f4ee2ULL,0x0100dbdbe14c0ef6ULL,0x010283e121450f08ULL,0x010447e651410f11ULL,0x01052feb6138cf1fULL,0x0105dbed1122cf39ULL,0x010683ed51034f58ULL,0x010727eb10dd0f76ULL,0x0107abefd0a18fa6ULL,0x0107bbf900434fd7ULL,0x01073c02dffa4fe4ULL,0x0106380b1fba4fdeULL,0x01041c12ff87cfcfULL,0x0100c01b4f630fb7ULL,0x01fdd8209f550fa1ULL,0x01fce01f4f5f8fa8ULL,0x01fc481e6f6a0faeULL,0x01fbc01d1f744fb5ULL,0x01fba81b9f7a8fbaULL,0x01fb5c19ff7ecfbeULL,0x01fbc016cf844fc7ULL,0x01fc6813ff848fceULL,0x01fd0811ff7f8fd0ULL,0x01fe14110f750fceULL,0x01ff800f5f6a8fccULL,0x0100e80e6f70cfd0ULL,0x0101d80f9f728fceULL,0x010264142f6e8fc6ULL,0x0102b81a2f6a8fbaULL,0x010350209f66cfaaULL,0x0103fc26ff668f98ULL,0x0104882cef674f86ULL,0x01053032af658f70ULL,0x0105cc37cf614f58ULL,0x0106983aff5d8f45ULL,0x0107a43d8f5b8f31ULL,0x0108d03eff59cf20ULL,0x0109c03f5f578f14ULL,0x010a643f1f554f0dULL,0x010ac03ddf51cf0bULL,0x010ad83b9f518f13ULL,0x010ac0398f538f1eULL,0x010a7436ff564f2cULL,0x0109ec35cf5e8f3cULL,0x010954352f67cf4aULL,0x0108dc354f730f55ULL,0x010894357f7e4f5dULL,0x01089835af894f61ULL,0x0108c8349f8e0f66ULL,0x010904329f8d8f6aULL,0x010888329f758f62ULL,0x0107c0348f610f56ULL,0x01077c34ef5a8f53ULL,0x01078834ff5b4f52ULL,0x0107b034ff5e4f53ULL,0x0107bc34df628f56ULL,0x0107ac357f66cf57ULL,0x0107b834bf678f5aULL,0x0107b8349f6a4f5cULL},
{0x01f04fe2dffc0f66ULL,0x01f107e890004f7bULL,0x01f27ff220038f9cULL,0x01f45ffcb004cfbaULL,0x01f6180520014fcdULL,0x01f7200920000fd5ULL,0x01f7400830030fd6ULL,0x01f6cc0370088fd4ULL,0x01f6bffff0100fd3ULL,0x01f763fbc01acfd8ULL,0x01f86ff5d022cfddULL,0x01f8d7ed50268fd7ULL,0x01f857e290278fc3ULL,0x01f773d8a0310fa4ULL,0x01f697d0e0460f82ULL,0x01f5fbc930590f5cULL,0x01f55bc5b0648f44ULL,0x01f4afc790690f41ULL,0x01f427cc40720f47ULL,0x01f38fcfc0790f48ULL,0x01f30fd3107acf4aULL,0x01f2e7d660750f55ULL,0x01f2efd9c069cf63ULL,0x01f353dd205ccf75ULL,0x01f3dbe33056cf8bULL,0x01f493ebe0560fa1ULL,0x01f553f400514fb4ULL,0x01f65bf750524fc0ULL,0x01f793f700534fcbULL,0x01f947f220524fd5ULL,0x01fb1bf3203a4fe7ULL,0x01fcdff810004ff8ULL,0x01fe17ff3fce0ff8ULL,0x01fe9c080f9f4feaULL,0x01fe18126f75cfcdULL,0x01fc5c1fbf4b8f98ULL,0x01fa342a5f3e8f6aULL,0x01f89c2dcf490f5eULL,0x01f754300f500f51ULL,0x01f64c32ef5bcf46ULL,0x01f59834bf638f3eULL,0x01f53c36df6e4f39ULL,0x01f4fc385f738f33ULL,0x01f518396f710f2fULL,0x01f55039ff680f2aULL,0x01f6183a7f5acf28ULL,0x01f70838bf500f31ULL,0x01f7dc369f484f3aULL,0x01f84034df420f3fULL,0x01f89033cf3b8f40ULL,0x01f8c4341f39cf3fULL,0x01f8d0347f378f3cULL,0x01f8cc35ef34cf35ULL,0x01f890380f314f28ULL,0x01f8703abf2b4f18ULL,0x01f8583d5f268f08ULL,0x01f8103e7f228efeULL,0x01f808402f220ef6ULL,0x01f7c0412f21ceefULL,0x01f798420f20cee9ULL,0x01f76042af22cee6ULL,0x01f728429f29ceeaULL,0x01f74042af2d8eeeULL,0x01f73441ff330ef6ULL,0x01f70840df398efeULL,0x01f710402f3fcf07ULL,0x01f6f03eff45cf0fULL,0x01f7083f2f4a8f13ULL,0x01f7043fbf4d0f13ULL,0x01f718412f4a0f0bULL,0x01f6c4436f460efbULL,0x01f63c453f464eedULL,0x01f608451f5d4efcULL,0x01f648430f71cf15ULL,0x01f68842bf768f1cULL,0x01f6c0430f724f1aULL,0x01f6e4431f6b0f17ULL,0x01f70c429f688f19ULL,0x01f760421f670f1dULL,0x01f77c425f644f1cULL,0x01f78c426f630f1bULL},
{0x01fe0053a0a00ee7ULL,0x01fe4c4b209ccf17ULL,0x01ff2034e08dcf7eULL,0x01ffbc17207e4fcfULL,0x01ff1ff9d08e0fd6ULL,0x01fdbbe550b7cfa3ULL,0x01fcf3de20d24f7eULL,0x01fd2fdf50ca4f88ULL,0x01fdb7e250b80f9eULL,0x01fe67e6b09f0fb8ULL,0x01ff13ebf0868fceULL,0x01ff7ff1b0740fdeULL,0x01ffc7f6c06c4fe5ULL,0x01ffeffd00730fe5ULL,0x01fffc0120644febULL,0x01000402f054cff1ULL,0x01000805804c0ff3ULL,0x0100140820434ff4ULL,0x01001009b034cff7ULL,0x01000c0cd0200ff8ULL,0x01000811900fcff5ULL,0x01000c1710080feeULL,0x0100101b100a0fe8ULL,0x0100201d200d0fe4ULL,0x0100281ed0100fe1ULL,0x0100481ea0210fdfULL,0x01ffcc2010330fdaULL,0x01feec23b0474fccULL,0x01fdc828b05a4fb8ULL,0x01fc882ea0704f9bULL,0x01fb403470854f79ULL,0x01f9f43a4099cf51ULL,0x01f8cc3e40accf2cULL,0x01f7d040a0bc8f0fULL,0x01f6b43c20c60f0fULL,0x01f55c3260c78f23ULL,0x01f41825e0c30f3cULL,0x01f2f81870bc0f4fULL,0x01f2400c50b64f58ULL,0x01f2e401d0b58f66ULL,0x01f3c3f5d0b50f6eULL,0x01f497e9b0b58f6bULL,0x01f5fbd700b64f54ULL,0x01f707c8a0b98f2eULL,0x01f773c1d0ba4f17ULL,0x01f7c7c030a78f21ULL,0x01f82fbdd092cf28ULL,0x01f897bc9081cf2fULL,0x01f907beb0788f40ULL,0x01f97bc330784f57ULL,0x01f9e7c7f07c8f69ULL,0x01fa63ccd0848f79ULL,0x01fadbd16090cf83ULL,0x01fb57d4909dcf87ULL,0x01fbcfd660a58f89ULL,0x01fc6bd780a6cf8dULL,0x01fcefd860a64f92ULL,0x01fd7fd8c0a18f97ULL,0x01fe0bd87099cf9dULL,0x01fe8bd840924fa2ULL,0x01feffd750890fa5ULL,0x01ff73d6a07f4fa9ULL,0x01ffb7d620760facULL,0x01fff7d6406d4fb0ULL,0x01003fd720670fb5ULL,0x010073d810670fb8ULL,0x01009fd9106b0fb8ULL,0x0100c3d9c06e0fb9ULL,0x0100ebda50704fb9ULL,0x01011bda706dcfbaULL,0x01013fdac068cfbdULL,0x01016fdb50638fc0ULL,0x010193dbf05e8fc3ULL,0x0101c3dc60598fc6ULL,0x0101e3dd20564fc8ULL,0x0101fbdec055cfccULL,0x01021be060560fcfULL,0x010237e1d05a0fd0ULL,0x01022fe3505d8fd2ULL,0x01021fe3805f0fd2ULL,0x010227e3705e0fd2ULL},
{0x011f68022d68894fULL,0x0121581cfd8e495aULL,0x0117901b0d34c9aaULL,0x0102dff31d1a4af9ULL,0x01e6afcc6dab0ae2ULL,0x01db1fd0ae868b47ULL,0x01da63eaeec34be2ULL,0x01dd87f84eb1cc6aULL,0x01e48ff4be89cd32ULL,0x01edc7dabe2a0d41ULL,0x01f5f3cb5da7cc47ULL,0x01ff7bdd8d6dcc10ULL,0x010167f2dd6e8c3bULL,0x01fd7fffdd764c58ULL,0x01f783f51dbb0cfbULL,0x01f9a3eb9e168de6ULL,0x0102e3f89e748ebbULL,0x01046011ce9c4eebULL,0x01ff10190eb84f12ULL,0x01fa5c1d3edf0f2cULL,0x01f6b0249f074f2cULL,0x01f3f8273f260f24ULL,0x01f23c2a2f2f8f0dULL,0x01f1202eef30ceeeULL,0x01f028320f390edcULL,0x01edb837bf4c0ea9ULL,0x01eba845ef4c0e40ULL,0x01ebe056ef314dceULL,0x01ee085c7f0e0db6ULL,0x01f39c5b7ee48deeULL,0x01f648507eff0e71ULL,0x01f8984a3f428ee8ULL,0x01faf038efb98f82ULL,0x01fee4273fd18fcaULL,0x01fd40162fc70fe5ULL,0x01f78c12bfce8fcbULL,0x01f3a41f7ff78f92ULL,0x01f66011efd74fc3ULL,0x010037cf1f7bcf90ULL,0x010593a3eeb20de9ULL,0x0108fb74aec54c47ULL,0x01090750eee28a8aULL,0x010623447f160a22ULL,0x0104d7454f54ca8aULL,0x0104f74ecf8d4b55ULL,0x0105535a9fba0c15ULL,0x010613632fc10c82ULL,0x0106cb63ffb84c83ULL,0x0106cf5fdfaf4c4bULL,0x0106375cffbdcc30ULL,0x01056b5bbfe14c2eULL,0x0105035a30078c1eULL,0x0104cf59b02c8c15ULL,0x0104fb58104c0bf2ULL,0x0105575650668bcbULL,0x01061755e081cbaeULL,0x0106e75690988b9fULL,0x0107b759c0ad0bb3ULL,0x01087b5e50c10bd7ULL,0x0108a764a0d24c17ULL,0x01094f69d0e10c3fULL,0x010a376a10ea0c2cULL,0x010a9b6850f28c07ULL,0x010ad763c0fd0bbbULL,0x010a935fc108cb78ULL,0x0109f75cc10c0b51ULL,0x01096359c10bcb2dULL,0x0107276221124bb4ULL,0x01063364e110cbe3ULL,0x0105ab678111cc08ULL,0x01052b6c91148c46ULL,0x0104b7713111cc83ULL,0x01042372710a0c9fULL,0x0101cb7660f4ccedULL,0x01ff7f6a90b94ca9ULL,0x01fdef7430a88d21ULL,0x01015372d0fc4cbeULL,0x0101476f91050c8fULL,0x01009f6d41050c74ULL,0x0100736c61068c68ULL,0x0100a76be1088c5fULL},
{0x0100037320000d5bULL,0x0100134880010b27ULL,0x01fffb405fff8a9aULL,0x01ff5739ffebca20ULL,0x01ff6b41fff94ab6ULL,0x01ff9b4afffecb4eULL,0x01ff6343b000cad4ULL,0x01ff6b3b90020a41ULL,0x01ff8b335004c99bULL,0x01ffd33ce003ca5aULL,0x01000351f0010bbaULL,0x01000354f0008be6ULL,0x0100035390000bd2ULL,0x01ffd75faffe0c78ULL,0x01ff238b0ff64e3aULL,0x01fe839a8ff50eaeULL,0x01fe7f850ff6ce06ULL,0x01fe3f792ff74d96ULL,0x01fd5b8d1ff4ce47ULL,0x01fc8b9bfff30eb2ULL,0x01fbe3a53ff14eebULL,0x01fb4fadeff24f1aULL,0x01fb63b26ff28f32ULL,0x01fc43b2fff74f3aULL,0x01fd6fb4bffccf46ULL,0x01ff0fa910010f0bULL,0x0100678a70040e35ULL,0x0100a364b0054cb6ULL,0x01004b4e90028b87ULL,0x01fff33b60000a3eULL,0x01ffeb3a4fff8a28ULL,0x01ffe7451fff4aedULL,0x01000f6ee0008d2dULL,0x01000380b0000de1ULL,0x0100038eb0000e58ULL,0x01001790e0004e69ULL,0x01006b7390068d5fULL,0x0100af4aa0108b48ULL,0x01006738500fca00ULL,0x01fff736d00649e3ULL,0x01ffcf51a0030bb6ULL,0x01ffdb6e20020d24ULL,0x010007835fffcdf8ULL,0x01001b840fff0dfeULL,0x01001f7b3fffcdacULL,0x01002369c0008cf3ULL,0x01002b5e9001cc69ULL,0x0100335d4002cc58ULL,0x01002f6080038c82ULL,0x01001f5bb0038c44ULL,0x0100135470024bdeULL,0x0100075020014b9fULL,0x0100074e9000cb87ULL,0x0100035100014badULL,0x01000355e0020bf3ULL,0x0100035af0030c3aULL,0x0100035e0003cc62ULL,0x0100035ed003cc6dULL,0x0100035d5003cc59ULL,0x0100075b30038c3dULL,0x0100075ae0030c39ULL,0x0100075df0038c61ULL,0x01000f60f0044c88ULL,0x0100136470048cb4ULL,0x01001365d0048cc4ULL,0x0100176840050ce1ULL,0x0100136c50054d10ULL,0x0100035720008c05ULL,0x01ffff514fff0bafULL,0x0100034fafff0b98ULL,0x0100034d5fff0b74ULL,0x01001b4a1ff8cb40ULL,0x01003b4a7ff14b46ULL,0x01004b43ffcecad3ULL,0x01010757df858be7ULL,0x01010b440f7ccaa7ULL,0x010087490fea4b2eULL,0x01005f4ddff5cb7bULL,0x01003f4ffff90b9cULL,0x010027521ffb0bbcULL,0x01002b538ffb8bd1ULL},
{0x01eb202d80434ed0ULL,0x01eddc30a054cefaULL,0x01ea784f0fd40e37ULL,0x01d2a442cf7c8a47ULL,0x01c8a7f5303d47efULL,0x01cdcbca70d3c8b9ULL,0x01d36bcc80c0ca97ULL,0x01d9cbc610064c4fULL,0x01dfc3cc1fb44d60ULL,0x01eb2be6af600ed5ULL,0x01f86004ff690fb4ULL,0x01fbe41fa01f0fd5ULL,0x01ffe041206acf61ULL,0x0105c842102d8f5fULL,0x01096c22effbcfacULL,0x0106b816d01acfd7ULL,0x01ff242a20720fadULL,0x01fca453101a4f1aULL,0x01fb7086ffa1cd77ULL,0x01fefc9d7f894c79ULL,0x01007c99bf6b0c94ULL,0x01fea4949f458cb1ULL,0x01faac903f234cb0ULL,0x01f540874f064cbaULL,0x01f0687c9ef94cc6ULL,0x01ebb0806ee7cc1bULL,0x01ea2486cece4b80ULL,0x01f0287eaf034cbaULL,0x01f8fc713f748e12ULL,0x0100645d9ffd0ee4ULL,0x01049857e0768eddULL,0x0100701cd0b3cfa5ULL,0x01f9b7aef09c0ee5ULL,0x01f97f8e20d5cdd6ULL,0x01febf70507ccd17ULL,0x01059364d0000ca5ULL,0x010613828f598d9dULL,0x010667bf2f104eeeULL,0x010b74168f2f8f55ULL,0x011a842b6f37cdf5ULL,0x011ad8256f74ce2aULL,0x01168031ff78ce7eULL,0x0110282d5f23ced2ULL,0x010b8433af20cf00ULL,0x010850331f234f26ULL,0x0106d839cf1a0f11ULL,0x010884406f140ee2ULL,0x010b90408f144ec1ULL,0x010de83c4f0b0ea9ULL,0x010e2c3d8efece93ULL,0x010c94418ef84e92ULL,0x010a9042ff058eb3ULL,0x01086840cf154ee3ULL,0x0106983c7f26cf14ULL,0x010544365f384f43ULL,0x010490307f4c4f6aULL,0x0104682c6f654f87ULL,0x01049428af86cfa3ULL,0x0104ac267fae0fb8ULL,0x01053023cfdd0fc7ULL,0x01057820f0128fcdULL,0x0105481da04b8fcaULL,0x0104dc1b607c0fbdULL,0x0103ec1b10a58faaULL,0x0103401d90c18f94ULL,0x0103081d60dd4f7eULL,0x0103001c30f2cf6cULL,0x0104b42a40fe4f39ULL,0x0105602e110b8f1cULL,0x0105782e0110cf16ULL,0x0105cc2cc116cf11ULL,0x0106ac2c811b0f07ULL,0x01079029a1198f0aULL,0x010a0028c109cf08ULL,0x010da01601084f03ULL,0x010f842220e18ef6ULL,0x0108dc2270d5cf56ULL,0x0107f41e40be0f7aULL,0x0107a81b60a64f93ULL,0x01078c1990a5cf97ULL,0x01076c18c0a80f98ULL},
{0x01ff33fa0f038f7fULL,0x01fe77fb7f1bcf96ULL,0x01fdbbfb9f5acfc6ULL,0x01fdbbf60fa94febULL,0x01fe9feadfef4fefULL,0x01fff7de5019cfdaULL,0x01009bd550264fc3ULL,0x010087ce80278faeULL,0x0100c7cd40278faaULL,0x01010bcf90274fb1ULL,0x010157d260284fb9ULL,0x010197d570240fc2ULL,0x0101ffd870148fcbULL,0x01026bdab0060fd0ULL,0x0102b7db8ffccfd1ULL,0x0102f7da3001cfceULL,0x010337d7900a8fc6ULL,0x010357d3f0154fbbULL,0x010373d050200fafULL,0x01038bcce0288fa3ULL,0x010363ca302b4f9aULL,0x01035bc94029cf97ULL,0x0102ffc960274f99ULL,0x01021bce802d8fabULL,0x0100c7d9403a8fc9ULL,0x01ff63e2b046cfdaULL,0x01fe1fe310414fdbULL,0x01fd47dc70284fd0ULL,0x01fcdbd580084fc1ULL,0x01fe63d7bfcd8fc6ULL,0x0100d3de8f8b0fc0ULL,0x0102efe7ff4f8fabULL,0x0103b3ef0f2a8f95ULL,0x01034bf29f1a8f8bULL,0x010293f5ff0fcf86ULL,0x0101cbf85f0b0f85ULL,0x0100f3f96f088f84ULL,0x01009bf9af084f84ULL,0x01008bf89f0d4f88ULL,0x01009ff59f19cf92ULL,0x0100bbf0df2d4fa0ULL,0x0100dbebdf420fabULL,0x0100f3e6bf58cfb3ULL,0x0100fbe2af6b4fb8ULL,0x0100ffe02f76cfb9ULL,0x0100e7dfdf864fc1ULL,0x0100b3e22f988fceULL,0x01007be52fb08fdcULL,0x010053e89fc08fe6ULL,0x01004febcfc70fecULL,0x010077ed2fc74fedULL,0x0100a3ed9fc3cfedULL,0x0100f7eb9fc00fe9ULL,0x010167e7afc00fe3ULL,0x0101bfe2afbe8fdaULL,0x01021bdc8fbe8fcdULL,0x010283d6dfc54fc0ULL,0x0102dbd03fc88fadULL,0x01031fca9fd20f9bULL,0x010337c49fdbcf87ULL,0x01035fc0afe3cf78ULL,0x01037fbd3fe28f69ULL,0x01037fbaffdf0f5fULL,0x0103a7b8bfdc0f53ULL,0x0103cbb6dfd88f49ULL,0x0103dbb54fd4cf41ULL,0x0103fbb4dfd40f3eULL,0x0103d7b4cfd3cf3eULL,0x0103dfb57fd74f42ULL,0x0103abb73fdf8f4dULL,0x01036bb90fea4f57ULL,0x010343bb6ff64f63ULL,0x010317bcaffecf6aULL,0x0102ffbd2005cf6cULL,0x0102e7be10098f70ULL,0x0102dbbf900c4f76ULL,0x0102d7c1700d4f7eULL,0x0102e7c3600c4f86ULL,0x0102dbc420088f89ULL,0x0102b7c430094f8aULL,0x0102a7c44009cf8aULL},
{0x01ebc3f2018f4dceULL,0x01f257fc916a0e91ULL,0x01fc6c09c1534f0eULL,0x0107f41b51544edcULL,0x0113a82e315d0deaULL,0x01211c30e13c4c65ULL,0x012a243151268ab0ULL,0x012d6838f1470964ULL,0x012d0c39d17b88fdULL,0x012a6430d1b64959ULL,0x01275c2181d0ca18ULL,0x0124180e81da4ae5ULL,0x011f47f011de8bbeULL,0x01167bcad1eb8c6cULL,0x01110bb802188c22ULL,0x010a4faeb2410becULL,0x0105c3b09270cb92ULL,0x0104e7af226c8b9dULL,0x01050fb0c25bcbddULL,0x01051bbb625c0c1eULL,0x01053bc45264cc30ULL,0x0104f3cb427c4c07ULL,0x01051fc9528bcbc9ULL,0x01054bbd32848ba2ULL,0x010477aee273cb85ULL,0x010337a862604b9eULL,0x0103bbaaf24d4beaULL,0x010687afd2538be5ULL,0x0109d7b4a265cba6ULL,0x010b23b482910afaULL,0x010b9fbd12b1caabULL,0x010bc3cb92c1cab8ULL,0x010cebd692b70afeULL,0x010e8be382954b85ULL,0x010e83f282780c05ULL,0x010c4c0de2644c6aULL,0x0108d027925b0c7fULL,0x01054831026fcc3dULL,0x01020834a2818c03ULL,0x010b702612af0b43ULL,0x010e841832c58ad7ULL,0x010c100982b50b5dULL,0x010c13fa12974bcdULL,0x0108cff162858c2fULL,0x010a07f9a2704c6cULL,0x010cf800f2540c98ULL,0x010fcc04a2450c90ULL,0x0111880582404c78ULL,0x01132c04a2418c4eULL,0x01151ffeb24b8bfdULL,0x01176ffac24e8badULL,0x01197ffc7255cb51ULL,0x011a67fd924fcb43ULL,0x011db80ef23b0af7ULL,0x011f241ed2200aecULL,0x011f3c2982034b1bULL,0x011e783711f78b24ULL,0x011eac4201da4b30ULL,0x011f5c4ae1b60b35ULL,0x011fec52c18bcb47ULL,0x01203858d16a4b52ULL,0x011fb456c15d4b92ULL,0x011fb85111544bcbULL,0x01230c50411d0b95ULL,0x01240848e1060bb7ULL,0x0124f444b0f04bbfULL,0x01252440e0de8be1ULL,0x0126d035c0e14bc0ULL,0x0127b02dd0cf4bc7ULL,0x0121981970f5ccf7ULL,0x011e6415210d4d5fULL,0x011c1c1151350d7eULL,0x011ca40de1374d6cULL,0x011d7407b14acd38ULL,0x011d6803d15fcd19ULL,0x011cf800316f8d0eULL,0x011cdbfb21828cf0ULL,0x011d43f791938cbeULL,0x011dd7f5b1a54c83ULL,0x011d97f6c1a64c8bULL,0x011d67f8a1a78c91ULL},
{0x01000097b0000ce2ULL,0x01ff9c9cdffe8ca4ULL,0x01fe64aacff74be9ULL,0x01fec8aebff88bb0ULL,0x010000a430000c46ULL,0x01ffe0b39ffc0b66ULL,0x010028bbfffb8adbULL,0x010010b86ffd4b19ULL,0x010004b3bffe4b64ULL,0x01fffcacafff0bcfULL,0x01fff0aacffe4bebULL,0x01ffe8a65fff4c29ULL,0x01ffbcad5fffcbc6ULL,0x01ffbcb180008b86ULL,0x01ffb0b520014b4dULL,0x01ffc8af00010bacULL,0x010014b6fffd8b30ULL,0x01fff4bdffff8ab9ULL,0x01fedccfd00a0954ULL,0x01fe50d0a00f4941ULL,0x01fdd0ccb0118995ULL,0x01fdd8c4600e4a3eULL,0x01fdf4bf200c8aa0ULL,0x01fe0cbe800c0aacULL,0x01fe64bd600a0ac1ULL,0x01fefcbaa0054af2ULL,0x01ff50ba80038af4ULL,0x01ff6cbab0038af0ULL,0x01ff78bbe004caddULL,0x01ff98bd60054ac2ULL,0x01ff88c0c00a0a86ULL,0x01ffacc3b007ca4fULL,0x01ffa8c8a009c9eeULL,0x01ff94cbe00bc9aaULL,0x01ff84cb200d89baULL,0x01ff98c2900aca64ULL,0x01ffb0b350060b69ULL,0x01ffc4a150040c6bULL,0x01ffd892d0024d1aULL,0x01ffb491f0028d24ULL,0x01ff989740014ce8ULL,0x01ffcc83c0008db6ULL,0x01ffe887bfff8d90ULL,0x0100048a4ffbcd76ULL,0x010020951ff54d01ULL,0x01002ca1efe88c62ULL,0x010058a77fde8c16ULL,0x010074a63fd40c25ULL,0x010068a48fb9cc34ULL,0x01005ca94fa1cbe8ULL,0x010034ae1f870b93ULL,0x010050b00f650b5cULL,0x010010b45f6bcb1dULL,0x01ffe0ae9f220b2cULL,0x01ffa4a6df080b7eULL,0x01ff6ca5ff168b9eULL,0x01ff949e8f228c13ULL,0x01ff4c9e3f278c1cULL,0x01ff1ca1df22cbe6ULL,0x01fed4a45f19cbb9ULL,0x01fec8a77f13cb84ULL,0x01fe24ac7f278b51ULL,0x01fd74b01f32cb24ULL,0x01fc7cae2ee50ad2ULL,0x01fbd8b0deda8a91ULL,0x01fb44b1aec18a51ULL,0x01faa8b24eb4ca29ULL,0x01f9dcbbeea34945ULL,0x01f950c46e978869ULL,0x01f8e4d7cf5d8807ULL,0x01f8c4d67fa6c86eULL,0x01f920d25fb988e2ULL,0x01f918d26fae08daULL,0x01f868d3dfa808abULL,0x01f828d20fa508d1ULL,0x01f810cdefa0c92dULL,0x01f7f4c9af9bc984ULL,0x01f7b4c53f9589d8ULL,0x01f738c0af8cca25ULL,0x01f6a4bfcf88ca2aULL,0x01f618be6f848a38ULL},
{0x01cc0bbcf126c6f2ULL,0x01c9b7cf311ac68bULL,0x01ca6bda70f04788ULL,0x01d00fd9f0c249dcULL,0x01dbd7d680778ccdULL,0x01eb4bde5fe10efbULL,0x01fbbc024f878fd9ULL,0x0107dc2f5fa78f89ULL,0x010c44449fd04f16ULL,0x010574447030cf56ULL,0x01f8dc44608acf28ULL,0x01f1fc4f80b30e88ULL,0x01f0f04b108ecea7ULL,0x01f24c3de05f0f11ULL,0x01f18034905dcf29ULL,0x01da9018e1040c39ULL,0x01e623fe9ffacea1ULL,0x01fc002040098fd6ULL,0x01f34bf120608f94ULL,0x01f2f3ea705d0f88ULL,0x01f31fecd0658f8bULL,0x01f3a7f4b076cf92ULL,0x01f3bffb60878f8eULL,0x01f313ff90960f7dULL,0x01f21001a09bcf6cULL,0x01f19c023093cf6aULL,0x01f2dffef073cf8dULL,0x01f547fb30488fbaULL,0x01f8cbf860158fe2ULL,0x01fc43f82fec0ff5ULL,0x01ffd7f8cfce8ff9ULL,0x01021ffbdfb10ff0ULL,0x0103dbfd7f8dcfdeULL,0x0104f4001f690fc6ULL,0x010568028f54cfb6ULL,0x0105ec06af4ccfacULL,0x0106d40ebf5bcfabULL,0x0108d416bf788fa3ULL,0x010b6c1b9f918f8cULL,0x0108f81e1ec78ef3ULL,0x0107680c3eb40f00ULL,0x0105601cbf248f76ULL,0x0103c4180fa94fd7ULL,0x0105c0176ff98fddULL,0x0103f4091ff3cff4ULL,0x010183fe6fd28ffaULL,0x01ffbbfaaf9b0feaULL,0x01fe27fcaf660fceULL,0x01fc0bfe9f504fbaULL,0x01fb13ff6f454faeULL,0x01f9fc00ff420fa5ULL,0x01f87ffeef4ccfa3ULL,0x01f893fc5f5d4faeULL,0x01f383f76f6dcf83ULL,0x01efcbf64f83cf57ULL,0x01ee53f40f950f43ULL,0x01ed17f4efa44f33ULL,0x01ec1befdfa68f1bULL,0x01eafbe6ef9f0ef3ULL,0x01ea03dcef910ec2ULL,0x01e95bd22f810e8cULL,0x01eab3cbff7d4e96ULL,0x01ebb7c8ef7e8ea2ULL,0x01e83fc4cf874e42ULL,0x01e7e7c67f8b0e42ULL,0x01e6ebc59f900e25ULL,0x01e64fc65f93ce19ULL,0x01e81bc28f7e0e30ULL,0x01e91bbddf708e2dULL,0x01f1e3c11f6aceebULL,0x01f5d3c75f6f8f39ULL,0x01f82fcbff870f6cULL,0x01f887cfbf85cf7bULL,0x01fa97d2af8c0f94ULL,0x01fb7bd79f9ecfaeULL,0x01fb57e05fb78fcaULL,0x01fb6bea2fd00fe1ULL,0x01fba3f44fe34fefULL,0x01fbeffcdff88ff6ULL,0x01fbaffb70040ff5ULL,0x01fb73fad00d8ff3ULL},
{0x01d4b80be0124bc1ULL,0x01d908123020cca0ULL,0x01dff02330348da4ULL,0x01e7f83a10544e50ULL,0x01f10c5000658ea4ULL,0x01f75c5c606c0eaaULL,0x01ff605a906f0edcULL,0x0103b852e07c0efbULL,0x01048c4d30810f13ULL,0x01034448f0638f3bULL,0x01fec44650330f5bULL,0x01fcec3f7fe90f79ULL,0x01fcb0310fb00fa1ULL,0x01fc701c7f930fc8ULL,0x01fc40057fa74fe8ULL,0x01f85bfaffa88fd2ULL,0x01faefeaffd44fe0ULL,0x01002fe180060fe2ULL,0x0105cbe36040cfccULL,0x010743eec05acfcbULL,0x010597fa103b0fe7ULL,0x0101f404b0284ff9ULL,0x0103c40d9fe90ff1ULL,0x010630173f9f4fc8ULL,0x01088026af7d0f89ULL,0x0109d03eff850f30ULL,0x010ea850ffaf0eacULL,0x010fd46d2fd60de7ULL,0x010f3c809fe48d4aULL,0x010b4087afc44d3dULL,0x0103b4877f994d72ULL,0x0105348bcf374cf6ULL,0x01f9ec85bf468d3eULL,0x01ee507b9f818d25ULL,0x01e354788fcd0c21ULL,0x01dbb47bf0054aa7ULL,0x01d80c79200549f0ULL,0x01d55076b010c952ULL,0x01d44077c04388e5ULL,0x01d44478805608d2ULL,0x01d36475d02c08c4ULL,0x01d24070cfe608acULL,0x01cf546bdfd907dfULL,0x01cea068efb207afULL,0x01ce705c3f860819ULL,0x01ce8c42ef9a091dULL,0x01d0282affc98a3eULL,0x01d0f416a0198abdULL,0x01d3d008c0488b80ULL,0x01d65bf8e0928beaULL,0x01d993e881038c0aULL,0x01de2be1e16e4c2aULL,0x01e0a7d751b54be3ULL,0x01e30be031e9cbdfULL,0x01e64fed02220bdaULL,0x01eb7bfd9255cbeeULL,0x01f0900b226b8c1eULL,0x01f4b814125e8c83ULL,0x01f3d414422e4cffULL,0x01f7581af201cd90ULL,0x01ff2c21620c8d94ULL,0x01fdf816517d4ec5ULL,0x01fec00cf10c0f6aULL,0x01fdb40680b50fbaULL,0x01fe7403704b0ff2ULL,0x01fe9003dfdb0ffbULL,0x01fd57fe8f658fccULL,0x01fa67fc6f094f76ULL,0x01f90bf36eaf8efcULL,0x01f37ffcce37cdf9ULL,0x01ec4416ce0cccfcULL,0x01e3302ffe054b81ULL,0x01dbd83e1e04c9d0ULL,0x01de0047ddff49f7ULL,0x01d6804fee3b488fULL,0x01ce284fdebf471dULL,0x01c7fc455f4345b0ULL,0x01c3c02abfb3c485ULL,0x01c22c0d7001440aULL,0x01c2200d600083fdULL,0x01c208136ffd03cbULL},
{0x01216c0000000da4ULL,0x011ce3fd10094e46ULL,0x011867f440284ec2ULL,0x0112dfecd0524f2fULL,0x010dbfecd06ecf7bULL,0x0107fbef10714fbdULL,0x010823f520568fcbULL,0x010c27f860320faeULL,0x01134ffab010cf3fULL,0x011ba7fc5ffb0e6dULL,0x0121f7fd5ffb0d8eULL,0x01274800b004cca1ULL,0x012a0802b00f8c0eULL,0x01299401700ccc28ULL,0x01265bfe5ffeccceULL,0x01252bfd7ffb8d05ULL,0x011ea3fe4fee4e0bULL,0x0115ec03afdf4f04ULL,0x010f7c07ffd18f7fULL,0x0115d002bfdd0f07ULL,0x01223ffcfff40d83ULL,0x012a3bfafffb4c04ULL,0x012feffa1ffe4a98ULL,0x0133a7fa2ff18970ULL,0x013577f99fed48c7ULL,0x0136a3fa7ff04851ULL,0x01330ffc0ff649a4ULL,0x01336fff1ffe0985ULL,0x0132e804e01549afULL,0x0131500e005dca0dULL,0x012d281550f24a9aULL,0x0123c01e01858ba4ULL,0x01200c04822ccac4ULL,0x011df3d1b26c09e2ULL,0x011c1f9cd23b0968ULL,0x011aab7521be095cULL,0x011ae364e13cc99aULL,0x012133702102897bULL,0x0121277fd0864ae4ULL,0x011edf999037cc6fULL,0x011b9fb4200d4da1ULL,0x0119cbd080058e56ULL,0x011bdbf000058e5eULL,0x011b780f70020e6aULL,0x011a042abfe6ce5dULL,0x01182c4caf9c4deeULL,0x0117d05ddf2a0d3aULL,0x0114286bcee34cdcULL,0x0114a4681e704c2aULL,0x0115805ebe07cb65ULL,0x011690505db6cabcULL,0x0117f43a0d858a6bULL,0x01187c356d99cabbULL,0x011bf01d7da60abcULL,0x011dd007cdcb4b0eULL,0x011c5bf83df90bd1ULL,0x011953ec2e270ca3ULL,0x011533e35e398d33ULL,0x01149be19e278d16ULL,0x010fb3d50e074d14ULL,0x0106efc92d6e0ba3ULL,0x010b8fbf7e000cefULL,0x010ee7babe584d65ULL,0x011013c14e7f8db8ULL,0x0115b7c4eed28dceULL,0x011d77d05f32cd82ULL,0x0125dfe71fa40cb8ULL,0x012d2bfccff34b54ULL,0x012e3c16c03f0aecULL,0x0132e834409748d0ULL,0x0136603600b1c736ULL,0x0139c02df0c0057fULL,0x013bd42060d0442eULL,0x013c400f7080c4e7ULL,0x013d4c00c0018495ULL,0x013bec0b6f5904e9ULL,0x013824309eeec59bULL,0x01321c619ee3467bULL,0x012c60835f17073aULL,0x012c9c848f1ac713ULL,0x0128ec8d1f76084cULL},
{0x01f4bc088fc38fb5ULL,0x01f4400c8fc0cfacULL,0x01f4c40e4fa04fa7ULL,0x01f6b40a7f6a8fa4ULL,0x01f903fd1f4e0fa7ULL,0x01fb8bf79f4e0fb4ULL,0x01fad7ed3f960fd0ULL,0x01f923e92ff94fd7ULL,0x01f6cfed106a0fb3ULL,0x01f377f860c74f5eULL,0x01f1e403b0e38f31ULL,0x01eacc0150ab0edaULL,0x01e287f430380e27ULL,0x01de27dd9fc48d5fULL,0x01e0f7d5bf8c0d9dULL,0x01e093e47f6a0da0ULL,0x01ec1bf22f4f0eecULL,0x01f96bf1cf368f92ULL,0x0102e7f06f824fd4ULL,0x01079bec4fb5cfcbULL,0x0103f7f8efc58fefULL,0x01ff2c113fba8fecULL,0x01f96414dffd0fdbULL,0x01f73c1d8021cfbbULL,0x01f6141d301c0fb1ULL,0x01f46c1e103f4f97ULL,0x01f44017406a0f92ULL,0x01f23c1820768f70ULL,0x01f0901190630f68ULL,0x01efec0980318f74ULL,0x01f404005fd14fb2ULL,0x01fb63f63f810fd2ULL,0x01046feecf348f9aULL,0x010c0fe74ee10efaULL,0x010defdcde984e66ULL,0x010a03d7ce3e4dedULL,0x010467edede00d75ULL,0x010333df8de54d6dULL,0x010313fe8ddccd7fULL,0x010354230e088dbbULL,0x010258415e544defULL,0x01ff34547eab0e20ULL,0x01fcf4594ece4e31ULL,0x01f988603f448e71ULL,0x01f5d46b7fc1ce42ULL,0x01f44867dff24e53ULL,0x01f588549fd30edaULL,0x01f85845bfe64f44ULL,0x01fc8425b01b4fcbULL,0x01fe2022c08e0fafULL,0x01fb382c10aa0f7cULL,0x01f6183890a14f32ULL,0x01f5644290ae0ef9ULL,0x01f0c84400ab8eb4ULL,0x01ee0840e0a44e95ULL,0x01ef303e10978ec0ULL,0x01f64844505b4f28ULL,0x01028c554029cf0eULL,0x0103745ee0704ebaULL,0x0109647dd04f8dadULL,0x0108e88e90cd0cb3ULL,0x0108cc943066ccc1ULL,0x01096c99afe5cc92ULL,0x0109c08f4fc78d00ULL,0x010be072df530db8ULL,0x010e083ddf3c0ecfULL,0x010df403cf48cf58ULL,0x010b67df9f5c4f66ULL,0x010a4bc13f624f18ULL,0x010697a63fa34ed1ULL,0x0103a3a03fe04eccULL,0x01007ba13fe3cedaULL,0x01fe3fa3efa6cedaULL,0x0101f3b2ffab4f30ULL,0x0103a3bf5f738f4bULL,0x01066bcc8f430f4eULL,0x0109afdecf2e4f54ULL,0x010d8ff96f34cf4dULL,0x010fb80d7f384f2aULL,0x0110000a7f3dcf2cULL,0x010ed818af420f32ULL},
{0x010e2feeaf900f76ULL,0x010e3fea2fb20f7dULL,0x010bb3de9fb0cf8aULL,0x0105a3ce3f908f88ULL,0x01fd6bc15f54cf43ULL,0x01f8d7bc0f140edeULL,0x01f4c3c41ee9ceaaULL,0x01f1dbce8ed84e93ULL,0x01eda7d92ed7ce67ULL,0x01e897e70ee34e1eULL,0x01ea1fe3fef38e54ULL,0x01e1fff28ef28d75ULL,0x01da3bfd4eec8c2bULL,0x01d46c03aef50af1ULL,0x01d10003bf228a49ULL,0x01d24fffff65caeeULL,0x01d32bf40fde8b60ULL,0x01d4ffe720164bbcULL,0x01d6abdf50120c09ULL,0x01d76be3f0098c3dULL,0x01d7e7ec0001cc67ULL,0x01d527f4f0130bdaULL,0x01d783fb00220c5fULL,0x01dbb40450310d26ULL,0x01df380d602d0db2ULL,0x01e0301230210dd3ULL,0x01df2012a0290da8ULL,0x01dc8c1940378d31ULL,0x01d8681b2079cc4eULL,0x01d5f413d0d84b82ULL,0x01d6340b71504ae3ULL,0x01d8640321d48a35ULL,0x01de1c02b23aca39ULL,0x01e2800be2538ab2ULL,0x01e59419c22b8b97ULL,0x01e76c2941e8cc60ULL,0x01ea1c4101bf4cacULL,0x01ea7c4c31b0cc97ULL,0x01eea06181894cbbULL,0x01f48875f1704ca9ULL,0x01fb7084715e8c7eULL,0x0102fc88715b0c61ULL,0x010bb48ca11b8c44ULL,0x01159881e0d14c41ULL,0x011a3070a0c20c6cULL,0x0119986bb0fc8c6aULL,0x01176c66d1438c71ULL,0x01175c66314f4c64ULL,0x0112b454117b4d16ULL,0x010b4c3c91a08dd4ULL,0x0101a02391bd4e3aULL,0x01f6241671b88e28ULL,0x01f3d81261690e9dULL,0x01e8000e911fce1aULL,0x01de900a00eccd1dULL,0x01d93c0950d98c40ULL,0x01d7680e80ab4c0aULL,0x01d6401770918bd1ULL,0x01d62c24309ccba3ULL,0x01d5642df0a08b4fULL,0x01d5e83340c50b33ULL,0x01d74834b0fe4b35ULL,0x01d99433614dcb3bULL,0x01daf43221bf4a8eULL,0x01e0343042220a87ULL,0x01e6542b42a289d0ULL,0x01ed94278306c90fULL,0x01f34c28031d0931ULL,0x01f40422830989baULL,0x01f88c2292cd0b0eULL,0x01fc1828d28d4c03ULL,0x01fee43bc24dcc87ULL,0x01008c4b91e78d3fULL,0x01ffb84ad1958decULL,0x0100b44ef1264e81ULL,0x0103145570b74ec9ULL,0x01070c5530244ef8ULL,0x010c3c4c3f95cedeULL,0x0112503f9f160e58ULL,0x01127c3faf130e51ULL,0x0116ac3f6ede8db2ULL},
{0x01148ffdc0418f1dULL,0x0117a000a017ceddULL,0x011b5005400d4e76ULL,0x011f4009c00bcdf2ULL,0x0123980b700d8d46ULL,0x01229009e0134d71ULL,0x01294807a0048c36ULL,0x012fb405bff78aa7ULL,0x0134e0042fe988ffULL,0x0138a0034fd9076bULL,0x013944029fd6c71bULL,0x013b64033fd305e9ULL,0x013c0404afde0583ULL,0x013b5405afea85f8ULL,0x01396c06fff2070aULL,0x01389c0bffe70769ULL,0x0133a0178fe10953ULL,0x012db0204fe70b02ULL,0x01278420aff5cc6aULL,0x0122f8191ffe8d4eULL,0x011ef81000008df6ULL,0x012204065ffc8d8bULL,0x011dc003cff80e29ULL,0x011974044ff14eacULL,0x011a04037fed8e9cULL,0x012090019ff34dc4ULL,0x0121f3ff8feacd8eULL,0x0128fbfb0fd7cc44ULL,0x012d2bf7bfc38b48ULL,0x012f07f65fb70ac6ULL,0x012f23f4dfaf4ab9ULL,0x012dcbf65fba8b1bULL,0x012d87f3bfb64b28ULL,0x012c17f13fb38b7fULL,0x012a83edffb6cbdaULL,0x012817ebafc90c60ULL,0x0126e3ea2fe50ca0ULL,0x012713e82feacc94ULL,0x012563e640020ce2ULL,0x012417e3b00dcd17ULL,0x012227e270130d66ULL,0x0120d7eb30114daaULL,0x0119480470190eb0ULL,0x01151826e00a0ee8ULL,0x011a4434afee8e35ULL,0x01257822bfe78cc7ULL,0x012e3c137fec0afdULL,0x012fac070ff8caa9ULL,0x0134dffd40018903ULL,0x013893fa00030778ULL,0x013aefff2fff863bULL,0x013c100ba003c577ULL,0x013af81fe00645e1ULL,0x0139043820434644ULL,0x0135584150aa075fULL,0x0131683790f808bbULL,0x012ba42fa144ca1cULL,0x0129641d71338b10ULL,0x012eb01280bf0a75ULL,0x012eb00550580ad8ULL,0x012f37fc5fa00ab1ULL,0x012de3f94ef14a4fULL,0x012b47f9de6149d6ULL,0x012c27f83e0dc890ULL,0x01293bf7bdd648a2ULL,0x01268bf3fd9dc876ULL,0x0123d7e9ad9488f2ULL,0x012117e1eda549c2ULL,0x01203fe78dd64aaaULL,0x011e7fe78e33cbfdULL,0x012153e65eb2cc86ULL,0x012533eb0f4ccca5ULL,0x0126840180004cc6ULL,0x0123201b50760d22ULL,0x01217827907d8d43ULL,0x011ef42cc06e0d9cULL,0x011a7c3350648e1eULL,0x0113b03a605f4eb3ULL,0x010a4c4270640f27ULL,0x01097c4250644f30ULL,0x0105f03f3059cf5eULL},
{0x010628000ff8cfecULL,0x01042ffca0288ff3ULL,0x0102200470358ff7ULL,0x01000013002e4ff0ULL,0x01fbe420f0160fd4ULL,0x01f67c2eb00a8f8cULL,0x01ef60237fe0cf48ULL,0x01e96c0f5fb78ee5ULL,0x01e357f97f9bce35ULL,0x01ddbbe32f850d3fULL,0x01dc5fcebf674cb4ULL,0x01db1fc7ff28cc22ULL,0x01ddbbd5dee50c7dULL,0x01e1fff24ecacd3fULL,0x01e7ac067ec40df1ULL,0x01f097ebbeadce8bULL,0x01f9fbe1ce934ec0ULL,0x01016be4aecc4f28ULL,0x0106cfe7bf300f7fULL,0x0109a7e4cf968fa3ULL,0x010b07e51fb64fa0ULL,0x010dcbdc1fa08f63ULL,0x010e57d50f384f09ULL,0x010e27c00ee6ce6dULL,0x010c37aeaed18e15ULL,0x010993b1cedd4e57ULL,0x0105bbcc2f0dcf22ULL,0x010417e65f42cf9bULL,0x010067ef9f700fceULL,0x01fa6bf32f7a4fc7ULL,0x01f6bff89f848fb4ULL,0x01f51bfb0f940fabULL,0x01f28bfebfc34f9cULL,0x01f668059fea0fcfULL,0x01fee40e6fd50ff4ULL,0x010f0c014f7c0f69ULL,0x011813e56fc08eb2ULL,0x01173be35fdb0ec9ULL,0x011913e1b0018e99ULL,0x0117a7ecdff38ed1ULL,0x011713f03ff0cee3ULL,0x01158fea6ff3cf00ULL,0x011373e7effa8f2aULL,0x0111f7e0bff0cf3aULL,0x010efbd8cfc54f55ULL,0x010c53da5f8e8f6bULL,0x010c73d62f61cf46ULL,0x010da3d50f2a0f07ULL,0x010cbbc54f120ec8ULL,0x010aa3b58f064e8fULL,0x0108bfadff068e7aULL,0x0108cfb67f1acebcULL,0x01095fac6f584eb4ULL,0x010d5bb63fa6cee2ULL,0x0113d7ad9fd28e4aULL,0x01185b9e3f830d54ULL,0x011a7f9c7eff0c89ULL,0x0119afbd5e94ccd9ULL,0x01173bc79eb2cd83ULL,0x0112c7e46eb54e4aULL,0x010b67ffded90f0dULL,0x0102501a9f0f8f73ULL,0x01f8a0315f4d4f56ULL,0x01f408344f774f39ULL,0x01eed0367fd70f04ULL,0x01ec4831a01ccee4ULL,0x01ebc42df026cee3ULL,0x01ed1432f0268eefULL,0x01ee143b403ecedfULL,0x01f27848f02b8ef1ULL,0x01f3884aafb18eeeULL,0x01f2c0388f614f0bULL,0x01eec0263f244ed3ULL,0x01ef1013bf0b4ee5ULL,0x01e844101f088e4fULL,0x01e36c144f118dc3ULL,0x01e12c17ff214d7fULL,0x01e3bc189f310de5ULL,0x01ece80ddf430ef4ULL,0x01ed100d9f4d0effULL,0x01f7a7fb1fa3cfcaULL}},
{{0x01f700323fddcf84ULL,0x01f6c8365fe54f75ULL,0x01f6fc40aff30f50ULL,0x01f73c4df00a4f14ULL,0x01f7c05250264efeULL,0x01f89853703f4efaULL,0x01f9444ee04d4f13ULL,0x01f9bc4860530f35ULL,0x01fa284280584f51ULL,0x01fa443cf05f0f66ULL,0x01fa7c3950624f74ULL,0x01fab037d060cf7bULL,0x01fb40388060cf7cULL,0x01fc603ac067cf75ULL,0x01fdc43dd0794f66ULL,0x01fe10406093cf4dULL,0x01fd2842d0b08f2dULL,0x01fc104510c40f10ULL,0x01fc004890cd4ef8ULL,0x01fcd44710c08f0cULL,0x01fe483fd0b44f3aULL,0x0100283950a40f61ULL,0x0100e03b008d8f68ULL,0x01ff444310804f4eULL,0x01fd244b607b4f26ULL,0x01fc085020774f0bULL,0x01fb785290708effULL,0x01fb5053206b4efdULL,0x01fb5452e0694f00ULL,0x01fb6c50e065cf0dULL,0x01fb6c4da05d4f21ULL,0x01fb5848904f8f3fULL,0x01fb3842a03f4f5eULL,0x01fb103b902c4f7eULL,0x01fae433e01a4f9bULL,0x01fab42c10080fb3ULL,0x01fa68224ff64fcaULL,0x01fa1414afe70fdfULL,0x01f9c4001fd9cfe9ULL,0x01f97be78fcc4fd1ULL,0x01f94bcd2fbf4f8eULL,0x01f92bb35fb28f1eULL,0x01f9c39e0f9cce9dULL,0x01fb5f8baf7b4e0cULL,0x01fd937daf560d7eULL,0x01ff5b731f368cfaULL,0x01ffe373df208cebULL,0x010033782f198d11ULL,0x0100d77eff1c8d58ULL,0x0102a7893f220db8ULL,0x0105838eff31cdebULL,0x010553990f4f0e52ULL,0x0103ef93ff64ce43ULL,0x0102578d3f704e1bULL,0x010113869f750de9ULL,0x0100437fff7a8db1ULL,0x0100177a8f82cd82ULL,0x010063755f8d0d52ULL,0x010073723f950d36ULL,0x01003f705f9a4d25ULL,0x01ffdf6f1f9a4d16ULL,0x01ff876ddf9a0d08ULL,0x01ff276c9f9a4cfaULL,0x01fee76b5f9bccecULL,0x01feab6a0f9d4cddULL,0x01fe87697f9e0cd7ULL,0x01fe6768ef9eccd0ULL,0x01fe5f68df9f0cd0ULL,0x01fe5368df9f4cd0ULL,0x01fe3b68df9f4ccfULL,0x01fdfb693f9d0cd3ULL,0x01fdbf699f9b0cd5ULL,0x01fd5f6a0f968cd7ULL,0x01fd076a6f924cd7ULL,0x01fca76adf8dccd9ULL,0x01fc6b6b3f8b4cdaULL,0x01fc2f6b9f88ccdcULL,0x01fc236bcf878cdeULL,0x01fc3f6c0f884ce2ULL,0x01fc576c4f88cce5ULL,0x01fc8b6c6f8b0ce8ULL},
{0x011a3c15d0884e5fULL,0x011a3410e07c8e6dULL,0x0119b0058067ce8eULL,0x011953f8904ccea2ULL,0x0118eff7602b0eb5ULL,0x011847f7c0144ecaULL,0x011763fc90084ee4ULL,0x01168401c0040ef9ULL,0x011584058ffe4f10ULL,0x0114c0082ff5cf1fULL,0x0114100b7fee8f2bULL,0x0113e40f3ff04f2cULL,0x0113fc135ff1cf26ULL,0x01143416aff08f1cULL,0x0114e81a7fec0f06ULL,0x0116981f3feb4ed6ULL,0x01194024eff1ce84ULL,0x011ba42c90000e28ULL,0x011cac336006cdefULL,0x011cb03cd0054dc9ULL,0x011c58462febcda7ULL,0x011aec4a3fcccdbaULL,0x01199443ffc64e01ULL,0x0119cc371fd68e36ULL,0x011a882c3fe7ce49ULL,0x011a9c271ff10e57ULL,0x011a24255ffbce6aULL,0x01197c24f0048e7dULL,0x0118e423400ece92ULL,0x011810200019ceaeULL,0x01171c1b5027ceceULL,0x01163c1530350eebULL,0x0115740e30424f02ULL,0x0114f406b04c0f10ULL,0x011497ff20518f18ULL,0x01143bf880500f1eULL,0x0113cbf2e048cf26ULL,0x011353f3203f4f32ULL,0x01131bfa30374f3dULL,0x0112f005402ccf43ULL,0x0112e01190230f3cULL,0x01129c1cc01ccf31ULL,0x01129823c0134f24ULL,0x0113042490064f1aULL,0x0113541f3ff78f20ULL,0x01130c152fef0f36ULL,0x01134c009fe78f3fULL,0x011377eeefd10f2fULL,0x0114cfe61fb58effULL,0x01166be2bfa28eccULL,0x011683e05f914ebeULL,0x01188fd52f758e5eULL,0x011a17d46f56ce1bULL,0x011c1bd45f4b0dd3ULL,0x011e43d50f510d90ULL,0x01200fd8bf58cd60ULL,0x01211fdf6f5ecd4cULL,0x012137e65f600d59ULL,0x012137eb8f5ecd61ULL,0x012157ef2f5acd5eULL,0x01218bf27f580d57ULL,0x01219bf57f56cd57ULL,0x01218bf7ff53cd58ULL,0x01216ffa1f4f4d5bULL,0x012143fc8f49cd5eULL,0x01211ffeff478d61ULL,0x0120e0010f428d67ULL,0x0120cc02bf408d67ULL,0x0120ac043f3c0d68ULL,0x012074071f39cd6dULL,0x0120100a1f378d78ULL,0x011f440b0f2f4d8dULL,0x011de8095f1fcdb0ULL,0x011cf4074f1f4dd1ULL,0x011c800b6f1e0ddcULL,0x011c5c0d8f1a4ddbULL,0x011c5c0f5f15cdd5ULL,0x011c380fef0f8dd2ULL,0x011bf00f7f0bcdd7ULL,0x011b980eef080ddfULL,0x011b340def054de9ULL},
{0x0109782d7ffe8f90ULL,0x010930280ffc0fa2ULL,0x01087c1e8ffc8fbdULL,0x0107e0132ffb4fd4ULL,0x0107ac085ff4cfdfULL,0x0107bfffffe3cfdfULL,0x0107f7fbafd4cfdbULL,0x010813fa5fcc8fd8ULL,0x010827f8ffcc0fd7ULL,0x01081bf68fd54fd8ULL,0x0107c3f48fde4fdaULL,0x01075bf44fe08fdeULL,0x0106e7f6efdc0fe2ULL,0x010663fb9fd2cfe6ULL,0x0105c401cfc84fe8ULL,0x01056c068fc20fe7ULL,0x010590089fc58fe6ULL,0x01061008cfd88fe7ULL,0x01063007dff88feaULL,0x01059c05f0140fedULL,0x0104e404801c8ff1ULL,0x0104780390158ff4ULL,0x01042002700c8ff6ULL,0x0103e400200bcff7ULL,0x010427fdb0130ff6ULL,0x0104bffc901ecff2ULL,0x0105a3fc702d4febULL,0x01069bfd603acfe2ULL,0x0107d3fe40438fd7ULL,0x0108dbffc0464fceULL,0x0109a400f0434fc7ULL,0x010a20019039cfc5ULL,0x010a7401802dcfc4ULL,0x010aa000c024cfc3ULL,0x010acbfff0214fc2ULL,0x010b47ff10228fbdULL,0x010c53fcd0290fafULL,0x010dabfc002a4f9cULL,0x010efbfdf0204f8bULL,0x010ffc03000e8f7cULL,0x0110880a0ff84f71ULL,0x011094113fe28f68ULL,0x010f3819bfdfcf72ULL,0x010c00215ff6cf93ULL,0x01087c23f0160fb1ULL,0x0107201fb021cfc4ULL,0x0107dc1700138fcfULL,0x010a000b9fffcfc9ULL,0x010c23fbeffe0fb4ULL,0x010d6bebe0160f96ULL,0x010ddbe0c0278f7bULL,0x010df7daf0214f6eULL,0x010d9bd76006cf6cULL,0x010cd3d6bfebcf74ULL,0x010b9fd84fe2cf87ULL,0x010a4fdadfe88f9dULL,0x01092bde4ff4cfb1ULL,0x010813e1effd4fc2ULL,0x010763e41001cfcbULL,0x01071be5e008cfd0ULL,0x010717e6c00c4fd1ULL,0x01071fe7700c8fd2ULL,0x01074be8d00fcfd3ULL,0x010753e9900e8fd4ULL,0x01076bea400f0fd4ULL,0x01077feaf00fcfd4ULL,0x01079beb20104fd4ULL,0x0107b3eb20124fd3ULL,0x0107b3ead0144fd2ULL,0x0107dbe96017cfcfULL,0x010837e8601a8fcaULL,0x010903ea40170fc6ULL,0x010a37efe012cfc2ULL,0x010b23f380020fbcULL,0x010bc7f1a0034fb3ULL,0x010be7f0b004cfb0ULL,0x010bf3f020084fafULL,0x010c1fefa00c0facULL,0x010c57ef90128fa9ULL,0x010cc3ef50174fa3ULL,0x010d23ef20194f9dULL},
{0x010633c8805e4f78ULL,0x01063bc7c06a0f70ULL,0x010603c6f078cf68ULL,0x01059fc750894f63ULL,0x01054fcb509c8f68ULL,0x010573d380a88f79ULL,0x010643db80ad0f86ULL,0x01077fe220a50f90ULL,0x01090be67096cf94ULL,0x010aa3e990834f94ULL,0x010c17ed1069cf94ULL,0x010d1fefa04f0f93ULL,0x010d8fef90360f94ULL,0x010d67eb00208f94ULL,0x010c9be0e00f4f8fULL,0x010bb3d0b001cf72ULL,0x010b1fbb3ffe4f27ULL,0x010aa3a730038ec4ULL,0x010a5b9d100e0e86ULL,0x010a639f001fce91ULL,0x010ab7aab03aced0ULL,0x010adbb8905ccf0dULL,0x010acbc5007c4f35ULL,0x010aafcdd0888f4fULL,0x010a2fd0d08a0f5dULL,0x01098fcf50878f60ULL,0x0108a7cc60848f61ULL,0x0107cbc9607f0f61ULL,0x01071bc7e0734f67ULL,0x0106abc6a0674f6aULL,0x010673c6d0654f6eULL,0x010673c6e0644f6eULL,0x0106a7c86064cf72ULL,0x0106fbc9805ecf76ULL,0x01077bcbc04fcf7fULL,0x0107dbcf603acf8eULL,0x010817d5101b8fa2ULL,0x0107bbdbbff94fb7ULL,0x0106d3e3dfe00fcdULL,0x01058febffd28fdfULL,0x0104c3f4ffcb4feaULL,0x01047ffe2fc5cfeeULL,0x01056c07bfbd8fe6ULL,0x010788127fac0fcaULL,0x0109cc1bef904f9dULL,0x010b18246f71cf6eULL,0x010a482c9f5ccf54ULL,0x0107b036bf698f54ULL,0x01045441ff90cf52ULL,0x0101104c2fb9cf3bULL,0x01feb8538fd18f1aULL,0x01fe48578fd00f02ULL,0x01ff7c578fbd8effULL,0x01013c535f9d8f0bULL,0x01035c4d4f7f0f18ULL,0x01054c480f6a4f1dULL,0x0106cc435f604f23ULL,0x0107fc401f5d0f25ULL,0x0108c43e6f5a4f23ULL,0x01093c3d1f574f22ULL,0x0109743c9f564f21ULL,0x01099c3c7f530f1eULL,0x0109983cbf52cf1dULL,0x0109783dff540f1aULL,0x0109503f3f538f16ULL,0x010910419f570f11ULL,0x0108b0445f5b8f0bULL,0x010864474f65cf07ULL,0x0108104a3f754f05ULL,0x0108004c7f8acf06ULL,0x0108384cff9d4f0aULL,0x01087c4c4fab4f10ULL,0x0108004c0fa34f13ULL,0x01076c4c2f9a4f13ULL,0x01079848ff9b4f22ULL,0x01081444ef9f0f33ULL,0x01088040af9dcf41ULL,0x0108a03d4f974f4bULL,0x0108a03baf924f4fULL,0x010894395f8b0f55ULL,0x010894375f8acf5cULL},
{0x01f04fe2dffc0f66ULL,0x01f0e7e8efff4f7aULL,0x01f1cff3bffc4f94ULL,0x01f24bff4ff48fa0ULL,0x01f268068ff04fa0ULL,0x01f238068ff50f9dULL,0x01f1c0026fff4f98ULL,0x01f137fcb00c4f8fULL,0x01f0bff880190f86ULL,0x01f0abf810230f83ULL,0x01f087f5e033cf7dULL,0x01f023f0e055cf69ULL,0x01f06fec207c8f57ULL,0x01f1fbecd0a28f5aULL,0x01f487f460c00f6eULL,0x01f767f960c60f8aULL,0x01f9bff870bb0fa4ULL,0x01fa5ff3d0b50fa9ULL,0x01f813f100c1cf8eULL,0x01f347f910c88f5bULL,0x01eed7f900b18f27ULL,0x01edbfec10758f2bULL,0x01ed73e5f02fcf34ULL,0x01eeafe1901f8f46ULL,0x01f017e040404f55ULL,0x01f0a7e160578f5aULL,0x01f0ffe400660f5eULL,0x01f0e7e5f06acf5eULL,0x01f01fe7c066cf56ULL,0x01ef3bebb05d8f50ULL,0x01eed3f0a05e4f4fULL,0x01ef0bf5806d4f50ULL,0x01ef0ffa10830f49ULL,0x01ef18006090cf43ULL,0x01ef3c0a5081cf4aULL,0x01efa014606a8f52ULL,0x01f0601d50514f5aULL,0x01f16c2050420f69ULL,0x01f2901f80358f7eULL,0x01f3ac1e602e0f90ULL,0x01f4a81d6021cfa0ULL,0x01f5741b90174faeULL,0x01f6241740040fbdULL,0x01f72412afe0cfcbULL,0x01f7b0103fa9cfc5ULL,0x01f794110f79cfaeULL,0x01f5f0121f70cf99ULL,0x01f3f0150f7a4f84ULL,0x01f2b81bff784f68ULL,0x01f28c25bf64cf45ULL,0x01f3042a8f644f3eULL,0x01f364284f7d0f58ULL,0x01f354262f9bcf6bULL,0x01f2a026bf9e8f61ULL,0x01f23c276f798f48ULL,0x01f2c422df554f44ULL,0x01f3f81e0f3a8f4aULL,0x01f5801c9f2ccf54ULL,0x01f6701baf260f59ULL,0x01f67419cf1f4f57ULL,0x01f608186f1bcf51ULL,0x01f59c177f1bcf4eULL,0x01f59c16bf1a4f4eULL,0x01f5b015af1b0f51ULL,0x01f5dc14af1bcf55ULL,0x01f640140f1acf59ULL,0x01f6a412ef1b4f5fULL,0x01f74811df1b8f66ULL,0x01f7d0110f1a8f6bULL,0x01f86c10af15cf6cULL,0x01f8a411af13cf6aULL,0x01f87813cf160f69ULL,0x01f8d814cf2f0f81ULL,0x01f9d4163f42cf95ULL,0x01faa01cff45cf91ULL,0x01fb10259f3e8f7cULL,0x01fb3c2cbf344f61ULL,0x01fb0830df2f4f4fULL,0x01fad432bf2dcf47ULL,0x01fa84348f2e0f3fULL,0x01fa18364f2f4f38ULL},
{0x01fe0053a0a00ee7ULL,0x01fe484af09e0f17ULL,0x01ff2834a08ccf7fULL,0x0100d01900594fdbULL,0x010223ffb01fcffbULL,0x01022be4e0248fe3ULL,0x010163d5903fcfbdULL,0x010007ce80600f9fULL,0x01fe43cc20724f8eULL,0x01fb2fd240748f96ULL,0x01f7fbd8607e0f8dULL,0x01f5a7e2f0828f8cULL,0x01f47ff1a08a0f90ULL,0x01f4300140950f8cULL,0x01f46c0eb09fcf82ULL,0x01f77c170078cfadULL,0x01fc881e10210fdaULL,0x01ff14246fee8fd4ULL,0x01ff10275ff10fcdULL,0x01ff1028aff6cfcaULL,0x01ff242940014fc9ULL,0x01ff3829f00b0fc7ULL,0x01ff842b1017cfc3ULL,0x01fff42cc0288fbdULL,0x0100542e30390fb5ULL,0x0100a82ff0440fadULL,0x0100f431304b0fa7ULL,0x01013c32504c0fa3ULL,0x01019432d0450fa3ULL,0x01021c33003bcfa4ULL,0x01035832b0288fa5ULL,0x0104c430d0198fa7ULL,0x0106242d80118faaULL,0x0107182b000e8fabULL,0x01075828a013cfafULL,0x0106a82310338fbdULL,0x0105241c70530fcbULL,0x0103241750748fceULL,0x0101141510964fc4ULL,0x01fefc12c0b88fb0ULL,0x01fd500e00d84f99ULL,0x01fc480910f18f82ULL,0x01fc2006d0f7cf7cULL,0x01fcdc0870e84f8dULL,0x01fdfc0c00d14fa2ULL,0x01fedc1280be0facULL,0x01fe5c1420c98fa1ULL,0x01fc7414f0f80f70ULL,0x01fae41561154f4aULL,0x01f9bc12f117cf43ULL,0x01f9401081084f54ULL,0x01f9580ed1020f5dULL,0x01f9e80560cd0f98ULL,0x01faf3fd40a84fbaULL,0x01fc1ff3e08d4fccULL,0x01fd5beb9075cfd3ULL,0x01fe53e4c0684fd1ULL,0x01ff1bdf905ecfccULL,0x01ff8bdcc05a4fc8ULL,0x01ffa7db6058cfc5ULL,0x01ffa7db6059cfc5ULL,0x01ffa7dba05a0fc5ULL,0x01ff97db305acfc4ULL,0x01ff83db705c0fc4ULL,0x01ff8bdb905bcfc4ULL,0x01ff8bdba05c0fc5ULL,0x01ff93dbf05c8fc5ULL,0x01ff8fdbf05c0fc5ULL,0x01ff93dc605dcfc6ULL,0x01ff97dc805e0fc6ULL,0x01ff8fdce05f0fc6ULL,0x01ff93dd605fcfc7ULL,0x01ff8bde10608fc8ULL,0x01ff8bde70614fc9ULL,0x01ff87de7062cfc8ULL,0x01ff83dec0634fc9ULL,0x01ff87df1064cfc9ULL,0x01ff93df30658fc9ULL,0x01ff7bdf70660fc9ULL,0x01ffa3dff068cfc9ULL,0x01ffe3e030698fc9ULL},
{0x011f68022d68894fULL,0x0121641c1d8ec95dULL,0x011634124d2a89c3ULL,0x01ffcfde9d340b3eULL,0x01e67f929e264aa9ULL,0x01dcab77ff3389c3ULL,0x01dd8372cef9494fULL,0x01e073967e3b0a00ULL,0x01e83bbd7e008bceULL,0x01f5fbd97deccd39ULL,0x01035beebdea8d95ULL,0x010dd801be18cda3ULL,0x0118e8391e87cd08ULL,0x0118d8355ea40d4aULL,0x01167820bec5ce01ULL,0x010ee00d8ee68ee6ULL,0x0108b81a1f0acf4aULL,0x010a34104f140f52ULL,0x010c63fc0f19cf46ULL,0x010c97f35f0bcf31ULL,0x010c77f6df050f2eULL,0x010bbbff3f06cf3cULL,0x010a48068f090f4eULL,0x0108b40dbf060f56ULL,0x01071c10af024f5cULL,0x0105700eaeffcf66ULL,0x01044010aefc4f67ULL,0x0103e4161ef64f5bULL,0x0103d0182eeccf4eULL,0x0104d41cfedf0f31ULL,0x0100c8204ef58f50ULL,0x01fb9025bef14f35ULL,0x01f4b02ceee2ced6ULL,0x01ecd4301edc4e40ULL,0x01e6282f8eee0dadULL,0x01e310315f0e4d68ULL,0x01e418334f41cdb7ULL,0x01e6482d8f6b4e2eULL,0x01e87020ff810e98ULL,0x01eac812ef8a0eeeULL,0x01edbc05ef8b0f38ULL,0x01f017f26f8ccf5dULL,0x01f18fe07f8a8f59ULL,0x01f223d3bf834f3fULL,0x01f1d3d0df7bcf2dULL,0x01ef7bb38fa38e9fULL,0x01ef03a4cfdbce51ULL,0x01efdbb0fffaceabULL,0x01eedfcdfff10f17ULL,0x01eea7cd8fd7cf0eULL,0x01f1fbadafceceb7ULL,0x01f76795cfc3ce5cULL,0x01fef77ea01bcdcbULL,0x01050f6bb0628ce2ULL,0x01085364407a0c60ULL,0x010a2f6320868c33ULL,0x010bff62908fcc0bULL,0x010d1361f0994be9ULL,0x010d036140a2cbdaULL,0x010c935f50a7cbc3ULL,0x010caf5eb0a98bb6ULL,0x010cf35d20a5cb9fULL,0x010cab5bb0a18b94ULL,0x010c9759709d8b79ULL,0x010c9358309a4b69ULL,0x010c635750984b61ULL,0x010c6f56e097cb5aULL,0x010c4b567099cb55ULL,0x010c0755109c0b43ULL,0x010c0f53009ecb1fULL,0x010be350d0a1cafdULL,0x010b775010a34af7ULL,0x010b0f4f10a18aefULL,0x0108c35120920b3fULL,0x0107434910540af6ULL,0x01069b5440544babULL,0x0109cf5430b7cb3dULL,0x010a4354e0c38b35ULL,0x01093f5540c40b48ULL,0x0108035600c38b63ULL,0x0106f755c0c50b69ULL},
{0x0100037310000d5aULL,0x010027499003cb38ULL,0x0100bb4f3013cb8fULL,0x01002f4fd0040b9aULL,0x01000f5aa0004c35ULL,0x01ffff61e0000c94ULL,0x01002b724fffcd51ULL,0x01fff762a0004c9eULL,0x01ffdf5360018bcfULL,0x01ffe74c50020b64ULL,0x01ffff4020030a96ULL,0x01000f405003ca99ULL,0x01002f3a8003ca2cULL,0x01ffd75f6ffe0c74ULL,0x01ff6b757ff94d72ULL,0x01fec7897ff70e2cULL,0x01fedf723ff94d50ULL,0x01fe2b7cdff68dbaULL,0x01fd3f91aff44e6aULL,0x01fc839d7ff2cebcULL,0x01fbfba1bff18ed5ULL,0x01fbb39edff30ec2ULL,0x01fbc7a0bff3cecfULL,0x01fc97a13ff84ed5ULL,0x01fda7a2dffd0ee3ULL,0x01ff17a520010ef4ULL,0x0100779ef004cecdULL,0x0100f39260080e74ULL,0x01009f8b6005ce3dULL,0x01ff7b801fff4ddaULL,0x0100d7849005ce03ULL,0x0100c789e0060e30ULL,0x0100378ae0028e39ULL,0x01ffff8e10008e53ULL,0x01ffff9510000e88ULL,0x01ffffa080000ed7ULL,0x010007a9b0004f0fULL,0x01000bada000cf25ULL,0x010007ac80004f1fULL,0x010003a5ffffcef9ULL,0x0100039ee0000ecdULL,0x010017a44fff4eefULL,0x010027a66ffe0efcULL,0x01002b96cffe4e95ULL,0x0100176f40000d31ULL,0x01003378d0010d95ULL,0x01006b97f0048e9dULL,0x010087a2d007cee6ULL,0x01005b8010070ddaULL,0x0100135270020bc2ULL,0x01000345efffcafbULL,0x01ffff463fff8b00ULL,0x01000751e0018bb9ULL,0x01000370a006cd40ULL,0x01000b878009ce1cULL,0x0100038320090df6ULL,0x0100037340078d5cULL,0x010007648004ccb4ULL,0x0100075b30034c3dULL,0x0100075ac0034c37ULL,0x0100075e4003cc66ULL,0x01000b61e0044c94ULL,0x01000f645004ccb2ULL,0x01001766e0050cd1ULL,0x0100176960054cefULL,0x01001b6b10058d02ULL,0x0100136b50054d05ULL,0x01000f6a10048cf7ULL,0x01000f6940044cedULL,0x0100076c20050d0eULL,0x01ffff70d0060d42ULL,0x01fffb7200024d4fULL,0x01000b759ffe0d74ULL,0x010023700fe84d38ULL,0x01008f88dfbdce1eULL,0x01008772dfbecd4eULL,0x01001b7deffbcdc6ULL,0x01fff78270014df0ULL,0x01fff38050020dddULL,0x01fff77d20020dbfULL,0x01fff37b5001cdaeULL},
{0x01eb202d80434ed0ULL,0x01eec030304ccf0fULL,0x01eb4049efb88e5eULL,0x01d2584f901eca08ULL,0x01d2044682068639ULL,0x01de181bd31e850aULL,0x01e1d7a10268486dULL,0x01e6b768f061cb28ULL,0x01edcf706fb8cc63ULL,0x01f43b8f4fe54e0dULL,0x01f7f3c9c03b4f79ULL,0x01f83fcf208ecf6cULL,0x01f81fadc0c08eb7ULL,0x01f94f94d0ad4e2cULL,0x01fb47a1405d4ebdULL,0x01fdefbb9ff18f67ULL,0x01ff13f25fe14ff7ULL,0x01f7c02a5ff48fa4ULL,0x01f00466bf5c8dddULL,0x01eed4654f404dbaULL,0x01eb2c61df340d76ULL,0x01e87c65ff448d1fULL,0x01e74c6e1f4a0cbeULL,0x01e65075cf504c5eULL,0x01e5947b9f564c11ULL,0x01e3847baf318b9fULL,0x01e0a0789ef90afcULL,0x01df50787ef44ab9ULL,0x01df6476df174b01ULL,0x01e09c748f538b94ULL,0x01e4486caf670c7eULL,0x01ea3c61bf9c8da9ULL,0x01f23c574fdb4ea1ULL,0x01faac49e008cf42ULL,0x01017836601acf9fULL,0x0103a413c01ecfeaULL,0x010297f9b025cff8ULL,0x0100ebe37034cfe0ULL,0x01001bd8b03c8fc7ULL,0x01feffd070444faeULL,0x01fd8bcb70484f9aULL,0x01fd2fbfb0528f6aULL,0x01fe17aec0478f1fULL,0x0102278acfdb4e32ULL,0x0108438dbf31cdcbULL,0x010bdb99fee94db1ULL,0x010cb3a2af080e07ULL,0x0109e3a70f5d4e93ULL,0x0108e7c1bf848f3cULL,0x010afffd0f8d4fa8ULL,0x010e982b8f930f3eULL,0x0110a038efcb0f02ULL,0x010e6438a00bcf2eULL,0x0109cc1a40460fafULL,0x010683ff10768fceULL,0x01059bfda0984fc1ULL,0x0105ec0700be4fa4ULL,0x0106c811b0da0f7fULL,0x0107081820df4f70ULL,0x0106f016a0e98f6aULL,0x0106b410d0f44f68ULL,0x0106bc0b60fecf62ULL,0x0107280940fd8f62ULL,0x0107a006e0fa0f63ULL,0x0108280450f64f64ULL,0x0108c40270f08f65ULL,0x01094002c0ea0f66ULL,0x0109b80520e08f6aULL,0x0109e407f0d68f70ULL,0x0109a807f0cf8f78ULL,0x01091c0610c68f86ULL,0x0109040610bccf8eULL,0x0109140210d24f7dULL,0x010a6c05409acf98ULL,0x010dc3f3e09b8f6aULL,0x010eb3ff50890f6cULL,0x010813fc30a98fa5ULL,0x0107abfa00c18f96ULL,0x01086bfe60a7cfa4ULL,0x01098001a0a94f99ULL,0x010a74062091cf9cULL},
{0x01ff33fa0f038f7fULL,0x01fe7ffb4f1c0f96ULL,0x01fe37fb8f5e8fc9ULL,0x01ff3bf9bfafcff1ULL,0x010103f94feecffcULL,0x0102bff980178ff9ULL,0x010393fa80130ff7ULL,0x01039ffbcff78ff8ULL,0x0103c3fc9fda4ff5ULL,0x0103d7fd4fbd8fefULL,0x0103dbfdbfa6cfe8ULL,0x0103dbfc7f958fe1ULL,0x0103dff92f8d4fdcULL,0x0103e7f1af9e4fdeULL,0x0103cbe56fcc4fdcULL,0x01035bd8bfff4fc9ULL,0x0102f7ceb01f8facULL,0x01030bc8b02e0f95ULL,0x0103b7c4303c0f7fULL,0x010503c1d0458f6eULL,0x01063bc340490f6bULL,0x010787c800498f74ULL,0x01089fce10470f80ULL,0x01097fd3d0414f8bULL,0x010a0fd8c03c4f94ULL,0x010a67da6037cf95ULL,0x010a0bd92034cf97ULL,0x010927d560328f96ULL,0x010803d1602d4f96ULL,0x0106c3cd70288f94ULL,0x0105a7cc00244f97ULL,0x01048fce301e4fa4ULL,0x01032fd3d0180fbbULL,0x0101c3db70124fd3ULL,0x01004fe3c00d8fe6ULL,0x01ff1febb00b4ff1ULL,0x01fe37f1400b4ff6ULL,0x01fdeff3900acff8ULL,0x01fe07f0e0148ff5ULL,0x01fe53ebc0224feeULL,0x01fe8fe5a030cfe3ULL,0x01fed7df903dcfd6ULL,0x01ff23d8d0484fc4ULL,0x01ffd7d1604a4fafULL,0x010103d0f0344fb3ULL,0x010273dc5009cfd4ULL,0x01041fedafda4fe9ULL,0x01055bfe0fc24fe9ULL,0x0104d4058fcb4fedULL,0x0102b8032fe34ff9ULL,0x01008ffd5ff50ffeULL,0x0100abfa9ff40ffeULL,0x010163f08ff04ff6ULL,0x0101f7e92fef0fecULL,0x01023be24fea0fe0ULL,0x010277db5fe54fd0ULL,0x0102bbd66fe74fc4ULL,0x0102dbd1bfe6cfb6ULL,0x0102fbcf0fe90faeULL,0x0102ffcc4fee8fa5ULL,0x0102fbcb8ff54fa3ULL,0x0102efca9ff98fa0ULL,0x0102cfc99ffccf9dULL,0x0102dfc890008f9aULL,0x0102e7c7e0044f97ULL,0x0102dbc7a0048f96ULL,0x0102ebc7b0058f96ULL,0x0102cfc770068f96ULL,0x0102f3c760058f95ULL,0x0102efc7c0050f96ULL,0x0102e7c760040f95ULL,0x0102fbc7b0044f96ULL,0x0102ffc780030f95ULL,0x010303c7b0030f96ULL,0x0102ffc790014f96ULL,0x010303c7a000cf96ULL,0x0102fbc7d001cf96ULL,0x010307c800014f97ULL,0x0102efc7b0018f96ULL,0x0102cbc7d001cf97ULL,0x0102bfc7e0020f98ULL},
{0x01ebc3f2018f4dceULL,0x01f1d7fff16b8e87ULL,0x01f90c1671580ee6ULL,0x0100781bb1768ec9ULL,0x01094006a1a70e60ULL,0x01115befe1ba0dbaULL,0x011677ea31c8cd19ULL,0x011c23f411c74c76ULL,0x0123c003c1be8b48ULL,0x012a401401b749c8ULL,0x012df01e71c7885aULL,0x012ed41f51dbc7bbULL,0x012d6c16b20747b0ULL,0x01249c01925dc916ULL,0x011d73ec227b4a15ULL,0x0117a7d8a278cad3ULL,0x0110afdef2a0cb20ULL,0x010e7fcdd2924b46ULL,0x010f07be6271cb60ULL,0x010da7c092514bf1ULL,0x010a67c822358c9aULL,0x010803d292244d0eULL,0x01056bdcf2234d46ULL,0x01021be4322d4d4bULL,0x01fda3e9c23e4d28ULL,0x01fa8fe9e24d4cefULL,0x01f96fe772570cc7ULL,0x01fa1be372604ca8ULL,0x01fbc3de326d4c7eULL,0x01fdcfd752714c66ULL,0x01ffbfcf126d4c57ULL,0x01014bc98262cc60ULL,0x010223c49251cc7aULL,0x0102dbc1323b8ca9ULL,0x01033fbe82234cdcULL,0x01030bbec20f4d12ULL,0x0102cbc431f78d66ULL,0x0101ffcad1f08d94ULL,0x01012fd391f2cdb0ULL,0x0100dfdcc1fe8db0ULL,0x010113e4a2104d98ULL,0x01014fe8e22e0d54ULL,0x010213ea02440d19ULL,0x01048fe862330d3aULL,0x0107cbe672198d61ULL,0x010af3ed72140d57ULL,0x010c3ffe92304d08ULL,0x010bec0e023c0ce6ULL,0x010e881a42290cdcULL,0x010f982372058d0dULL,0x010fc82cc1eb8d2cULL,0x010fc43d01f48cd5ULL,0x010e8049e1f28cadULL,0x0111185ba1d10c55ULL,0x01142c60e1b98c17ULL,0x01194c5391af8bf7ULL,0x011f084581b0cb73ULL,0x0124f436e19d4ad2ULL,0x0128fc28b1830a63ULL,0x012ae020f1610a50ULL,0x012b941cf1480a60ULL,0x012aac18a1434aafULL,0x0129f414513f0aedULL,0x012c101b511f4a8fULL,0x012bac1d91220a9eULL,0x012bf420a11d4a8aULL,0x012bd023c11d0a8aULL,0x012b9824711e8a94ULL,0x012b902461108aadULL,0x01257014d13d0bebULL,0x01222c1331574c5bULL,0x0120180ee17a4c7bULL,0x0121400d51734c59ULL,0x0121300e51854c37ULL,0x01204413a19c4c28ULL,0x011f1c1721a9cc35ULL,0x011e201a61b58c3dULL,0x011da81e31be4c32ULL,0x011cb022e1c60c39ULL,0x011c1426f1cb4c37ULL,0x011ae82de1cf4c3fULL},
{0x01000097b0000ce2ULL,0x01fffc9a40000cc3ULL,0x01fef0a6cff60c22ULL,0x01fd98bdffe00ab1ULL,0x01fdf0d13fe0c931ULL,0x01ffa8d2eff04910ULL,0x010040c7eff849feULL,0x010024c58ffa4a2dULL,0x010018cf4ff84963ULL,0x01ffe4d82ff70892ULL,0x01ffacdb3ff6c842ULL,0x01ff70d7affbc89eULL,0x01ff44cf7fff095eULL,0x01ffd8ab80004bdfULL,0x0100688fcffe8d3cULL,0x0100ac808ffd0dd5ULL,0x01fff076a0020e2dULL,0x01fffc8c8fffcd5fULL,0x01ff2cb920074b0bULL,0x01fe84c6900d8a16ULL,0x01fe04c5e00fca21ULL,0x01fe04bf600d0a9bULL,0x01fe5cb4a00a4b53ULL,0x01fefca930064c00ULL,0x01fff49b80004cb5ULL,0x0100c895cffc0cf8ULL,0x0100fc971ffb0ce9ULL,0x01009c9e4ffc4c92ULL,0x010010a92fff8c01ULL,0x01ffd0b400024b5fULL,0x01ff94be20090ab5ULL,0x01ffb0c2b0078a62ULL,0x01ffb8c480080a3fULL,0x01ffacc4c0094a3bULL,0x01ff9cc4c00b4a3bULL,0x01ff94c4500b4a43ULL,0x01ff70c4200a8a46ULL,0x01ff44c4800c8a3fULL,0x01ff2cc4f00b8a36ULL,0x01ff1cc4e0078a38ULL,0x01ff28c42002ca47ULL,0x01ff60c320018a5aULL,0x01ffb8c34ffeca58ULL,0x010008c81ff609f9ULL,0x010040cd6fea498aULL,0x010048cdafda0981ULL,0x010080cbffce49a1ULL,0x0100a8cb6fbfc9a9ULL,0x010094ce2f99c958ULL,0x010078cf5f7d0928ULL,0x01003cc94f674997ULL,0x010058c2ef4a89faULL,0x010010b7ef670adeULL,0x01ffe0ab7f27cb63ULL,0x01ff9ca86f044b63ULL,0x01fee8b2eef30aa3ULL,0x01fdf4b39eddca71ULL,0x01fc3cb76ec5c9faULL,0x01fabcbd2ea6893cULL,0x01f974beee91c8d7ULL,0x01f900c17e87487dULL,0x01f88cc67eac8865ULL,0x01f868c92ecac86cULL,0x01f888c23e84885cULL,0x01f8bcc17e8e088bULL,0x01f8fcbf2e8448a7ULL,0x01f914bdae8648ceULL,0x01f918bcfe9108fbULL,0x01f8c8bfae93c8c2ULL,0x01f898ce7f5808e5ULL,0x01f8ccc73f9b49c1ULL,0x01f990bfdfa38a5eULL,0x01f990bf7f98ca5eULL,0x01f8a4b80f8f0ad2ULL,0x01f7fcaecf840b5aULL,0x01f804a81f7c0bb8ULL,0x01f828a2cf75cbffULL,0x01f8309bff6e8c53ULL,0x01f82490bf640cd1ULL,0x01f810884f5c8d26ULL,0x01f8487abf5b8daaULL},
{0x01cc07bcf12706f2ULL,0x01ca37ce511786ceULL,0x01caefd9d0980847ULL,0x01d3f3d88f930b35ULL,0x01dc2be3bf32ccbcULL,0x01dd27e63f44ccfdULL,0x01e633f80f294e3dULL,0x01f6e013ff07cf4dULL,0x0109dc1eff238f4eULL,0x011728174f3fce89ULL,0x011994194f384e3dULL,0x010b5826df578f55ULL,0x01f2e0123f6f0f73ULL,0x01e213df3099cdc8ULL,0x01dcb7fe10b70d08ULL,0x01cd442840bc88f2ULL,0x01de1013ffce4d7bULL,0x01fa5049cfba8f37ULL,0x01f7642040204fb7ULL,0x01f7900b401acfd6ULL,0x01f54c0090144fc4ULL,0x01f1d80070128f99ULL,0x01ef3805801fcf6dULL,0x01ee3409c03e4f53ULL,0x01ede810a08e8f25ULL,0x01ee4011e0b8cf0dULL,0x01ee880f70c54f0cULL,0x01eee80980b90f21ULL,0x01efd001a09c4f48ULL,0x01f053f9f07e4f61ULL,0x01f13bf21065cf75ULL,0x01f12bed80540f76ULL,0x01f12fe8c048cf73ULL,0x01f17be5c03f8f76ULL,0x01f18fe140390f70ULL,0x01f1cfdcd0364f6bULL,0x01f287d7c036cf69ULL,0x01f423d190358f6dULL,0x01f67bcca02f0f79ULL,0x01f947c9b0284f87ULL,0x01fc9fc9e01dcf9bULL,0x01011fcaf0174fa4ULL,0x01057fce50170fa1ULL,0x01081bd39024cf9dULL,0x0108ffdb102fcfa7ULL,0x0108f7e4401f4fbcULL,0x010937e78ffd8fc1ULL,0x01080bea5fd20fccULL,0x0106afe8cf4a8f96ULL,0x01020fdaff5fcf9fULL,0x01fc1fd31fa88fa8ULL,0x01f9e3c47fa98f6cULL,0x01f80fc25fc7cf5fULL,0x01f197b46ff50edaULL,0x01eea7a54ff88e50ULL,0x01ee639e4fd50e18ULL,0x01ee43a4afaa0e34ULL,0x01ee07ac4f7cce49ULL,0x01ed53b0af750e4fULL,0x01ec9bb27f774e4bULL,0x01ebbfafcf7ace2bULL,0x01ecf3aeef784e3fULL,0x01ed97b21f72ce5bULL,0x01ea07b16f734e06ULL,0x01e99fb28f698dfcULL,0x01e85fb31f610dd8ULL,0x01e7d3b58f5c8dd3ULL,0x01e777b9cf5a8dddULL,0x01e737bb8f598ddeULL,0x01ef13c3af5a8ebbULL,0x01f18fd07f75cf25ULL,0x01f293da6f9dcf63ULL,0x01f26bde8f84cf5fULL,0x01f303eb6fb90f92ULL,0x01f397f20fd80fa8ULL,0x01f3abf6efef0fafULL,0x01f3e7fa8ffc4fb4ULL,0x01f427fffff0cfb8ULL,0x01f3b40bc0118faeULL,0x01f33813600d0fa0ULL,0x01f2341f901e8f7dULL},
{0x01e7240e003bceafULL,0x01e7b80f8054ceb5ULL,0x01e9900ee09b4ec1ULL,0x01ed140aa0fa0ec2ULL,0x01f33005e1580eb7ULL,0x01f81003318f0e99ULL,0x01fad002e194cea3ULL,0x01fb5c0421804ec7ULL,0x01fb9c05916e0ee5ULL,0x01fc2006e15ccf00ULL,0x01fc8c075150cf13ULL,0x01fc5806b14b0f1aULL,0x01fb0c0721438f1fULL,0x01f76c09a1398f10ULL,0x01f1780e611ecee5ULL,0x01ed701630f20ec5ULL,0x01ed281d90c44edcULL,0x01ee902140a90f05ULL,0x01eec41fb08dcf1dULL,0x01ed201da08bcf04ULL,0x01eb7020008d8edaULL,0x01e8e42410904e92ULL,0x01e5d420e093ce44ULL,0x01e41c1790908e25ULL,0x01e3440bd081ce21ULL,0x01e26c0630764e0fULL,0x01e1ac02806dcdfbULL,0x01e1180030648debULL,0x01e0cbff7057cde5ULL,0x01e0abfff04f4de4ULL,0x01e0b800c0504de6ULL,0x01e0e80130584deaULL,0x01e15c00e0680df3ULL,0x01e203fff07bcdffULL,0x01e29bff20900e07ULL,0x01e36ffe10a4ce14ULL,0x01e4bffc30be4e29ULL,0x01e6bff950db8e49ULL,0x01e9aff680fa0e76ULL,0x01ed6ff4b11b8ea3ULL,0x01f1b3f5c1378eccULL,0x01f5b3fca1510ee2ULL,0x01f88404b16c0ed5ULL,0x01f9980c71954e95ULL,0x01f9581031cc4e28ULL,0x01f9041242018daeULL,0x01f7b00c72274d4cULL,0x01f52c05623a0d01ULL,0x01f16bfe123f4cb8ULL,0x01ec53f412378c59ULL,0x01e74ff122284befULL,0x01e31feb52028bb9ULL,0x01e2c3f331fe8bc1ULL,0x01e3f3fbe1f94c03ULL,0x01e50fff51ff8c1cULL,0x01e5d0027208cc1eULL,0x01e5dc06420d0c12ULL,0x01e5980b52154befULL,0x01e5240eb2148bddULL,0x01e53010d2134bdfULL,0x01e56012d213cbe2ULL,0x01e5c41552150be8ULL,0x01e62c17b2170becULL,0x01e6941a4216cbf5ULL,0x01e6f81c92168bfeULL,0x01e7701f12164c08ULL,0x01e7ac2032160c0dULL,0x01e80c2192168c14ULL,0x01e85c2262170c1aULL,0x01e8b82362184c1fULL,0x01e94c23a219cc2bULL,0x01ea0422d21ccc3bULL,0x01eae02042208c4fULL,0x01ebdc1de2254c62ULL,0x01ecdc1bc2294c76ULL,0x01ed941a222a8c87ULL,0x01ee1c19222b0c94ULL,0x01ee6018c22b8c99ULL,0x01ee6019522b4c99ULL,0x01ee6419f22bcc96ULL,0x01ee341b422b4c91ULL},
{0x012c400000000b8dULL,0x012bd7fe8003cba7ULL,0x012a97fb800a0bf0ULL,0x012847f9600c8c6cULL,0x0124cffa0007cd15ULL,0x012233fd9000cd85ULL,0x0120cbffcffe0dbdULL,0x012077ffeffe0dc9ULL,0x012068001ffe0dcbULL,0x012024003ffecdd5ULL,0x011fb400afff0de5ULL,0x011f8000dfff4decULL,0x011f8400cfff8decULL,0x01205c006fff4dcdULL,0x012224001fff4d87ULL,0x0121afffefff4d9aULL,0x011f9fffdfff4de9ULL,0x011e9fffefff4e0cULL,0x011f700000000defULL,0x01216c001000cda4ULL,0x01232fffc0024d5dULL,0x0124c3ff40044d18ULL,0x012707ff5005ccaeULL,0x0129c3ff50058c1fULL,0x012c27ff60048b95ULL,0x012da3ff80034b37ULL,0x012ec7ffb0020aeaULL,0x012f2fffc0014acfULL,0x012f3fffe000cacaULL,0x012f300000000aceULL,0x012f24003fff8ad1ULL,0x012f18007fff0ad5ULL,0x012f0800affe8ad9ULL,0x012efc00bffe4adcULL,0x012eec009ffe8ae0ULL,0x012ea8005fff4af2ULL,0x012e5fffd0008b07ULL,0x012e03ff40024b1eULL,0x012daffe90050b34ULL,0x012d1bfe10080b58ULL,0x012c7ffd900a4b7fULL,0x012bfffd000ccb9eULL,0x012be7fc60108ba3ULL,0x012cabfbb0148b73ULL,0x012dbbfbb0134b2fULL,0x012e8bfbc0128af9ULL,0x012f57fbb011cac2ULL,0x013023fbe0110a8aULL,0x0130e3fc20108a51ULL,0x01310ffc50108a44ULL,0x013153fc60118a30ULL,0x013367fc2014c985ULL,0x01353bfb801788deULL,0x013593fbb01a88bdULL,0x013607fb701c488fULL,0x013627fb301d4883ULL,0x013643fb8020c876ULL,0x013627fb90204881ULL,0x013607fbe024888cULL,0x0135fffbe0248890ULL,0x0135bbfbe02688aaULL,0x0135a3fc002708b3ULL,0x01356bfbf02708c9ULL,0x01355ffbe02688cdULL,0x013547fc102508d8ULL,0x013537fc002348ddULL,0x01352bfc302308e2ULL,0x013527fc1021c8e5ULL,0x013533fc202188dfULL,0x01352ffbf02188e1ULL,0x013527fb802208e3ULL,0x013533fb502008dfULL,0x013577fb101b48c7ULL,0x0135cbfa801708a7ULL,0x0135fbf9f0144893ULL,0x01362ff9a013c880ULL,0x01363ff99012c879ULL,0x01366bf950124867ULL,0x01365bf96012086eULL,0x01365ff93012086dULL,0x01365ff94012086cULL},
{0x01f39ff740354fa9ULL,0x01f44bf5902acfb3ULL,0x01f4e7f3b0060fbcULL,0x01f5cff34fd18fc1ULL,0x01f6e7fadf8c8fbaULL,0x01f844022f634fb0ULL,0x01f90c0a4f554faaULL,0x01f95c11ff578fa7ULL,0x01f9c4182f5acfa3ULL,0x01fa4c1def5c0f9dULL,0x01faf022df56cf93ULL,0x01fbf4257f464f86ULL,0x01fd7427ef360f78ULL,0x01ffdc2a8f160f58ULL,0x01032431ff0fcf36ULL,0x0106503b3f318f25ULL,0x0107b43b2f59cf39ULL,0x01062036df5e0f58ULL,0x010204375f3e0f50ULL,0x01ff703b3f14cf1fULL,0x01fda03fff024ef6ULL,0x01fc7c41ef004ee8ULL,0x01fb7c3f5f09cef9ULL,0x01fa1038cf198f1bULL,0x01f8b033af290f31ULL,0x01f7b82e2f3bcf4bULL,0x01f6ec28df4f0f61ULL,0x01f69424ef60cf74ULL,0x01f66020af774f89ULL,0x01f6381c2f8d8f9cULL,0x01f5c4163fa40faaULL,0x01f5180f8fb80fb1ULL,0x01f44407ffc7cfb1ULL,0x01f37801bfd2cfacULL,0x01f2bffddfda4fa3ULL,0x01f22bfa7fdfcf9bULL,0x01f15ff55fe34f8dULL,0x01f03bf25fd94f77ULL,0x01ee97f3ffc10f57ULL,0x01ec47ef8fb38f22ULL,0x01e9dbee5fa74ee7ULL,0x01e79fee7fa2ceadULL,0x01e5f3f29f9a4e80ULL,0x01e4c7f70f86ce57ULL,0x01e3f7f83f7f4e3aULL,0x01e373f5ff814e2aULL,0x01e343ec8f854e1cULL,0x01e3abe36f820e18ULL,0x01e527debf7e8e3aULL,0x01e7cbe04f760e83ULL,0x01ea0fe5df6b8ec1ULL,0x01ea47e2ef4d8eacULL,0x01e96fdfaf330e7bULL,0x01e953df7f238e69ULL,0x01e97fdfaf170e62ULL,0x01e9ebdfcf0e0e63ULL,0x01ea97e01f06ce6cULL,0x01eb63dfff050e7dULL,0x01ec03e02f044e8bULL,0x01eca7e06f038e98ULL,0x01ed33e08f064ea7ULL,0x01ed73dfaf098eadULL,0x01eda7df8f0e8eb6ULL,0x01ed9bdf2f108eb7ULL,0x01ed7fdf0f154eb9ULL,0x01ed5fdecf18ceb9ULL,0x01ed13de2f1a0eb3ULL,0x01eccbdddf1d8eb0ULL,0x01ec97dd6f1e4eabULL,0x01ec2fdcaf1e0ea1ULL,0x01ebe3db9f1c4e95ULL,0x01eb57db4f188e85ULL,0x01ea8fdadf14ce6eULL,0x01e9abda9f0e4e51ULL,0x01e8e7da8f078e36ULL,0x01e853da4f014e1fULL,0x01e7f3da2effce13ULL,0x01e78fda2efd4e05ULL,0x01e767d9beff4e02ULL,0x01e737d95f00cdfdULL,0x01e70bd8ff02cdf9ULL},
{0x01e61bee7faace86ULL,0x01e8bbee0fa14ec8ULL,0x01eb6fed8f75cef3ULL,0x01ede3efbf30cef6ULL,0x01ee27fb8ef2cec5ULL,0x01ed1408dec08e6fULL,0x01eb58128eafce26ULL,0x01e9e4177eb28e00ULL,0x01e8c41baeb48ddeULL,0x01e7f01efeb58dc2ULL,0x01e77c203eb60db3ULL,0x01e74c1e5eb68db3ULL,0x01e7481bfeb08daeULL,0x01e7281a0e9dcd91ULL,0x01e74419ae7ecd60ULL,0x01e8ec1b8e59cd45ULL,0x01ec141dce344d44ULL,0x01ef381ede15cd43ULL,0x01f1981e2df9cd2fULL,0x01f1a41f3df44d20ULL,0x01f028240df24cf3ULL,0x01ee48269df04cbfULL,0x01ede0220df18cc6ULL,0x01efd8195df00d00ULL,0x01f27c105dec0d34ULL,0x01f4180a7deacd50ULL,0x01f518054dee8d6aULL,0x01f5b4016df38d7eULL,0x01f637fe3df70d8dULL,0x01f63bfbddfd4d9bULL,0x01f5cbf93e09cdb2ULL,0x01f44bf7ae1e4dccULL,0x01f153fa5e370dd5ULL,0x01edc0051e534dcaULL,0x01eaf0130e784dc2ULL,0x01eab01bceaa4e00ULL,0x01efbc1a3eed0ec6ULL,0x01f750165f204f65ULL,0x01fca4173f29cf8dULL,0x01ffec190f0d8f76ULL,0x0100dc1bcedc4f3cULL,0x0101c81b2eafcf02ULL,0x010258176e988ee5ULL,0x01fd80189e9f4eedULL,0x01f9b816eebb8f06ULL,0x01f6fc0feee8cf31ULL,0x01f777fedee40f38ULL,0x01f96beb6ed78f2bULL,0x01f95bdeeed70f14ULL,0x01f85fd5aee40f05ULL,0x01f693d37efa0f07ULL,0x01f5ffd9dec60ed4ULL,0x01f513ef4e9d0eb7ULL,0x01f483fb7e878e97ULL,0x01f27400be758e5eULL,0x01efe8042e6a8e20ULL,0x01ed5c078e65cde3ULL,0x01eae80b1e690daeULL,0x01e9400dee6bcd86ULL,0x01e8780f1e6b8d6fULL,0x01e8300ffe6d4d69ULL,0x01e7e8108e6fcd65ULL,0x01e7c40ffe708d63ULL,0x01e7b00f1e704d62ULL,0x01e79c0e5e708d60ULL,0x01e7980d3e6f4d5fULL,0x01e7bc0cce6dcd61ULL,0x01e8000bfe6b8d64ULL,0x01e82c0b6e69cd67ULL,0x01e8a40aee650d6bULL,0x01e9400a6e5f0d71ULL,0x01ea0c0a6e580d78ULL,0x01eab40b0e4f8d78ULL,0x01eb400c1e468d72ULL,0x01ebd80d3e3e0d6eULL,0x01ec340dbe390d6bULL,0x01ec9c0e2e344d6bULL,0x01ecc80e3e328d6bULL,0x01ece80e4e314d6bULL,0x01ece40e4e30cd69ULL,0x01ece40e1e300d68ULL},
{0x013638000000087eULL,0x01367c010001c863ULL,0x01358c03000508c0ULL,0x0133ec03f0064958ULL,0x01328802800449d0ULL,0x0130f8008001ca4cULL,0x012ffbff60004a96ULL,0x012f23ff10008ad2ULL,0x012e3bfed0008b10ULL,0x012d53fec0018b4bULL,0x012c83fed0010b7eULL,0x012b63ff0000cbc2ULL,0x012a8bff5000cbf3ULL,0x01297fffa0008c2eULL,0x01283ffff0000c70ULL,0x0126f8004fff8cb0ULL,0x012534007fff4d03ULL,0x012340006fff4d59ULL,0x012180006fff8da1ULL,0x011f74005fff8deeULL,0x011d93fff0000e30ULL,0x011b5bff7000ce76ULL,0x0119cffeb0020ea4ULL,0x01190ffdd0028eb8ULL,0x01183ffd20030ecdULL,0x011737fcd002cee8ULL,0x01150ffca0028f1bULL,0x01124ffc8001cf54ULL,0x010f9ffc90014f83ULL,0x010d37fc80004fa7ULL,0x010c07fc70004fb6ULL,0x010c87fc9fffcfb0ULL,0x0110abfcbfff4f71ULL,0x01184ffcffff8eccULL,0x0121f7fd7fff8d8fULL,0x012a7ffe6fffcbf6ULL,0x012f7fff30000ab8ULL,0x012ee7fef0000ae2ULL,0x012c23fe3fffcb95ULL,0x012947fd8fff8c39ULL,0x01264ffcdfff4cd0ULL,0x0121a7fbdffe8d9bULL,0x011b97fa9ffd4e6eULL,0x011bb3faeffd0e6bULL,0x011acffb2ffc4e86ULL,0x0119e3fb9ffbcea1ULL,0x0118e7fc0ffb4ebcULL,0x011657fc5ffa8efdULL,0x0116cffd1ffa8ef2ULL,0x011877fddffb8ec8ULL,0x01184bfe1ffc0ecdULL,0x011ba3ff2ffe4e6eULL,0x011e07fff0000e20ULL,0x011e5c006000ce15ULL,0x0120040100028ddaULL,0x012168018003cda4ULL,0x0122800200050d79ULL,0x01231c026005cd5fULL,0x0123bc029006cd45ULL,0x0123d002c0074d41ULL,0x01240802e007cd38ULL,0x0123dc02f0080d3fULL,0x01238802d0080d4dULL,0x01236002e007cd54ULL,0x01234802c0078d58ULL,0x0122e802b0070d68ULL,0x0122c8028006cd6dULL,0x0122980250060d75ULL,0x01227401e004cd7aULL,0x01229c0120024d74ULL,0x01229c0030004d74ULL,0x01229ffecffe8d74ULL,0x01229ffcfffd8d74ULL,0x0122bffaaffd8d6eULL,0x01229ff89ffe0d72ULL,0x0122a3f7dffe8d71ULL,0x01225ff73ffe8d7bULL,0x012263f6cffecd7bULL,0x012243f67fff0d80ULL,0x0121f7f62fff4d8bULL,0x0121e3f60fff4d8eULL},
{0x01fb5c098002cff1ULL,0x01f7f00ab0038fdbULL,0x01f4440e601a0fb2ULL,0x01f0241540444f67ULL,0x01ebf41d40728ef9ULL,0x01e97022509a0e9eULL,0x01e97424a0a6ce90ULL,0x01eb2825a0a54eb7ULL,0x01ece026a0a34edbULL,0x01ee7c2810a3cef6ULL,0x01ef9029709f8f09ULL,0x01f0a02a909d8f19ULL,0x01f1782ae09f0f25ULL,0x01f2382a50a5cf2dULL,0x01f2ec28b0b30f32ULL,0x01f3682750c44f2fULL,0x01f3d826e0d8cf24ULL,0x01f4582650ee8f18ULL,0x01f50024b1060f0bULL,0x01f60022c1184f06ULL,0x01f76421e124cf07ULL,0x01f91c20b12bcf0fULL,0x01fa341f811e8f29ULL,0x01fac81fe1048f49ULL,0x01fc081f80ed8f67ULL,0x01fda41d40e20f7cULL,0x01fff818e0da4f8dULL,0x01031c13b0d2cf96ULL,0x0106140e50cb0f94ULL,0x01089c0a00c3cf8aULL,0x010a500870b94f83ULL,0x010b7c0840b1cf7bULL,0x010c140b50ba8f6bULL,0x010b280ea0d2cf60ULL,0x0108281520e8cf63ULL,0x0102481c40db4f84ULL,0x01fa781b10a40fa3ULL,0x01f51812407bcf9aULL,0x01f3580c10820f88ULL,0x01f55007a0ae0f87ULL,0x01fa1c04d0d40f94ULL,0x01fa17fd30d18f96ULL,0x01f933fc10a00fb5ULL,0x0102f3f520bacfb2ULL,0x010917f480d4cf77ULL,0x010963e9408ccf9bULL,0x0108ebf6a0e5cf6bULL,0x01053c055122cf47ULL,0x0102d00201304f42ULL,0x0101b3fa21340f3fULL,0x01014fef913c8f2dULL,0x01ff57e78168cee4ULL,0x01fe43e19190ce97ULL,0x01fe67e061990e86ULL,0x01febbe6d190cea2ULL,0x01ff1fecc1844ec0ULL,0x01ff93eff17a4ed4ULL,0x01000ff101720ee3ULL,0x01004bf1216cceebULL,0x01008ff13166cef4ULL,0x0100cbf1f15f8effULL,0x0100fff261590f09ULL,0x01015bf3a152cf12ULL,0x0101b3f5414b8f1dULL,0x010203f6f1444f27ULL,0x010233f801428f2aULL,0x010263f961404f2dULL,0x01025bfa51414f2cULL,0x01024bfb81434f2aULL,0x010207fd9146cf27ULL,0x0101c800014b0f22ULL,0x01019402b14ecf1cULL,0x01019805c1544f14ULL,0x0101d0092157cf0dULL,0x0102200bb15c0f04ULL,0x01025c0cc15eceffULL,0x0102900dd161cef9ULL,0x0102c40dc1630ef6ULL,0x0102e80d81648ef4ULL,0x0103040d5165cef2ULL,0x0103180d01670ef0ULL}}};
static const unsigned long long body140[2][19][64]={{{0x0107d3ee100ecfd6ULL,0x01073ff2fffe8fdfULL,0x0107e3fe0ff9cfe0ULL,0x010a280cffffcfc6ULL,0x010d2c1cd0134f8cULL,0x010ff024202a4f50ULL,0x0110142ea0440f2bULL,0x010f3c38a056cf11ULL,0x010ef04540670edaULL,0x010f1852007f0e8aULL,0x010ec05ae08cce53ULL,0x01108c66809c8dd9ULL,0x0112086e10978d84ULL,0x011334709083cd62ULL,0x011394714063cd65ULL,0x01137c73d0634d51ULL,0x0112ac77c04d4d4aULL,0x0111b47990430d52ULL,0x0111047720420d77ULL,0x01116c70b0484da4ULL,0x0112c06650568dd4ULL,0x0114605da0538deeULL,0x0114c85060730e28ULL,0x0114b03fa0934e6cULL,0x01146c2b3098cebaULL,0x0114501340758f02ULL,0x01139c03403a8f33ULL,0x011297e58feb0f37ULL,0x0112b3c5df9c8ec7ULL,0x01142ba88f644df4ULL,0x0115f7900f34cce9ULL,0x0115b37d2f0b0c0aULL,0x0116976deedecaf6ULL,0x0116b7679ebb4a5aULL,0x01165f683eb04a59ULL,0x0115576b2ec14ac6ULL,0x0114136cbed68b27ULL,0x0113076b2ee5cb48ULL,0x01112766aee54b3bULL,0x010f5f5e2ed44acfULL,0x010dff558ebd0a3aULL,0x010cf74f6eac49c4ULL,0x010ba3461eba894eULL,0x010a47447ebfc952ULL,0x0109a744eec4096eULL,0x010a3b475eb1896cULL,0x010ba74beea18986ULL,0x010c974dfea589a3ULL,0x010dfb580ec20a6eULL,0x010f9765fee90b5bULL,0x01110375bf174c3eULL,0x01119f853f578d10ULL,0x01114395ef7dcdc1ULL,0x01112fa90fb2ce5eULL,0x01111fbd1fc80ecfULL,0x0110abce7fc20f1aULL,0x01100fdd5faf8f48ULL,0x010eefea2fa1cf6dULL,0x010d6bf66faa0f92ULL,0x010c1c001fae0fa8ULL,0x010ad00a1fbecfb8ULL,0x010990135fd24fc1ULL,0x0108481a3fe90fc6ULL,0x0108081d6feb0fc2ULL},
{0x010c28526fc2ceceULL,0x010bfc4e2fd20eebULL,0x010afc401fd14f39ULL,0x0109682b2fc3cf90ULL,0x010828135fb8cfc8ULL,0x01074005ffb6cfd9ULL,0x01084bfd2fc64fd6ULL,0x01096bfbefd4cfceULL,0x010927fb1fe10fd2ULL,0x010827fcbfe28fdcULL,0x010813ffffe74fddULL,0x01060ffc2fda0fe9ULL,0x010403fd7fd4cff3ULL,0x0101bc053fd38ff9ULL,0x01fff8104fdb8ff4ULL,0x01ffb416afce8feaULL,0x01001c19ffe14fe8ULL,0x0101b019afee0fe8ULL,0x0103c01a1febcfe2ULL,0x01053c1c4fd64fd5ULL,0x010618203fac0fbeULL,0x0105d423df8f0facULL,0x010798299f5f4f78ULL,0x0109ac348f358f24ULL,0x010b3c452f1fcebbULL,0x010bec573f224e54ULL,0x010bac5fdf4cce45ULL,0x010a1c756f6ccdccULL,0x01073889af888d3cULL,0x01034c987f974cb7ULL,0x01ffa49c9fb7cc9bULL,0x01ff5499ffe8ccc6ULL,0x01fe289820198cdaULL,0x01ff148e8045cd3eULL,0x0101647b8059cdf0ULL,0x01047c6020484ebdULL,0x0106f449c02b8f34ULL,0x01083442e0154f4dULL,0x010a344220050f3eULL,0x010be0485ffacf0eULL,0x010d24506ff68ed4ULL,0x010de8565ff04ea6ULL,0x010df05c6fca8e7bULL,0x010eec5eafb70e57ULL,0x010fac622fad0e30ULL,0x011054686fc48dfeULL,0x011020700fe4cdcdULL,0x010e8c7cbfed4d7cULL,0x010cf8812fe9cd6bULL,0x010b80813fdf8d7fULL,0x0109907fffca8d9fULL,0x01082480df978d93ULL,0x01075c871f7b4d4dULL,0x0106748b3f544d0eULL,0x0104f490df4a4cd2ULL,0x0102e8989f52cc89ULL,0x010070a04f61cc3aULL,0x01fe98a5ef728bf9ULL,0x01fe14a8df760bd1ULL,0x01fd88ab2f7bcbb2ULL,0x01fdecaabf7a8bb9ULL,0x01fec8a8cf7b0bd8ULL,0x01001ca66f79cbf9ULL,0x01002ca4ff78cc0cULL},
{0x0109782d7ffe8f90ULL,0x010924280ffa4fa2ULL,0x0108041d4ff50fc4ULL,0x01064c0c3ff28fe6ULL,0x010463f7dff40ff3ULL,0x0102a7e74ff3cfe8ULL,0x0101ebdf3ff00fdbULL,0x01026fde2feccfd7ULL,0x010347df0fed8fd7ULL,0x01047fe58febcfdeULL,0x01055becefe90fe4ULL,0x010617f3dfeb8fe7ULL,0x0106f7fc2ff0cfe6ULL,0x010824030ff78fddULL,0x010944080fffcfd2ULL,0x010a0409f006cfc9ULL,0x010a5008e00e0fc7ULL,0x010a540610154fc7ULL,0x010a6c02b0170fc7ULL,0x010ad3fe70124fc3ULL,0x010b4bfaf00a8fbeULL,0x010baff90ffe4fb9ULL,0x010bcff84fee0fb6ULL,0x010bb7f50fdd8fb4ULL,0x010b77efbfcd4fafULL,0x010ac3eaffc40fb0ULL,0x0109a7e93fd34fbcULL,0x010857ebffe2cfceULL,0x0106ffeeffef8fddULL,0x01058bf2cff98feaULL,0x01051bf1e0088fecULL,0x010573ee80160fe6ULL,0x0105cbeb501d4fdfULL,0x01065fe870224fd7ULL,0x010733e63025cfcdULL,0x0108dbe2c02c4fb9ULL,0x010a67df10368fa0ULL,0x010aa3de50440f99ULL,0x010adbdcd04f8f90ULL,0x010b1bdbf05acf87ULL,0x010b57dc20660f80ULL,0x010ba3dce0718f79ULL,0x010c13dce083cf6bULL,0x010c4fdb80970f5aULL,0x010c4fda40ab4f4aULL,0x010c7fd820be0f34ULL,0x010c73d7b0c74f2cULL,0x010c67d890c04f34ULL,0x010babdb30b44f4dULL,0x010aa7e2d09bcf7aULL,0x010a07ed107c8fa2ULL,0x010947f8d05dcfc1ULL,0x0108d403303f0fd0ULL,0x0108880d90280fd1ULL,0x0107e416101acfcfULL,0x0106ec1c40154fcdULL,0x0105d81ff0128fcdULL,0x0104d4218011cfcfULL,0x0103d82130118fd4ULL,0x01031020b013cfd8ULL,0x0102741f30138fddULL,0x0102041da0128fe1ULL,0x0101d41d2013cfe2ULL,0x0101ac1c70130fe4ULL},
{0x010633c8805e4f78ULL,0x01063bc7d0694f71ULL,0x010607c76070cf6dULL,0x0105c7c7c06f8f71ULL,0x010563cb50650f84ULL,0x010503d140548f9fULL,0x0104a7d5504dcfafULL,0x0103ffd4e04c8fb1ULL,0x010423d2c0494fabULL,0x01048bcec0458f9eULL,0x01045fcb30408f95ULL,0x010337c8503ccf90ULL,0x0101fbc570394f8aULL,0x01009fc260398f80ULL,0x01ff37be304b0f6aULL,0x01fe03ba406d4f4aULL,0x01fcfbba10960f31ULL,0x01fbffbd60bd4f20ULL,0x01fb33c130ea8f05ULL,0x01faffc531170ee5ULL,0x01fb97ca91348ed8ULL,0x01fcbfd031468ed7ULL,0x01fe9fd6514f4ee2ULL,0x0100dbdbe14c0ef6ULL,0x010283e121450f08ULL,0x010447e651410f11ULL,0x01052feb6138cf1fULL,0x0105dbed1122cf39ULL,0x010683ed51034f58ULL,0x010727eb10dd0f76ULL,0x0107abefd0a18fa6ULL,0x0107bbf900434fd7ULL,0x01073c02dffa4fe4ULL,0x0106380b1fba4fdeULL,0x01041c12ff87cfcfULL,0x0100c01b4f630fb7ULL,0x01fdd8209f550fa1ULL,0x01fce01f4f5f8fa8ULL,0x01fc481e6f6a0faeULL,0x01fbc01d1f744fb5ULL,0x01fba81b9f7a8fbaULL,0x01fb6019cf7dcfbeULL,0x01fbc4160f800fc7ULL,0x01fc60126f7b8fcbULL,0x01fd000f4f6fcfcaULL,0x01fe200d0f5e8fc5ULL,0x01ffd009bf4d8fbdULL,0x0101b406ef4e8fbeULL,0x010364057f4ccfb9ULL,0x0104c406cf4d4fb3ULL,0x0105c4085f574fb4ULL,0x0106ec08ef6c8fbaULL,0x0107f007cf8c8fc3ULL,0x0108dc050fb0cfcaULL,0x0109c8022fd24fcbULL,0x010a9bffbfec8fc6ULL,0x010b57fdcffecfbeULL,0x010bfbfc800a4fb6ULL,0x010cb7fbd00ecfacULL,0x010d43fb000f0fa5ULL,0x010dbbfac00c4f9fULL,0x010e43faa0054f97ULL,0x010e7bfa70028f94ULL,0x010ea7fac0028f91ULL},
{0x01f04fe2dffc0f66ULL,0x01f107e890004f7bULL,0x01f27ff220038f9cULL,0x01f45ffcb004cfbaULL,0x01f6180520014fcdULL,0x01f7200920000fd5ULL,0x01f7400830030fd6ULL,0x01f6cc0370088fd4ULL,0x01f6bffff0100fd3ULL,0x01f763fbc01acfd8ULL,0x01f86ff5d022cfddULL,0x01f8d7ed50268fd7ULL,0x01f857e290278fc3ULL,0x01f773d8a0310fa4ULL,0x01f697d0e0460f82ULL,0x01f5fbc930590f5cULL,0x01f55bc5b0648f44ULL,0x01f4afc790690f41ULL,0x01f427cc40720f47ULL,0x01f38fcfc0790f48ULL,0x01f30fd3107acf4aULL,0x01f2e7d660750f55ULL,0x01f2efd9c069cf63ULL,0x01f353dd205ccf75ULL,0x01f3dbe33056cf8bULL,0x01f493ebe0560fa1ULL,0x01f553f400514fb4ULL,0x01f65bf750524fc0ULL,0x01f793f700534fcbULL,0x01f947f220524fd5ULL,0x01fb1bf3203a4fe7ULL,0x01fcdff810004ff8ULL,0x01fe17ff3fce0ff8ULL,0x01fe9c080f9f4feaULL,0x01fe18126f75cfcdULL,0x01fc5c1fbf4b8f98ULL,0x01fa342a5f3e8f6aULL,0x01f89c2dcf490f5eULL,0x01f754300f500f51ULL,0x01f64c32ef5bcf46ULL,0x01f59834bf638f3eULL,0x01f544366f6e4f3bULL,0x01f51436ef730f3aULL,0x01f540367f6f8f3bULL,0x01f57c350f650f3cULL,0x01f634330f574f42ULL,0x01f6f02e4f4ecf52ULL,0x01f78427bf4b0f67ULL,0x01f824201f4e0f80ULL,0x01f8f417ff598f9dULL,0x01f9c80fbf6fcfbbULL,0x01fa9005ff8b8fd4ULL,0x01fb7ffc9faa4fe6ULL,0x01fc7ff3cfc78feeULL,0x01fdb7ec8fe20fefULL,0x01ff07e66ffa4feaULL,0x010077e1100fcfe0ULL,0x0101dfdd70204fd6ULL,0x01032bdae02c8fcbULL,0x01046fd90033cfc0ULL,0x010587d7e0380fb7ULL,0x01066bd8603c0fb2ULL,0x010737d7e03c0fabULL,0x0107d3d7a03bcfa6ULL},
{0x01fe0053a0a00ee7ULL,0x01fe4c4b209ccf17ULL,0x01ff2034e08dcf7eULL,0x01ffbc17207e4fcfULL,0x01ff1ff9d08e0fd6ULL,0x01fdbbe550b7cfa3ULL,0x01fcf3de20d24f7eULL,0x01fd2fdf50ca4f88ULL,0x01fdb7e250b80f9eULL,0x01fe67e6b09f0fb8ULL,0x01ff13ebf0868fceULL,0x01ff7ff1b0740fdeULL,0x01ffc7f6c06c4fe5ULL,0x01ffeffd00730fe5ULL,0x01fffc0120644febULL,0x01000402f054cff1ULL,0x01000805804c0ff3ULL,0x0100140820434ff4ULL,0x01001009b034cff7ULL,0x01000c0cd0200ff8ULL,0x01000811900fcff5ULL,0x01000c1710080feeULL,0x0100101b100a0fe8ULL,0x0100201d200d0fe4ULL,0x0100281ed0100fe1ULL,0x0100481ea0210fdfULL,0x01ffcc2010330fdaULL,0x01feec23b0474fccULL,0x01fdc828b05a4fb8ULL,0x01fc882ea0704f9bULL,0x01fb403470854f79ULL,0x01f9f43a4099cf51ULL,0x01f8cc3e40accf2cULL,0x01f7d040a0bc8f0fULL,0x01f6b43c20c60f0fULL,0x01f55c3260c78f23ULL,0x01f41825e0c30f3cULL,0x01f2f81870bc0f4fULL,0x01f2400c50b64f58ULL,0x01f2e401d0b58f66ULL,0x01f3c3f5d0b50f6eULL,0x01f48fe9b0b54f6bULL,0x01f5e3d6f0b5cf53ULL,0x01f6cbc870b90f2cULL,0x01f723c140ba4f12ULL,0x01f797bf00a7cf1aULL,0x01f85fbbb0918f21ULL,0x01f95bb9c07acf2cULL,0x01fa7bbc70684f48ULL,0x01fb8fc3d05ccf71ULL,0x01fc53cd9052cf9aULL,0x01fca3d9d04d8fbfULL,0x01fc6be5b0494fd8ULL,0x01fc07ef4044cfe5ULL,0x01fbcbf5803f8febULL,0x01fbf7fa303d8feeULL,0x01fc07fd1040cfefULL,0x01fc2ffe20488fedULL,0x01fc57fe30514febULL,0x01fc6bfcb05c8fe7ULL,0x01fc83fbb0684fe3ULL,0x01fc8ffa90700fdfULL,0x01fc97f8d0768fdcULL,0x01fca3f7d0808fd7ULL},
{0x011f68022d68894fULL,0x0121581cfd8e495aULL,0x0117901b0d34c9aaULL,0x0102dff31d1a4af9ULL,0x01e6afcc6dab0ae2ULL,0x01db1fd0ae868b47ULL,0x01da63eaeec34be2ULL,0x01dd87f84eb1cc6aULL,0x01e48ff4be89cd32ULL,0x01edc7dabe2a0d41ULL,0x01f5f3cb5da7cc47ULL,0x01ff7bdd8d6dcc10ULL,0x010167f2dd6e8c3bULL,0x01fd7fffdd764c58ULL,0x01f783f51dbb0cfbULL,0x01f9a3eb9e168de6ULL,0x0102e3f89e748ebbULL,0x01046011ce9c4eebULL,0x01ff10190eb84f12ULL,0x01fa5c1d3edf0f2cULL,0x01f6b0249f074f2cULL,0x01f3f8273f260f24ULL,0x01f23c2a2f2f8f0dULL,0x01f1202eef30ceeeULL,0x01f028320f390edcULL,0x01edb837bf4c0ea9ULL,0x01eba845ef4c0e40ULL,0x01ebe056ef314dceULL,0x01ee085c7f0e0db6ULL,0x01f39c5b7ee48deeULL,0x01f648507eff0e71ULL,0x01f8984a3f428ee8ULL,0x01faf038efb98f82ULL,0x01fee4273fd18fcaULL,0x01fd40162fc70fe5ULL,0x01f78c12bfce8fcbULL,0x01f3a41f7ff78f92ULL,0x01f66011efd74fc3ULL,0x010037cf1f7bcf90ULL,0x010593a3eeb20de9ULL,0x0108fb74aec54c47ULL,0x01093b4f5ee60a73ULL,0x0106f73f3f2389caULL,0x0106a33acf7309d0ULL,0x0107fb3cefc48a1dULL,0x010a1f4040128a48ULL,0x010d974120494a09ULL,0x01123f3bd0774904ULL,0x01170734a0ad0757ULL,0x011aab31910bc53fULL,0x011ceb353180c29dULL,0x011d1f4231f7bf71ULL,0x011ad35a225b3c2bULL,0x01169f7a829a7939ULL,0x0110df9d42b6f6f0ULL,0x010a1fbe12c07571ULL,0x0103dbd8d2b93495ULL,0x01fda7ebf2afb43bULL,0x01f7fff962a37427ULL,0x01f36802229b3448ULL,0x01efb408c295b482ULL,0x01ecbc0dd29134c0ULL,0x01eaa810c29074feULL,0x01e9881262947534ULL},
{0x0100037320000d5bULL,0x0100134880010b27ULL,0x01fffb405fff8a9aULL,0x01ff5739ffebca20ULL,0x01ff6b41fff94ab6ULL,0x01ff9b4afffecb4eULL,0x01ff6343b000cad4ULL,0x01ff6b3b90020a41ULL,0x01ff8b335004c99bULL,0x01ffd33ce003ca5aULL,0x01000351f0010bbaULL,0x01000354f0008be6ULL,0x0100035390000bd2ULL,0x01ffd75faffe0c78ULL,0x01ff238b0ff64e3aULL,0x01fe839a8ff50eaeULL,0x01fe7f850ff6ce06ULL,0x01fe3f792ff74d96ULL,0x01fd5b8d1ff4ce47ULL,0x01fc8b9bfff30eb2ULL,0x01fbe3a53ff14eebULL,0x01fb4fadeff24f1aULL,0x01fb63b26ff28f32ULL,0x01fc43b2fff74f3aULL,0x01fd6fb4bffccf46ULL,0x01ff0fa910010f0bULL,0x0100678a70040e35ULL,0x0100a364b0054cb6ULL,0x01004b4e90028b87ULL,0x01fff33b60000a3eULL,0x01ffeb3a4fff8a28ULL,0x01ffe7451fff4aedULL,0x01000f6ee0008d2dULL,0x01000380b0000de1ULL,0x0100038eb0000e58ULL,0x01001790e0004e69ULL,0x01006b7390068d5fULL,0x0100af4aa0108b48ULL,0x01006738500fca00ULL,0x01fff736d00649e3ULL,0x01ffcf51a0030bb6ULL,0x01ffe36e30028d25ULL,0x010003834fff4df7ULL,0x01fff7832ffb8df6ULL,0x01ffc3791ff88d98ULL,0x01ff9f66eff78cd1ULL,0x01ff5f5a8ff58c33ULL,0x01ff1b57dff40c0eULL,0x01fee359eff44c2aULL,0x01fedf552ff60be8ULL,0x01ff374fcffa0b98ULL,0x01ff8f4d3ffd0b72ULL,0x01ffaf4c4ffdcb63ULL,0x01ff874d2ffd0b71ULL,0x01ff3f4e9ffb8b86ULL,0x01feef4e7ff98b84ULL,0x01fefb4f1ffa4b8eULL,0x01ff1b4e1ffacb7fULL,0x01ff534c5ffc0b64ULL,0x01ff8f4b8ffd4b57ULL,0x01ffbb4c1ffe4b60ULL,0x01ffd74ceffecb6dULL,0x01ffeb4dbfff8b7aULL,0x01fffb4ebfffcb89ULL},
{0x01eb202d80434ed0ULL,0x01eddc30a054cefaULL,0x01ea784f0fd40e37ULL,0x01d2a442cf7c8a47ULL,0x01c8a7f5303d47efULL,0x01cdcbca70d3c8b9ULL,0x01d36bcc80c0ca97ULL,0x01d9cbc610064c4fULL,0x01dfc3cc1fb44d60ULL,0x01eb2be6af600ed5ULL,0x01f86004ff690fb4ULL,0x01fbe41fa01f0fd5ULL,0x01ffe041206acf61ULL,0x0105c842102d8f5fULL,0x01096c22effbcfacULL,0x0106b816d01acfd7ULL,0x01ff242a20720fadULL,0x01fca453101a4f1aULL,0x01fb7086ffa1cd77ULL,0x01fefc9d7f894c79ULL,0x01007c99bf6b0c94ULL,0x01fea4949f458cb1ULL,0x01faac903f234cb0ULL,0x01f540874f064cbaULL,0x01f0687c9ef94cc6ULL,0x01ebb0806ee7cc1bULL,0x01ea2486cece4b80ULL,0x01f0287eaf034cbaULL,0x01f8fc713f748e12ULL,0x0100645d9ffd0ee4ULL,0x01049857e0768eddULL,0x0100701cd0b3cfa5ULL,0x01f9b7aef09c0ee5ULL,0x01f97f8e20d5cdd6ULL,0x01febf70507ccd17ULL,0x01059364d0000ca5ULL,0x010613828f598d9dULL,0x010667bf2f104eeeULL,0x010b74168f2f8f55ULL,0x011a842b6f37cdf5ULL,0x011ad8256f74ce2aULL,0x01163831df794e86ULL,0x010f282c7f298eebULL,0x01098831df33cf2dULL,0x010548308f4b8f65ULL,0x0102e4362f5f8f6aULL,0x01039c3bef7c0f63ULL,0x0105843c1f9c4f69ULL,0x0106b437afb20f7aULL,0x01061036efcecf88ULL,0x0103e8363ff34f9aULL,0x0101b8317028cfadULL,0x0100002960638fb5ULL,0x01ff242050990fafULL,0x01feec1720cc8f9bULL,0x01ff5c0ed0fdcf78ULL,0x01ffec07e1264f50ULL,0x0100ac01914d8f1fULL,0x01015ffc81738ee6ULL,0x0101fff791908eb4ULL,0x01025ff2b1a8ce85ULL,0x01029bee91bece56ULL,0x0102c7eb61cd4e35ULL,0x0102e3e921d5ce1fULL},
{0x01ff33fa0f038f7fULL,0x01fe77fb7f1bcf96ULL,0x01fdbbfb9f5acfc6ULL,0x01fdbbf60fa94febULL,0x01fe9feadfef4fefULL,0x01fff7de5019cfdaULL,0x01009bd550264fc3ULL,0x010087ce80278faeULL,0x0100c7cd40278faaULL,0x01010bcf90274fb1ULL,0x010157d260284fb9ULL,0x010197d570240fc2ULL,0x0101ffd870148fcbULL,0x01026bdab0060fd0ULL,0x0102b7db8ffccfd1ULL,0x0102f7da3001cfceULL,0x010337d7900a8fc6ULL,0x010357d3f0154fbbULL,0x010373d050200fafULL,0x01038bcce0288fa3ULL,0x010363ca302b4f9aULL,0x01035bc94029cf97ULL,0x0102ffc960274f99ULL,0x01021bce802d8fabULL,0x0100c7d9403a8fc9ULL,0x01ff63e2b046cfdaULL,0x01fe1fe310414fdbULL,0x01fd47dc70284fd0ULL,0x01fcdbd580084fc1ULL,0x01fe63d7bfcd8fc6ULL,0x0100d3de8f8b0fc0ULL,0x0102efe7ff4f8fabULL,0x0103b3ef0f2a8f95ULL,0x01034bf29f1a8f8bULL,0x010293f5ff0fcf86ULL,0x0101cbf85f0b0f85ULL,0x0100f3f96f088f84ULL,0x01009bf9af084f84ULL,0x01008bf89f0d4f88ULL,0x01009ff59f19cf92ULL,0x0100bbf0df2d4fa0ULL,0x010113e99f454faaULL,0x0101a7ddef668faaULL,0x010253cf5f8b8f96ULL,0x01030bbeffb30f68ULL,0x01039badefea8f1fULL,0x01042b9c90304eafULL,0x0105678930858df3ULL,0x0107b773e0dc4ccbULL,0x010acb5eb1358b1eULL,0x010e474b618cc8cbULL,0x0111df3df1d945d8ULL,0x01157f39f2104264ULL,0x01183741222bfebfULL,0x0119835032233b5eULL,0x0119736452007879ULL,0x01184f79e1d0b633ULL,0x01169b8da197747eULL,0x01149f9e215df345ULL,0x011287ac812bf263ULL,0x0110b3b71100b1cdULL,0x010f3bbe10deb16eULL,0x010e23c420c8b12eULL,0x010d77c840b9b108ULL},
{0x01ebc3f2018f4dceULL,0x01f257fc916a0e91ULL,0x01fc6c09c1534f0eULL,0x0107f41b51544edcULL,0x0113a82e315d0deaULL,0x01211c30e13c4c65ULL,0x012a243151268ab0ULL,0x012d6838f1470964ULL,0x012d0c39d17b88fdULL,0x012a6430d1b64959ULL,0x01275c2181d0ca18ULL,0x0124180e81da4ae5ULL,0x011f47f011de8bbeULL,0x01167bcad1eb8c6cULL,0x01110bb802188c22ULL,0x010a4faeb2410becULL,0x0105c3b09270cb92ULL,0x0104e7af226c8b9dULL,0x01050fb0c25bcbddULL,0x01051bbb625c0c1eULL,0x01053bc45264cc30ULL,0x0104f3cb427c4c07ULL,0x01051fc9528bcbc9ULL,0x01054bbd32848ba2ULL,0x010477aee273cb85ULL,0x010337a862604b9eULL,0x0103bbaaf24d4beaULL,0x010687afd2538be5ULL,0x0109d7b4a265cba6ULL,0x010b23b482910afaULL,0x010b9fbd12b1caabULL,0x010bc3cb92c1cab8ULL,0x010cebd692b70afeULL,0x010e8be382954b85ULL,0x010e83f282780c05ULL,0x010c4c0de2644c6aULL,0x0108d027925b0c7fULL,0x01054831026fcc3dULL,0x01020834a2818c03ULL,0x010b702612af0b43ULL,0x010e841832c58ad7ULL,0x010c1c0982b24b67ULL,0x010c27fa328b8bf5ULL,0x0108d7f2326acc85ULL,0x01099bfa923e4d05ULL,0x010b6c01d2030d87ULL,0x010cc00521cf0de7ULL,0x010cdc0701a14e3eULL,0x010c7808a1798e87ULL,0x010aec05a156ced2ULL,0x0108580551300f21ULL,0x01059c0aa10ecf59ULL,0x01014c1090f10f82ULL,0x01fdd41ee0ce0f8aULL,0x01f9882d00b60f67ULL,0x01f51c3710aa8f26ULL,0x01f1444370a90ec0ULL,0x01ee204a70a78e67ULL,0x01eb884e20a84e1bULL,0x01e95051d0a80dcfULL,0x01e79453d0ac8d8fULL,0x01e65c5420b20d65ULL,0x01e5985500b74d43ULL,0x01e52056f0be0d21ULL},
{0x01000097b0000ce2ULL,0x01ff9c9cdffe8ca4ULL,0x01fe64aacff74be9ULL,0x01fec8aebff88bb0ULL,0x010000a430000c46ULL,0x01ffe0b39ffc0b66ULL,0x010028bbfffb8adbULL,0x010010b86ffd4b19ULL,0x010004b3bffe4b64ULL,0x01fffcacafff0bcfULL,0x01fff0aacffe4bebULL,0x01ffe8a65fff4c29ULL,0x01ffbcad5fffcbc6ULL,0x01ffbcb180008b86ULL,0x01ffb0b520014b4dULL,0x01ffc8af00010bacULL,0x010014b6fffd8b30ULL,0x01fff4bdffff8ab9ULL,0x01fedccfd00a0954ULL,0x01fe50d0a00f4941ULL,0x01fdd0ccb0118995ULL,0x01fdd8c4600e4a3eULL,0x01fdf4bf200c8aa0ULL,0x01fe0cbe800c0aacULL,0x01fe64bd600a0ac1ULL,0x01fefcbaa0054af2ULL,0x01ff50ba80038af4ULL,0x01ff6cbab0038af0ULL,0x01ff78bbe004caddULL,0x01ff98bd60054ac2ULL,0x01ff88c0c00a0a86ULL,0x01ffacc3b007ca4fULL,0x01ffa8c8a009c9eeULL,0x01ff94cbe00bc9aaULL,0x01ff84cb200d89baULL,0x01ff98c2900aca64ULL,0x01ffb0b350060b69ULL,0x01ffc4a150040c6bULL,0x01ffd892d0024d1aULL,0x01ffb491f0028d24ULL,0x01ff989740014ce8ULL,0x01ffc883b000cdb7ULL,0x01ffcc8750014d94ULL,0x01ffb48930004d81ULL,0x01ff5c92ffffcd19ULL,0x01fe949dffffcc95ULL,0x01fde0a150048c68ULL,0x01fd249c400b4ca6ULL,0x01fc5494f00a4cfaULL,0x01fb5c936012cd06ULL,0x01fa689050208d20ULL,0x01f9f489c026cd62ULL,0x01fa1083203b4da0ULL,0x01f9f877e0310e08ULL,0x01faa46900318e81ULL,0x01fba45f70354ec7ULL,0x01fca44fa0324f29ULL,0x01fd6048f02c4f4eULL,0x01fdf44650250f5cULL,0x01fe7841901d0f73ULL,0x01fef03ef014cf80ULL,0x01ff643eb00d0f82ULL,0x01ffbc3e20064f84ULL,0x01ffec3b6001cf8fULL},
{0x01cc0bbcf126c6f2ULL,0x01c9b7cf311ac68bULL,0x01ca6bda70f04788ULL,0x01d00fd9f0c249dcULL,0x01dbd7d680778ccdULL,0x01eb4bde5fe10efbULL,0x01fbbc024f878fd9ULL,0x0107dc2f5fa78f89ULL,0x010c44449fd04f16ULL,0x010574447030cf56ULL,0x01f8dc44608acf28ULL,0x01f1fc4f80b30e88ULL,0x01f0f04b108ecea7ULL,0x01f24c3de05f0f11ULL,0x01f18034905dcf29ULL,0x01da9018e1040c39ULL,0x01e623fe9ffacea1ULL,0x01fc002040098fd6ULL,0x01f34bf120608f94ULL,0x01f2f3ea705d0f88ULL,0x01f31fecd0658f8bULL,0x01f3a7f4b076cf92ULL,0x01f3bffb60878f8eULL,0x01f313ff90960f7dULL,0x01f21001a09bcf6cULL,0x01f19c023093cf6aULL,0x01f2dffef073cf8dULL,0x01f547fb30488fbaULL,0x01f8cbf860158fe2ULL,0x01fc43f82fec0ff5ULL,0x01ffd7f8cfce8ff9ULL,0x01021ffbdfb10ff0ULL,0x0103dbfd7f8dcfdeULL,0x0104f4001f690fc6ULL,0x010568028f54cfb6ULL,0x0105ec06af4ccfacULL,0x0106d40ebf5bcfabULL,0x0108d416bf788fa3ULL,0x010b6c1b9f918f8cULL,0x0108f81e1ec78ef3ULL,0x0107680c3eb40f00ULL,0x0105481daf22cf74ULL,0x0103681b6fa34fd1ULL,0x0104c01eafee0fd6ULL,0x01022414dfe4cfeeULL,0x01fe980ebfc34ff0ULL,0x01fafc0fef91cfd3ULL,0x01f6f817af640f94ULL,0x01f2601e0f52cf47ULL,0x01eec81faf574f0dULL,0x01eb781cef694edbULL,0x01e820164f7ccea2ULL,0x01e6000c6f8e0e7cULL,0x01e2dffdefa18e2aULL,0x01e103f2afb20deaULL,0x01e063e76fb44dc5ULL,0x01e043e28fb50db7ULL,0x01e0f7dbffb30dc0ULL,0x01e25fd6efbbcde6ULL,0x01e3e3d53fce8e19ULL,0x01e523d40fe20e3fULL,0x01e587d29fec8e47ULL,0x01e543d1bfef8e3dULL,0x01e51fd29ff44e3cULL},
{0x01d4b80be0124bc1ULL,0x01d908123020cca0ULL,0x01dff02330348da4ULL,0x01e7f83a10544e50ULL,0x01f10c5000658ea4ULL,0x01f75c5c606c0eaaULL,0x01ff605a906f0edcULL,0x0103b852e07c0efbULL,0x01048c4d30810f13ULL,0x01034448f0638f3bULL,0x01fec44650330f5bULL,0x01fcec3f7fe90f79ULL,0x01fcb0310fb00fa1ULL,0x01fc701c7f930fc8ULL,0x01fc40057fa74fe8ULL,0x01f85bfaffa88fd2ULL,0x01faefeaffd44fe0ULL,0x01002fe180060fe2ULL,0x0105cbe36040cfccULL,0x010743eec05acfcbULL,0x010597fa103b0fe7ULL,0x0101f404b0284ff9ULL,0x0103c40d9fe90ff1ULL,0x010630173f9f4fc8ULL,0x01088026af7d0f89ULL,0x0109d03eff850f30ULL,0x010ea850ffaf0eacULL,0x010fd46d2fd60de7ULL,0x010f3c809fe48d4aULL,0x010b4087afc44d3dULL,0x0103b4877f994d72ULL,0x0105348bcf374cf6ULL,0x01f9ec85bf468d3eULL,0x01ee507b9f818d25ULL,0x01e354788fcd0c21ULL,0x01dbb47bf0054aa7ULL,0x01d80c79200549f0ULL,0x01d55076b010c952ULL,0x01d44077c04388e5ULL,0x01d44478805608d2ULL,0x01d36475d02c08c4ULL,0x01d25070afe688b3ULL,0x01cf9c6b9fda47ffULL,0x01cf58690fb487f7ULL,0x01cfd85ddf88c88dULL,0x01d0a0476f96c9a4ULL,0x01d29c32cfb98ac3ULL,0x01d33021cff4cb39ULL,0x01d5b816000b0bedULL,0x01d73c09102c8c4cULL,0x01d84bfc60608c73ULL,0x01d9f3f8d07f0cb3ULL,0x01d9f3f550824caeULL,0x01dca7feb0708d37ULL,0x01e1680660714deeULL,0x01e7fc0b20884ea8ULL,0x01ef1c0b509ecf36ULL,0x01f60c0a60ab0f90ULL,0x01f8340ab094cfb1ULL,0x01fed00a309a0fccULL,0x0108c80540f14f63ULL,0x0109ec04e0a14f99ULL,0x010c840410828f8dULL,0x010cc0043083cf8aULL},
{0x01216c0000000da4ULL,0x011ce3fd10094e46ULL,0x011867f440284ec2ULL,0x0112dfecd0524f2fULL,0x010dbfecd06ecf7bULL,0x0107fbef10714fbdULL,0x010823f520568fcbULL,0x010c27f860320faeULL,0x01134ffab010cf3fULL,0x011ba7fc5ffb0e6dULL,0x0121f7fd5ffb0d8eULL,0x01274800b004cca1ULL,0x012a0802b00f8c0eULL,0x01299401700ccc28ULL,0x01265bfe5ffeccceULL,0x01252bfd7ffb8d05ULL,0x011ea3fe4fee4e0bULL,0x0115ec03afdf4f04ULL,0x010f7c07ffd18f7fULL,0x0115d002bfdd0f07ULL,0x01223ffcfff40d83ULL,0x012a3bfafffb4c04ULL,0x012feffa1ffe4a98ULL,0x0133a7fa2ff18970ULL,0x013577f99fed48c7ULL,0x0136a3fa7ff04851ULL,0x01330ffc0ff649a4ULL,0x01336fff1ffe0985ULL,0x0132e804e01549afULL,0x0131500e005dca0dULL,0x012d281550f24a9aULL,0x0123c01e01858ba4ULL,0x01200c04822ccac4ULL,0x011df3d1b26c09e2ULL,0x011c1f9cd23b0968ULL,0x011aab7521be095cULL,0x011ae364e13cc99aULL,0x012133702102897bULL,0x0121277fd0864ae4ULL,0x011edf999037cc6fULL,0x011b9fb4200d4da1ULL,0x0119c7d0c0054e57ULL,0x011bd3f040054e5fULL,0x011b900ef0030e68ULL,0x011a8828bfec4e54ULL,0x0119d4486fb00dddULL,0x011b30589f550d1cULL,0x011a10658f284cb9ULL,0x011d48633edc0bf6ULL,0x0121645b0e9fcb1dULL,0x0125e04b7e7c0a5bULL,0x0129ac344e7b09fcULL,0x012b40288eb38a46ULL,0x012d2c133ef08a6fULL,0x012c6403ff350b12ULL,0x012887fbff6b8c29ULL,0x0123fff94f910d1bULL,0x011f93f98fa50dd6ULL,0x011ee3fbffb60df6ULL,0x011ad7fd1fb34e79ULL,0x01115000df014ee0ULL,0x0115b0008fa20efaULL,0x0117a4010fd78edaULL,0x01174c01afdbcee3ULL},
{0x01f4bc088fc38fb5ULL,0x01f4400c8fc0cfacULL,0x01f4c40e4fa04fa7ULL,0x01f6b40a7f6a8fa4ULL,0x01f903fd1f4e0fa7ULL,0x01fb8bf79f4e0fb4ULL,0x01fad7ed3f960fd0ULL,0x01f923e92ff94fd7ULL,0x01f6cfed106a0fb3ULL,0x01f377f860c74f5eULL,0x01f1e403b0e38f31ULL,0x01eacc0150ab0edaULL,0x01e287f430380e27ULL,0x01de27dd9fc48d5fULL,0x01e0f7d5bf8c0d9dULL,0x01e093e47f6a0da0ULL,0x01ec1bf22f4f0eecULL,0x01f96bf1cf368f92ULL,0x0102e7f06f824fd4ULL,0x01079bec4fb5cfcbULL,0x0103f7f8efc58fefULL,0x01ff2c113fba8fecULL,0x01f96414dffd0fdbULL,0x01f73c1d8021cfbbULL,0x01f6141d301c0fb1ULL,0x01f46c1e103f4f97ULL,0x01f44017406a0f92ULL,0x01f23c1820768f70ULL,0x01f0901190630f68ULL,0x01efec0980318f74ULL,0x01f404005fd14fb2ULL,0x01fb63f63f810fd2ULL,0x01046feecf348f9aULL,0x010c0fe74ee10efaULL,0x010defdcde984e66ULL,0x010a03d7ce3e4dedULL,0x010467edede00d75ULL,0x010333df8de54d6dULL,0x010313fe8ddccd7fULL,0x010354230e088dbbULL,0x010258415e544defULL,0x01ff38544eac4e24ULL,0x01fd04587ed30e3dULL,0x01f9b85e3f4d0e86ULL,0x01f670679fcfce69ULL,0x01f56861c0088e8bULL,0x01f7004c9ff4cf19ULL,0x01f98039e00acf7fULL,0x01fc78168042cfe0ULL,0x01fc600d10b7cfb0ULL,0x01f7a40e60da8f76ULL,0x01f12013a0d58f25ULL,0x01eef414d0d10f03ULL,0x01e8ec1020b4ce9dULL,0x01e58c07a0894e66ULL,0x01e69400705b8e9cULL,0x01ed280050380f43ULL,0x01f83806301a8fdeULL,0x01f7f402101f4fdcULL,0x01ffdc0d4fe20ff8ULL,0x0104f40f403f0fe4ULL,0x010454095febcff2ULL,0x0106e4084fb88fdbULL,0x01074c06cfb70fd8ULL},
{0x010e2feeaf900f76ULL,0x010e3fea2fb20f7dULL,0x010bb3de9fb0cf8aULL,0x0105a3ce3f908f88ULL,0x01fd6bc15f54cf43ULL,0x01f8d7bc0f140edeULL,0x01f4c3c41ee9ceaaULL,0x01f1dbce8ed84e93ULL,0x01eda7d92ed7ce67ULL,0x01e897e70ee34e1eULL,0x01ea1fe3fef38e54ULL,0x01e1fff28ef28d75ULL,0x01da3bfd4eec8c2bULL,0x01d46c03aef50af1ULL,0x01d10003bf228a49ULL,0x01d24fffff65caeeULL,0x01d32bf40fde8b60ULL,0x01d4ffe720164bbcULL,0x01d6abdf50120c09ULL,0x01d76be3f0098c3dULL,0x01d7e7ec0001cc67ULL,0x01d527f4f0130bdaULL,0x01d783fb00220c5fULL,0x01dbb40450310d26ULL,0x01df380d602d0db2ULL,0x01e0301230210dd3ULL,0x01df2012a0290da8ULL,0x01dc8c1940378d31ULL,0x01d8681b2079cc4eULL,0x01d5f413d0d84b82ULL,0x01d6340b71504ae3ULL,0x01d8640321d48a35ULL,0x01de1c02b23aca39ULL,0x01e2800be2538ab2ULL,0x01e59419c22b8b97ULL,0x01e76c2941e8cc60ULL,0x01ea1c4101bf4cacULL,0x01ea7c4c31b0cc97ULL,0x01eea06181894cbbULL,0x01f48875f1704ca9ULL,0x01fb7084715e8c7eULL,0x0102f487f1590c6aULL,0x010b788a61174c67ULL,0x0114e47d30cf4c86ULL,0x0118c06960c48cd6ULL,0x01172c6070fecd0bULL,0x0113ac564141cd52ULL,0x0112304fb14b0d8dULL,0x010bc03741664e48ULL,0x0102b81aa16c4ed7ULL,0x01f7dc01015e0ee5ULL,0x01ec57f8312c4e79ULL,0x01ebb3f1e0d9cec1ULL,0x01e1dff280934de5ULL,0x01d9cbf260660cb3ULL,0x01d467f270550b99ULL,0x01d21ff0c0524b08ULL,0x01d0e3ef804e0ab4ULL,0x01d0abf090460aa9ULL,0x01d013ef10338a83ULL,0x01d0f7ec00164ac3ULL,0x01d287e79ffb0b25ULL,0x01d48be40fe1cb98ULL,0x01d48fe3afdd0b98ULL},
{0x01148ffdc0418f1dULL,0x0117a000a017ceddULL,0x011b5005400d4e76ULL,0x011f4009c00bcdf2ULL,0x0123980b700d8d46ULL,0x01229009e0134d71ULL,0x01294807a0048c36ULL,0x012fb405bff78aa7ULL,0x0134e0042fe988ffULL,0x0138a0034fd9076bULL,0x013944029fd6c71bULL,0x013b64033fd305e9ULL,0x013c0404afde0583ULL,0x013b5405afea85f8ULL,0x01396c06fff2070aULL,0x01389c0bffe70769ULL,0x0133a0178fe10953ULL,0x012db0204fe70b02ULL,0x01278420aff5cc6aULL,0x0122f8191ffe8d4eULL,0x011ef81000008df6ULL,0x012204065ffc8d8bULL,0x011dc003cff80e29ULL,0x011974044ff14eacULL,0x011a04037fed8e9cULL,0x012090019ff34dc4ULL,0x0121f3ff8feacd8eULL,0x0128fbfb0fd7cc44ULL,0x012d2bf7bfc38b48ULL,0x012f07f65fb70ac6ULL,0x012f23f4dfaf4ab9ULL,0x012dcbf65fba8b1bULL,0x012d87f3bfb64b28ULL,0x012c17f13fb38b7fULL,0x012a83edffb6cbdaULL,0x012817ebafc90c60ULL,0x0126e3ea2fe50ca0ULL,0x012713e82feacc94ULL,0x012563e640020ce2ULL,0x012417e3b00dcd17ULL,0x012227e270130d66ULL,0x0120d3eb50118dabULL,0x0119500440190eafULL,0x01155424a00a8ee8ULL,0x011aa02fbff10e3cULL,0x0125a81dffeb8ccbULL,0x012e440fffefcb00ULL,0x012fa8056ffacaabULL,0x0134e7fe10008901ULL,0x0138a7fc20014771ULL,0x013af3ff9fff863aULL,0x013c1405c000457fULL,0x013b600dbffdc5e6ULL,0x013af814600d0612ULL,0x0139ac14602286cbULL,0x0137c80ed029c7c2ULL,0x0135240a302c88dcULL,0x0132a004701f89c4ULL,0x01340401800dc950ULL,0x0131080030044a46ULL,0x012cec000ffc8b64ULL,0x012804002ffa0c7cULL,0x0122b0004ffa8d71ULL,0x012270003ffccd7bULL},
{0x010628000ff8cfecULL,0x01042ffca0288ff3ULL,0x0102200470358ff7ULL,0x01000013002e4ff0ULL,0x01fbe420f0160fd4ULL,0x01f67c2eb00a8f8cULL,0x01ef60237fe0cf48ULL,0x01e96c0f5fb78ee5ULL,0x01e357f97f9bce35ULL,0x01ddbbe32f850d3fULL,0x01dc5fcebf674cb4ULL,0x01db1fc7ff28cc22ULL,0x01ddbbd5dee50c7dULL,0x01e1fff24ecacd3fULL,0x01e7ac067ec40df1ULL,0x01f097ebbeadce8bULL,0x01f9fbe1ce934ec0ULL,0x01016be4aecc4f28ULL,0x0106cfe7bf300f7fULL,0x0109a7e4cf968fa3ULL,0x010b07e51fb64fa0ULL,0x010dcbdc1fa08f63ULL,0x010e57d50f384f09ULL,0x010e27c00ee6ce6dULL,0x010c37aeaed18e15ULL,0x010993b1cedd4e57ULL,0x0105bbcc2f0dcf22ULL,0x010417e65f42cf9bULL,0x010067ef9f700fceULL,0x01fa6bf32f7a4fc7ULL,0x01f6bff89f848fb4ULL,0x01f51bfb0f940fabULL,0x01f28bfebfc34f9cULL,0x01f668059fea0fcfULL,0x01fee40e6fd50ff4ULL,0x010f0c014f7c0f69ULL,0x011813e56fc08eb2ULL,0x01173be35fdb0ec9ULL,0x011913e1b0018e99ULL,0x0117a7ecdff38ed1ULL,0x011713f03ff0cee3ULL,0x01157bea9ff3cf02ULL,0x011337e88ffa0f30ULL,0x01119be22fef8f44ULL,0x010e77db7fc54f63ULL,0x010b93ddaf944f7eULL,0x010b13daef6f8f6bULL,0x010b5fdc6f438f4eULL,0x0109e7d19f380f38ULL,0x0107c7c84f3d0f30ULL,0x0105d7c72f55cf4cULL,0x0104f3d4df868f9aULL,0x010597d43fb88fa9ULL,0x0107b7e2bff84fc6ULL,0x010acbe6b01b8fafULL,0x010b9fe41015cfa1ULL,0x01094be27ff68fb8ULL,0x01049fe91fe3cfe2ULL,0x0101d3e9eff38feeULL,0x01fddbed8ff3cff2ULL,0x01fa77f2bffa8feaULL,0x01f77bf74ffacfd8ULL,0x01f49ffa4ff54fbcULL,0x01f46ff98ff40fbaULL}},
{{0x01f700323fddcf84ULL,0x01f6c8365fe54f75ULL,0x01f6fc40aff30f50ULL,0x01f73c4df00a4f14ULL,0x01f7c05250264efeULL,0x01f89853703f4efaULL,0x01f9444ee04d4f13ULL,0x01f9bc4860530f35ULL,0x01fa284280584f51ULL,0x01fa443cf05f0f66ULL,0x01fa7c3950624f74ULL,0x01fab037d060cf7bULL,0x01fb40388060cf7cULL,0x01fc603ac067cf75ULL,0x01fdc43dd0794f66ULL,0x01fe10406093cf4dULL,0x01fd2842d0b08f2dULL,0x01fc104510c40f10ULL,0x01fc004890cd4ef8ULL,0x01fcd44710c08f0cULL,0x01fe483fd0b44f3aULL,0x0100283950a40f61ULL,0x0100e03b008d8f68ULL,0x01ff444310804f4eULL,0x01fd244b607b4f26ULL,0x01fc085020774f0bULL,0x01fb785290708effULL,0x01fb5053206b4efdULL,0x01fb5452e0694f00ULL,0x01fb6c50e065cf0dULL,0x01fb6c4da05d4f21ULL,0x01fb5848904f8f3fULL,0x01fb3842a03f4f5eULL,0x01fb103b902c4f7eULL,0x01fae433e01a4f9bULL,0x01fab42c10080fb3ULL,0x01fa68224ff64fcaULL,0x01fa1414afe70fdfULL,0x01f9c4001fd9cfe9ULL,0x01f97be78fcc4fd1ULL,0x01f94bcd2fbf4f8eULL,0x01f933b43fb30f23ULL,0x01f9dfa1ef9f4eb8ULL,0x01fb8b949f814e57ULL,0x01fdab8d9f618e15ULL,0x01ff4b8c3f49cdfaULL,0x01ff8b98df404e54ULL,0x01ff6fac1f48ced6ULL,0x01ff93c4ef5c8f5aULL,0x0100abe2ff76cfbfULL,0x01025bfdff9a0fe8ULL,0x0101341c4fc64fdfULL,0x01ff48308fea8fb4ULL,0x01fd8c44d0058f65ULL,0x01fc2858f01bcef6ULL,0x01fb306c402fce6dULL,0x01fa947e20420dd0ULL,0x01fa488d60518d32ULL,0x01f9f89a605c8c96ULL,0x01f9c4a4b0630c0cULL,0x01f9b0ac6065cb9cULL,0x01f9b0b180660b4eULL,0x01f9ccb480630b21ULL,0x01fa10b5d05d0b10ULL},
{0x011a3c15d0884e5fULL,0x011a3410e07c8e6dULL,0x0119b0058067ce8eULL,0x011953f8904ccea2ULL,0x0118eff7602b0eb5ULL,0x011847f7c0144ecaULL,0x011763fc90084ee4ULL,0x01168401c0040ef9ULL,0x011584058ffe4f10ULL,0x0114c0082ff5cf1fULL,0x0114100b7fee8f2bULL,0x0113e40f3ff04f2cULL,0x0113fc135ff1cf26ULL,0x01143416aff08f1cULL,0x0114e81a7fec0f06ULL,0x0116981f3feb4ed6ULL,0x01194024eff1ce84ULL,0x011ba42c90000e28ULL,0x011cac336006cdefULL,0x011cb03cd0054dc9ULL,0x011c58462febcda7ULL,0x011aec4a3fcccdbaULL,0x01199443ffc64e01ULL,0x0119cc371fd68e36ULL,0x011a882c3fe7ce49ULL,0x011a9c271ff10e57ULL,0x011a24255ffbce6aULL,0x01197c24f0048e7dULL,0x0118e423400ece92ULL,0x011810200019ceaeULL,0x01171c1b5027ceceULL,0x01163c1530350eebULL,0x0115740e30424f02ULL,0x0114f406b04c0f10ULL,0x011497ff20518f18ULL,0x01143bf880500f1eULL,0x0113cbf2e048cf26ULL,0x011353f3203f4f32ULL,0x01131bfa30374f3dULL,0x0112f005402ccf43ULL,0x0112e01190230f3cULL,0x0112941cb01d8f32ULL,0x0112842360168f26ULL,0x0112f023e00e8f1dULL,0x0113581e6006cf21ULL,0x01133c14b004cf33ULL,0x0113a80130028f39ULL,0x011423f1aff34f28ULL,0x0115b3ebffe84efeULL,0x01171fecefea4eddULL,0x011727f05fe88ee0ULL,0x0118c3ef9fed4eb6ULL,0x0119bff65ffacea2ULL,0x0119bffc901a8ea3ULL,0x0118b002103d8ebaULL,0x01171006e0534edcULL,0x0115500a30584f01ULL,0x0113bc0b80518f25ULL,0x0112900b80474f40ULL,0x0111a00af03c8f55ULL,0x0110ec0a40328f65ULL,0x01104c09902b4f71ULL,0x010fc00920248f7cULL,0x010f580900204f83ULL},
{0x0109782d7ffe8f90ULL,0x010930280ffc0fa2ULL,0x01087c1e8ffc8fbdULL,0x0107e0132ffb4fd4ULL,0x0107ac085ff4cfdfULL,0x0107bfffffe3cfdfULL,0x0107f7fbafd4cfdbULL,0x010813fa5fcc8fd8ULL,0x010827f8ffcc0fd7ULL,0x01081bf68fd54fd8ULL,0x0107c3f48fde4fdaULL,0x01075bf44fe08fdeULL,0x0106e7f6efdc0fe2ULL,0x010663fb9fd2cfe6ULL,0x0105c401cfc84fe8ULL,0x01056c068fc20fe7ULL,0x010590089fc58fe6ULL,0x01061008cfd88fe7ULL,0x01063007dff88feaULL,0x01059c05f0140fedULL,0x0104e404801c8ff1ULL,0x0104780390158ff4ULL,0x01042002700c8ff6ULL,0x0103e400200bcff7ULL,0x010427fdb0130ff6ULL,0x0104bffc901ecff2ULL,0x0105a3fc702d4febULL,0x01069bfd603acfe2ULL,0x0107d3fe40438fd7ULL,0x0108dbffc0464fceULL,0x0109a400f0434fc7ULL,0x010a20019039cfc5ULL,0x010a7401802dcfc4ULL,0x010aa000c024cfc3ULL,0x010acbfff0214fc2ULL,0x010b47ff10228fbdULL,0x010c53fcd0290fafULL,0x010dabfc002a4f9cULL,0x010efbfdf0204f8bULL,0x010ffc03000e8f7cULL,0x0110880a0ff84f71ULL,0x011088114fe3cf69ULL,0x010f1819efe48f74ULL,0x010bd021afff8f95ULL,0x0108482450210fb1ULL,0x0106f82070300fc1ULL,0x0107f418c0294fc9ULL,0x010a800f90234fbdULL,0x010cdc0470318fa6ULL,0x010dabfb604f8f93ULL,0x010d73f920598f92ULL,0x010d27fee04d4f9cULL,0x010cac0860350fa6ULL,0x010ba01310228fadULL,0x0109c01af01d8fb6ULL,0x01079c1ed01c0fc2ULL,0x0105b81ff019cfcdULL,0x0104581fb016cfd5ULL,0x0103581eb0140fdbULL,0x0102ac1e50148fdeULL,0x01023c1d70138fe1ULL,0x0101e81ca0128fe3ULL,0x0101cc1cb013cfe3ULL,0x0101a81c50130fe4ULL},
{0x010633c8805e4f78ULL,0x01063bc7c06a0f70ULL,0x010603c6f078cf68ULL,0x01059fc750894f63ULL,0x01054fcb509c8f68ULL,0x010573d380a88f79ULL,0x010643db80ad0f86ULL,0x01077fe220a50f90ULL,0x01090be67096cf94ULL,0x010aa3e990834f94ULL,0x010c17ed1069cf94ULL,0x010d1fefa04f0f93ULL,0x010d8fef90360f94ULL,0x010d67eb00208f94ULL,0x010c9be0e00f4f8fULL,0x010bb3d0b001cf72ULL,0x010b1fbb3ffe4f27ULL,0x010aa3a730038ec4ULL,0x010a5b9d100e0e86ULL,0x010a639f001fce91ULL,0x010ab7aab03aced0ULL,0x010adbb8905ccf0dULL,0x010acbc5007c4f35ULL,0x010aafcdd0888f4fULL,0x010a2fd0d08a0f5dULL,0x01098fcf50878f60ULL,0x0108a7cc60848f61ULL,0x0107cbc9607f0f61ULL,0x01071bc7e0734f67ULL,0x0106abc6a0674f6aULL,0x010673c6d0654f6eULL,0x010673c6e0644f6eULL,0x0106a7c86064cf72ULL,0x0106fbc9805ecf76ULL,0x01077bcbc04fcf7fULL,0x0107dbcf603acf8eULL,0x010817d5101b8fa2ULL,0x0107bbdbbff94fb7ULL,0x0106d3e3dfe00fcdULL,0x01058febffd28fdfULL,0x0104c3f4ffcb4feaULL,0x010483fe1fc54feeULL,0x010578074fbb8fe5ULL,0x01078c115fa90fcaULL,0x0109c019ff8e4fa0ULL,0x010b1021af72cf75ULL,0x010a6c286f5f0f60ULL,0x0107e42f6f65cf68ULL,0x01040c344f7dcf7eULL,0x010010345f940f91ULL,0x01fd642eaf9fcfa4ULL,0x01fd8024dfa74fc2ULL,0x01ffe0195fb54fe0ULL,0x0103600e6fc60fecULL,0x0106d4064fd88fe3ULL,0x010950016fea0fd2ULL,0x010af3fe7ff68fc3ULL,0x010bfffcdfff0fb6ULL,0x010cd7fbe0030fabULL,0x010d67fb00054fa4ULL,0x010dcbfab0054f9eULL,0x010e43faa0014f97ULL,0x010e77fa7000cf94ULL,0x010ea3fac0020f92ULL},
{0x01f04fe2dffc0f66ULL,0x01f0e7e8efff4f7aULL,0x01f1cff3bffc4f94ULL,0x01f24bff4ff48fa0ULL,0x01f268068ff04fa0ULL,0x01f238068ff50f9dULL,0x01f1c0026fff4f98ULL,0x01f137fcb00c4f8fULL,0x01f0bff880190f86ULL,0x01f0abf810230f83ULL,0x01f087f5e033cf7dULL,0x01f023f0e055cf69ULL,0x01f06fec207c8f57ULL,0x01f1fbecd0a28f5aULL,0x01f487f460c00f6eULL,0x01f767f960c60f8aULL,0x01f9bff870bb0fa4ULL,0x01fa5ff3d0b50fa9ULL,0x01f813f100c1cf8eULL,0x01f347f910c88f5bULL,0x01eed7f900b18f27ULL,0x01edbfec10758f2bULL,0x01ed73e5f02fcf34ULL,0x01eeafe1901f8f46ULL,0x01f017e040404f55ULL,0x01f0a7e160578f5aULL,0x01f0ffe400660f5eULL,0x01f0e7e5f06acf5eULL,0x01f01fe7c066cf56ULL,0x01ef3bebb05d8f50ULL,0x01eed3f0a05e4f4fULL,0x01ef0bf5806d4f50ULL,0x01ef0ffa10830f49ULL,0x01ef18006090cf43ULL,0x01ef3c0a5081cf4aULL,0x01efa014606a8f52ULL,0x01f0601d50514f5aULL,0x01f16c2050420f69ULL,0x01f2901f80358f7eULL,0x01f3ac1e602e0f90ULL,0x01f4a81d6021cfa0ULL,0x01f5801b1016cfafULL,0x01f64c15a0024fc1ULL,0x01f77c0f5fde0fd1ULL,0x01f8640aefa74fcfULL,0x01f8d0094f784fbeULL,0x01f7cc071f6b4fb0ULL,0x01f66804af698fa3ULL,0x01f600044f5f0f98ULL,0x01f6cc055f500f96ULL,0x01f83801df5b8fabULL,0x01f95bf77f80cfc6ULL,0x01fa37ecbfa94fd4ULL,0x01fb5be3ffc38fd4ULL,0x01fd5bde0fd10fd3ULL,0x01ffdfd9afe2cfcfULL,0x010217d7dff88fcaULL,0x01039fd7e00c0fc5ULL,0x0104b7d7f01bcfc0ULL,0x01059fd760260fb8ULL,0x01064fd7102e0fb2ULL,0x0106dbd7e0358fafULL,0x010767d7a0394fa9ULL,0x0107dfd7903b0fa5ULL},
{0x01fe0053a0a00ee7ULL,0x01fe484af09e0f17ULL,0x01ff2834a08ccf7fULL,0x0100d01900594fdbULL,0x010223ffb01fcffbULL,0x01022be4e0248fe3ULL,0x010163d5903fcfbdULL,0x010007ce80600f9fULL,0x01fe43cc20724f8eULL,0x01fb2fd240748f96ULL,0x01f7fbd8607e0f8dULL,0x01f5a7e2f0828f8cULL,0x01f47ff1a08a0f90ULL,0x01f4300140950f8cULL,0x01f46c0eb09fcf82ULL,0x01f77c170078cfadULL,0x01fc881e10210fdaULL,0x01ff14246fee8fd4ULL,0x01ff10275ff10fcdULL,0x01ff1028aff6cfcaULL,0x01ff242940014fc9ULL,0x01ff3829f00b0fc7ULL,0x01ff842b1017cfc3ULL,0x01fff42cc0288fbdULL,0x0100542e30390fb5ULL,0x0100a82ff0440fadULL,0x0100f431304b0fa7ULL,0x01013c32504c0fa3ULL,0x01019432d0450fa3ULL,0x01021c33003bcfa4ULL,0x01035832b0288fa5ULL,0x0104c430d0198fa7ULL,0x0106242d80118faaULL,0x0107182b000e8fabULL,0x01075828a013cfafULL,0x0106a82310338fbdULL,0x0105241c70530fcbULL,0x0103241750748fceULL,0x0101141510964fc4ULL,0x01fefc12c0b88fb0ULL,0x01fd500e00d84f99ULL,0x01fc380900f14f82ULL,0x01fbe40690f68f7cULL,0x01fc4c0820e64f8dULL,0x01fd0c0bc0d04fa0ULL,0x01fd801230c04fa8ULL,0x01fc5c1430cccf98ULL,0x01f9241520f2cf64ULL,0x01f5fc14b1038f37ULL,0x01f3a00fe0f58f30ULL,0x01f28c09d0d24f47ULL,0x01f22c0470b4cf5cULL,0x01f517fd107ecfa3ULL,0x01f7dffb3061cfcaULL,0x01fa2bfbb0538fe0ULL,0x01fbd7fe004f4feaULL,0x01fc87ffb051cfecULL,0x01fcd3ffd0570febULL,0x01fcd7ff205c4fe9ULL,0x01fcbffd00638fe6ULL,0x01fcaffba06c4fe2ULL,0x01fca7fa60720fdfULL,0x01fc9ff8b0774fdcULL,0x01fca7f7c0808fd7ULL},
{0x011f68022d68894fULL,0x0121641c1d8ec95dULL,0x011634124d2a89c3ULL,0x01ffcfde9d340b3eULL,0x01e67f929e264aa9ULL,0x01dcab77ff3389c3ULL,0x01dd8372cef9494fULL,0x01e073967e3b0a00ULL,0x01e83bbd7e008bceULL,0x01f5fbd97deccd39ULL,0x01035beebdea8d95ULL,0x010dd801be18cda3ULL,0x0118e8391e87cd08ULL,0x0118d8355ea40d4aULL,0x01167820bec5ce01ULL,0x010ee00d8ee68ee6ULL,0x0108b81a1f0acf4aULL,0x010a34104f140f52ULL,0x010c63fc0f19cf46ULL,0x010c97f35f0bcf31ULL,0x010c77f6df050f2eULL,0x010bbbff3f06cf3cULL,0x010a48068f090f4eULL,0x0108b40dbf060f56ULL,0x01071c10af024f5cULL,0x0105700eaeffcf66ULL,0x01044010aefc4f67ULL,0x0103e4161ef64f5bULL,0x0103d0182eeccf4eULL,0x0104d41cfedf0f31ULL,0x0100c8204ef58f50ULL,0x01fb9025bef14f35ULL,0x01f4b02ceee2ced6ULL,0x01ecd4301edc4e40ULL,0x01e6282f8eee0dadULL,0x01e310315f0e4d68ULL,0x01e418334f41cdb7ULL,0x01e6482d8f6b4e2eULL,0x01e87020ff810e98ULL,0x01eac812ef8a0eeeULL,0x01edbc05ef8b0f38ULL,0x01f01ff23f8a0f5cULL,0x01f1abdfbf7f0f53ULL,0x01f253d22f688f2dULL,0x01f1f7cdaf49cf04ULL,0x01ef07af1f4cce4cULL,0x01ecbf9d6f578db3ULL,0x01eaafa5cf488db1ULL,0x01e737bcaf030d92ULL,0x01e633b36ea44cb8ULL,0x01e9d38dfe4d0b51ULL,0x01f13b76bdea89f4ULL,0x01f85b652da6085eULL,0x010037701d2c46dcULL,0x0107fb923cd586aaULL,0x010e33b29cc8475dULL,0x011143c97ce1c85fULL,0x011337d80d04c92fULL,0x01149fe06d26c9c7ULL,0x01155be5fd40ca33ULL,0x0115dfe90d548a7bULL,0x011667ea8d62caa6ULL,0x0116bfebdd6a4abaULL,0x0116d7ecbd6a4ab9ULL},
{0x0100037310000d5aULL,0x010027499003cb38ULL,0x0100bb4f3013cb8fULL,0x01002f4fd0040b9aULL,0x01000f5aa0004c35ULL,0x01ffff61e0000c94ULL,0x01002b724fffcd51ULL,0x01fff762a0004c9eULL,0x01ffdf5360018bcfULL,0x01ffe74c50020b64ULL,0x01ffff4020030a96ULL,0x01000f405003ca99ULL,0x01002f3a8003ca2cULL,0x01ffd75f6ffe0c74ULL,0x01ff6b757ff94d72ULL,0x01fec7897ff70e2cULL,0x01fedf723ff94d50ULL,0x01fe2b7cdff68dbaULL,0x01fd3f91aff44e6aULL,0x01fc839d7ff2cebcULL,0x01fbfba1bff18ed5ULL,0x01fbb39edff30ec2ULL,0x01fbc7a0bff3cecfULL,0x01fc97a13ff84ed5ULL,0x01fda7a2dffd0ee3ULL,0x01ff17a520010ef4ULL,0x0100779ef004cecdULL,0x0100f39260080e74ULL,0x01009f8b6005ce3dULL,0x01ff7b801fff4ddaULL,0x0100d7849005ce03ULL,0x0100c789e0060e30ULL,0x0100378ae0028e39ULL,0x01ffff8e10008e53ULL,0x01ffff9510000e88ULL,0x01ffffa080000ed7ULL,0x010007a9b0004f0fULL,0x01000bada000cf25ULL,0x010007ac80004f1fULL,0x010003a5ffffcef9ULL,0x0100039ee0000ecdULL,0x010013a43fff4eefULL,0x01000fa5efff0ef9ULL,0x01fff395a001ce8cULL,0x01ffe76e60044d28ULL,0x01ffe776e00f0d81ULL,0x01001f93c02d0e7aULL,0x0100939c10460eb0ULL,0x01011b79c03b4d96ULL,0x0100b350a013cba5ULL,0x01ffdf462ffd4affULL,0x01ff8b473ff78b10ULL,0x01019f4dd0198b78ULL,0x0107df5370748b82ULL,0x010a4b4be0960ad2ULL,0x01078f434069ca82ULL,0x0103e3443032caccULL,0x0101bb46d0158b07ULL,0x0100cb4800094b1eULL,0x01007b48d005cb2bULL,0x0100534a40040b43ULL,0x0100334bc0028b5bULL,0x0100174d30014b72ULL,0x0100074e90004b87ULL},
{0x01eb202d80434ed0ULL,0x01eec030304ccf0fULL,0x01eb4049efb88e5eULL,0x01d2584f901eca08ULL,0x01d2044682068639ULL,0x01de181bd31e850aULL,0x01e1d7a10268486dULL,0x01e6b768f061cb28ULL,0x01edcf706fb8cc63ULL,0x01f43b8f4fe54e0dULL,0x01f7f3c9c03b4f79ULL,0x01f83fcf208ecf6cULL,0x01f81fadc0c08eb7ULL,0x01f94f94d0ad4e2cULL,0x01fb47a1405d4ebdULL,0x01fdefbb9ff18f67ULL,0x01ff13f25fe14ff7ULL,0x01f7c02a5ff48fa4ULL,0x01f00466bf5c8dddULL,0x01eed4654f404dbaULL,0x01eb2c61df340d76ULL,0x01e87c65ff448d1fULL,0x01e74c6e1f4a0cbeULL,0x01e65075cf504c5eULL,0x01e5947b9f564c11ULL,0x01e3847baf318b9fULL,0x01e0a0789ef90afcULL,0x01df50787ef44ab9ULL,0x01df6476df174b01ULL,0x01e09c748f538b94ULL,0x01e4486caf670c7eULL,0x01ea3c61bf9c8da9ULL,0x01f23c574fdb4ea1ULL,0x01faac49e008cf42ULL,0x01017836601acf9fULL,0x0103a413c01ecfeaULL,0x010297f9b025cff8ULL,0x0100ebe37034cfe0ULL,0x01001bd8b03c8fc7ULL,0x01feffd070444faeULL,0x01fd8bcb70484f9aULL,0x01fd47bfe0548f6aULL,0x01fe7bafd04e8f23ULL,0x01034f8dffe70e4aULL,0x010b33935f408de4ULL,0x011117a15efd4da6ULL,0x0113e3ab7f28cddbULL,0x011213afcf8ace63ULL,0x01126fc6dfc78edeULL,0x01186bf45ff24ec4ULL,0x0120d00b10310db1ULL,0x01240ffcb0ab4cf1ULL,0x012163e6e1168cd7ULL,0x0115e7d8317d8d93ULL,0x010b03df41c00df8ULL,0x0106fbe4a1d70dfeULL,0x010517e471ce0e1dULL,0x010463e451c44e34ULL,0x010417e651c4ce39ULL,0x0103c3e8d1c40e40ULL,0x010367e9e1c70e3dULL,0x01032bea01ce4e2fULL,0x010307e961d3ce23ULL,0x0102f3e8a1d74e1bULL},
{0x01ff33fa0f038f7fULL,0x01fe7ffb4f1c0f96ULL,0x01fe37fb8f5e8fc9ULL,0x01ff3bf9bfafcff1ULL,0x010103f94feecffcULL,0x0102bff980178ff9ULL,0x010393fa80130ff7ULL,0x01039ffbcff78ff8ULL,0x0103c3fc9fda4ff5ULL,0x0103d7fd4fbd8fefULL,0x0103dbfdbfa6cfe8ULL,0x0103dbfc7f958fe1ULL,0x0103dff92f8d4fdcULL,0x0103e7f1af9e4fdeULL,0x0103cbe56fcc4fdcULL,0x01035bd8bfff4fc9ULL,0x0102f7ceb01f8facULL,0x01030bc8b02e0f95ULL,0x0103b7c4303c0f7fULL,0x010503c1d0458f6eULL,0x01063bc340490f6bULL,0x010787c800498f74ULL,0x01089fce10470f80ULL,0x01097fd3d0414f8bULL,0x010a0fd8c03c4f94ULL,0x010a67da6037cf95ULL,0x010a0bd92034cf97ULL,0x010927d560328f96ULL,0x010803d1602d4f96ULL,0x0106c3cd70288f94ULL,0x0105a7cc00244f97ULL,0x01048fce301e4fa4ULL,0x01032fd3d0180fbbULL,0x0101c3db70124fd3ULL,0x01004fe3c00d8fe6ULL,0x01ff1febb00b4ff1ULL,0x01fe37f1400b4ff6ULL,0x01fdeff3900acff8ULL,0x01fe07f0e0148ff5ULL,0x01fe53ebc0224feeULL,0x01fe8fe5a030cfe3ULL,0x01fec7dfd03d4fd6ULL,0x01fed3d9c047cfc6ULL,0x01ff27d3404b8fb4ULL,0x01ffe7d3e03c4fbaULL,0x010103dfe01d4fdcULL,0x01028ff1ffff8ff6ULL,0x010380043ffc4ff8ULL,0x0102340e40140ff5ULL,0x01fee80e10298ff5ULL,0x01fb8c0ba025cfeeULL,0x01fa2c13200b0fe2ULL,0x01f98c1c5fd88fceULL,0x01f8342bafa4cf93ULL,0x01f6bc387f7acf4aULL,0x01f5983f6f62cf14ULL,0x01f4a0413f568ef9ULL,0x01f3fc401f4f0ef0ULL,0x01f3803e9f4c4eeeULL,0x01f3303bdf4a0ef4ULL,0x01f2f839ff4a4ef8ULL,0x01f2e0394f4a4efaULL,0x01f2d037df498efeULL,0x01f2cc36bf4acf02ULL},
{0x01ebc3f2018f4dceULL,0x01f1d7fff16b8e87ULL,0x01f90c1671580ee6ULL,0x0100781bb1768ec9ULL,0x01094006a1a70e60ULL,0x01115befe1ba0dbaULL,0x011677ea31c8cd19ULL,0x011c23f411c74c76ULL,0x0123c003c1be8b48ULL,0x012a401401b749c8ULL,0x012df01e71c7885aULL,0x012ed41f51dbc7bbULL,0x012d6c16b20747b0ULL,0x01249c01925dc916ULL,0x011d73ec227b4a15ULL,0x0117a7d8a278cad3ULL,0x0110afdef2a0cb20ULL,0x010e7fcdd2924b46ULL,0x010f07be6271cb60ULL,0x010da7c092514bf1ULL,0x010a67c822358c9aULL,0x010803d292244d0eULL,0x01056bdcf2234d46ULL,0x01021be4322d4d4bULL,0x01fda3e9c23e4d28ULL,0x01fa8fe9e24d4cefULL,0x01f96fe772570cc7ULL,0x01fa1be372604ca8ULL,0x01fbc3de326d4c7eULL,0x01fdcfd752714c66ULL,0x01ffbfcf126d4c57ULL,0x01014bc98262cc60ULL,0x010223c49251cc7aULL,0x0102dbc1323b8ca9ULL,0x01033fbe82234cdcULL,0x01030bbec20f4d12ULL,0x0102cbc431f78d66ULL,0x0101ffcad1f08d94ULL,0x01012fd391f2cdb0ULL,0x0100dfdcc1fe8db0ULL,0x010113e4a2104d98ULL,0x01013fe6722dcd51ULL,0x0101bbe072420d0cULL,0x010377d3922b4d1fULL,0x01056bc2d206cd2eULL,0x0106f3b741f74d0dULL,0x010657b092104cacULL,0x010433a34226cc21ULL,0x01041b9112374b52ULL,0x01034376b2200a74ULL,0x0103335791fd8901ULL,0x01031b3c820bc63fULL,0x0104cf2451ee827dULL,0x01078b1ca1bb3e6fULL,0x0109f3233159fa86ULL,0x010cc738b0ebb73aULL,0x010eeb4fb088f53bULL,0x0111c7664035340aULL,0x01147779bfeef362ULL,0x0116bb881fb9731bULL,0x01187793cf8df2fbULL,0x0119af9dff6d32e4ULL,0x011a6fa4af55f2ddULL,0x011ae7a77f4572e7ULL},
{0x01000097b0000ce2ULL,0x01fffc9a40000cc3ULL,0x01fef0a6cff60c22ULL,0x01fd98bdffe00ab1ULL,0x01fdf0d13fe0c931ULL,0x01ffa8d2eff04910ULL,0x010040c7eff849feULL,0x010024c58ffa4a2dULL,0x010018cf4ff84963ULL,0x01ffe4d82ff70892ULL,0x01ffacdb3ff6c842ULL,0x01ff70d7affbc89eULL,0x01ff44cf7fff095eULL,0x01ffd8ab80004bdfULL,0x0100688fcffe8d3cULL,0x0100ac808ffd0dd5ULL,0x01fff076a0020e2dULL,0x01fffc8c8fffcd5fULL,0x01ff2cb920074b0bULL,0x01fe84c6900d8a16ULL,0x01fe04c5e00fca21ULL,0x01fe04bf600d0a9bULL,0x01fe5cb4a00a4b53ULL,0x01fefca930064c00ULL,0x01fff49b80004cb5ULL,0x0100c895cffc0cf8ULL,0x0100fc971ffb0ce9ULL,0x01009c9e4ffc4c92ULL,0x010010a92fff8c01ULL,0x01ffd0b400024b5fULL,0x01ff94be20090ab5ULL,0x01ffb0c2b0078a62ULL,0x01ffb8c480080a3fULL,0x01ffacc4c0094a3bULL,0x01ff9cc4c00b4a3bULL,0x01ff94c4500b4a43ULL,0x01ff70c4200a8a46ULL,0x01ff44c4800c8a3fULL,0x01ff2cc4f00b8a36ULL,0x01ff1cc4e0078a38ULL,0x01ff28c42002ca47ULL,0x01ff94c480060a40ULL,0x010088c8401209f5ULL,0x0101c4d1f026091eULL,0x010340dc2047880aULL,0x010514e2206f872dULL,0x010798e640a68633ULL,0x010ab8eb30cf44b6ULL,0x010f14efb0cd82a1ULL,0x0111f0ee40eec064ULL,0x011470e6d1187e6dULL,0x011768d9412bbc15ULL,0x011a54bf9159f9aeULL,0x011d40a521227752ULL,0x011dc881a0f7f50eULL,0x011ccc5290d6731cULL,0x011ad02cc0ac7201ULL,0x0116c00b7080b134ULL,0x01118bf2b059f0b4ULL,0x010c6be48039f06eULL,0x0107ffd920243053ULL,0x010483ce90157059ULL,0x01020bc7b009b068ULL,0x010087c63002306bULL},
{0x01cc07bcf12706f2ULL,0x01ca37ce511786ceULL,0x01caefd9d0980847ULL,0x01d3f3d88f930b35ULL,0x01dc2be3bf32ccbcULL,0x01dd27e63f44ccfdULL,0x01e633f80f294e3dULL,0x01f6e013ff07cf4dULL,0x0109dc1eff238f4eULL,0x011728174f3fce89ULL,0x011994194f384e3dULL,0x010b5826df578f55ULL,0x01f2e0123f6f0f73ULL,0x01e213df3099cdc8ULL,0x01dcb7fe10b70d08ULL,0x01cd442840bc88f2ULL,0x01de1013ffce4d7bULL,0x01fa5049cfba8f37ULL,0x01f7642040204fb7ULL,0x01f7900b401acfd6ULL,0x01f54c0090144fc4ULL,0x01f1d80070128f99ULL,0x01ef3805801fcf6dULL,0x01ee3409c03e4f53ULL,0x01ede810a08e8f25ULL,0x01ee4011e0b8cf0dULL,0x01ee880f70c54f0cULL,0x01eee80980b90f21ULL,0x01efd001a09c4f48ULL,0x01f053f9f07e4f61ULL,0x01f13bf21065cf75ULL,0x01f12bed80540f76ULL,0x01f12fe8c048cf73ULL,0x01f17be5c03f8f76ULL,0x01f18fe140390f70ULL,0x01f1cfdcd0364f6bULL,0x01f287d7c036cf69ULL,0x01f423d190358f6dULL,0x01f67bcca02f0f79ULL,0x01f947c9b0284f87ULL,0x01fc9fc9e01dcf9bULL,0x0100f7ca40194fa2ULL,0x0104e7cb001f0f98ULL,0x010703cbc0364f8aULL,0x010793cd404c4f85ULL,0x010777cf304a4f8cULL,0x01079bc9003c0f7bULL,0x0105dbc0c02d0f6aULL,0x01044bb25fda0f31ULL,0x01fdc7a06005ced4ULL,0x01f5cf9c5045ce78ULL,0x01efdb92205c4dccULL,0x01eab793c06b0d60ULL,0x01e287a5905e0cf1ULL,0x01de67b2f048ccaeULL,0x01ddcfb80020ccbdULL,0x01de93bfcffd8d08ULL,0x01e033c2ffe20d56ULL,0x01e213c67fddcda9ULL,0x01e3cbcb2fea0df8ULL,0x01e517ce4ff6ce2cULL,0x01e57bcf0ffa8e3bULL,0x01e53fcffff64e37ULL,0x01e51fd24ff60e3bULL},
{0x01e7240e003bceafULL,0x01e7b80f8054ceb5ULL,0x01e9900ee09b4ec1ULL,0x01ed140aa0fa0ec2ULL,0x01f33005e1580eb7ULL,0x01f81003318f0e99ULL,0x01fad002e194cea3ULL,0x01fb5c0421804ec7ULL,0x01fb9c05916e0ee5ULL,0x01fc2006e15ccf00ULL,0x01fc8c075150cf13ULL,0x01fc5806b14b0f1aULL,0x01fb0c0721438f1fULL,0x01f76c09a1398f10ULL,0x01f1780e611ecee5ULL,0x01ed701630f20ec5ULL,0x01ed281d90c44edcULL,0x01ee902140a90f05ULL,0x01eec41fb08dcf1dULL,0x01ed201da08bcf04ULL,0x01eb7020008d8edaULL,0x01e8e42410904e92ULL,0x01e5d420e093ce44ULL,0x01e41c1790908e25ULL,0x01e3440bd081ce21ULL,0x01e26c0630764e0fULL,0x01e1ac02806dcdfbULL,0x01e1180030648debULL,0x01e0cbff7057cde5ULL,0x01e0abfff04f4de4ULL,0x01e0b800c0504de6ULL,0x01e0e80130584deaULL,0x01e15c00e0680df3ULL,0x01e203fff07bcdffULL,0x01e29bff20900e07ULL,0x01e36ffe10a4ce14ULL,0x01e4bffc30be4e29ULL,0x01e6bff950db8e49ULL,0x01e9aff680fa0e76ULL,0x01ed6ff4b11b8ea3ULL,0x01f1b3f5c1378eccULL,0x01f5b3fca1514ee1ULL,0x01f87004716c8ed3ULL,0x01f9580be196ce91ULL,0x01f8a00f51cdce20ULL,0x01f7841132010da3ULL,0x01f5100c121f8d41ULL,0x01f15006a224ccfdULL,0x01ec680262148cc0ULL,0x01e6cfff11ea0c8dULL,0x01e2640361af0c7aULL,0x01e06c06816b8cb2ULL,0x01e1a80f714bcd0fULL,0x01e40c1511348d7eULL,0x01e5f417c1270dc9ULL,0x01e7bc19a11b8e08ULL,0x01e9741af10f0e42ULL,0x01eb181bb1068e72ULL,0x01ec981bd1028e98ULL,0x01edcc1b41034eb1ULL,0x01eeb41b21064ebfULL,0x01ef4c1b910acec5ULL,0x01ef801c910fcec1ULL,0x01ef441dc1130eb6ULL},
{0x012c400000000b8dULL,0x012bd7fe8003cba7ULL,0x012a97fb800a0bf0ULL,0x012847f9600c8c6cULL,0x0124cffa0007cd15ULL,0x012233fd9000cd85ULL,0x0120cbffcffe0dbdULL,0x012077ffeffe0dc9ULL,0x012068001ffe0dcbULL,0x012024003ffecdd5ULL,0x011fb400afff0de5ULL,0x011f8000dfff4decULL,0x011f8400cfff8decULL,0x01205c006fff4dcdULL,0x012224001fff4d87ULL,0x0121afffefff4d9aULL,0x011f9fffdfff4de9ULL,0x011e9fffefff4e0cULL,0x011f700000000defULL,0x01216c001000cda4ULL,0x01232fffc0024d5dULL,0x0124c3ff40044d18ULL,0x012707ff5005ccaeULL,0x0129c3ff50058c1fULL,0x012c27ff60048b95ULL,0x012da3ff80034b37ULL,0x012ec7ffb0020aeaULL,0x012f2fffc0014acfULL,0x012f3fffe000cacaULL,0x012f300000000aceULL,0x012f24003fff8ad1ULL,0x012f18007fff0ad5ULL,0x012f0800affe8ad9ULL,0x012efc00bffe4adcULL,0x012eec009ffe8ae0ULL,0x012ea8005fff4af2ULL,0x012e5fffd0008b07ULL,0x012e03ff40024b1eULL,0x012daffe90050b34ULL,0x012d1bfe10080b58ULL,0x012c7ffd900a4b7fULL,0x012beffd000d8ba1ULL,0x012ba7fc50150bb1ULL,0x012c17fba0200b94ULL,0x012ccbfb80284b68ULL,0x012d23fb60334b4fULL,0x012d53fae0400b3fULL,0x012d53fa204e0b38ULL,0x012d1ff8f05c4b3eULL,0x012bf7f7106c0b7dULL,0x012a6bf5107d4bccULL,0x01299ff210970be3ULL,0x012807f020ab0c27ULL,0x012503eff0afccb8ULL,0x0121fbf030ac4d40ULL,0x011edff1309e0dc3ULL,0x011beff2e08ace35ULL,0x011957f4f0714e91ULL,0x01170bf720584edaULL,0x01153ff970404f0dULL,0x0113d3fb902a4f32ULL,0x0112f3fd70188f46ULL,0x011273fed00b0f51ULL,0x01126fffb002cf51ULL},
{0x01f39ff740354fa9ULL,0x01f44bf5902acfb3ULL,0x01f4e7f3b0060fbcULL,0x01f5cff34fd18fc1ULL,0x01f6e7fadf8c8fbaULL,0x01f844022f634fb0ULL,0x01f90c0a4f554faaULL,0x01f95c11ff578fa7ULL,0x01f9c4182f5acfa3ULL,0x01fa4c1def5c0f9dULL,0x01faf022df56cf93ULL,0x01fbf4257f464f86ULL,0x01fd7427ef360f78ULL,0x01ffdc2a8f160f58ULL,0x01032431ff0fcf36ULL,0x0106503b3f318f25ULL,0x0107b43b2f59cf39ULL,0x01062036df5e0f58ULL,0x010204375f3e0f50ULL,0x01ff703b3f14cf1fULL,0x01fda03fff024ef6ULL,0x01fc7c41ef004ee8ULL,0x01fb7c3f5f09cef9ULL,0x01fa1038cf198f1bULL,0x01f8b033af290f31ULL,0x01f7b82e2f3bcf4bULL,0x01f6ec28df4f0f61ULL,0x01f69424ef60cf74ULL,0x01f66020af774f89ULL,0x01f6381c2f8d8f9cULL,0x01f5c4163fa40faaULL,0x01f5180f8fb80fb1ULL,0x01f44407ffc7cfb1ULL,0x01f37801bfd2cfacULL,0x01f2bffddfda4fa3ULL,0x01f22bfa7fdfcf9bULL,0x01f15ff55fe34f8dULL,0x01f03bf25fd94f77ULL,0x01ee97f3ffc10f57ULL,0x01ec47ef8fb38f22ULL,0x01e9dbee5fa74ee7ULL,0x01e7afee8fa14eaeULL,0x01e633f2af944e84ULL,0x01e553f6bf768e5eULL,0x01e4d7f6ff614e42ULL,0x01e4abf36f510e2eULL,0x01e4ffe92f404e1dULL,0x01e633deff288e18ULL,0x01e8b7d8af15ce3bULL,0x01ec63d76f048e7dULL,0x01efc7d7def48eafULL,0x01f277d15edb0ea9ULL,0x01f4bfcb5ec84e9bULL,0x01f75bc7cec24ea3ULL,0x01f9f7c45ec5ceafULL,0x01fc77c11ed0cebcULL,0x01fecbbeaee1cecdULL,0x0100b7bc9ef58edcULL,0x010253babf098ee6ULL,0x010397b95f1cceeeULL,0x0104a3b81f2e0ef4ULL,0x01054bb76f3ccef9ULL,0x0105b7b71f488effULL,0x0105e3b75f524f06ULL},
{0x01e61bee7faace86ULL,0x01e8bbee0fa14ec8ULL,0x01eb6fed8f75cef3ULL,0x01ede3efbf30cef6ULL,0x01ee27fb8ef2cec5ULL,0x01ed1408dec08e6fULL,0x01eb58128eafce26ULL,0x01e9e4177eb28e00ULL,0x01e8c41baeb48ddeULL,0x01e7f01efeb58dc2ULL,0x01e77c203eb60db3ULL,0x01e74c1e5eb68db3ULL,0x01e7481bfeb08daeULL,0x01e7281a0e9dcd91ULL,0x01e74419ae7ecd60ULL,0x01e8ec1b8e59cd45ULL,0x01ec141dce344d44ULL,0x01ef381ede15cd43ULL,0x01f1981e2df9cd2fULL,0x01f1a41f3df44d20ULL,0x01f028240df24cf3ULL,0x01ee48269df04cbfULL,0x01ede0220df18cc6ULL,0x01efd8195df00d00ULL,0x01f27c105dec0d34ULL,0x01f4180a7deacd50ULL,0x01f518054dee8d6aULL,0x01f5b4016df38d7eULL,0x01f637fe3df70d8dULL,0x01f63bfbddfd4d9bULL,0x01f5cbf93e09cdb2ULL,0x01f44bf7ae1e4dccULL,0x01f153fa5e370dd5ULL,0x01edc0051e534dcaULL,0x01eaf0130e784dc2ULL,0x01eab01bceaa4e00ULL,0x01efbc1a3eed0ec6ULL,0x01f750165f204f65ULL,0x01fca4173f29cf8dULL,0x01ffec190f0d8f76ULL,0x0100dc1bcedc4f3cULL,0x0101b01abeb0cf04ULL,0x010218160e9cceeeULL,0x01fd2c15fea60efaULL,0x01f968133ec1cf11ULL,0x01f6900b5ee78f30ULL,0x01f6fbfaced74f23ULL,0x01f8ebe98ebb8f01ULL,0x01f957e08ea38ed1ULL,0x01f927da2e924ea7ULL,0x01f897d7fe868e8aULL,0x01fb17dc9e5cce5fULL,0x01fdcbe6be488e5aULL,0x01005fe83e3fce4eULL,0x01026be68e35ce34ULL,0x01041be2ce320e1fULL,0x010583de6e358e14ULL,0x0106abd92e3e8e11ULL,0x01079bd3ee4c8e15ULL,0x01083fcf0e5b8e1cULL,0x010867cb2e694e26ULL,0x010833c83e744e30ULL,0x01079fc68e7dce3fULL,0x0106bbc5de83ce4dULL},
{0x013638000000087eULL,0x01367c010001c863ULL,0x01358c03000508c0ULL,0x0133ec03f0064958ULL,0x01328802800449d0ULL,0x0130f8008001ca4cULL,0x012ffbff60004a96ULL,0x012f23ff10008ad2ULL,0x012e3bfed0008b10ULL,0x012d53fec0018b4bULL,0x012c83fed0010b7eULL,0x012b63ff0000cbc2ULL,0x012a8bff5000cbf3ULL,0x01297fffa0008c2eULL,0x01283ffff0000c70ULL,0x0126f8004fff8cb0ULL,0x012534007fff4d03ULL,0x012340006fff4d59ULL,0x012180006fff8da1ULL,0x011f74005fff8deeULL,0x011d93fff0000e30ULL,0x011b5bff7000ce76ULL,0x0119cffeb0020ea4ULL,0x01190ffdd0028eb8ULL,0x01183ffd20030ecdULL,0x011737fcd002cee8ULL,0x01150ffca0028f1bULL,0x01124ffc8001cf54ULL,0x010f9ffc90014f83ULL,0x010d37fc80004fa7ULL,0x010c07fc70004fb6ULL,0x010c87fc9fffcfb0ULL,0x0110abfcbfff4f71ULL,0x01184ffcffff8eccULL,0x0121f7fd7fff8d8fULL,0x012a7ffe6fffcbf6ULL,0x012f7fff30000ab8ULL,0x012ee7fef0000ae2ULL,0x012c23fe3fffcb95ULL,0x012947fd8fff8c39ULL,0x01264ffcdfff4cd0ULL,0x0121b7fbeffe0d98ULL,0x011bdffabff9ce65ULL,0x011c3ffb5ff50e5aULL,0x011baffbffee0e6bULL,0x011b1ffcafe5ce7bULL,0x011a7ffd9fdcce8dULL,0x01187ffe3fd00ec3ULL,0x01192ffebfce4eb0ULL,0x011adbff0fd54e81ULL,0x011b13ff3fd84e7bULL,0x011d3bffbfee4e3aULL,0x011e24000fff0e1cULL,0x011d800000060e32ULL,0x011d37ffd010ce3bULL,0x011cabff60174e4cULL,0x011bf7ff1019ce62ULL,0x011b17fef0184e7dULL,0x011a2ffef0154e98ULL,0x01194bff20104eb1ULL,0x01189bff500b8ec4ULL,0x0117fbff9006ced5ULL,0x01179fffd0030edeULL,0x011787fff000cee1ULL},
{0x01fb5c098002cff1ULL,0x01f7f00ab0038fdbULL,0x01f4440e601a0fb2ULL,0x01f0241540444f67ULL,0x01ebf41d40728ef9ULL,0x01e97022509a0e9eULL,0x01e97424a0a6ce90ULL,0x01eb2825a0a54eb7ULL,0x01ece026a0a34edbULL,0x01ee7c2810a3cef6ULL,0x01ef9029709f8f09ULL,0x01f0a02a909d8f19ULL,0x01f1782ae09f0f25ULL,0x01f2382a50a5cf2dULL,0x01f2ec28b0b30f32ULL,0x01f3682750c44f2fULL,0x01f3d826e0d8cf24ULL,0x01f4582650ee8f18ULL,0x01f50024b1060f0bULL,0x01f60022c1184f06ULL,0x01f76421e124cf07ULL,0x01f91c20b12bcf0fULL,0x01fa341f811e8f29ULL,0x01fac81fe1048f49ULL,0x01fc081f80ed8f67ULL,0x01fda41d40e20f7cULL,0x01fff818e0da4f8dULL,0x01031c13b0d2cf96ULL,0x0106140e50cb0f94ULL,0x01089c0a00c3cf8aULL,0x010a500870b94f83ULL,0x010b7c0840b1cf7bULL,0x010c140b50ba8f6bULL,0x010b280ea0d2cf60ULL,0x0108281520e8cf63ULL,0x0102481c40db4f84ULL,0x01fa781b10a40fa3ULL,0x01f51812407bcf9aULL,0x01f3580c10820f88ULL,0x01f55007a0ae0f87ULL,0x01fa1c04d0d40f94ULL,0x01fa03fd40d1cf95ULL,0x01f8fffc10a24fb2ULL,0x01023ff550c40fadULL,0x01078ff4a0e90f72ULL,0x010767ea40aecf98ULL,0x010547f4610e4f5bULL,0x01ffc7fcb1484f26ULL,0x01fc43f5b152cf0dULL,0x01fa73ed31528efdULL,0x01f987e4d14d8ef0ULL,0x01f717dca14c8ecdULL,0x01f58bd731454eb9ULL,0x01f54fd8513b0ec7ULL,0x01f567dcb130cee0ULL,0x01f5bbdf81234efbULL,0x01f61be0f1150f13ULL,0x01f697e11107cf27ULL,0x01f6f7e1c0fd8f37ULL,0x01f75be270f58f44ULL,0x01f7c7e350f04f4fULL,0x01f823e4c0ed0f57ULL,0x01f877e5c0e90f60ULL,0x01f8c7e620e38f68ULL}}};
static const float wrist140[2][82][4]={{{0.00000000f,0.00000000f,0.00000000f,1.00000000f},{0.02533930f,0.01583110f,-0.02016998f,0.99935002f},{0.07694529f,0.05070260f,-0.03014347f,0.99528892f},{0.11971591f,0.15542114f,0.03553222f,0.97992338f},{0.07488810f,0.33035192f,0.12437258f,0.93262578f},{-0.05427983f,0.42404981f,0.07987564f,0.90047506f},{-0.17285480f,0.37821258f,-0.06256186f,0.90728302f},{-0.19311839f,0.27093165f,-0.22660775f,0.91539623f},{-0.16157352f,0.26753182f,-0.28694871f,0.90552811f},{-0.00408348f,0.43272117f,-0.28593744f,0.85497105f},{0.17757657f,0.59176098f,-0.16268265f,0.76929829f},{0.21926950f,0.68498977f,-0.02897842f,0.69416867f},{0.07111033f,0.78385174f,0.05164784f,0.61469689f},{-0.23715936f,0.84805041f,-0.03816484f,0.47234456f},{-0.39813739f,0.82272763f,-0.26559530f,0.30670018f},{0.11589484f,0.94069578f,-0.24950717f,0.19850947f},{0.21330240f,0.68875186f,-0.64374505f,0.25634990f},{0.42225725f,0.40246549f,-0.69682293f,0.41732260f},{0.36799529f,0.56098493f,-0.63843056f,0.37720260f},{0.28742939f,0.64469715f,-0.54731012f,0.44966829f},{0.22472398f,0.73777854f,-0.43651193f,0.46329180f},{0.19134952f,0.82472332f,-0.31647726f,0.42785389f},{0.18609916f,0.88974106f,-0.18543693f,0.37328421f},{0.17387518f,0.93089205f,-0.07267141f,0.31293174f},{0.13267874f,0.95507469f,0.01236175f,0.26471849f},{0.05253310f,0.96353121f,0.08012119f,0.24985692f},{-0.06598625f,0.94638550f,0.15874350f,0.27349737f},{-0.18449823f,0.89362582f,0.25377170f,0.32092557f},{-0.27903191f,0.82469937f,0.35369915f,0.34191966f},{-0.34506263f,0.76921919f,0.43638538f,0.31432693f},{-0.39404398f,0.71986117f,0.50433494f,0.26865500f},{-0.43453975f,0.66914222f,0.55587017f,0.23330721f},{-0.45275571f,0.62779002f,0.59683007f,0.21139022f},{-0.45732726f,0.58830761f,0.64029574f,0.18645994f},{-0.44161167f,0.55212100f,0.68978994f,0.15598519f},{-0.41339792f,0.51865785f,0.73971520f,0.11365564f},{-0.38660139f,0.49321141f,0.77356383f,0.09423840f},{-0.34421809f,0.47241986f,0.80751574f,0.07906769f},{-0.28346632f,0.44882604f,0.84672790f,0.03541040f},{0.12111960f,-0.31753453f,-0.93194357f,0.12642411f},{-0.07272653f,-0.21270506f,-0.95721201f,0.18224320f},{-0.18714529f,-0.15464356f,-0.95882400f,0.14737210f},{-0.31146784f,-0.07145267f,-0.94429333f,0.07869190f},{-0.36491521f,-0.04795842f,-0.92676891f,0.07507510f},{-0.41841938f,-0.03870858f,-0.90451443f,0.07266715f},{-0.47008736f,-0.02972133f,-0.87824649f,0.08256885f},{-0.51859031f,-0.02098076f,-0.84766049f,0.10997995f},{-0.54938788f,-0.03389360f,-0.82033822f,0.15514310f},{-0.57842279f,-0.06040976f,-0.79259441f,0.18322619f},{-0.59657252f,-0.08089578f,-0.77314022f,0.19952770f},{-0.61198167f,-0.10883177f,-0.75495233f,0.20900016f},{-0.62900109f,-0.12543605f,-0.73910653f,0.20577892f},{-0.64437822f,-0.14479170f,-0.72296167f,0.20282625f},{-0.66544109f,-0.15437208f,-0.70374553f,0.19519130f},{-0.68153906f,-0.16099445f,-0.68732634f,0.19278951f},{-0.69288060f,-0.16649795f,-0.67304170f,0.19801458f},{-0.70131466f,-0.17204592f,-0.65931416f,0.20943444f},{-0.70253691f,-0.18911898f,-0.64348310f,0.23791890f},{-0.69819099f,-0.20768638f,-0.62424468f,0.28233719f},{-0.69301989f,-0.23314051f,-0.59521783f,0.33329366f},{-0.68789630f,-0.24735096f,-0.57112087f,0.37341283f},{-0.68100790f,-0.26195019f,-0.55676415f,0.39701892f},{-0.67678737f,-0.27276340f,-0.55228025f,0.40316933f},{-0.67446060f,-0.28753550f,-0.54429935f,0.40763274f},{-0.66529196f,-0.30105992f,-0.54761287f,0.40849685f},{-0.65791585f,-0.31239783f,-0.54947803f,0.40942426f},{-0.64875109f,-0.32769294f,-0.55159033f,0.40925233f},{-0.63380755f,-0.34280710f,-0.55915283f,0.41002365f},{-0.63090197f,-0.35636508f,-0.56088757f,0.40046444f},{-0.64843243f,-0.36292608f,-0.57517584f,0.34204209f},{-0.69141465f,-0.35703293f,-0.58443446f,0.23002094f},{-0.75732350f,-0.22498850f,-0.60410555f,0.10439242f},{-0.80903079f,-0.08085601f,-0.58202061f,0.01354575f},{-0.81703679f,0.03281902f,-0.57439583f,-0.03798986f},{-0.81169399f,-0.01422581f,-0.57547967f,-0.09886173f},{-0.79783299f,-0.04166251f,-0.58415673f,-0.14313516f},{-0.78756778f,-0.07423868f,-0.58385474f,-0.18259037f},{-0.76889644f,-0.10287676f,-0.59496466f,-0.21031334f},{-0.72384548f,-0.14915000f,-0.63660866f,-0.22029847f},{-0.68942964f,-0.21310675f,-0.66497118f,-0.19257626f},{-0.65064376f,-0.27808507f,-0.69159848f,-0.14499284f},{0.00000000f,0.00000000f,0.00000000f,1.00000000f}},
{{0.00000000f,0.00000000f,0.00000000f,1.00000000f},{0.01176399f,0.01846368f,-0.01068147f,0.99970326f},{0.03404233f,-0.01145808f,-0.02500395f,0.99904186f},{0.02057061f,-0.12018598f,0.08257640f,0.98909722f},{0.03264419f,-0.08285526f,0.15268188f,0.98425485f},{0.07719053f,0.12202517f,0.23634578f,0.96088093f},{-0.10133300f,0.24468710f,0.29579970f,0.91780302f},{-0.36401820f,0.30210088f,0.15089134f,0.86801936f},{-0.49070793f,0.35704207f,-0.12197052f,0.78539791f},{-0.48113601f,0.40341396f,-0.30603907f,0.71561541f},{-0.38480411f,0.47538928f,-0.32875826f,0.71961715f},{-0.15881770f,0.65018817f,-0.17814084f,0.72131693f},{0.00479499f,0.83897179f,0.17462864f,0.51537189f},{0.03865129f,0.91588307f,0.37342755f,0.14218353f},{-0.27000148f,0.88750658f,0.32827360f,0.17795427f},{0.01645814f,0.95185744f,0.19719211f,0.23411922f},{0.04226620f,0.85858161f,-0.47939101f,0.17673552f},{0.39701658f,0.51597296f,-0.67668664f,0.34386761f},{0.37952389f,0.57616238f,-0.63710794f,0.34364517f},{0.28849430f,0.62682731f,-0.58884587f,0.42085520f},{0.21333644f,0.71616357f,-0.49182267f,0.44688675f},{0.18951275f,0.80506969f,-0.36642036f,0.42624387f},{0.20324617f,0.87073615f,-0.22127997f,0.38928745f},{0.20972705f,0.90783324f,-0.09756239f,0.34976414f},{0.23034227f,0.91737483f,-0.01592354f,0.32421026f},{0.18716967f,0.92306777f,0.04237512f,0.33334329f},{0.09499189f,0.91298130f,0.10314114f,0.38314957f},{-0.01584579f,0.87060042f,0.17459482f,0.45969606f},{-0.11394354f,0.81235156f,0.25466193f,0.51210264f},{-0.18300759f,0.76590450f,0.33721718f,0.51592935f},{-0.23370019f,0.72365041f,0.41291584f,0.50121334f},{-0.27442766f,0.67508695f,0.47436304f,0.49388944f},{-0.28704686f,0.62773957f,0.52493396f,0.49798742f},{-0.29521700f,0.57661077f,0.57688214f,0.49756802f},{-0.28786672f,0.51910307f,0.64043083f,0.48735316f},{-0.28346602f,0.45908051f,0.70808467f,0.45553069f},{-0.27829651f,0.40533162f,0.75596135f,0.43218026f},{-0.26546637f,0.35934470f,0.79683125f,0.40676647f},{-0.25116914f,0.31620621f,0.84009629f,0.36216835f},{-0.23444989f,0.27693927f,0.87988343f,0.30682739f},{-0.21600372f,0.24867491f,0.90686036f,0.26288301f},{-0.18878690f,0.22856560f,0.92502441f,0.23758603f},{-0.15163191f,0.22094573f,0.93549777f,0.23029257f},{-0.11204254f,0.21106001f,0.94757300f,0.21214511f},{-0.06440322f,0.21035954f,0.95402967f,0.20353985f},{-0.01411585f,0.21712394f,0.95632345f,0.19520094f},{0.03737475f,0.22070299f,0.95885531f,0.17461333f},{0.08625403f,0.22366519f,0.96115102f,0.13683147f},{0.14248149f,0.24757632f,0.95817993f,0.01721074f},{0.23525126f,0.24379252f,0.94075114f,-0.01446905f},{0.33310305f,0.23504086f,0.91285016f,-0.02242197f},{0.41631775f,0.25328346f,0.87074663f,-0.06578239f},{0.50788495f,0.24499248f,0.82103654f,-0.08905365f},{0.60950671f,0.20685683f,0.75813135f,-0.10463592f},{0.68525792f,0.18883108f,0.69205650f,-0.12578636f},{0.73053018f,0.18079652f,0.64304720f,-0.14187518f},{0.76297745f,0.17919253f,0.60220578f,-0.15199887f},{0.77327838f,0.19191458f,0.57936513f,-0.17188773f},{0.77462891f,0.20292055f,0.56530182f,-0.19800796f},{0.77317459f,0.22052418f,0.54857380f,-0.22942737f},{0.77458494f,0.22940856f,0.53351136f,-0.25051052f},{0.77499242f,0.23560755f,0.52779458f,-0.25555570f},{0.77235610f,0.23841960f,0.53321102f,-0.24961601f},{0.77067807f,0.24667430f,0.53510000f,-0.24264190f},{0.76561821f,0.25179855f,0.54113238f,-0.24000415f},{0.76240475f,0.25863566f,0.54595360f,-0.23190785f},{0.75702451f,0.26535365f,0.55377920f,-0.22322617f},{0.75600851f,0.26895715f,0.55683093f,-0.21459848f},{0.75440962f,0.27608153f,0.55994447f,-0.20274937f},{0.76455018f,0.27995657f,0.56239481f,-0.14422002f},{0.78971050f,0.26805495f,0.55105574f,-0.02900756f},{0.80950060f,0.13629320f,0.56153809f,0.10396109f},{0.81924965f,0.01125473f,0.54546025f,0.17656855f},{0.79877474f,-0.12665630f,0.53995422f,0.23316635f},{0.79947449f,-0.07758395f,0.52673001f,0.27816679f},{0.79179093f,-0.03961677f,0.52634220f,0.30734593f},{0.78717914f,0.00125644f,0.52164130f,0.32899511f},{0.77578157f,0.05560961f,0.53486594f,0.33013475f},{0.74157995f,0.09554640f,0.57629513f,0.32986965f},{0.70613170f,0.16954591f,0.62139428f,0.29411114f},{0.67034124f,0.22629900f,0.66101200f,0.24998906f},{0.00000000f,0.00000000f,0.00000000f,1.00000000f}}};
static const float hip140[2][81][4]={{{0.00000000f,71.60675425f,0.00000000f,0.00000000f},{0.00000000f,72.59150801f,0.00000000f,0.00000000f},{0.00000000f,72.51363293f,0.00000000f,0.00000000f},{0.00000000f,72.16036624f,0.00000000f,0.00000000f},{0.00000000f,71.80709956f,0.00000000f,0.00000000f},{0.00000000f,71.78546759f,0.00000000f,0.00000000f},{0.00000000f,72.04172322f,0.00000000f,0.00000000f},{0.00000000f,72.67526255f,0.00000000f,0.00000000f},{0.00000000f,73.30880189f,0.00000000f,0.00000000f},{0.00000000f,73.94234123f,0.00000000f,0.00000000f},{0.00000000f,74.35151823f,0.00000000f,0.00000000f},{0.00000000f,74.76069523f,0.00000000f,0.00000000f},{0.00000000f,75.00363888f,0.00000000f,0.00000000f},{0.00000000f,75.24658252f,0.00000000f,0.00000000f},{0.00000000f,75.48952616f,0.00000000f,0.00000000f},{0.00000000f,75.43483611f,0.00000000f,0.00000000f},{0.00000000f,75.38014606f,0.00000000f,0.00000000f},{0.00000000f,75.32545600f,0.00000000f,0.00000000f},{0.00000000f,74.68348574f,0.00000000f,0.00000000f},{0.00000000f,73.66212404f,0.00000000f,0.00000000f},{0.00000000f,72.64076234f,0.00000000f,0.00000000f},{0.00000000f,72.02508324f,0.00000000f,0.00000000f},{0.00000000f,71.77548361f,0.00000000f,0.00000000f},{0.00000000f,71.52588397f,0.00000000f,0.00000000f},{0.00000000f,71.58079589f,0.00000000f,0.00000000f},{0.00000000f,71.86866747f,0.00000000f,0.00000000f},{0.00000000f,72.44441063f,0.00000000f,0.00000000f},{0.00000000f,73.43249238f,0.00000000f,0.00000000f},{0.00000000f,74.65575245f,0.00000000f,0.00000000f},{0.00000000f,75.87901253f,0.00000000f,0.00000000f},{0.00000000f,77.10227260f,0.00000000f,0.00000000f},{0.00000000f,78.54595688f,0.00000000f,0.00000000f},{0.00000000f,80.56105793f,0.00000000f,0.00000000f},{0.00000000f,83.14424775f,0.00000000f,0.00000000f},{0.00000000f,85.88035894f,0.00000000f,0.00000000f},{0.00000000f,88.61647013f,0.00000000f,0.00000000f},{0.00000000f,90.68947829f,0.00000000f,0.00000000f},{0.00000000f,92.07392426f,0.00000000f,0.00000000f},{0.00000000f,92.88961586f,0.00000000f,0.00000000f},{0.00000000f,93.24837374f,0.00000000f,0.00000000f},{0.00000000f,93.33590001f,0.00000000f,0.00000000f},{0.00000000f,93.10893074f,0.00000000f,0.00000000f},{0.00000000f,92.07492266f,0.00000000f,0.00000000f},{0.00000000f,90.33504681f,0.00000000f,0.00000000f},{0.00000000f,87.88930319f,0.00000000f,0.00000000f},{0.00000000f,85.44355958f,0.00000000f,0.00000000f},{0.00000000f,83.50866321f,0.00000000f,0.00000000f},{0.00000000f,81.91688314f,0.00000000f,0.00000000f},{0.00000000f,80.63693622f,0.00000000f,0.00000000f},{0.00000000f,79.72905915f,0.00000000f,0.00000000f},{0.00000000f,79.59860174f,0.00000000f,0.00000000f},{0.00000000f,80.37934940f,0.00000000f,0.00000000f},{0.00000000f,81.59007402f,0.00000000f,0.00000000f},{0.00000000f,82.80079865f,0.00000000f,0.00000000f},{0.00000000f,83.55691914f,0.00000000f,0.00000000f},{0.00000000f,83.68404855f,0.00000000f,0.00000000f},{0.00000000f,83.17985729f,0.00000000f,0.00000000f},{0.00000000f,81.81770889f,0.00000000f,0.00000000f},{0.00000000f,79.92341407f,0.00000000f,0.00000000f},{0.00000000f,78.02911924f,0.00000000f,0.00000000f},{0.00000000f,76.68560761f,0.00000000f,0.00000000f},{0.00000000f,76.30355377f,0.00000000f,0.00000000f},{0.00000000f,76.71855476f,0.00000000f,0.00000000f},{0.00000000f,77.84874191f,0.00000000f,0.00000000f},{0.00000000f,79.38450072f,0.00000000f,0.00000000f},{0.00000000f,80.92025954f,0.00000000f,0.00000000f},{0.00000000f,82.45601835f,0.00000000f,0.00000000f},{0.00000000f,83.31164590f,0.00000000f,0.00000000f},{0.00000000f,84.16727345f,0.00000000f,0.00000000f},{0.00000000f,84.79659732f,0.00000000f,0.00000000f},{0.00000000f,85.14969761f,0.00000000f,0.00000000f},{0.00000000f,85.12307365f,0.00000000f,0.00000000f},{0.00000000f,84.71006945f,0.00000000f,0.00000000f},{0.00000000f,84.01063581f,0.00000000f,0.00000000f},{0.00000000f,83.31120217f,0.00000000f,0.00000000f},{0.00000000f,82.61176853f,0.00000000f,0.00000000f},{0.00000000f,82.19843153f,0.00000000f,0.00000000f},{0.00000000f,82.16847958f,0.00000000f,0.00000000f},{0.00000000f,82.56184860f,0.00000000f,0.00000000f},{0.00000000f,82.56184860f,0.00000000f,0.00000000f},{0.00000000f,82.56184860f,0.00000000f,0.00000000f}},
{{0.00000000f,71.60654909f,0.00000000f,0.00000000f},{0.00000000f,71.15181479f,0.00000000f,0.00000000f},{0.00000000f,70.22464405f,0.00000000f,0.00000000f},{0.00000000f,69.29747330f,0.00000000f,0.00000000f},{0.00000000f,68.70826757f,0.00000000f,0.00000000f},{0.00000000f,69.11103223f,0.00000000f,0.00000000f},{0.00000000f,69.89967143f,0.00000000f,0.00000000f},{0.00000000f,70.68831062f,0.00000000f,0.00000000f},{0.00000000f,71.55376743f,0.00000000f,0.00000000f},{0.00000000f,72.41922424f,0.00000000f,0.00000000f},{0.00000000f,73.28468105f,0.00000000f,0.00000000f},{0.00000000f,74.15013786f,0.00000000f,0.00000000f},{0.00000000f,75.07736274f,0.00000000f,0.00000000f},{0.00000000f,76.00458762f,0.00000000f,0.00000000f},{0.00000000f,76.93181251f,0.00000000f,0.00000000f},{0.00000000f,77.60644332f,0.00000000f,0.00000000f},{0.00000000f,78.03454318f,0.00000000f,0.00000000f},{0.00000000f,78.14432903f,0.00000000f,0.00000000f},{0.00000000f,77.88772896f,0.00000000f,0.00000000f},{0.00000000f,77.20075536f,0.00000000f,0.00000000f},{0.00000000f,76.11361559f,0.00000000f,0.00000000f},{0.00000000f,75.02647581f,0.00000000f,0.00000000f},{0.00000000f,73.81623296f,0.00000000f,0.00000000f},{0.00000000f,72.60599011f,0.00000000f,0.00000000f},{0.00000000f,71.61109643f,0.00000000f,0.00000000f},{0.00000000f,71.01831780f,0.00000000f,0.00000000f},{0.00000000f,70.70487594f,0.00000000f,0.00000000f},{0.00000000f,70.70617518f,0.00000000f,0.00000000f},{0.00000000f,71.04576426f,0.00000000f,0.00000000f},{0.00000000f,71.38535334f,0.00000000f,0.00000000f},{0.00000000f,72.05056465f,0.00000000f,0.00000000f},{0.00000000f,72.71577596f,0.00000000f,0.00000000f},{0.00000000f,73.59243872f,0.00000000f,0.00000000f},{0.00000000f,74.46910148f,0.00000000f,0.00000000f},{0.00000000f,75.34576425f,0.00000000f,0.00000000f},{0.00000000f,76.22242701f,0.00000000f,0.00000000f},{0.00000000f,77.25792196f,0.00000000f,0.00000000f},{0.00000000f,77.99686519f,0.00000000f,0.00000000f},{0.00000000f,78.24761868f,0.00000000f,0.00000000f},{0.00000000f,78.00725912f,0.00000000f,0.00000000f},{0.00000000f,77.38622199f,0.00000000f,0.00000000f},{0.00000000f,76.44443479f,0.00000000f,0.00000000f},{0.00000000f,75.50264758f,0.00000000f,0.00000000f},{0.00000000f,74.15200552f,0.00000000f,0.00000000f},{0.00000000f,72.80136345f,0.00000000f,0.00000000f},{0.00000000f,71.45072139f,0.00000000f,0.00000000f},{0.00000000f,70.10007933f,0.00000000f,0.00000000f},{0.00000000f,68.93108738f,0.00000000f,0.00000000f},{0.00000000f,68.23047175f,0.00000000f,0.00000000f},{0.00000000f,68.33051330f,0.00000000f,0.00000000f},{0.00000000f,68.75893797f,0.00000000f,0.00000000f},{0.00000000f,65.29711073f,0.00000000f,0.00000000f},{0.00000000f,61.83528350f,0.00000000f,0.00000000f},{0.00000000f,61.02942936f,0.00000000f,0.00000000f},{0.00000000f,59.73213738f,0.00000000f,0.00000000f},{0.00000000f,58.43484539f,0.00000000f,0.00000000f},{0.00000000f,57.61275075f,0.00000000f,0.00000000f},{0.00000000f,57.12943315f,0.00000000f,0.00000000f},{0.00000000f,56.96118146f,0.00000000f,0.00000000f},{0.00000000f,57.07989959f,0.00000000f,0.00000000f},{0.00000000f,57.19861773f,0.00000000f,0.00000000f},{0.00000000f,57.51823097f,0.00000000f,0.00000000f},{0.00000000f,57.83784422f,0.00000000f,0.00000000f},{0.00000000f,58.15745747f,0.00000000f,0.00000000f},{0.00000000f,58.47707072f,0.00000000f,0.00000000f},{0.00000000f,58.79668397f,0.00000000f,0.00000000f},{0.00000000f,59.11629722f,0.00000000f,0.00000000f},{0.00000000f,59.19923209f,0.00000000f,0.00000000f},{0.00000000f,59.28216696f,0.00000000f,0.00000000f},{0.00000000f,59.36510184f,0.00000000f,0.00000000f},{0.00000000f,59.17985175f,0.00000000f,0.00000000f},{0.00000000f,58.99460166f,0.00000000f,0.00000000f},{0.00000000f,58.80935157f,0.00000000f,0.00000000f},{0.00000000f,58.48508270f,0.00000000f,0.00000000f},{0.00000000f,58.16081384f,0.00000000f,0.00000000f},{0.00000000f,57.83654498f,0.00000000f,0.00000000f},{0.00000000f,57.72773356f,0.00000000f,0.00000000f},{0.00000000f,57.61892214f,0.00000000f,0.00000000f},{0.00000000f,57.69959688f,0.00000000f,0.00000000f},{0.00000000f,57.78027161f,0.00000000f,0.00000000f},{0.00000000f,57.86094635f,0.00000000f,0.00000000f}}};
static const float path140[2][81][2]={{{0.00000000f,0.00000000f},{1.83891654f,1.70559838f},{1.81640437f,6.44662688f},{1.14214452f,9.15533111f},{0.65465380f,12.55888515f},{0.52154550f,16.45029893f},{0.68342844f,20.64933183f},{1.16891354f,24.50953787f},{1.74010859f,27.73922024f},{2.80061581f,31.74017954f},{3.86112304f,35.74113885f},{5.39182755f,40.13697157f},{7.33679686f,44.92003498f},{9.77060762f,50.11453102f},{12.58606100f,55.66632380f},{15.95044286f,62.47597946f},{19.66265815f,70.31612735f},{23.37487344f,78.15627524f},{26.69026063f,84.85638538f},{29.58978672f,90.76929626f},{31.76366382f,95.97047967f},{33.93754093f,101.17166308f},{35.65196519f,106.33367759f},{37.36638944f,111.49569210f},{38.84998213f,116.85832778f},{40.24270753f,123.44634482f},{41.15389770f,130.91677656f},{42.06508786f,138.38720829f},{42.52429512f,146.87125460f},{42.77115126f,155.98773525f},{42.82058252f,164.30534030f},{42.87001378f,172.62294534f},{42.91944504f,180.94055038f},{42.64393705f,189.65642559f},{42.11232248f,199.95306823f},{41.32124496f,212.90555301f},{40.14268530f,225.13261712f},{38.96412564f,237.35968123f},{37.78556598f,249.58674533f},{36.37188380f,260.81197738f},{35.00568182f,271.30924119f},{33.75924457f,282.45295099f},{32.80779856f,295.21723401f},{31.85635255f,307.98151702f},{31.15910983f,319.50927306f},{30.46186711f,331.03702909f},{29.87917038f,339.64654324f},{29.39434018f,347.87901697f},{28.90950999f,356.11149070f},{28.53793645f,364.69998739f},{28.26308336f,373.69927981f},{28.12244372f,383.27750760f},{28.17585895f,393.53275223f},{28.45509168f,404.36565844f},{28.76146179f,415.75648256f},{28.99513808f,427.84311185f},{29.22881437f,439.92974114f},{29.42937730f,452.28609445f},{29.57237458f,462.74883868f},{29.71537186f,473.21158291f},{29.85836914f,483.67432714f},{30.00136642f,494.13707138f},{30.14436370f,504.59981561f},{30.25258583f,515.73015066f},{30.34730065f,527.70309462f},{30.37752323f,537.73224237f},{30.40774582f,547.76139012f},{30.43796840f,557.79053787f},{30.46819098f,567.81968562f},{30.49841357f,577.84883337f},{30.52863615f,587.87798113f},{30.55885873f,597.90712888f},{30.58908132f,607.93627663f},{30.56540261f,617.91850662f},{30.54172390f,627.90073662f},{30.51804520f,637.88296661f},{30.49436649f,647.86519661f},{30.47068779f,657.84742661f},{30.44700908f,667.82965660f},{30.44700908f,667.82965660f},{30.44700908f,667.82965660f}},
{{0.00000000f,0.00000000f},{-0.86486658f,0.04737346f},{-2.22445852f,0.28516963f},{-3.40168820f,1.08773171f},{-4.76850240f,2.40489957f},{-5.43565940f,2.18475234f},{-6.07302455f,1.29673225f},{-6.58715975f,-0.14862261f},{-7.10129494f,-1.59397747f},{-7.41365803f,-2.74487379f},{-7.42629700f,-3.38627323f},{-7.43893597f,-4.02767267f},{-6.98814608f,-4.64941058f},{-6.53735619f,-5.27114849f},{-6.08656630f,-5.89288640f},{-5.12239353f,-6.63971501f},{-3.59307830f,-7.49801057f},{-1.51667627f,-8.52861546f},{0.55972576f,-9.55922036f},{2.86588619f,-11.01432858f},{5.17204662f,-12.46943680f},{7.27733772f,-14.39502846f},{8.91679254f,-16.83197478f},{10.55624737f,-19.26892111f},{11.93028384f,-21.87910566f},{12.89716496f,-24.02856012f},{13.86404608f,-26.17801459f},{14.83092720f,-28.32746905f},{15.89305197f,-30.71146857f},{16.95517675f,-33.09546809f},{18.60862472f,-35.34384948f},{20.26207268f,-37.59223087f},{22.08569533f,-39.36316213f},{23.90931799f,-41.13409339f},{25.57766188f,-42.38623887f},{27.03926835f,-43.21945436f},{28.42142988f,-43.58357975f},{29.24883095f,-43.34996359f},{30.07623202f,-43.11634743f},{30.71720830f,-42.62217726f},{31.35818457f,-42.12800708f},{32.41895518f,-41.76155947f},{33.47972578f,-41.39511185f},{35.40716853f,-41.45270311f},{37.35266696f,-42.31378534f},{39.25754012f,-43.80604922f},{41.16241329f,-45.29831309f},{42.73235378f,-46.81426369f},{43.90687511f,-48.78072657f},{44.78167231f,-51.02771462f},{45.48674622f,-51.88693907f},{46.12411136f,-51.63520953f},{46.72626795f,-50.97755449f},{47.40786949f,-51.07230140f},{48.08608558f,-52.19927877f},{48.76430168f,-53.32625614f},{49.44251778f,-54.45323351f},{50.12073388f,-55.58021088f},{50.46890738f,-56.34406915f},{50.81708088f,-57.10792743f},{51.16525438f,-57.87178571f},{51.38779051f,-58.17088871f},{51.61032664f,-58.46999171f},{51.64854447f,-58.41673527f},{51.68676231f,-58.36347884f},{51.72498014f,-58.31022240f},{51.44692283f,-57.93611143f},{51.16886551f,-57.56200046f},{50.89080820f,-57.18788949f},{50.61275088f,-56.81377852f},{50.24591985f,-56.31310611f},{49.87908883f,-55.81243370f},{49.51225780f,-55.31176129f},{49.14542678f,-54.81108888f},{48.77859575f,-54.31041647f},{48.41176473f,-53.80974406f},{48.27598609f,-53.55652829f},{48.14020745f,-53.30331252f},{48.00442882f,-53.05009676f},{47.86865018f,-52.79688099f},{47.73287154f,-52.54366522f}}};
static struct {u32 desc[16],tracks[22][9],data[22][1088];} clip140[2];
static void *actor140;
static unsigned id140,slot140;
static volatile unsigned diag140[6];
static void *bank140,*saved140;
/* Keep Crimson action IDs, events and attacks. Only the two round
 * entries select 327 F0..12 followed by the main clip from F13. */
static struct {void *actor,*bank;u32 orig,clip,slot,area,stamp;} link185;
#include "grip188.h"
static struct {void *actor,*object;unsigned area,stamp,motion;float start[16];} carry193;
static struct {void *actor,*object;unsigned area,stamp;float rel[7],duration;} handoff203;
static struct {void *actor,*bank;u32 saved,clip,area;} second194;
static volatile u32 diag194[4];
static void release194(void *a){
 if(second194.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&l==second194.bank&&word(l,8+106*4)==second194.clip)put(l,8+106*4,second194.saved);
 second194.actor=0;
}
static void enter194(void *a){
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=106)return;
 void *v=(void *)(uptr)word(l,8+4*21),*d=(void *)(uptr)word(l,8+4*106);
 if(!v||!d||word(v,4)!=22||word(v,8)!=121||word(d,8)!=121||word(v,52)!=word(d,52))return;
 second194.actor=a;second194.bank=l;second194.area=byte(a,AREA);second194.saved=(u32)(uptr)d;
 second194.clip=(u32)(uptr)v;put(l,8+4*106,second194.clip);
 diag194[0]++;diag194[1]=u16(a,ACTION);diag194[2]=sample_sequence;diag194[3]=u16(a,MOTION);
}


static struct {void *actor,*bank;u32 saved,clip,area;} back201;
static volatile u32 diag201[4];
static void release201(void *a){
 if(back201.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&l==back201.bank&&word(l,8+103*4)==back201.clip)put(l,8+103*4,back201.saved);
 back201.actor=0;
}
static void enter201(void *a){
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=103)return;
 void *v=(void *)(uptr)word(l,8+4*20),*d=(void *)(uptr)word(l,8+4*103);
 if(!v||!d||word(v,4)!=22||word(v,8)!=99||word(d,8)!=99||word(v,52)!=word(d,52))return;
 back201.actor=a;back201.bank=l;back201.area=byte(a,AREA);back201.saved=(u32)(uptr)d;
 back201.clip=(u32)(uptr)v;put(l,8+4*103,back201.clip);
 diag201[0]++;diag201[1]=u16(a,ACTION);diag201[2]=sample_sequence;diag201[3]=u16(a,MOTION);
}


#include "grip220.h"
#include "grip221.h"
static struct {void *actor,*bank;u32 saved,clip,area,slot;} side202;
static void release202(void *a){
 if(side202.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 unsigned at=8+4*side202.slot;
 if(l&&l==side202.bank&&word(l,at)==side202.clip)put(l,at,side202.saved);
 side202.actor=0;
}
static void enter202(void *a,unsigned slot){
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=slot)return;
 unsigned at=8+4*slot,frames=slot==128?91:89;
 void *v=(void *)(uptr)word(l,8+4*(slot==128?19:18)),*d=(void *)(uptr)word(l,at);
 if(!v||!d||word(v,4)!=22||word(v,8)!=frames||word(d,8)!=frames||word(v,52)!=word(d,52))return;
 side202.actor=a;side202.bank=l;side202.area=byte(a,AREA);side202.saved=(u32)(uptr)d;
 side202.slot=slot;side202.clip=(u32)(uptr)v;put(l,at,side202.clip);
}
#include "grip201.h"
static struct {void *actor,*bank;u32 saved,clip,area;} third205;
static volatile u32 diag205[4];
static void release205(void *a){
 if(third205.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&l==third205.bank&&word(l,8+108*4)==third205.clip)put(l,8+108*4,third205.saved);
 third205.actor=0;
}
static void enter205(void *a){
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=108)return;
 void *v=(void *)(uptr)word(l,8+4*17),*d=(void *)(uptr)word(l,8+4*108);
 if(!v||!d||word(v,4)!=22||word(v,8)!=201||word(d,8)!=201||word(v,52)!=word(d,52))return;
 third205.actor=a;third205.bank=l;third205.area=byte(a,AREA);third205.saved=(u32)(uptr)d;
 third205.clip=(u32)(uptr)v;put(l,8+4*108,third205.clip);
 diag205[0]++;diag205[1]=u16(a,ACTION);diag205[2]=sample_sequence;diag205[3]=u16(a,MOTION);
}


#include "grip205.h"
#include "grip194.h"
/* Native Spirit III: use the extended blade for all three native windows only. */
static void reach197(void *a){
 if(u16(a,STATE)!=16||u16(a,ACTION)!=26||u16(a,MOTION)!=0x56c||
    !byte(a,0x3025)||word(a,0x30a8)!=0)return;
 float f=real(a,FRAME);
 if(!((f>=0.f&&f<46.f)||(f>=78.f&&f<98.f)))return;
 void *r=(void *)(uptr)word(a,0x319c),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&word(l,8)==20&&word(l,16+8*18)==4){
    unsigned group=(f>=78.f&&word(l,16+8*19)==4)?19:18;
    put(a,0x30a8,group);
 }
}
static void reach194(void *a){
 if(second194.actor!=a||second194.area!=byte(a,AREA)||u16(a,STATE)!=16||
    u16(a,ACTION)!=23||u16(a,MOTION)!=0x56a||!byte(a,0x3025)||word(a,0x30a8)!=0)return;
 void *r=(void *)(uptr)word(a,0x319c),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&word(l,8)==20&&word(l,16+8*18)==4)put(a,0x30a8,18);
}
static struct {void *actor,*obj;unsigned area,stamp,motion,active;float off[3],q[4];} round194;
static struct {void *actor,*bank;u32 saved,clip,area;} first191;
static volatile u32 diag191[4];
static void release191(void *a){
 if(first191.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&l==first191.bank&&word(l,8+104*4)==first191.clip)put(l,8+104*4,first191.saved);
 first191.actor=0;
}
static void enter191(void *a){
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=104)return;
 void *v=(void *)(uptr)word(l,8+4*22),*d=(void *)(uptr)word(l,8+4*104);
 if(!v||!d||word(v,4)!=22||word(v,8)!=143||word(d,8)!=143||word(v,52)!=word(d,52))return;
 first191.actor=a;first191.bank=l;first191.area=byte(a,AREA);first191.saved=(u32)(uptr)d;
 first191.clip=(u32)(uptr)v;put(l,8+4*104,first191.clip);
 diag191[0]++;diag191[1]=u16(a,ACTION);diag191[2]=sample_sequence;diag191[3]=u16(a,MOTION);
}

static struct {void *actor;unsigned area,stamp,live;} left191;
static volatile u32 link191[6];
static void range191(void *a){
 if(left191.actor!=a)return;
 if(left191.area!=byte(a,AREA)||u16(a,STATE)!=16||u16(a,ACTION)!=26||u16(a,MOTION)!=0x56c){
  if(left191.live||sample_sequence-left191.stamp>6)left191.actor=0;
  return;
 }
 left191.live=1;
 if(!byte(a,0x3025)||word(a,0x30a8)!=0)return;
 void *r=(void *)(uptr)word(a,0x319c),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&word(l,8)==20&&word(l,16+8*18)==4){put(a,0x30a8,18);link191[3]++;}
}
static struct {void *actor,*bank;u32 saved,clip,area;} fade188;
static volatile u32 diag188[4];
static void release188(void *a){
 if(fade188.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&l==fade188.bank&&word(l,8+130*4)==fade188.clip)put(l,8+130*4,fade188.saved);
 fade188.actor=0;
}
static void enter188(void *a){
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=130)return;
 void *v=(void *)(uptr)word(l,8+4*23),*d=(void *)(uptr)word(l,8+4*130);
 if(!v||!d||word(v,4)!=22||word(v,8)!=117||word(d,8)!=117||word(v,52)!=word(d,52))return;
 fade188.actor=a;fade188.bank=l;fade188.area=byte(a,AREA);fade188.saved=(u32)(uptr)d;
 fade188.clip=(u32)(uptr)v;put(l,8+4*130,fade188.clip);
 diag188[0]++;diag188[1]=u16(a,ACTION);diag188[2]=sample_sequence;diag188[3]=u16(a,MOTION);
}
#include "grip186.h"
static volatile u32 diag185[6];
static void reset185(void *a){
 if(link185.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 unsigned off=8+4*link185.slot;
 if(l&&l==link185.bank&&word(l,off)==link185.clip)put(l,off,link185.orig);
 link185.actor=0;
}
static void entry185(void *a,unsigned n){
 reset185(a);
 if(n!=98&&n!=247)return;
 unsigned from=n==98?24:25;
 void *r=(void *)(uptr)word(a,0xf18),*l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=n)return;
 void *d=(void *)(uptr)word(l,8+4*n),*v=(void *)(uptr)word(l,8+4*from);
 if(!d||!v||word(v,4)!=22||word(v,8)!=(n==98?140:138)||word(d,8)!=word(v,8)||word(d,52)!=word(v,52))return;
 link185.actor=a;link185.bank=l;link185.orig=(u32)(uptr)d;link185.clip=(u32)(uptr)v;link185.slot=n;
 put(l,8+4*n,link185.clip);
 diag185[0]++;diag185[1]=n;diag185[2]=from;diag185[3]=sample_sequence;
}
static void release140(void *a)
{
    if(actor140!=a||!bank140)return;
    void *res=(void *)(uptr)word(a,0xf18);
    void *bank=res?(void *)(uptr)word(res,0x64):0;
    unsigned off=8+4*slot140;
    if(bank==bank140&&word(bank,0)==0x00544d4c&&u16(bank,6)>slot140&&
       word(bank,off)==(u32)(uptr)clip140[id140==13].desc)
        put(bank,off,(u32)(uptr)saved140);
    actor140=bank140=saved140=0;
}
static void entry140(void *a,unsigned slot,float blend,float start,float rate)
{
    release140(a);
    unsigned id=active_radiance_grip(a),idx=id==13;
    void *res=(void *)(uptr)word(a,0xf18);
    void *bank=res?(void *)(uptr)word(res,0x64):0;
    unsigned use=(id==10||id==13)&&(slot==230||slot==79)&&(start<3.f||start>=80.f)&&
        bank&&word(bank,0)==0x00544d4c&&u16(bank,6)>slot;
    u32 off=8+4*slot;
    void *d=use?(void *)(uptr)word(bank,off):0;
    void *t=d?(void *)(uptr)word(d,0):0;
    use=use&&t&&word(d,4)==22&&word(d,8)==272&&(start>=80.f||((slot==79)==(id==10)));
    __typeof__(clip140[0]) *c=clip140+idx;
    if(use){
        for(unsigned j=0;j<16;j++)c->desc[j]=word(d,j*4);
        c->desc[0]=(u32)(uptr)c->tracks;
        unsigned bone=0;
        for(unsigned i=0;i<22;i++){
            for(unsigned j=0;j<9;j++)c->tracks[i][j]=word(t,i*36+4*j);
            if(!i)continue;
            unsigned len=c->tracks[i][2],kind=c->tracks[i][0]&255;
            if(!c->tracks[i][3]||len!=(i==1||i==3?4352:2176)||kind!=(i==1||i==3?3:6)){use=0;break;}
            u32 *src=(u32 *)(uptr)c->tracks[i][3],*dst=c->data[i];
            for(unsigned j=0;j<len/4;j++)dst[j]=src[j];
            c->tracks[i][3]=(u32)(uptr)dst;
            if(i==1){
                if(id==13&&slot==230&&start<3.f)for(unsigned j=0;j<272;j++){
                    unsigned k=j>80?80:j;
                    ((float *)dst)[4*j]=path140[idx][k][0];
                    ((float *)dst)[4*j+2]=path140[idx][k][1];
                }
            }else if(i==3){
                for(unsigned j=0;j<64;j++){
                    float h=enhanced_sheathe_ease((float)j,0,6)*(1-enhanced_sheathe_ease((float)j,40,64));
                    float *y=(float *)(dst+4*j+1);
                    *y+=h*(hip140[idx][j][1]-*y);
                }
            }else{
                for(unsigned j=0;j<272;j++){
                    if(bone>=13&&j>=64)break;
                    unsigned long long v=(idx&&bone<13&&j>80)?tail313[bone][j>118?37:j-81]:bone<13?upper237[idx][bone][j>80?80:j]:body140[idx][bone][j];
                    dst[2*j]=(u32)v;dst[2*j+1]=(u32)(v>>32);
                }
                bone++;
            }
        }
    }
    reset312(a);
    if(use&&slot==230&&id==13){
        unsigned m=model312(a);
        for(unsigned i=0;i<3;i++){
            u32 *dst=(u32 *)(uptr)c->tracks[9+i][3];
            for(unsigned j=m?42:56;j<272;j++){
                unsigned long long q=grip313[m==178?0:m==95?1:2][i][(j>118?118:j)-42];
                dst[2*j]=(u32)q;dst[2*j+1]=(dst[2*j+1]&0xff000000u)|(u32)(q>>32);
            }
        }
    }
    actor140=use?a:0;id140=id;slot140=slot;
    /* Keep the entry descriptor live while sampled, then restore the original. */
    if(use)put(bank,off,(u32)(uptr)c->desc);
    original_layer(a,0,5000+slot,blend>0?0x81:0,blend>2?blend-2:0,start,rate);
    if(use){bank140=bank;saved140=d;}
    diag140[0]=id;diag140[1]=slot;diag140[2]=use;diag140[3]++;
}
static void pivot140(void *a,float *pose,float f,unsigned id)
{
    if(a!=actor140||id!=id140||slot140+0x500!=u16(a,MOTION))return;
    unsigned i=(unsigned)f;
    const float *x=wrist140[id==13][i],*y=x+4;
    float t=f-i,d=0,n=0,q[4],r[4];
    for(unsigned j=0;j<4;j++)d+=x[j]*y[j];
    for(unsigned j=0;j<4;j++){q[j]=(1-t)*x[j]+(d<0?-t:t)*y[j];n+=q[j]*q[j];}
    if(n<.0001f)return;
    n=att_sqrt(n);
    for(unsigned j=0;j<4;j++)q[j]/=n;
    attachment_multiply(q,pose+4,r);
    for(unsigned j=0;j<4;j++)pose[4+j]=r[j];
    /* Residual rotation relative to the F10 blade, before the palm constraint.
     * Keys spaced 10/3 motion frames apart. Do not alter the wrist or root. */
    if(f>10.f&&f<23.333333f){
        static const float fine[2][5][4]={{{-0.000000000f,0.000000000f,0.000000000f,1.000000000f},{-0.000990610f,0.013519335f,0.002622664f,0.999904679f},{0.002489958f,0.002800752f,-0.022145957f,0.999747724f},{0.003399984f,-0.001061541f,-0.000317879f,0.999993606f},{0.000000000f,0.000000000f,0.000000000f,1.000000000f}},{{-0.000000000f,0.000000000f,0.000000000f,1.000000000f},{0.008735292f,0.011087944f,0.005663257f,0.999884333f},{-0.003572426f,0.019185566f,-0.024866652f,0.999500276f},{0.003453963f,-0.001444468f,0.000328759f,0.999992938f},{0.000000000f,0.000000000f,0.000000000f,1.000000000f}}};
        float u=(f-10.f)*.3f;
        unsigned j=(unsigned)u;if(j>3)j=3;
        float t=u-j,h[4],len=0;
        const float *v=fine[id==13][j];
        for(unsigned k=0;k<4;k++){h[k]=v[k]+t*(v[k+4]-v[k]);len+=h[k]*h[k];}
        len=att_sqrt(len);
        for(unsigned k=0;k<4;k++)h[k]/=len;
        attachment_multiply(r,h,pose+4);
        for(unsigned k=0;k<4;k++)r[k]=pose[k+4];
    }
    /* Keep the same longitudinal grip, center the handle line at the palm. */
    float axis[3],z[3]={0,0,1},palm[3]={-5.8f,-2.9f,-.1f},along=0;
    attachment_rotate(r,z,axis);
    float k=enhanced_sheathe_ease(f,0,6);
    for(unsigned j=0;j<3;j++)along+=(pose[j]-palm[j])*axis[j];
    for(unsigned j=0;j<3;j++)pose[j]+=k*(palm[j]+along*axis[j]-pose[j]);
    diag140[4]++;
}

static void radiance_blade_turn(void *a,float *pose,u32 joint)
{
    float f=real(a,FRAME);
    if(joint!=12||!(f>0.f&&f<64.f))return;
    unsigned id=active_radiance_grip(a);
    if(id!=10&&id!=13)return;
    static const float corrections[2][65][4]={{
    {-0.220383207f,-0.086237459f,0.187625268f,0.953305356f},
    {-0.306667934f,0.057343118f,0.441920021f,0.841054838f},
    {-0.315102543f,0.079367952f,0.282030369f,0.902701494f},
    {-0.304371278f,-0.041132002f,0.100061803f,0.946389940f},
    {-0.188341173f,-0.175711512f,-0.020066422f,0.966048863f},
    {-0.012180389f,-0.209322926f,-0.080891334f,0.974418874f},
    {0.172654393f,-0.187835938f,-0.114609007f,0.960090046f},
    {0.343221595f,-0.122409466f,-0.053197914f,0.929722992f},
    {-0.227650421f,0.102628238f,-0.695879027f,0.673346204f},
    {-0.166501677f,0.088255329f,-0.640749834f,0.744263286f},
    {-0.103275110f,-0.018835989f,-0.515988214f,0.850138589f},
    {-0.008726529f,-0.179097153f,-0.435856006f,0.881973695f},
    {0.157910898f,-0.295666027f,-0.404907349f,0.850703114f},
    {0.328199775f,-0.383092702f,-0.351141699f,0.788812016f},
    {0.408842095f,-0.470082090f,-0.279489112f,0.730586618f},
    {0.501561931f,-0.505776809f,-0.217395150f,0.667356574f},
    {0.574963165f,-0.491206597f,-0.206408221f,0.620909884f},
    {0.681062504f,-0.397552924f,-0.246252569f,0.563440512f},
    {0.750282907f,-0.274207787f,-0.309725483f,0.515709001f},
    {0.775749685f,-0.152586405f,-0.398466214f,0.464924178f},
    {0.747330514f,-0.041217492f,-0.494953123f,0.441383765f},
    {0.679114103f,0.047541855f,-0.590009962f,0.434087609f},
    {0.602642345f,0.121635732f,-0.664415332f,0.424946138f},
    {0.538630953f,0.179095186f,-0.723359094f,0.393132588f},
    {0.495387604f,0.226919865f,-0.768583243f,0.335228721f},
    {0.479351763f,0.289185968f,-0.792677816f,0.241361229f},
    {0.492603969f,0.372712437f,-0.779340769f,0.105141499f},
    {0.516172376f,0.472232799f,-0.713769267f,-0.033101286f},
    {0.513988555f,0.570192590f,-0.627478284f,-0.130258125f},
    {0.479515980f,0.642789963f,-0.567941223f,-0.185278856f},
    {0.432847647f,0.702145085f,-0.522217867f,-0.216618775f},
    {0.392703046f,0.750128327f,-0.474729852f,-0.240256901f},
    {0.365759489f,0.784540259f,-0.437489910f,-0.243555246f},
    {0.327663172f,0.822031019f,-0.405861911f,-0.228424953f},
    {0.284481570f,0.855904660f,-0.385796166f,-0.194058671f},
    {0.232526961f,0.886795764f,-0.371118601f,-0.147632889f},
    {0.205495392f,0.906776872f,-0.353605650f,-0.102422613f},
    {0.185202995f,0.921738354f,-0.337221478f,-0.048784547f},
    {0.140049313f,0.933663767f,-0.328386285f,0.028646244f},
    {-0.047990374f,0.938343309f,-0.258382628f,0.224604487f},
    {-0.121716896f,0.881756991f,-0.174725607f,0.420904465f},
    {-0.101466095f,0.838120927f,-0.101068604f,0.526348820f},
    {-0.055953213f,0.774872792f,0.003078747f,0.629628394f},
    {-0.055593234f,0.737257791f,0.028629667f,0.672711442f},
    {-0.050192254f,0.696021759f,0.039470892f,0.715175850f},
    {-0.056183672f,0.648338780f,0.044509535f,0.757970397f},
    {-0.078506956f,0.601229693f,0.041174032f,0.794143698f},
    {-0.110468576f,0.561837084f,0.010444794f,0.819772341f},
    {-0.123047896f,0.524615331f,-0.023785992f,0.842064248f},
    {-0.128050855f,0.500635582f,-0.049463247f,0.854704850f},
    {-0.126268028f,0.478096038f,-0.078101121f,0.865667822f},
    {-0.118494437f,0.455891561f,-0.092529451f,0.877245834f},
    {-0.114039366f,0.425997209f,-0.098454315f,0.892092007f},
    {-0.108462751f,0.392483878f,-0.091206618f,0.908775874f},
    {-0.106913030f,0.360875595f,-0.086721529f,0.922397846f},
    {-0.112226179f,0.332654835f,-0.077003527f,0.933175494f},
    {-0.121965889f,0.312384271f,-0.074554661f,0.939138963f},
    {-0.132993093f,0.289916233f,-0.077555861f,0.944588007f},
    {-0.143203919f,0.270807722f,-0.087043446f,0.947934204f},
    {-0.153916511f,0.252964843f,-0.102463274f,0.949641918f},
    {-0.162518645f,0.242785486f,-0.115252659f,0.949399664f},
    {-0.168026359f,0.235058963f,-0.134579887f,0.947841063f},
    {-0.168520764f,0.234325331f,-0.150926381f,0.945470052f},
    {-0.167681813f,0.231737586f,-0.164537968f,0.943985041f},
    {-0.165921032f,0.240763593f,-0.177554212f,0.939668881f}
},
{
    {-0.220223112f,-0.085238761f,0.188327047f,0.953293794f},
    {-0.175781135f,0.045057830f,0.277340499f,0.943479217f},
    {-0.190650150f,0.331500204f,0.199995400f,0.902087565f},
    {-0.192457019f,0.489931526f,-0.092408361f,0.845214819f},
    {-0.198798077f,0.370060535f,-0.118671250f,0.899695315f},
    {-0.230737164f,0.127558690f,-0.132616031f,0.955459120f},
    {-0.056964023f,0.018587996f,-0.217036293f,0.974322757f},
    {0.244951718f,-0.015842620f,-0.155295416f,0.956886096f},
    {0.455421583f,-0.058918423f,0.064822390f,0.885955901f},
    {0.511467487f,-0.105571954f,0.240114377f,0.818291304f},
    {0.432668350f,-0.176246559f,0.298555967f,0.832225681f},
    {0.186772849f,-0.373625343f,0.239617914f,0.876415005f},
    {-0.037184209f,-0.659661781f,-0.044457841f,0.749324475f},
    {-0.211056193f,-0.826958202f,-0.288048910f,0.434307772f},
    {-0.118078123f,-0.700738932f,-0.499288522f,0.495715118f},
    {0.239530049f,-0.520235421f,-0.548702790f,0.609020287f},
    {0.449374408f,-0.466493388f,-0.478373082f,0.592963536f},
    {0.609989888f,-0.380843556f,-0.360673001f,0.593957497f},
    {0.724227503f,-0.287643160f,-0.324980514f,0.535857819f},
    {0.769604439f,-0.205053724f,-0.391293267f,0.461033140f},
    {0.756935025f,-0.099681046f,-0.488336504f,0.422658865f},
    {0.697905848f,0.000110118f,-0.577667257f,0.423353228f},
    {0.629232317f,0.091258529f,-0.640809176f,0.430235020f},
    {0.577823133f,0.161436195f,-0.684466851f,0.414202742f},
    {0.555605025f,0.200507825f,-0.695196741f,0.409635400f},
    {0.565718578f,0.249727174f,-0.704598720f,0.348050964f},
    {0.610431926f,0.312238510f,-0.689446167f,0.233546482f},
    {0.668070900f,0.386013431f,-0.628787972f,0.096439560f},
    {0.698245472f,0.462914306f,-0.545919285f,-0.011650759f},
    {0.691377995f,0.531282254f,-0.483936526f,-0.074438389f},
    {0.670877983f,0.592502253f,-0.432165723f,-0.109984544f},
    {0.653197850f,0.644151050f,-0.374364644f,-0.135104061f},
    {0.645100896f,0.681063755f,-0.319458006f,-0.133953640f},
    {0.623074241f,0.724876320f,-0.266697611f,-0.123309349f},
    {0.588254362f,0.772785019f,-0.218412750f,-0.095162970f},
    {0.532446735f,0.825249730f,-0.175582813f,-0.068073733f},
    {0.488236669f,0.861336536f,-0.134325063f,-0.041001283f},
    {0.446484698f,0.888964223f,-0.101113794f,-0.013039356f},
    {0.388885910f,0.917808595f,-0.077212567f,0.020817100f},
    {0.323150131f,0.942664978f,-0.060229628f,0.057698562f},
    {0.273747155f,0.956015824f,-0.050687090f,0.092342071f},
    {0.244500481f,0.960170402f,-0.038328911f,0.129704310f},
    {0.240055813f,0.954960248f,-0.035762964f,0.170719481f},
    {0.222848156f,0.950659747f,-0.030379947f,0.213686225f},
    {0.219221429f,0.939266846f,-0.030172335f,0.262315435f},
    {0.219193495f,0.922379314f,-0.036821602f,0.315934776f},
    {0.206497678f,0.905939707f,-0.045935528f,0.366772250f},
    {0.177843497f,0.888254224f,-0.061281094f,0.419071297f},
    {0.081963981f,0.860985723f,-0.125140981f,0.486132931f},
    {0.060492733f,0.809620788f,-0.130279178f,0.569106444f},
    {0.058796222f,0.745044838f,-0.123708603f,0.652799644f},
    {0.030257637f,0.674486787f,-0.155837422f,0.721017856f},
    {0.008876274f,0.584018752f,-0.146839226f,0.798299161f},
    {-0.015337967f,0.475611096f,-0.103231052f,0.873442718f},
    {-0.035065811f,0.372283419f,-0.084955241f,0.923557281f},
    {-0.048090075f,0.297550255f,-0.067074680f,0.951132051f},
    {-0.052700991f,0.244108680f,-0.057145580f,0.966627095f},
    {-0.053783238f,0.213357398f,-0.052642603f,0.974071219f},
    {-0.048131233f,0.199278301f,-0.047682346f,0.977598045f},
    {-0.043084565f,0.193622190f,-0.047786278f,0.978964064f},
    {-0.034779355f,0.191718860f,-0.047276627f,0.979693419f},
    {-0.025577003f,0.189790379f,-0.050317894f,0.980200764f},
    {-0.019690729f,0.197019293f,-0.052233911f,0.978809119f},
    {-0.012712102f,0.202764319f,-0.053132547f,0.977702391f},
    {-0.010387140f,0.211188304f,-0.056388954f,0.975762212f}
}};
    unsigned i=(unsigned)f;
    const float *v=corrections[id==13][i],*w=corrections[id==13][i+1];
    float mix=f-(float)i,q[4],length=0.f;
    float gain=enhanced_sheathe_ease(f,0.f,6.f)*(1.f-enhanced_sheathe_ease(f,52.f,64.f));
    float sign=(f<6.f||f>=52.f)&&v[3]<0.f?-1.f:1.f;
    for(unsigned j=0;j<4;j++){
        q[j]=sign*gain*(v[j]+mix*(w[j]-v[j]))+(j==3?1.f-gain:0.f);
        length+=q[j]*q[j];
    }
    if(length<.0001f)return;
    float out[4];
    length=att_sqrt(length);
    for(unsigned j=0;j<4;j++)q[j]/=length;
    attachment_multiply(pose+4,q,out);
    for(unsigned j=0;j<4;j++)pose[4+j]=out[j];
    pivot140(a,pose,f,id);
}
static void enhanced_sheathe_insert(void *a,float *pose,u32 *joint,unsigned closed)
{
    float frame=real(a,FRAME);
    unsigned enhanced=u16(a,MOTION)==0x500+ENHANCED_SHEATHE_SLOT;
    static struct { void *owner; unsigned area,model,enhanced,sample; float gap; } insert;
    if(frame<52.f){insert.owner=0;return;}
    float seated[12];u32 parent;
    if(!seat_special_sheathe(a,seated,&parent))return;
    if(closed||frame>=80.f){
        for(unsigned i=0;i<12;++i)pose[i]=seated[i];
        *joint=parent;
        return;
    }
    const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
    float rel[7],origin[3],grip[4],axis[3],forward[]={0,0,1};
    if(!attachment_relative_pose(matrix(a,parent),matrix(a,*joint),rel))return;
    attachment_rotate(rel+3,pose,origin);
    attachment_multiply(rel+3,pose+4,grip);
    attachment_rotate(seated+4,forward,axis);
    float axial=0,dot=0,norm=0;
    for(unsigned i=0;i<3;++i){
        origin[i]+=rel[i];
        axial+=(origin[i]-seated[i])*axis[i];
    }
    for(unsigned i=0;i<4;++i)dot+=grip[i]*seated[4+i];
    /* Do not follow the animated hand through the stop and back out.
     * Use the observed extension just before the final slide. */
    if(frame<62.f&&axial<0.f){
        insert.owner=a;insert.area=byte(a,AREA);insert.model=word(a,0x23a0);
        insert.enhanced=enhanced;insert.sample=sample_sequence;insert.gap=axial;
    }
    float align=enhanced_sheathe_ease(frame,52.f,64.f);
    float guide=enhanced_sheathe_ease(frame,52.f,64.f);
    float slide=1.f-enhanced_sheathe_ease(frame,64.f,80.f);
    if(frame>=62.f&&insert.owner==a&&insert.area==byte(a,AREA)&&
       insert.model==word(a,0x23a0)&&insert.enhanced==enhanced&&sample_sequence-insert.sample<60u)
        axial=insert.gap;
    if(axial>0.f)axial=0.f;
    for(unsigned i=0;i<3;++i)
        pose[i]=origin[i]+guide*(seated[i]+axis[i]*axial*slide-origin[i]);
    for(unsigned i=0;i<4;++i){
        pose[4+i]=grip[i]+align*((dot<0?-1.f:1.f)*seated[4+i]-grip[i]);
        norm+=pose[4+i]*pose[4+i];
    }
    if(norm>.00001f){
        float inv=1.f/att_sqrt(norm);
        for(unsigned i=4;i<8;++i)pose[i]*=inv;
    }
    *joint=parent;
}
#endif
static void release_wrist_offset(void *a,float *pose,const float *local,float amount)
{
    const float *hand=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,12);
    if(!hand)return;
    const float *root=(const float *)((uptr)a+0xb0);
    float direction[3],axis[3];
    for(unsigned i=0;i<3;++i)
        direction[i]=local[0]*root[i]+local[1]*root[4+i]+local[2]*root[8+i];
    for(unsigned i=0;i<3;++i){
        const float *basis=hand+4*i;
        float length=att_sqrt(basis[0]*basis[0]+basis[1]*basis[1]+basis[2]*basis[2]);
        if(!(length>.01f))return;
        axis[i]=(basis[0]*direction[0]+basis[1]*direction[1]+basis[2]*direction[2])/length;
    }
    float length=att_sqrt(axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2]);
    if(!(length>.01f))return;
    float scale=amount/length;
    float correction[4]={axis[0]*scale,axis[1]*scale,axis[2]*scale,1},rotation[4];
    attachment_multiply(correction,pose+4,rotation);
    float norm=att_sqrt(1.f+amount*amount);
    for(unsigned i=0;i<4;++i)pose[4+i]=rotation[i]/norm;
}
/* Retain the hand position. Redistribute wrist rotation between the
 * authored hit windows and return to the authored grip before each strike. */
static void release_wrist_pose(void *a,float *pose)
{
    float frame=real(a,FRAME);
    if(frame>33.f&&frame<37.f){
        static const float axis[]={-.36f,.89f,.28f};
        float t=frame<34.7f?(frame-33.f)/1.7f:(37.f-frame)/2.3f;
        release_wrist_offset(a,pose,axis,.04366f*t*t*(3.f-2.f*t));
    }else if(frame>73.5f&&frame<80.5f){
        static const float axis[]={.48f,-.86f,.15f};
        /* Tangent of half the angle, keyed once per frame from F73.5. */
        static const float correction[]={0,.02968f,.06554f,.03055f,-.01746f,.00873f,.00873f,0};
        float position=frame-73.5f;
        unsigned i=(unsigned)position;
        float t=position-i;
        float amount=correction[i]+(correction[i+1]-correction[i])*t*t*(3.f-2.f*t);
        release_wrist_offset(a,pose,axis,amount);
    }
}
/* MOT295 releases the hand constraint at F120 and closes at F140.
 * Begin the visual alignment at F118, then seat along the blade axis. */
static unsigned blend_blade_to_back(void *a,unsigned hand,float *pose,u32 *joint,u32 *closed,
                                    const float *rest,float start,float align,float finish)
{
    float frame=real(a,FRAME);
    if(!(frame>=start&&frame<finish))return 0;
    if(!(rest[8]>.01f&&rest[9]>.01f&&rest[10]>.01f))return 0;
    float aligned[3];
    const float axis[3]={0,0,-18.f};
    attachment_rotate(rest+4,axis,aligned);
    float t=1,depth=0;
    if(frame<align){
        if(!hand)return 0;
        const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
        float relative[7],point[3],rotation[4];
        if(!attachment_relative_pose(matrix(a,2),matrix(a,12),relative))return 0;
        attachment_rotate(relative+3,pose,point);
        attachment_multiply(relative+3,pose+4,rotation);
        for(unsigned i=0;i<3;++i)pose[i]=relative[i]+point[i];
        for(unsigned i=0;i<4;++i)pose[4+i]=rotation[i];
        t=(frame-start)/(align-start);
        t=t*t*(3-2*t);
        depth=align==finish?0.f:1.f;
    }else{
        for(unsigned i=0;i<12;++i)pose[i]=rest[i];
        float insert=(frame-align)/(finish-align);
        depth=1-insert*insert*(3-2*insert);
    }
    float slide=t;
    if(align==finish){
        slide=(frame-finish+10.f)*.1f;
        if(slide<0.f)slide=0.f;
        slide=slide*slide*(3.f-2.f*slide);
    }
    for(unsigned i=0;i<3;++i)pose[i]+=slide*(rest[i]+depth*aligned[i]-pose[i]);
    if(t<1){
        float dot=0,length=0;
        for(unsigned i=0;i<4;++i)dot+=pose[4+i]*rest[4+i];
        for(unsigned i=0;i<4;++i){
            pose[4+i]=pose[4+i]*(1-t)+(dot<0?-t:t)*rest[4+i];
            length+=pose[4+i]*pose[4+i];
        }
        if(!(length>.00001f))return 0;
        float norm=att_sqrt(length);
        for(unsigned i=0;i<4;++i)pose[4+i]/=norm;
        for(unsigned i=8;i<11;++i)pose[i]+=t*(rest[i]-pose[i]);
    }
    *joint=2;*closed=0;
    return 1;
}

static unsigned release_blade_seating(void *a,void *blade,unsigned hand,float *pose,u32 *joint,u32 *closed)
{
    float frame=real(a,FRAME);
    if(frame<W_RELEASE_SEAT_START)return 0;
    const float *rest=0;
    if(back_rest[0].owner==a&&back_rest[0].epoch==byte(a,AREA)&&
       back_rest[0].model==(u32)(uptr)blade)rest=back_rest[0].pose;
    const void *scabbard=(const void *)(uptr)word(a,0x23a4);
    if(!rest&&scabbard&&word(scabbard,0x13cc)==2)
        rest=(const float *)((uptr)scabbard+0x40);
    if(!rest)return 0;
    if(frame>=W_RELEASE_SHEATHE_FRAME){
        for(unsigned i=0;i<12;++i)pose[i]=rest[i];
        *joint=2;*closed=1;
        return 1;
    }
    return blend_blade_to_back(a,hand,pose,joint,closed,rest,
                               W_RELEASE_SEAT_START,W_RELEASE_SEAT_ALIGN,W_RELEASE_SHEATHE_FRAME);
}
#endif
#if ML_ASCENDANCE_PROTOTYPE
/* The pursuit donor places the blade on joint 12. Let the native idle
 * socket carry the outgoing world-space blade before it takes full weight. */
static struct {
    void *owner,*blade;
    unsigned area,started,socket_motion,start_heading;
    float grip_progress,yaw_lag;
    unsigned last_heading,rear_turn;
    float initial[7],last;
} pursuit_idle_grip;
static unsigned step_round_grip_offsets(void *a,float *yaw,float *pitch);
/* Preserve the corrected blade pose in joint 12 space at the end of the
 * joint 8 phase. Native placement selects joint 12 at roundslash F53. */
static struct {
    void *actor,*blade;
    unsigned area;
    float frame,position[3],rotation[4];
} step_round_transfer;

static unsigned step_round_receive(void *a,void *blade,float f,unsigned posed,
                                   float *pose,u32 *joint,u32 *closed)
{
    if(step_round_transfer.actor!=a||step_round_transfer.blade!=blade||
       step_round_transfer.area!=byte(a,AREA)||f<53||f>=step_round_transfer.frame+13||
       word(blade,0x13cc)!=12||word(blade,0x13d4)!=0)return posed;
    if(posed&&(*joint!=12||*closed))return posed;
    if(!posed)for(unsigned i=0;i<12;++i)pose[i]=real(blade,0x40+i*4);
    float t=(f-step_round_transfer.frame)/10;
    if(t>1)t=1;
    t=t*t*(3-2*t);
    /* Resolve the larger angular offset over the remaining recovery. */
    float r=(f-step_round_transfer.frame)/13;
    float rotation_weight=r*r*(3-2*r);
    float dot=0,n=0,q[4];
    for(unsigned i=0;i<4;++i)dot+=step_round_transfer.rotation[i]*pose[4+i];
    for(unsigned i=0;i<4;++i){
        q[i]=(1-rotation_weight)*step_round_transfer.rotation[i]+(dot<0?-rotation_weight:rotation_weight)*pose[4+i];
        n+=q[i]*q[i];
    }
    if(!(n>.00001f))return posed;
    n=att_sqrt(n);
    for(unsigned i=0;i<4;++i)pose[4+i]=q[i]/n;
    for(unsigned i=0;i<3;++i)pose[i]=(1-t)*step_round_transfer.position[i]+t*pose[i];
    *joint=12;*closed=0;
    return 1;
}
/* Apply yaw and elevation around the native grip origin. */
static unsigned step_round_grip(void *a,void *blade,unsigned posed,float *pose,u32 *joint,u32 *closed)
{
    float yaw,pitch;
    if(!step_round_grip_offsets(a,&yaw,&pitch))return posed;
    float f=real(a,FRAME);
    unsigned round=u16(a,MOTION)==0x57f;
    if(!round||f<50)step_round_transfer.actor=0;
    if(round&&f>=53)return step_round_receive(a,blade,f,posed,pose,joint,closed);
    if(!posed){
        if(word(blade,0x13cc)!=8||word(blade,0x13d4)!=1)return 0;
        *joint=8;*closed=0;
        for(unsigned i=0;i<12;++i)pose[i]=real(blade,0x40+i*4);
    }
    if((*joint!=8 && !(u16(a,MOTION)==0x500+224 && *joint==12))||*closed)return posed;
    const float *m=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,*joint);
    if(!m)return posed;
    float length=att_sqrt(m[1]*m[1]+m[5]*m[5]+m[9]*m[9]);
    if(!(length>.001f))return posed;
    float up[3]={m[1]/length,m[5]/length,m[9]/length};
    float offset[4]={up[0]*yaw,up[1]*yaw,up[2]*yaw,1},q[4];
    attachment_multiply(offset,pose+4,q);
    float n=att_sqrt(1+yaw*yaw);
    for(unsigned i=0;i<4;++i)pose[4+i]=q[i]/n;
    const float blade_axis[3]={0,0,1};
    float forward[3];
    attachment_rotate(pose+4,blade_axis,forward);
    float axis[3]={forward[1]*up[2]-forward[2]*up[1],
                   forward[2]*up[0]-forward[0]*up[2],
                   forward[0]*up[1]-forward[1]*up[0]};
    float horizontal=att_sqrt(axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2]);
    if(horizontal>.001f){
        for(unsigned i=0;i<3;++i)offset[i]=axis[i]*pitch/horizontal;
        attachment_multiply(offset,pose+4,q);
        n=att_sqrt(1+pitch*pitch);
        for(unsigned i=0;i<4;++i)pose[4+i]=q[i]/n;
    }
    if(round&&f>=50&&*joint==8){
        const float *dest=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,12);
        float relative[7],offset_position[3];
        if(attachment_relative_pose(dest,m,relative)){
            attachment_rotate(relative+3,pose,offset_position);
            for(unsigned i=0;i<3;++i)step_round_transfer.position[i]=relative[i]+offset_position[i];
            attachment_multiply(relative+3,pose+4,step_round_transfer.rotation);
            step_round_transfer.actor=a;step_round_transfer.blade=blade;
            step_round_transfer.area=byte(a,AREA);step_round_transfer.frame=f;
        }
    }
    return 1;
}
static unsigned pursuit_grip_return(void *a,void *o,unsigned motion,unsigned posed,
                                    float *pose,u32 *joint,u32 *closed)
{
    float f=real(a,FRAME);
    unsigned flash=motion==0x500+RADIANCE_FLASH_SLOT&&f>=RADIANCE_FLASH_FRAMES-4;
    if(flash||(motion==0x500+PURSUIT_SECOND_SLOT&&f>=30)||
       (motion==0x500+PURSUIT_FIRST_SLOT&&f>=PURSUIT_FIRST_BRANCH)){
        pursuit_idle_grip.owner=a;pursuit_idle_grip.blade=o;
        pursuit_idle_grip.area=byte(a,AREA);pursuit_idle_grip.started=0;
        return posed;
    }
    unsigned walk=motion==0x504;
    if((motion!=0x501&&!walk)||!(f>=0&&f<(walk?(pursuit_idle_grip.rear_turn?29:12):8))||pursuit_idle_grip.owner!=a||
       pursuit_idle_grip.blade!=o||pursuit_idle_grip.area!=byte(a,AREA)||
       (pursuit_idle_grip.started&&pursuit_idle_grip.socket_motion==motion&&f<pursuit_idle_grip.last)){
        pursuit_idle_grip.owner=0;return posed;
    }
    if(!posed){
        *joint=word(o,0x13cc);*closed=word(o,0x13d4)==2;
        for(unsigned i=0;i<12;++i)pose[i]=real(o,0x40+4*i);
    }
    if(!pursuit_idle_grip.started||pursuit_idle_grip.socket_motion!=motion){
        if(f>1||*joint>=255){
            pursuit_idle_grip.owner=0;return posed;
        }
        const float *before=(const float *)((uptr)o+0xb0);
        const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,*joint);
        if(!attachment_relative_pose(parent,before,pursuit_idle_grip.initial)){
            pursuit_idle_grip.owner=0;return posed;
        }
        pursuit_idle_grip.started=1;pursuit_idle_grip.socket_motion=motion;
        pursuit_idle_grip.start_heading=pursuit_idle_grip.last_heading=u16(a,HEADING);
        pursuit_idle_grip.grip_progress=0;pursuit_idle_grip.yaw_lag=0;pursuit_idle_grip.rear_turn=0;
    }
    float progress=f;
    if(walk){
        /* Native lateral locomotion turns the body while holding pose F0.
         * Count that motion towards the handoff even before the gait advances. */
        int delta=((u16(a,HEADING)-pursuit_idle_grip.start_heading+32768u)&65535u)-32768;
        /* On the left turn the blade crosses the body just before yaw settles.
         * Finish the socket blend earlier to carry it through the first step. */
        unsigned yaw=u16(a,HEADING);
        int step=(int)((yaw-pursuit_idle_grip.last_heading+32768u)&65535u)-32768;
        if(delta>18204||delta< -18204)pursuit_idle_grip.rear_turn=1;
        if(pursuit_idle_grip.rear_turn&&(step||f!=pursuit_idle_grip.last)){
            /* Follow the final turn around the grip and settle as the feet
             * straighten. Ignore teleports and large heading corrections. */
            if(step>3072||step< -3072)pursuit_idle_grip.yaw_lag=0;
            else pursuit_idle_grip.yaw_lag=.60f*(pursuit_idle_grip.yaw_lag-step);
        }
        pursuit_idle_grip.last_heading=yaw;
        unsigned left=delta>0;
        float turn=w_scale_integer((unsigned)(left?delta:-delta),1.f/16384.f);if(turn>1)turn=1;
        progress=left?(f+3*turn)/(1+.2f*turn):(f+4*turn)/(1+turn);
        if(progress<pursuit_idle_grip.grip_progress)progress=pursuit_idle_grip.grip_progress;
        pursuit_idle_grip.grip_progress=progress;
    }
    pursuit_idle_grip.last=f;
    float t=progress/8;if(t>1)t=1;t=t*t*(3-2*t);
    const float *src=pursuit_idle_grip.initial;
    for(unsigned i=0;i<3;++i)pose[i]=src[i]+t*(pose[i]-src[i]);
    float dot=0,len=0;
    for(unsigned i=0;i<4;++i)dot+=src[3+i]*pose[4+i];
    for(unsigned i=0;i<4;++i){
        pose[4+i]=(1-t)*src[3+i]+(dot<0?-t:t)*pose[4+i];
        len+=pose[4+i]*pose[4+i];
    }
    len=att_sqrt(len);for(unsigned i=4;i<8;++i)pose[i]/=len;
    if(walk&&pursuit_idle_grip.rear_turn){
        const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,*joint);
        if(parent){
            int traveled=(int)((u16(a,HEADING)-pursuit_idle_grip.start_heading+32768u)&65535u)-32768;
            if(traveled<0)traveled=-traveled;
            float w=((float)traveled-18204.f)/7282.f;
            if(w<0)w=0;if(w>1)w=1;
            float half=pursuit_idle_grip.yaw_lag*.0000479369f*w*w*(3-2*w);
            float axis_len=att_sqrt(parent[1]*parent[1]+parent[5]*parent[5]+parent[9]*parent[9]);
            if(axis_len>.001f){
                float scale=half/axis_len;
                float yaw_q[4]={parent[1]*scale,parent[5]*scale,parent[9]*scale,1};
                float dest[4];attachment_multiply(yaw_q,pose+4,dest);
                float norm=att_sqrt(1+half*half);
                for(unsigned i=0;i<4;++i)pose[4+i]=dest[i]/norm;
            }
        }
    }
    return 1;
}
#endif
static unsigned holster_pose(void *a,void *o,unsigned ix,unsigned prior,float *out,u32 *joint,u32 *closed)
{
    float f=real(a,FRAME);
    const float start=34,finish=68;
    if(u16(a,MOTION)!=0x5f6||!(f>=start&&f<90)){
        holster[ix].object=0;return 0;
    }
    unsigned rest=back_rest[1].owner==a&&back_rest[1].epoch==byte(a,AREA)&&
        back_rest[1].model==word(a,0x23a4);
    *joint=word(o,0x13cc);*closed=1;
    if(*joint>=255)return 0;
    if(!holster[ix].object&&prior&&f<start+5){
        if(!equipment_joint_pose(a,o,*joint,holster[ix].pose))return 0;
        holster[ix].object=o;holster[ix].owner=a;holster[ix].epoch=byte(a,AREA);holster[ix].last=f;
    }
    unsigned active=holster[ix].object==o&&holster[ix].owner==a&&holster[ix].epoch==byte(a,AREA);
    if(!active||holster[ix].last>f)return 0;
    holster[ix].last=f;
    float t=(f-start)/(finish-start);if(t>1)t=1;t=t*t*(3-2*t);float *v=holster[ix].pose;
    for(unsigned i=0;i<12;++i)out[i]=rest?back_rest[1].pose[i]:real(o,0x40+i*4);
    for(unsigned i=0;i<3;++i)out[i]=v[i]+t*(out[i]-v[i]);
    float dot=0,n=0;for(unsigned i=0;i<4;++i)dot+=v[3+i]*out[4+i];
    for(unsigned i=0;i<4;++i){out[4+i]=v[3+i]*(1-t)+(dot<0?-t:t)*out[4+i];n+=out[4+i]*out[4+i];}
    if(!(n>.001f))return 0;n=att_sqrt(n);for(unsigned i=0;i<4;++i)out[4+i]/=n;
    return 1;
}
#if ML_WILDS_MOVES
static struct {void *actor,*object;unsigned motion,epoch;float pose[7],start[7];unsigned blend;} handoff;
static void blend_entry_grip(void *a,void *o,unsigned motion,float *pose)
{
    float frame=real(a,FRAME);
    unsigned valid=handoff.actor==a&&handoff.object==o&&handoff.epoch==byte(a,AREA);
    unsigned duration=motion==0x500+219?10:8,release=motion==0x500+250,dividing=0;
#if ML_ASCENDANCE_PROTOTYPE
    dividing=dividing_slot(motion-0x500);
    if(dividing)duration=10;
#endif
    unsigned focus_cut=motion==0x500+215;
    if(focus_cut)duration=4;
    if(motion==0x500+218)duration=6;
    if(!valid||motion!=handoff.motion){
        /* Keep the outgoing grip when the move changes the hand-local weapon track. */
        unsigned charged_round=valid&&(motion==0x500+218||motion==0x500+219)&&
            (handoff.motion==0x500+210||handoff.motion==0x500+211||handoff.motion==0x500+217);
        handoff.blend=(release||charged_round||(focus_cut&&valid&&handoff.motion==0x500+251)||(motion>=0x554&&motion<=0x557)||dividing)&&frame<duration;
        if(handoff.blend){
            if(valid)for(unsigned i=0;i<7;++i)handoff.start[i]=handoff.pose[i];
            else handoff.blend=equipment_joint_pose(a,o,12,handoff.start);
        }
    }
    if(handoff.blend&&frame>=0&&frame<duration){
        float t=frame/duration;t=t*t*(3-2*t);
        for(unsigned i=0;i<3;++i)pose[i]=handoff.start[i]+(pose[i]-handoff.start[i])*t;
        float dot=0,n=0;
        for(unsigned i=0;i<4;++i)dot+=handoff.start[3+i]*pose[4+i];
        for(unsigned i=0;i<4;++i){
            pose[4+i]=handoff.start[3+i]*(1-t)+pose[4+i]*(dot<0?-t:t);
            n+=pose[4+i]*pose[4+i];
        }
        n=att_sqrt(n);if(n>0)for(unsigned i=0;i<4;++i)pose[4+i]/=n;
    }else handoff.blend=0;
    for(unsigned i=0;i<7;++i)handoff.pose[i]=pose[i+(i>=3)];
    handoff.actor=a;handoff.object=o;handoff.epoch=byte(a,AREA);handoff.motion=motion;
}

/* The release ends while the right hand is still raised. Carry its local
 * grip through the body blend, then hand it back to GU's drawn socket. */
enum { VALOR_RELEASE_BODY_BLEND=18, VALOR_RELEASE_GRIP_HOLD=10, VALOR_RELEASE_GRIP_END=22 };
static struct {
    void *actor,*blade;
    unsigned area,motion;
    float last,elapsed,pose[12];
} valor_release_grip;
static unsigned valor_release_grip_return(void *a,void *blade,unsigned motion,unsigned posed,
                                           float *pose,u32 *joint,u32 *closed)
{
    float frame=real(a,FRAME);
    if(motion==0x500+250&&frame>=W_DRAWN_RELEASE_END-5&&frame<W_DRAWN_RELEASE_END+2&&
       posed&&*joint==12&&!*closed){
        valor_release_grip.actor=a;valor_release_grip.blade=blade;
        valor_release_grip.area=byte(a,AREA);valor_release_grip.motion=motion;
        valor_release_grip.last=frame;valor_release_grip.elapsed=0;
        for(unsigned i=0;i<12;++i)valor_release_grip.pose[i]=pose[i];
        return posed;
    }
    if(valor_release_grip.actor!=a||valor_release_grip.blade!=blade)return posed;
    unsigned state=u16(a,STATE);
    if(valor_release_grip.area!=byte(a,AREA)||!(byte(a,DRAWN)&1)||
       (state!=1&&state!=2)||u16(a,ACTION)>5||!(frame>=0&&frame<10000)){
        valor_release_grip.actor=0;return posed;
    }
    float elapsed=valor_release_grip.elapsed;
    if(motion!=valor_release_grip.motion||frame<valor_release_grip.last)elapsed+=frame;
    else elapsed+=frame-valor_release_grip.last;
    valor_release_grip.motion=motion;valor_release_grip.last=frame;valor_release_grip.elapsed=elapsed;
    if(elapsed>=VALOR_RELEASE_GRIP_END){
        valor_release_grip.actor=0;return posed;
    }
    const float *grip=valor_release_grip.pose;
    if(elapsed<=VALOR_RELEASE_GRIP_HOLD){
        for(unsigned i=0;i<12;++i)pose[i]=grip[i];
    }else{
        if(!posed){
            *joint=word(blade,0x13cc);*closed=word(blade,0x13d4)==2;
            for(unsigned i=0;i<12;++i)pose[i]=real(blade,0x40+4*i);
        }
        if(*closed||*joint>=255){valor_release_grip.actor=0;return posed;}
        if(*joint!=12){
            const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
            float relative[7],point[3],rotation[4];
            if(!attachment_relative_pose(matrix(a,12),matrix(a,*joint),relative))return posed;
            attachment_rotate(relative+3,pose,point);
            attachment_multiply(relative+3,pose+4,rotation);
            for(unsigned i=0;i<3;++i)pose[i]=relative[i]+point[i];
            for(unsigned i=0;i<4;++i)pose[4+i]=rotation[i];
        }
        float t=(elapsed-VALOR_RELEASE_GRIP_HOLD)/(VALOR_RELEASE_GRIP_END-VALOR_RELEASE_GRIP_HOLD);
        t=t*t*(3-2*t);
        float dot=0,n=0;
        for(unsigned i=4;i<8;++i)dot+=grip[i]*pose[i];
        for(unsigned i=4;i<8;++i){
            pose[i]=(1-t)*grip[i]+(dot<0?-t:t)*pose[i];
            n+=pose[i]*pose[i];
        }
        if(!(n>.00001f))return posed;
        n=att_sqrt(n);
        for(unsigned i=4;i<8;++i)pose[i]/=n;
        for(unsigned i=0;i<3;++i)pose[i]=grip[i]+t*(pose[i]-grip[i]);
        for(unsigned i=8;i<11;++i)pose[i]=grip[i]+t*(pose[i]-grip[i]);
    }
    *joint=12;*closed=0;return 1;
}
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
static unsigned world_valor_sheathe_grip(void *a);
static unsigned world_valor_item_action(void *a);
static struct {
    void *actor,*blade;
    unsigned area,joint,palm_valid;
    float pose[12],palm[12];
} valor_evade_hand;

static struct {
    void *actor,*object;
    unsigned area,motion,joint,sample,blending;
    float first_frame,last_frame,start[7];
} equipment_handoff[2];

static unsigned equipment_handoff_pose(void *a,void *object,unsigned ix,unsigned motion,
                                       unsigned posed,float *pose,u32 *joint,u32 *closed)
{
    __typeof__(equipment_handoff[0]) *bridge=equipment_handoff+ix;
    unsigned area=byte(a,AREA),native_joint=word(object,0x13cc);
    unsigned target=posed?*joint:native_joint;
    unsigned valid=bridge->actor==a&&bridge->object==object&&bridge->area==area&&
        sample_sequence-bridge->sample<=10;
    unsigned changed=valid&&(bridge->motion!=motion||bridge->joint!=target);
    float frame=real(a,FRAME);
    if(!valid||changed||frame<bridge->last_frame){
        unsigned in_double=double_draw_slot(motion-0x500);
        unsigned was_double=double_draw_slot(bridge->motion-0x500);
        unsigned action=u16(a,ACTION);
        unsigned roll=motion<0x100&&u16(a,STATE)==1&&(action==6||action==13||action==14);
        /* The incoming clip already animates the gripping hand. Carrying the
         * previous world-space blade pose here makes the hilt slide out of it. */
        unsigned valor_double=changed&&hunter_style(a)==5&&
            ((ix==1&&in_double)||(was_double&&
                (motion==0x5c0||motion==0x568||motion==0x501||roll)));
        /* Carry the last left-hand pose into the native back mount on Iai draws.
         * Resolve in the destination socket so the turning torso stays attached. */
        unsigned iai_transfer=ix==1&&changed&&(motion==0x500+238||motion==0x500+239||
            motion==0x500+240||motion==0x500+241||motion==0x500+245)&&bridge->motion==motion&&
            bridge->joint==8&&target==2;
        bridge->first_frame=frame;
        /* Keep the evaluated pose on the switching frame, expressed in the new socket. */
        /* Carry only the scabbard through the dash stop and the pickup
         * at the beginning of the final sheathing clip. Do not float
         * the hilt away from the incoming hand. */
        unsigned stop=ix==1&&changed&&posed&&target==2&&frame<4.f&&
            motion==0x500+PURSUIT_BRAKE_SLOT&&bridge->motion==0x500+PURSUIT_RUN_SLOT;
        unsigned pickup=ix==1&&changed&&posed&&target==8&&frame<4.f&&
            motion==0x500+41&&bridge->motion==0x500+40&&bridge->joint==2;
        bridge->blending=(stop||pickup||((valor_double||iai_transfer)&&bridge->joint!=target))&&target<255&&
            equipment_joint_pose(a,object,target,bridge->start);
    }
    float previous_frame=bridge->last_frame;
    bridge->actor=a;bridge->object=object;bridge->area=area;bridge->motion=motion;
    bridge->joint=target;bridge->last_frame=frame;bridge->sample=sample_sequence;
    float t=(frame-bridge->first_frame)/(ix==1?((motion==0x500+239||motion==0x500+240||motion==0x500+241||motion==0x500+245)?16.f:8.f):5.f);
    unsigned moving_socket=ix==1&&posed&&
        (motion==0x500+41||motion==0x500+PURSUIT_BRAKE_SLOT);
    if(moving_socket&&bridge->blending){
        /* A start transform frozen in the incoming wrist's space sweeps
         * the scabbard across the torso. Rebase the last displayed pose
         * on the current socket and consume the remaining interval. */
        float end=bridge->first_frame+(motion==0x500+41?18.f:10.f);
        if(frame>=end||!equipment_joint_pose(a,object,target,bridge->start))t=1.f;
        else if(changed||frame<=previous_frame)t=0.f;
        else {
            float remain=(end-frame)/(end-previous_frame);
            t=1.f-remain*remain;
        }
    }
    if(!bridge->blending||!(t>=0.f&&t<1.f)){
        bridge->blending=0;
        return posed;
    }
    if(!posed){
        for(unsigned i=0;i<12;++i)pose[i]=real(object,0x40+4*i);
        *joint=target;*closed=word(object,0x13d4)==2;
    }
    /* Keep the mouth close to the wrist but do not inherit its full
     * roll during the return spin. Match the two-hand pose when the hand picks up the scabbard at F18. */
    float turn=t;
    if(moving_socket&&motion==0x500+41){
        float dt=changed?0.f:frame-previous_frame;
        float release=(frame-7.f)/11.f;
        if(release<0.f)release=0.f;
        if(release>1.f)release=1.f;
        release=release*release*(3.f-2.f*release);
        float follow=dt>0.f?dt/(10.f+dt):0.f;
        turn=follow+(1.f-follow)*release;
        /* Limit shortest-arc catch-up in animation time, not render ticks.
         * tan(half step) gives the nlerp weight at the angular limit. */
        if(frame>=28.f&&frame<49.f&&dt>=0.f&&dt<10.f){
            float d=0.f,n=0.f;
            for(unsigned j=0;j<4;++j){
                d+=bridge->start[3+j]*pose[4+j];
                n+=bridge->start[3+j]*bridge->start[3+j];
            }
            if(n>.0001f){
                n=att_sqrt(n);
                d=(d<0.f?-d:d)/n;
                float half=.080f*dt;
                float slope=half*(1.f+half*half/3.f);
                if(d<1.f){
                    float den=att_sqrt(1.f-d*d)+slope*(1.f-d);
                    if(den>.00001f){
                        float limit=slope/den;
                        if(turn>limit)turn=limit;
                    }
                }
            }
        }
        float reach=dt>0.f?dt/(2.5f+dt):0.f;
        t=reach+(1.f-reach)*release;
    }else{
        if(!moving_socket)t=t*t*(3.f-2.f*t);
        turn=t;
    }
    for(unsigned i=0;i<3;++i)pose[i]=bridge->start[i]+t*(pose[i]-bridge->start[i]);
    float dot=0.f,length=0.f;
    for(unsigned i=0;i<4;++i)dot+=bridge->start[3+i]*pose[4+i];
    for(unsigned i=0;i<4;++i){
        pose[4+i]=(1.f-turn)*bridge->start[3+i]+(dot<0.f?-turn:turn)*pose[4+i];
        length+=pose[4+i]*pose[4+i];
    }
    if(!(length>.00001f))return posed;
    length=att_sqrt(length);
    for(unsigned i=4;i<8;++i)pose[i]/=length;
    return 1;
}
#endif
#if ML_RADIANCE_POSE_PROBE
/* Defined by radiance_pose_probe.h, which world_adapter.inc includes later. */
static void radiance_pose_probe_late(void *a);
#endif

static u32 preview_placement(void *object,u32 owner,u32 native_role,u32 flags)
{
    void *a=(void *)(uptr)owner;
    unsigned role=native_role,scabbard=0;
#if ML_WILDS_MOVES
    if(native_role==25&&local_supported(a)&&word(a,0x23a4)==(u32)(uptr)object){
        role=10;
        scabbard=1;
    }
#endif
    unsigned ix=role==10?1:0;
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    if(role==9&&local_supported(a)&&world_valor_sheathe_grip(a)&&
       valor_evade_hand.actor==a&&valor_evade_hand.blade==object&&
       valor_evade_hand.area==byte(a,AREA)){
        /* The same blade already has an authored hand-local pose. Use it
         * directly during the recovery; consulting the current animation
         * can publish a back socket even if we replace it at the end. */
        attachment_native[ix].active=0;
        holster[ix].object=0;handoff.actor=0;equipment_handoff[ix].actor=0;
        const float *grip=valor_evade_hand.palm_valid?valor_evade_hand.palm:valor_evade_hand.pose;
        /* Use the same palm bone as the authored attacks. Native joint 8
         * can rotate away from that palm during the crouch blend. */
        for(unsigned i=0;i<12;++i)*(float *)((uptr)object+0x40+4*i)=grip[i];
        unsigned j=valor_evade_hand.palm_valid?12u:valor_evade_hand.joint;
        put(object,0x13c8,j);put(object,0x13cc,j);
        put(object,0x13d4,1);put(object,0x1408,0);
        ((void (*)(void *,void *,u32))(*(uptr **)object)[0x48/4])(object,a,j);
        return 0;
    }
#endif
    unsigned prior=attachment_native[ix].active&&attachment_native[ix].object==(u32)(uptr)object&&attachment_native[ix].owner==owner;
    if((role==9||role==10)&&attachment_native[ix].active){
        if(attachment_native[ix].object==(u32)(uptr)object&&attachment_native[ix].owner==owner){
            for(unsigned i=0;i<12;++i)put(object,0x40+4*i,attachment_native[ix].pose[i]);
            put(object,0x13c8,attachment_native[ix].previous);
            put(object,0x13cc,attachment_native[ix].joint);
            put(object,0x13d4,attachment_native[ix].kind);
            put(object,0x1408,attachment_native[ix].cache);
        }
        attachment_native[ix].active=0;
    }
    float pose[12];u32 joint,closed;
    if((role!=9&&role!=10)||!local_supported(a))return original_placement(object,owner,native_role,flags);
#if ML_RADIANCE_POSE_PROBE
    /* The pose has already been evaluated here; writing the upper body from
     * this point is what the composition strategy depends on. */
    if(role==9)radiance_pose_probe_late(a);
#endif
    unsigned motion=u16(a,MOTION),private_pose=0,round_seat=0,round_scabbard=0,release_seat=0;
    u32 result;
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    if(world_valor_item_action(a)){
        /* This pose must use the original stowed socket, not the carried
         * hand-local pose from a previous evade/drawn transition. */
        valor_evade_hand.actor=0;
        holster[ix].object=0;handoff.actor=0;
        return original_placement(object,owner,native_role,flags);
    }
    if(role==9&&world_valor_sheathe_grip(a)){
        uint16_t *clip=(uint16_t *)((uptr)a+MOTION);
        unsigned char *drawn=(unsigned char *)((uptr)a+DRAWN);
        unsigned char native_drawn=*drawn;
        /* Ask the native equipment code for this weapon's hand-local pose.
         * Do not interpolate from the just-sampled back mount. */
        uint16_t *group=(uint16_t *)((uptr)a+STATE);
        uint16_t *action=(uint16_t *)((uptr)a+ACTION);
        unsigned native_group=*group,native_action=*action;
        /* The retreat's action also selects a stowed socket on some frames.
         * Query the ordinary drawn placement, not the retreat's back table. */
        *clip=0x501;*drawn=native_drawn|1u;*group=1;*action=0;
        result=original_placement(object,owner,native_role,flags);
        *clip=(uint16_t)motion;*drawn=native_drawn;
        *group=(uint16_t)native_group;*action=(uint16_t)native_action;
        holster[ix].object=0;handoff.actor=0;equipment_handoff[ix].actor=0;
        unsigned socket=word(object,0x13cc),kind=word(object,0x13d4);
        if(kind==1&&(socket==8||socket==12)){
            valor_evade_hand.actor=a;valor_evade_hand.blade=object;
            valor_evade_hand.area=byte(a,AREA);valor_evade_hand.joint=socket;valor_evade_hand.palm_valid=0;
            for(unsigned i=0;i<12;++i)valor_evade_hand.pose[i]=real(object,0x40+4*i);
            return result;
        }
        if(valor_evade_hand.actor==a&&valor_evade_hand.blade==object&&
           valor_evade_hand.area==byte(a,AREA)){
            joint=valor_evade_hand.joint;closed=0;
            for(unsigned i=0;i<12;++i)pose[i]=valor_evade_hand.pose[i];
            goto apply_attachment;
        }
        return result;
    }
#endif
#if ML_WILDS_MOVES
    unsigned charged_round=role==9&&motion==0x500+219;
    round_seat=charged_round&&real(a,FRAME)>=W_DEMO_ROUND_SEAT;
    round_scabbard=role==10&&motion==0x500+219;
    release_seat=role==9&&motion==0x500+250&&real(a,FRAME)>=W_RELEASE_SHEATHE_FRAME;
    if(ported_round_motion(motion)){
        *(uint16_t *)((uptr)a+MOTION)=0x500+127;
        u32 result=original_placement(object,owner,native_role,flags);
        *(uint16_t *)((uptr)a+MOTION)=(uint16_t)motion;
        holster[ix].object=0;
        if(role==9)handoff.actor=0;
        return result;
    }
#endif
#if ML_ASCENDANCE_PROTOTYPE
    unsigned enhanced_sheathe=motion==0x500+ENHANCED_SHEATHE_SLOT;
    unsigned flash=motion==0x500+RADIANCE_FLASH_SLOT;
    unsigned pursuit=radiance_pursuit_pose(motion);
    if(enhanced_sheathe)*(uint16_t *)((uptr)a+MOTION)=0x500+RADIANCE_HOLD_SLOT;
#endif
    /* The sheathed tails use the model's native stowed placement. */
    if(round_seat||release_seat)*(uint16_t *)((uptr)a+MOTION)=1;
    result=original_placement(object,owner,native_role,flags);
    if(round_seat||release_seat)*(uint16_t *)((uptr)a+MOTION)=(uint16_t)motion;
#if ML_ASCENDANCE_PROTOTYPE
    if(enhanced_sheathe)*(uint16_t *)((uptr)a+MOTION)=(uint16_t)motion;
#endif
#if ML_WILDS_MOVES
    /* Blend the drawn socket in upper-back space before GU transfers
     * ownership. No change to native drawn state, timing or movement. */
    if(role==9&&u16(a,STATE)==1&&word(object,0x13cc)==12&&
       ((motion==0x503&&u16(a,ACTION)==2)||(motion==0x509&&u16(a,ACTION)==3))&&
       back_rest[0].owner==a&&back_rest[0].epoch==byte(a,AREA)&&
       back_rest[0].model==(u32)(uptr)object){
        float f=real(a,FRAME),end=motion==0x503?50.f:44.f;
        float begin=motion==0x503?37.f:18.f;
        if(f>=begin&&f<end){
            for(unsigned i=0;i<12;i++)pose[i]=real(object,0x40+4*i);
            joint=12;closed=0;
            if(blend_blade_to_back(a,1,pose,&joint,&closed,back_rest[0].pose,begin,end,end))
                goto apply_attachment;
        }
    }
    /* Standing draw. Keep the native socket and position; the arm and
       blade rotate independently until the native left-hand transfer. */
    if(role==9&&motion==0x502&&u16(a,STATE)==1&&u16(a,ACTION)==1&&
       word(object,0x13cc)==12&&real(a,FRAME)>=16.f&&real(a,FRAME)<54.f){
static const float draw166[39][4]={
    {-0.110742991f,-0.096313593f,-0.830293865f,0.537653959f},
    {-0.095868883f,-0.113232403f,-0.821436018f,0.550663644f},
    {-0.080531410f,-0.128527897f,-0.796043389f,0.585926783f},
    {-0.063439229f,-0.137952318f,-0.749604790f,0.644233872f},
    {-0.049095729f,-0.142034906f,-0.686946405f,0.710999530f},
    {-0.038084654f,-0.144916866f,-0.608294486f,0.779439849f},
    {-0.031447751f,-0.147796626f,-0.522923189f,0.838879332f},
    {-0.030799648f,-0.148740857f,-0.436114532f,0.886978948f},
    {-0.035298251f,-0.149960205f,-0.360148487f,0.920086429f},
    {-0.042242172f,-0.148689291f,-0.295956808f,0.942611617f},
    {-0.050734306f,-0.147936865f,-0.240357751f,0.958002539f},
    {-0.062428045f,-0.144789761f,-0.187985798f,0.969432826f},
    {-0.072053647f,-0.142740618f,-0.133731968f,0.978033306f},
    {-0.082901521f,-0.138174081f,-0.084346432f,0.983321382f},
    {-0.093134653f,-0.132764884f,-0.035267023f,0.986131664f},
    {-0.101794931f,-0.125418573f,0.012517112f,0.986788374f},
    {-0.109246193f,-0.117936030f,0.058232714f,0.985274232f},
    {-0.113024083f,-0.108972158f,0.102349757f,0.982280587f},
    {-0.111326712f,-0.101840124f,0.143537212f,0.978075673f},
    {-0.098932799f,-0.092825878f,0.185769832f,0.973183039f},
    {-0.073238604f,-0.082857070f,0.226070813f,0.967813412f},
    {-0.044149723f,-0.076428135f,0.260468308f,0.961439443f},
    {-0.020029682f,-0.074909460f,0.286901446f,0.954816708f},
    {-0.004094998f,-0.080250733f,0.304600062f,0.949084745f},
    {-0.002931737f,-0.104013412f,0.311890971f,0.944402794f},
    {-0.007540276f,-0.145486462f,0.312355023f,0.938728487f},
    {-0.013652471f,-0.184586248f,0.307247171f,0.933456321f},
    {-0.013596940f,-0.208018015f,0.301863575f,0.930280609f},
    {-0.008708296f,-0.214542226f,0.290879799f,0.932354407f},
    {-0.000533175f,-0.217236235f,0.273364358f,0.937059263f},
    {0.005205800f,-0.214125898f,0.257062293f,0.942359792f},
    {0.006685004f,-0.209555242f,0.250299019f,0.945194325f},
    {-0.000297943f,-0.200935366f,0.255033565f,0.945823858f},
    {-0.014753545f,-0.190425648f,0.270986768f,0.943443998f},
    {-0.001625885f,-0.224854510f,0.258031037f,0.939605124f},
    {0.011397869f,-0.259841905f,0.244544886f,0.934103887f},
    {-0.015615994f,-0.257279197f,0.273959892f,0.926557895f},
    {-0.039325012f,-0.255639152f,0.300500627f,0.918042233f},
    {-0.053057314f,-0.252485767f,0.317939459f,0.912332373f},
};

        float p166=real(a,FRAME)-16.f;
        unsigned key166=(unsigned)p166;
        float t166=p166-key166,len166=0.f;
        for(unsigned j=0;j<12;j++)pose[j]=real(object,0x40+4*j);
        for(unsigned j=0;j<4;j++){
            float v=draw166[key166][j]*(1.f-t166)+draw166[key166+1][j]*t166;
            pose[4+j]=v;len166+=v*v;
        }
        if(len166>.001f){
            float inv166=1.f/att_sqrt(len166);
            for(unsigned j=0;j<4;j++)pose[4+j]*=inv166;
            joint=12;closed=0;
            goto apply_attachment;
        }
    }
    /* Step draw: independent palm rotation through the native handoff. */
    if(role==9&&motion==0x573&&u16(a,STATE)==16&&u16(a,ACTION)==3&&
       real(a,FRAME)>=6.f&&real(a,FRAME)<26.f&&
       (word(object,0x13cc)==12||(word(object,0x13cc)==2&&real(a,FRAME)<8.f))){
static const float move_draw168[21][7]={
    {-9.862189496f,-1.639240691f,7.749200495f,-0.247688244f,-0.112126593f,0.320505130f,0.907388904f},
    {-9.648040246f,-1.901644758f,7.956071055f,-0.226215558f,-0.105082307f,0.320227010f,0.913914051f},
    {-9.464093402f,-2.078241067f,8.130919391f,-0.206871790f,-0.098626724f,0.316479691f,0.920498472f},
    {-9.364112433f,-2.170721546f,8.222005005f,-0.191547907f,-0.093049322f,0.309646629f,0.926698542f},
    {-9.294952915f,-2.126005640f,8.311675543f,-0.183441532f,-0.087779555f,0.300683986f,0.931790263f},
    {-9.268477741f,-1.968454099f,8.379767827f,-0.179986827f,-0.083654760f,0.292222422f,0.935528022f},
    {-9.256017798f,-1.938557876f,8.400483788f,-0.177585540f,-0.081139564f,0.288088927f,0.937488409f},
    {-9.228202608f,-1.737986181f,8.474649294f,-0.171330990f,-0.075505660f,0.272910706f,0.943644177f},
    {-9.229488728f,-1.697868860f,8.481378376f,-0.165040675f,-0.074006493f,0.265568519f,0.946973060f},
    {-9.205325273f,-1.805509516f,8.485406413f,-0.160768464f,-0.074515161f,0.265591527f,0.947661402f},
    {-9.189771825f,-2.030613915f,8.451313562f,-0.155231371f,-0.078919139f,0.272894620f,0.946151952f},
    {-9.179421240f,-2.328252866f,8.385550923f,-0.150962471f,-0.083486587f,0.282229769f,0.943709002f},
    {-9.148920697f,-2.634352200f,8.328111345f,-0.134773424f,-0.087756160f,0.282008739f,0.945836165f},
    {-9.176811127f,-2.584840918f,8.312925776f,-0.121586470f,-0.086696392f,0.266928657f,0.952076445f},
    {-9.261690109f,-1.998732358f,8.380105327f,-0.119208597f,-0.079630412f,0.232390278f,0.961999515f},
    {-9.539794642f,-1.172150025f,8.223039736f,-0.111485759f,-0.082984245f,0.176330793f,0.974470108f},
    {-9.796227116f,-1.165750139f,7.916751916f,-0.091662517f,-0.098065407f,0.151663914f,0.979274842f},
    {-9.773643740f,-2.302995752f,7.692340255f,-0.061556417f,-0.111093722f,0.182712595f,0.974928254f},
    {-9.738592151f,-3.795296604f,7.124292709f,-0.032256604f,-0.139050999f,0.230409141f,0.962567379f},
    {-9.758799291f,-4.554955402f,6.634622648f,-0.020211302f,-0.162579188f,0.256334110f,0.952602926f},
    {-10.488881164f,-5.221885600f,4.766055256f,0.034191183f,-0.156124183f,0.136383281f,0.977678783f},
};

        float index=real(a,FRAME)-6.f;
        unsigned k=(unsigned)index;
        float t=index-k,len=0.f;
        for(unsigned j=0;j<12;++j)pose[j]=real(object,0x40+4*j);
        for(unsigned j=0;j<7;j++){
            float value=move_draw168[k][j]*(1.f-t)+move_draw168[k+1][j]*t;
            pose[j+(j>=3)]=value;
            if(j>=3)len+=value*value;
        }
        if(len>.001f){
            float inv=1.f/att_sqrt(len);
            for(unsigned j=0;j<4;j++)pose[4+j]*=inv;
            pose[8]=pose[9]=pose[10]=1.f;
            joint=12;closed=0;
            goto apply_attachment;
        }
    }
    /* Action IDs change before the outgoing motion releases its grip. */
    if(role==9&&side202.actor==a&&side202.area==byte(a,AREA)&&motion==0x500+side202.slot&&u16(a,STATE)==16){
        const float (*grip)[7]=side202.slot==128?grip220:grip221;
        unsigned end=side202.slot==128?90:88;
        float f=real(a,FRAME);
        if(f>=0&&f<=end+1.f){
            unsigned k=f>=end?end-1:(unsigned)f;
            float t=f>=end?1.f:f-k,len=0.f;
            for(unsigned i=0;i<7;i++){
                float v=grip[k][i]*(1.f-t)+grip[k+1][i]*t;
                pose[i+(i>=3)]=v;if(i>=3)len+=v*v;
            }
            if(len>.001f){
                float inv=1.f/att_sqrt(len);
                for(unsigned i=4;i<8;i++)pose[i]*=inv;
                pose[3]=pose[11]=0;pose[8]=pose[9]=pose[10]=1.f;
                joint=8;closed=0;goto apply_attachment;
            }
        }
    }
    if(role==9&&back201.actor==a&&back201.area==byte(a,AREA)&&motion==0x567&&u16(a,STATE)==16){
        float f=real(a,FRAME);
        if(f>=0&&f<=99.f){
            unsigned k=f>=98.f?97:(unsigned)f;
            float t=f>=98.f?1.f:f-k,len=0.f;
            for(unsigned i=0;i<7;i++){
                float v=grip201[k][i]*(1.f-t)+grip201[k+1][i]*t;
                pose[i+(i>=3)]=v;if(i>=3)len+=v*v;
            }
            if(len>.001f){
                float inv=1.f/att_sqrt(len);
                for(unsigned i=4;i<8;i++)pose[i]*=inv;
                pose[3]=pose[11]=0;pose[8]=pose[9]=pose[10]=1.f;
                joint=8;closed=0;goto apply_attachment;
            }
        }
    }
    if(role==9&&third205.actor==a&&third205.area==byte(a,AREA)&&motion==0x56c&&u16(a,STATE)==16){
        float f=real(a,FRAME);
        if(f>=0&&f<=201.f){
            unsigned k=f>=200.f?199:(unsigned)f;
            float t=f>=200.f?1.f:f-k,len=0.f;
            for(unsigned i=0;i<7;i++){
                float v=grip205[k][i]*(1.f-t)+grip205[k+1][i]*t;
                pose[i+(i>=3)]=v;if(i>=3)len+=v*v;
            }
            if(len>.001f){
                float inv=1.f/att_sqrt(len);
                for(unsigned i=4;i<8;i++)pose[i]*=inv;
                pose[3]=pose[11]=0;pose[8]=pose[9]=pose[10]=1.f;
                /* Keep the outgoing pose available to the 108 -> 219 handoff. */
                round194.actor=a;round194.obj=object;round194.area=byte(a,AREA);
                round194.motion=motion;round194.stamp=sample_sequence;round194.active=0;
                joint=8;closed=0;goto apply_attachment;
            }
        }
    }
    if(role==9&&second194.actor==a&&second194.area==byte(a,AREA)&&motion==0x56a&&u16(a,STATE)==16){
        float f=real(a,FRAME);
        if(f>=0&&f<=121.f){
            unsigned k=f>=120.f?119:(unsigned)f;
            float t=f>=120.f?1.f:f-k,len=0.f;
            for(unsigned i=0;i<7;i++){
                float v=grip194[k][i]*(1.f-t)+grip194[k+1][i]*t;
                pose[i+(i>=3)]=v;if(i>=3)len+=v*v;
            }
            if(len>.001f){
                float inv=1.f/att_sqrt(len);
                for(unsigned i=4;i<8;i++)pose[i]*=inv;
                pose[3]=pose[11]=0;pose[8]=pose[9]=pose[10]=1.f;
                joint=8;closed=0;goto apply_attachment;
            }
        }
    }
    if(role==9&&first191.actor==a&&first191.area==byte(a,AREA)&&motion==0x568&&
       u16(a,STATE)==16){
        carry193.actor=a;carry193.object=object;carry193.area=byte(a,AREA);
        carry193.stamp=sample_sequence;carry193.motion=0;
        pose[0]=24.474588f;pose[1]=-4.924716f;pose[2]=53.657115f;
        pose[4]=-.13807623f;pose[5]=.02561913f;pose[6]=-.98614579f;pose[7]=.08828979f;
        pose[3]=pose[11]=0;pose[8]=pose[9]=pose[10]=1.f;
        joint=8;closed=0;goto apply_attachment;
    }
    if(role==9&&fade188.actor==a&&fade188.area==byte(a,AREA)&&motion==0x582&&
       u16(a,STATE)==16&&(u16(a,ACTION)==48||u16(a,ACTION)==49)){
        float f=real(a,FRAME);
        if(f>=0&&f<=117.f){
            unsigned k=f>=116.f?115:(unsigned)f;
            float t=f>=116.f?1.f:f-k,len=0.f;
            for(unsigned i=0;i<7;i++){
                float v=grip188[k][i]*(1.f-t)+grip188[k+1][i]*t;
                pose[i+(i>=3)]=v;if(i>=3)len+=v*v;
            }
            if(len>.001f){
                float inv=1.f/att_sqrt(len);
                for(unsigned i=4;i<8;i++)pose[i]*=inv;
                pose[3]=pose[11]=0;pose[8]=pose[9]=pose[10]=1.f;
                /* Capture once in receiving wrist space; never freeze the grip in world space. */
                if(handoff203.actor==a&&handoff203.area==byte(a,AREA)&&f<handoff203.duration){
                    if(!handoff203.object&&f<2.1f&&sample_sequence-handoff203.stamp<=6&&
                       equipment_joint_pose(a,object,12,handoff203.rel))handoff203.object=object;
                    if(handoff203.object==object){
                        float w=f/handoff203.duration,dot=0,n=0,q[4];
                        w=w*w*(3.f-2.f*w);
                        for(unsigned j=0;j<4;j++)dot+=handoff203.rel[j+3]*pose[j+4];
                        for(unsigned j=0;j<4;j++){
                            q[j]=handoff203.rel[j+3]*(1.f-w)+(dot<0?-w:w)*pose[j+4];
                            n+=q[j]*q[j];
                        }
                        if(n>.001f){float norm=att_sqrt(n);for(unsigned j=0;j<4;j++)pose[4+j]=q[j]/norm;}
                    }
                }else if(handoff203.actor==a)handoff203.actor=0;
                joint=12;closed=0;goto apply_attachment;
            }
        }
    }
    /* The reserved bridge slots have no GU draw events. Keep the same
       blade attachment as the three surrounding native attacks. */
    if(role==9&&motion>=0x51a&&motion<=0x51d&&u16(a,STATE)==16&&
       ((motion<=0x51b&&u16(a,ACTION)==25)||(motion==0x51c&&u16(a,ACTION)==5)||
        (motion==0x51d&&u16(a,ACTION)==4))){
        static const float grip[12]={10,0,58,0,0,0,-1,0,1,1,1,0};
        for(unsigned j=0;j<12;j++)pose[j]=grip[j];
        joint=8;closed=0;
        goto apply_attachment;
    }
    private_pose=focus_walk_clip(motion)!=0;
#if ML_ASCENDANCE_PROTOTYPE
    private_pose|=dividing_slot(motion-0x500)||musou_clip(motion)!=0||pursuit||musou_entry_slot(motion-0x500);
#endif
    for(unsigned i=0;!private_pose&&i<sizeof(wilds_clips)/sizeof(*wilds_clips);++i)
        private_pose=motion==0x500+wilds_clips[i].slot;
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    if(role==9&&(motion==0x501||motion==0x504)&&(byte(a,DRAWN)&1)&&
       word(object,0x13d4)==1&&(word(object,0x13cc)==8||word(object,0x13cc)==12)){
        valor_evade_hand.actor=a;valor_evade_hand.blade=object;
        valor_evade_hand.area=byte(a,AREA);valor_evade_hand.joint=word(object,0x13cc);
        for(unsigned i=0;i<12;++i)valor_evade_hand.pose[i]=real(object,0x40+4*i);
        /* Calibrate in ordinary drawn idle/walk, never from a crouch
         * sample affected by the disputed placement. */
        float palm[7];
        valor_evade_hand.palm_valid=0;
        if(real(a,FRAME)>=3.f&&equipment_joint_pose(a,object,12,palm)){
            float radius=palm[0]*palm[0]+palm[1]*palm[1]+palm[2]*palm[2];
            if(radius<=3600.f){
                for(unsigned i=0;i<12;++i)valor_evade_hand.palm[i]=valor_evade_hand.pose[i];
                for(unsigned i=0;i<3;++i)valor_evade_hand.palm[i]=palm[i];
                for(unsigned i=0;i<4;++i)valor_evade_hand.palm[4+i]=palm[3+i];
                valor_evade_hand.palm_valid=1;
            }
        }
    }
#endif
    if(!private_pose&&!round_seat
#if ML_ASCENDANCE_PROTOTYPE
       &&!musou_stance_motion(motion)&&motion!=0x500+32&&motion!=0x500+41&&!enhanced_sheathe&&!flash&&!double_draw_motion(motion)
#endif
       &&(role==10||!(byte(a,DRAWN)&1))&&
       word(object,0x13cc)==2&&word(object,0x13d4)==2&&word(object,0x1408)&&
       (motion>>8!=5||motion<0x5e0)){
        back_rest[ix].owner=a;back_rest[ix].epoch=byte(a,AREA);back_rest[ix].model=(u32)(uptr)object;
        for(unsigned i=0;i<12;++i)back_rest[ix].pose[i]=real(object,0x40+4*i);
    }
#if ML_ASCENDANCE_PROTOTYPE
    if(scabbard&&!round_scabbard&&!flash&&!pursuit&&!musou_stance_motion(motion)&&motion!=0x500+32&&motion!=0x500+41&&!double_draw_motion(motion)&&motion!=0x500+230&&motion!=0x500+RADIANCE_WALK_SLOT&&motion!=0x500+ENHANCED_SHEATHE_SLOT){
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
        if(equipment_handoff_pose(a,object,ix,motion,0,pose,&joint,&closed))
            goto apply_attachment;
#endif
        return result;
    }
#else
    if(scabbard&&!round_scabbard&&motion!=0x500+230)return result;
#endif
    unsigned native_back=role==10&&back_rest[1].owner==a&&
        back_rest[1].epoch==byte(a,AREA)&&back_rest[1].model==(u32)(uptr)object;
    unsigned wilds_back=private_pose&&native_back;
    /* Some GU scabbards have separate drawn and stowed back mounts.
     * Reach the stowed mount before the blade starts sliding in at F74. */
    if(round_scabbard&&(!wilds_back||word(object,0x13cc)!=2||
       real(a,FRAME)<=W_DEMO_ROUND_TAIL))return result;
    if(wilds_back){
        for(unsigned j=0;j<12;++j)pose[j]=back_rest[1].pose[j];
        joint=2;closed=1;
        if(round_scabbard&&real(a,FRAME)<W_DEMO_ROUND_ALIGN){
            float t=(real(a,FRAME)-W_DEMO_ROUND_TAIL)/(float)(W_DEMO_ROUND_ALIGN-W_DEMO_ROUND_TAIL);
            t=t*t*(3.f-2.f*t);
            float dot=0,length=0;
            for(unsigned j=4;j<8;++j)dot+=real(object,0x40+4*j)*pose[j];
            for(unsigned j=0;j<12;++j){
                float end=pose[j];
                if(j>=4&&j<8&&dot<0)end=-end;
                pose[j]=(1.f-t)*real(object,0x40+4*j)+t*end;
            }
            for(unsigned j=4;j<8;++j)length+=pose[j]*pose[j];
            if(!(length>.00001f))return result;
            float norm=att_sqrt(length);
            for(unsigned j=4;j<8;++j)pose[j]/=norm;
        }
    }
#if ML_WILDS_MOVES
    if(role==9&&!private_pose)handoff.actor=0;
#endif
    unsigned posed;
#if ML_ASCENDANCE_PROTOTYPE
    if((enhanced_sheathe||motion==0x500+230||motion==0x500+RADIANCE_WALK_SLOT)&&role==10)posed=enhanced_scabbard_pose(a,pose,&joint,&closed);
    else if(flash&&native_back)
        posed=radiance_scabbard_pose(a,object,back_rest[1].pose,pose,&joint,&closed);
    else
#endif
    posed=!round_seat&&(wilds_back||attachment_pose(a,role,pose,&joint,&closed));
#if ML_WILDS_MOVES
    if(charged_round&&back_rest[0].owner==a&&back_rest[0].epoch==byte(a,AREA)&&
       back_rest[0].model==(u32)(uptr)object){
        const float *rest=back_rest[0].pose;
        if(round_seat){
            for(unsigned i=0;i<12;++i)pose[i]=rest[i];
            joint=2;closed=1;posed=1;
        }else if(blend_blade_to_back(a,posed,pose,&joint,&closed,rest,
                                    W_DEMO_ROUND_TAIL,W_DEMO_ROUND_ALIGN,W_DEMO_ROUND_SEAT))posed=1;
    }
    if(role==9&&motion==0x500+250){
        if(posed&&joint==12&&!closed)release_wrist_pose(a,pose);
        if(release_blade_seating(a,object,posed,pose,&joint,&closed))posed=1;
    }
#endif
#if ML_ASCENDANCE_PROTOTYPE
    if(role==9&&(motion==0x500+127||motion==0x500+224))posed=step_round_grip(a,object,posed,pose,&joint,&closed);
#if ML_WORLD_PRESENTATION && ML_RECOMP_RUNTIME == 1
    if(role==9&&posed&&joint==12&&!closed&&motion==0x500+PURSUIT_SECOND_SLOT&&(real(a,FRAME)<10.f||pursuit_recovery_confirmed(a))){
        float f=real(a,FRAME);
        /* During the compressed first-to-second grip change the live
         * blade can pitch down through the feet. Tilt around the grip,
         * retaining the actual sweep heading and all authored translation. */
        if(f>1.5f&&f<10.f){
            const float *hand=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,12);
            if(hand){
                float up[3],dir[3],z[3]={0.f,0.f,1.f},len=0.f;
                for(unsigned k=0;k<3;++k){up[k]=hand[4*k+1];len+=up[k]*up[k];}
                if(len>.0001f){
                    len=att_sqrt(len);
                    for(unsigned k=0;k<3;++k)up[k]/=len;
                    attachment_rotate(pose+4,z,dir);
                    float y=dir[0]*up[0]+dir[1]*up[1]+dir[2]*up[2];
                    if(y<.045f&&y>-.75f){
                        float w=f<3.f?(f-1.5f)/1.5f:f>7.f?(10.f-f)/3.f:1.f;
                        w=w*w*(3.f-2.f*w);
                        float h=att_sqrt(1.f-y*y);
                        float target=y+(.045f-y)*w;
                        float g=att_sqrt(1.f-target*target);
                        float k=(target*h-y*g)/(h*(1.f+y*target+h*g));
                        float q[4]={k*(dir[1]*up[2]-dir[2]*up[1]),
                                    k*(dir[2]*up[0]-dir[0]*up[2]),
                                    k*(dir[0]*up[1]-dir[1]*up[0]),1.f};
                        float r[4];attachment_multiply(q,pose+4,r);
                        float norm=att_sqrt(1.f+k*k*h*h);
                        for(unsigned j=0;j<4;++j)pose[4+j]=r[j]/norm;
                    }
                }
            }
        }
        // Clip 109 now carries the complete motion 28 recovery and local grip.
    }
#endif
    if(role==9)posed=pursuit_grip_return(a,object,motion,posed,pose,&joint,&closed);
#endif
#if ML_WILDS_MOVES
    if(role==9)posed=valor_release_grip_return(a,object,motion,posed,pose,&joint,&closed);
#endif
    if(posed)holster[ix].object=0;
    else if(!round_seat)posed=holster_pose(a,object,ix,prior,pose,&joint,&closed);
#if ML_WILDS_MOVES
#if ML_ASCENDANCE_PROTOTYPE
    float seat_begin=motion==0x500+41?52:12;
    if(posed&&role==9&&(motion==0x500+DOUBLE_DRAW_RETURN||motion==0x500+41)&&real(a,FRAME)>=seat_begin){
        float seated[12];
        for(unsigned i=0;i<12;++i)seated[i]=pose[i];
        u32 parent=joint;
        seat_special_sheathe(a,seated,&parent);
        if(parent==8){
            float f=real(a,FRAME);
            if(f>=seat_begin+6){
                for(unsigned i=0;i<12;++i)pose[i]=seated[i];
                joint=parent;
            }else{
                const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
                float rel[7],point[3],q[4];
                if(attachment_relative_pose(matrix(a,parent),matrix(a,joint),rel)){
                    attachment_rotate(rel+3,pose,point);attachment_multiply(rel+3,pose+4,q);
                    float t=(f-seat_begin)/6;t=t*t*(3-2*t);
                    float dot=0,len=0;
                    for(unsigned i=0;i<4;++i)dot+=q[i]*seated[i+4];
                    for(unsigned i=0;i<3;++i)pose[i]=(1-t)*(point[i]+rel[i])+t*seated[i];
                    for(unsigned i=0;i<4;++i){
                        pose[4+i]=(1-t)*q[i]+(dot<0?-t:t)*seated[4+i];
                        len+=pose[4+i]*pose[4+i];
                    }
                    if(len>.00001f){len=att_sqrt(len);for(unsigned i=4;i<8;++i)pose[i]/=len;}
                    joint=parent;
                }
            }
        }
    }
    if(posed&&role==9&&!closed&&(motion==0x500+230||motion==0x500+RADIANCE_WALK_SLOT))radiance_blade_turn(a,pose,joint);
    if(posed&&role==9&&(motion==0x500+ENHANCED_SHEATHE_SLOT||motion==0x500+230||motion==0x500+RADIANCE_WALK_SLOT))enhanced_sheathe_insert(a,pose,&joint,closed);
    else if(posed&&role==9&&closed&&(musou_stance_motion(motion)||motion==0x500+32||motion==0x500+230||motion==0x500+RADIANCE_WALK_SLOT))
        seat_special_sheathe(a,pose,&joint);
#else
    if(posed&&role==9&&motion==0x500+230&&closed)seat_special_sheathe(a,pose,&joint);
#endif
    if(posed&&role==9&&joint==12&&!closed&&link185.actor==a&&motion==0x500+link185.slot){
        float f=real(a,FRAME);
        if(f>=0.f&&f<13.f){
            unsigned k=(unsigned)f;float t=f-k,len=0.f;
            for(unsigned j=0;j<7;j++){
                float v=grip186[k][j]*(1.f-t)+grip186[k+1][j]*t;
                pose[j+(j>=3)]=v;if(j>=3)len+=v*v;
            }
            if(len>.001f){float norm=1.f/att_sqrt(len);for(unsigned j=4;j<8;j++)pose[j]*=norm;}
        }
    }
    if(posed&&role==9&&private_pose&&joint==12&&!closed)blend_entry_grip(a,object,motion,pose);
    else if(role==9)handoff.actor=0;
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    posed=equipment_handoff_pose(a,object,ix,motion,posed,pose,&joint,&closed);
    /* The entering draw is still seated while the hand pose blends in.
     * Use the seated transform until the incoming hand has settled. */
    /* Match the blade to the actual sheath until the draw starts.
     * Valor uses a separately blended scabbard, outside this path. */
    unsigned double_seat=double_draw_slot(motion-0x500)&&hunter_style(a)!=5;
    if(posed&&role==9&&joint==12&&!closed&&
       (double_seat||motion==0x500+238||motion==0x500+239||motion==0x500+240||
        motion==0x500+241||motion==0x500+245||(flash&&fx95_release()))){
        /* The independent release uses the donor clock. The charged
         * counter starts drawn and must never seat its blade here. */
        float f82=flash?radiance_flash_sample(real(a,FRAME)):real(a,FRAME);
        float seated[12],rel[7],q[4];u32 socket=0;
        float release_begin=double_seat?2.f+double_draw_offset(motion-0x500):6.f;
        float release_span=double_seat?3.f:2.f;
        if(f82>=0.f&&f82<release_begin+release_span&&seat_special_sheathe(a,seated,&socket)&&socket==8){
            const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
            if(attachment_relative_pose(matrix(a,joint),matrix(a,socket),rel)){
                attachment_multiply(rel+3,seated+4,q);
                float t=f82<=release_begin?0.f:(f82-release_begin)/release_span;t=t*t*(3.f-2.f*t);
                float point[3];
                attachment_rotate(rel+3,seated,point);
                for(unsigned i=0;i<3;i++)pose[i]=(1.f-t)*(point[i]+rel[i])+t*pose[i];
                float dot=0.f,norm=0.f,v[4];
                for(unsigned i=0;i<4;i++)dot+=q[i]*pose[i+4];
                for(unsigned i=0;i<4;i++){
                    v[i]=(1.f-t)*q[i]+(dot<0.f?-t:t)*pose[i+4];
                    norm+=v[i]*v[i];
                }
                if(norm>.00001f){
                    norm=att_sqrt(norm);
                    for(unsigned i=0;i<4;i++)pose[i+4]=v[i]/norm;
                }
            }
        }
    }
#endif
    /* Match the last blade transform in the receiving wrist's space, then
       fade only the difference so the original round cut stays animated. */
    if(role==9){
        float f=real(a,FRAME);
        unsigned same=round194.actor==a&&round194.obj==object&&round194.area==byte(a,AREA)&&
                      sample_sequence-round194.stamp<=6;
        if(!same||motion!=0x5db||!posed||closed||joint!=12||!(f>=0&&f<8.f))round194.active=0;
        else if(round194.motion==0x56c&&f<1.f){
            float p[7],inv[4]={-pose[4],-pose[5],-pose[6],pose[7]};
            round194.active=equipment_joint_pose(a,object,joint,p);
            if(round194.active){
                attachment_multiply(p+3,inv,round194.q);
                for(unsigned j=0;j<3;j++)round194.off[j]=p[j]-pose[j];
            }
        }
        if(round194.active){
            float t=f/8.f,w=1.f-t*t*(3.f-2.f*t),q[4],v[4],len=0;
            for(unsigned j=0;j<3;j++)pose[j]+=w*round194.off[j];
            for(unsigned j=0;j<4;j++){
                q[j]=round194.q[j]*(round194.q[3]<0?-w:w)+(j==3?1.f-w:0);len+=q[j]*q[j];
            }
            if(len>.001f){
                len=att_sqrt(len);for(unsigned j=0;j<4;j++)q[j]/=len;
                attachment_multiply(q,pose+4,v);for(unsigned j=0;j<4;j++)pose[4+j]=v[j];
            }
        }
        round194.actor=a;round194.obj=object;round194.area=byte(a,AREA);
        round194.motion=motion;round194.stamp=sample_sequence;
    }
    if(!posed)return result;
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
apply_attachment:
    /* A local quaternion blend alone can flip as the receiving wrist rolls.
       Retain only the incoming orientation. The grip origin follows the hand. */
    if(role==9&&carry193.actor==a&&carry193.object==object&&motion!=0x568){
        float f=real(a,FRAME);
        if(byte(a,AREA)!=carry193.area||joint!=12||closed||!(f>=0&&f<10.f)||
           (motion!=0x554&&motion!=0x5d2)||
           (carry193.motion?carry193.motion!=motion:sample_sequence-carry193.stamp>6)){
            carry193.actor=0;
        }else{
            if(!carry193.motion){
                carry193.motion=motion;
                for(unsigned i=0;i<16;i++)carry193.start[i]=real(object,0xb0+4*i);
            }
            const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,joint);
            float rel[7];
            if(attachment_relative_pose(parent,carry193.start,rel)){
                float w=motion==0x554?(f-3.f)/7.f:f*.1f;
                if(w<0)w=0;
                w=w*w*(3-2*w);
                float dot=0,len=0,q[4];
                for(unsigned j=0;j<4;j++)dot+=rel[3+j]*pose[4+j];
                for(unsigned j=0;j<4;j++){
                    q[j]=rel[3+j]*(1-w)+pose[4+j]*(dot<0?-w:w);len+=q[j]*q[j];
                }
                if(len>.001f){len=att_sqrt(len);for(unsigned j=0;j<4;j++)pose[4+j]=q[j]/len;}
            }
        }
    }
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    if(role==9&&joint==12&&motion==0x500+RADIANCE_FLASH_SLOT&&alive244(a,real(a,FRAME))&&last238.actor==a&&last238.area==byte(a,AREA)&&sample_sequence-last238.stamp<=65u){
        float f=real(a,FRAME);
        if(f>=3.2f&&f<24.f){
            float old[4],d=0,r=0,w=enhanced_sheathe_ease(f,15.f,24.f);
            for(int j=0;j<4;j++)old[j]=pose[4+j];
            flash238(a,pose,12,f);
            for(int j=0;j<4;j++)d+=old[j]*pose[4+j];
            for(int j=0;j<4;j++){pose[4+j]=(1-w)*pose[4+j]+(d<0?-w:w)*old[j];r+=pose[4+j]*pose[4+j];}
            if(r>.01f){r=att_sqrt(r);for(int j=0;j<4;j++)pose[4+j]/=r;}
            center238(a,pose,12,enhanced_sheathe_ease(f,3.2f,4.4f)*(1-w),6.f);
        }
    }
    /* Match the outgoing object in the receiving joint. Blend out a
       constant correction rather than reselecting quaternion signs. */
    if(role==9||role==10){
        static struct edge243 {void *actor,*obj; unsigned area,stamp,motion,ok;float delta[4],blend252[4];unsigned ready252;} edge[2];
        struct edge243 *b=&edge[role-9];
        float f=real(a,FRAME);
        unsigned same=b->actor==a&&b->obj==object&&b->area==byte(a,AREA)&&sample_sequence-b->stamp<=6u;
        if(motion==0x500+93&&alive244(a,f)&&last238.actor==a&&last238.area==byte(a,AREA)&&
           sample_sequence-last238.stamp<=65u&&f>=9.f&&f<24.f){
            b->actor=a;b->obj=object;b->area=byte(a,AREA);b->motion=motion;b->stamp=sample_sequence;b->ok=0;b->ready252=0;
        }else if(same&&(motion==0x500+112||motion==0x500+113)&&f>=0.f&&f<(role==10?(motion==0x500+112?22.f:17.f):10.f)){
            if(b->motion==0x500+93&&f<2.f){
                float rel[7],inv[4]={-pose[4],-pose[5],-pose[6],pose[7]};
                b->ok=equipment_joint_pose(a,object,joint,rel);
                if(b->ok)attachment_multiply(rel+3,inv,b->delta);
                b->motion=motion;
            }
            if(b->ok&&motion==b->motion){
                /* The back already yaws rapidly at handoff F4..6. Avoid
                   peaking the release of the sheath correction on the same frames. */
                float t=enhanced_sheathe_ease(f,0.f,10.f);
                if(role==10){
                    /* Bank turn dominates F4..6. Give that interval only
                       the tail of the first correction and finish at F17. */
                    t=.16f*enhanced_sheathe_ease(f,0.f,2.f)+.84f*enhanced_sheathe_ease(f,6.f,17.f);
                }
                float q[4],out[4],r=0;
                for(int k=0;k<4;k++){
                    q[k]=(1-t)*b->delta[k]+(k==3?(b->delta[3]<0?-t:t):0);r+=q[k]*q[k];
                }
                if(r>.001f){
                    r=att_sqrt(r);for(int k=0;k<4;k++)q[k]/=r;
                    attachment_multiply(q,pose+4,out);
                    for(int k=0;k<4;k++)pose[k+4]=out[k];
                }
                /* 520/25: shift some F2..6 roll into the entry.
                   Local postrotation keeps the sheath socket fixed. */
                if(role==10&&motion==0x500+112&&f<16.f){
                    float w=.080f*enhanced_sheathe_ease(f,0.f,2.f)
                            -.177f*enhanced_sheathe_ease(f,2.f,6.f)
                            +.097f*enhanced_sheathe_ease(f,8.f,16.f);
                    float adjust[4]={.38f*w,.61f*w,-.696f*w,att_sqrt(1.f-1.000916f*w*w)};
                    attachment_multiply(pose+4,adjust,out);
                    for(int k=0;k<4;k++)pose[k+4]=out[k];
                }
                /* Slot 112 only. Relative rotation fitted to two- and
                   four-frame travel and the F12 axis reversal of Demo 520/25. Hermite tangents
                   vanish at the seam and before entering the run. */
                if(role==10&&motion==0x500+112&&f<22.f){
                    static const float roll[12][3]={
                        {0.00000f, 0.00000f, 0.00000f},
                        {0.23800f, 0.05500f, -0.06500f},
                        {0.26200f, 0.09300f, -0.06500f},
                        {0.19600f, 0.12500f, -0.06400f},
                        {0.16632f, 0.16177f, -0.02482f},
                        {0.12923f, 0.24500f, 0.01108f},
                        {-0.03735f, 0.22953f, -0.10166f},
                        {-0.21925f, 0.04996f, -0.13750f},
                        {-0.24671f, -0.08661f, -0.06644f},
                        {-0.11519f, -0.11438f, 0.02695f},
                        {-0.10400f, -0.02972f, 0.03633f},
                        {0.00000f, 0.00000f, 0.00000f}
                    };
                    unsigned i=(unsigned)(f*.5f);
                    float u=f*.5f-i,h=u*u*(3.f-2.f*u),v[4],len=1.f;
                    for(unsigned k=0;k<3;k++){
                        float a0=roll[i][k],a1=roll[i+1][k];
                        float m0=i?.5f*(a1-roll[i-1][k]):0.f;
                        float m1=i<10?.5f*(roll[i+2][k]-a0):0.f;
                        v[k]=a0+h*(a1-a0)+u*(1.f-u)*((1.f-u)*m0-u*m1);
                        len+=v[k]*v[k];
                    }
                    v[3]=1.f;len=att_sqrt(len);
                    for(int k=0;k<4;k++)v[k]/=len;
                    attachment_multiply(pose+4,v,out);
                    for(int k=0;k<4;k++)pose[k+4]=out[k];
                    /* Sample entry orientation once. Nearby examples blend continuously.
                       Each row contains an F8 reference and three local corrections.
                       No dependency on the later choice of run or brake. */
                    static const float guide252[4][4][4]={
                        {{-0.75457152f, -0.64576442f, 0.11259534f, -0.03053556f}, {-0.04989243f, 0.04726670f, -0.04832739f, 0.99646428f}, {-0.00357985f, 0.02885889f, -0.02076058f, 0.99936147f}, {0.04381742f, 0.03445390f, 0.00598571f, 0.99842733f}},
                        {{-0.80267113f, -0.55703479f, -0.10786265f, -0.18383947f}, {0.01403275f, -0.00650115f, -0.00513291f, 0.99986723f}, {0.02305766f, 0.01193407f, 0.01449474f, 0.99955781f}, {0.02965691f, 0.02148938f, 0.01224294f, 0.99925411f}},
                        {{-0.84017105f, -0.47295948f, -0.06705467f, -0.25675984f}, {-0.00548895f, 0.00959618f, -0.03194756f, 0.99942841f}, {-0.03205553f, 0.01349615f, 0.00041989f, 0.99939488f}, {-0.01200452f, 0.00973989f, 0.01903543f, 0.99969929f}},
                        {{0.69289171f, 0.71271254f, -0.03631672f, 0.10306804f}, {-0.03288213f, 0.00601829f, 0.00754303f, 0.99941265f}, {0.00085695f, -0.00447681f, -0.00332719f, 0.99998408f}, {0.03686489f, 0.00269261f, -0.01130215f, 0.99925272f}}
                    };
                    if(!b->ready252&&f>=7.999f&&f<9.99f){
                        const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
                        const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,joint);
                        unsigned half=u16(a,HEADING)>>1;
                        float yaw[4]={0,world_sin(half),0,world_sin(half+16384)},rel[7],local[4],total=0;
                        if(attachment_relative_pose(parent,identity,rel)){
                            attachment_multiply(rel+3,yaw,local);
                            for(int j=0;j<4;j++){
                                float dot=0,m=0;
                                attachment_multiply(local,guide252[j][0],out);
                                for(int k=0;k<4;k++){dot+=out[k]*pose[4+k];m+=out[k]*out[k];}
                                float d=m>.01f?1.f-dot*dot/m:1.f;
                                d=(d>0?d:0)+.00055f;
                                b->blend252[j]=1.f/(d*d);total+=b->blend252[j];
                            }
                            for(int j=0;j<4;j++)b->blend252[j]/=(total+500.f);
                            b->ready252=1;
                        }
                    }
                    if(b->ready252&&f>8.f&&f<16.f){
                        unsigned a0=i-4,a1=a0+1;
                        float z[4]={0,0,0,1},nn=1;
                        for(int j=0;j<4;j++)for(int k=0;k<3;k++){
                            float x=a0?guide252[j][a0][k]:0;
                            float y=a1<4?guide252[j][a1][k]:0;
                            z[k]+=b->blend252[j]*(x+h*(y-x));
                        }
                        for(int k=0;k<3;k++)nn-=z[k]*z[k];
                        z[3]=att_sqrt(nn);
                        attachment_multiply(pose+4,z,out);
                        for(int k=0;k<4;k++)pose[4+k]=out[k];
                    }
                }
                b->stamp=sample_sequence;
            }
        }else b->actor=0;
    }
    /* Resolve the current wrist in hunter space. Interpolate once from
       the outgoing grip, never accumulate rotations from a prior draw. */
    if(role==9&&joint==12&&(motion==0x500+112||motion==0x500+113||motion==0x500+94)){
        static struct {void *a,*o;unsigned area,motion,stamp;float q[4],prev;} join323;
        unsigned running=motion==0x500+94;
        float f=real(a,FRAME);
        if(f>=0.f&&f<(running?10.f:24.f)){
            const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
            const float id[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            float rel[7],toLocal[4],q[4],out[4];
            unsigned half=u16(a,HEADING)>>1;
            float yaw[4]={0,world_sin(half),0,world_sin(half+16384)};
            if(attachment_relative_pose(matrix(a,joint),id,rel)){
                attachment_multiply(rel+3,yaw,toLocal);
                float at=running?24.f+f:f*24.f/22.f;
                unsigned n=(unsigned)at;
                float dot=0.f,r=0.f,t=1.f;
                if(!running){
                    unsigned fresh=join323.a!=a||join323.o!=object||join323.area!=byte(a,AREA)||
                        join323.motion!=motion||sample_sequence-join323.stamp>6u||f<join323.prev;
                    if(fresh){
                        float inv[4]={-toLocal[0],-toLocal[1],-toLocal[2],toLocal[3]};
                        attachment_multiply(inv,pose+4,join323.q);
                        join323.a=a;join323.o=object;join323.motion=motion;join323.area=byte(a,AREA);
                    }
                    join323.stamp=sample_sequence;join323.prev=f;
                    /* The two incoming poses point in different directions.
                       Take the short path to the first raised-blade pose. */
                    unsigned lead=motion==0x500+112?8:6;
                    if(at<lead){
                        t=enhanced_sheathe_ease(at,0.f,(float)lead);
                        n=lead;at=(float)lead;
                        for(int j=0;j<4;j++)dot+=join323.q[j]*start323[n][j];
                    }
                }
                for(int j=0;j<4;j++){
                    float u=start323[n][j]+(at-n)*(start323[n+1][j]-start323[n][j]);
                    q[j]=t*u+(dot<0?t-1:1-t)*join323.q[j];r+=q[j]*q[j];
                }
                if(r>.01f){
                    r=att_sqrt(r);for(int j=0;j<4;j++)q[j]/=r;
                    attachment_multiply(toLocal,q,out);
                    for(int j=0;j<4;j++)pose[j+4]=out[j];
                    center238(a,pose,12,running?1.f:enhanced_sheathe_ease(f,0.f,5.f),15.f);
                }
            }
        }
    }
    if(motion==0x500+PURSUIT_RUN_SLOT&&(role==9||role==10)){
        float f=real(a,FRAME);
        if(f>=0.f&&f<118.f){
            unsigned i=(unsigned)f;
            const float (*keys)[4]=sway253;
            if(role==10&&joint==2){
                unsigned j=i<117?i+1:i;
                float q[4],dst[4],len=0;
                for(int k=0;k<4;k++){
                    q[k]=keys[i][k]+(keys[j][k]-keys[i][k])*(f-i);
                    len+=q[k]*q[k];
                }
                if(len>.01f){
                    len=att_sqrt(len);for(int k=0;k<4;k++)q[k]/=len;
                    if(role==10)attachment_multiply(q,pose+4,dst);
                    for(int k=0;k<4;k++)pose[k+4]=role==10?dst[k]:q[k];
                    if(role==10){stride253[10]=f;stride253[11]=q[3];}
                }
            }
            if(role==9&&joint==12){
                const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
                float w=enhanced_sheathe_ease(f,0.f,1.9f);
                stride253[0]=f;
                stride253[1]=center238(a,pose,joint,w,15.f);
                stride253[2]=center238(a,pose,joint,0,6.f);
                const float *hip=matrix(a,0),*neck=matrix(a,3);
                if(hip&&neck){
                    unsigned h=u16(a,HEADING);
                    float sn=world_sin(h),cs=world_sin(h+16384);
                    float x=neck[12]-hip[12],z=neck[14]-hip[14];
                    stride253[3]=x*cs-z*sn;stride253[4]=neck[13]-hip[13];
                    stride253[5]=x*sn+z*cs;
                }
                for(int j=0;j<4;j++)stride253[6+j]=pose[4+j];
            }
        }
    }
    /* The arrival clip enters at F21. Spread its sharp back-joint
       roll over the full planted step. Leave F0 obstruction stops alone. */
    if(role==10){
        static struct {void *actor,*obj;unsigned area,seq;float start[16],prev;} stop248;
        float f=real(a,FRAME);
        unsigned recent=stop248.actor==a&&stop248.obj==object&&stop248.area==byte(a,AREA)&&
                        sample_sequence-stop248.seq<=6u;
        if(motion==0x500+PURSUIT_RUN_SLOT){
            stop248.actor=a;stop248.obj=object;stop248.area=byte(a,AREA);
            stop248.prev=-1;stop248.seq=sample_sequence;
        }else if(recent&&motion==0x500+PURSUIT_BRAKE_SLOT&&f>=21.f&&f<35.f&&f>=stop248.prev){
            if(stop248.prev<0.f&&f<24.f){
                for(unsigned i=0;i<16;i++)stop248.start[i]=real(object,0xb0+4*i);
                stop248.prev=f;
            }
            if(stop248.prev>=0.f){
                const float *parent=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,joint);
                float rel[7],dot=0,norm=0,t=(f-21.f)/14.f;
                if(attachment_relative_pose(parent,stop248.start,rel)){
                    /* Keep the point passing through the back harness stationary
                       in the incoming socket, rather than rotating at the mouth. */
                    float seat[3]={0,0,80.f*pose[10]},before[3],after[3];
                    attachment_rotate(pose+4,seat,before);
                    for(int k=0;k<4;k++)dot+=rel[3+k]*pose[4+k];
                    for(int k=0;k<4;k++){
                        float q=rel[3+k]*(1-t)+(dot<0?-t:t)*pose[4+k];norm+=q*q;pose[4+k]=q;
                    }
                    if(norm>.01f){norm=att_sqrt(norm);for(int k=0;k<4;k++)pose[4+k]/=norm;}
                    attachment_rotate(pose+4,seat,after);
                    for(int k=0;k<3;k++)pose[k]+=before[k]-after[k];
                }
                stop248.prev=f;stop248.seq=sample_sequence;
            }
        }else stop248.actor=0;
    }
    if(role==9&&joint==12){
        float f=real(a,FRAME);
        if(motion==0x500+RADIANCE_FLASH_SLOT&&f>13.f&&f<47.f){
            unsigned id=release309();
            if(id==12||id==15){
                float w=enhanced_sheathe_ease(f,13.f,16.5f)*(1.f-enhanced_sheathe_ease(f,37.f,47.f));
                align309(a,pose,finish309[id==15],27,f-13.f,w);
            }
        }else if(motion==0x500+40&&finish_musou309(40)&&f>=0.f&&f<5.f){
            /* The native blend can put the blade on the opposite side at entry. */
            align309(a,pose,turn309,5,f,1.f-enhanced_sheathe_ease(f,3.f,5.f));
        }else if(motion==0x500+40&&(finish_musou309(40)||finish_musou309(41))&&f>28.f&&f<=34.1f){
            align309(a,pose,join309,6,f-28.f,enhanced_sheathe_ease(f,28.f,30.f));
        }else if(motion==0x500+41&&finish_musou309(41)&&f>=0.f&&f<20.f){
            align309(a,pose,seat309,20,f,1.f-enhanced_sheathe_ease(f,18.f,20.f));
        }else if(motion==0x500+PURSUIT_BRAKE_SLOT&&f>=21.f&&arrival309()){
            align309(a,pose,stop309,20,f-21.f,enhanced_sheathe_ease(f,21.f,25.f));
        }
    }
    if(probe312&&role==9&&(motion==0x500+41||motion==0x500+32||motion==0x500+230||motion==0x500+79||motion==0x500+93)){
        const unsigned js[8]={2,5,6,7,8,10,11,12};
        for(unsigned j=0;j<8;j++){
            const float *p=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,js[j]);
            if(p)for(unsigned i=0;i<16;i++)bones312[j*16+i]=p[i];
        }
        bones312[128]=motion-0x500;bones312[129]=real(a,FRAME);bones312[130]=sample_sequence;bones312[131]=support312.actor==a?support312.model:0;
    }
    if((motion==0x500+41||motion==0x500+32) && (role==9||role==10)){
        unsigned left=role==10;
        if(joint==(left?8:12)&&real(a,FRAME)<20.f&&finish_musou309(41))guide310(a,pose,joint,real(a,FRAME));
        const float *hand=((const float *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,left?8:12);
        if(hand){
            for(unsigned i=0;i<3;i++)hands310[4*left+i]=hand[12+i]+(left?5.790964f:-5.790964f)*hand[i]-2.860127f*hand[4+i]-.117639f*hand[8+i];
            hands310[4*left+3]=real(a,FRAME);
        }
    }
    if(role==9&&holds235(a)){
        float f=real(a,FRAME);
        if(f>=36.f&&f<=90.f){
            float w=enhanced_sheathe_ease(f,36,40)*(1-enhanced_sheathe_ease(f,57,64));
            palm238[0]=f;palm238[1]=center238(a,pose,joint,w,32.f);
            palm238[2]=center238(a,pose,joint,0,32.f);palm238[3]=joint;palm238[4]=motion-0x500;palm238[5]=sample_sequence;
        }
    }
#endif
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    if(role==9||role==10){
        static struct { void *actor;unsigned area,stamp;float amount;} pivot313;
        float f=real(a,FRAME),w=0.f;
        unsigned cut=motion==0x500+93;
        unsigned hold314=holds235(a),walk314=hold314==10;
        if(hold314==13||walk314){
            w=walk314?enhanced_sheathe_ease(f,24.f,39.f):enhanced_sheathe_ease(f,31.f,51.f);
            pivot313.actor=a;pivot313.area=byte(a,AREA);pivot313.stamp=sample_sequence;pivot313.amount=w;
        }else if(cut&&f>=0.f&&f<9.2f&&last238.actor==a&&(last238.id==13||last238.id==10)&&pivot313.actor==a&&
            pivot313.area==byte(a,AREA)&&sample_sequence-pivot313.stamp<=65u&&alive244(a,f))
            w=pivot313.amount*(1.f-enhanced_sheathe_ease(f,0.f,9.2f));
        if(w>0.f){
            const float *(*matrix)(void *,u32)=(const float *(*)(void *,u32))(*(uptr **)a)[0x54/4];
            float rel[7];const float *m=matrix(a,joint),*r=matrix(a,12);
            if(m&&r&&attachment_relative_pose(m,r,rel)){
                float palm[]={-5.790964f,-2.860127f,-.117639f},rp[3];
                attachment_rotate(rel+3,palm,rp);
                unsigned ang=(unsigned)(16384.f*w);
                float step[]={world_sin(ang),0,0,world_sin(ang+16384)},q[4],axis[]={0,0,1},v[3];
                if(cut&&pivot313.amount>=.999f){
                    // Match the releasing pose at F9.2, maintaining separate tracks after F6.
                    float t=f/1.15f;unsigned j=t<8.f?(unsigned)t:7;
                    const float *l=exit313[role-9][j],*b=exit313[role-9][j+1];
                    float norm=0;
                    for(unsigned k=0;k<4;++k){step[k]=l[k]+(b[k]-l[k])*(t-j);norm+=step[k]*step[k];}
                    norm=1.f/att_sqrt(norm);for(unsigned k=0;k<4;++k)step[k]*=norm;
                }
                attachment_multiply(pose+4,step,q);attachment_rotate(q,axis,v);
                float phase314=walk314?31.f+(f-24.f)*(20.f/15.f):f;
                float carry=cut?(support312.actor==a&&support312.slot==93&&support312.model==2&&pivot313.amount>=.999f?
                    1.f-enhanced_sheathe_ease(f,5.75f,9.2f):w):(role==9?enhanced_sheathe_ease(phase314,31.f,34.f):enhanced_sheathe_ease(phase314,40.f,54.f));
                // The stone guard extends into the usual grip. Move both hands onto its narrow section.
                float reach=2.3f+(model312(a)==178?22.7f:6.7f)*w;
                if(!cut&&role==10&&carry<1.f){
                    float hand[7],lp[3],anchor[]={5.790964f,-2.860127f,-.117639f};
                    const float *left=matrix(a,8);
                    if(left&&attachment_relative_pose(m,left,hand)){
                        attachment_rotate(hand+3,anchor,lp);
                        float t=enhanced_sheathe_ease(phase314,31.f,36.f);
                        for(unsigned k=0;k<3;++k)pose[k]+=t*(hand[k]+lp[k]-55.f*v[k]-pose[k]);
                    }
                }
                for(unsigned k=0;k<3;k++)pose[k]+=(rp[k]+rel[k]+reach*v[k]-pose[k])*carry;
                for(unsigned k=0;k<4;k++)pose[k+4]=q[k];
            }
        }
    }
#endif

#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    /* Align both halves of the wide guard ahead of the draw. */
    if(motion==0x500+230&&(role==9||role==10)&&holds235(a)==13&&fit319(a)==1){
        float t=enhanced_sheathe_ease(real(a,FRAME),33.f,55.f);
        unsigned k=(unsigned)(15474.f*t);
        float z[4]={0,0,world_sin(k),world_sin(k+16384)},q[4];
        attachment_multiply(pose+4,z,q);
        for(unsigned i=0;i<4;i++)pose[4+i]=q[i];
    }
    /* EX60 transfers the grip while EX12/15 swing with the left hand.
       Never inherit the old right-hand blade or back-mounted scabbard
       correction during the draw. The two parents overlap at the return. */
    if(motion==0x500+93 && support312.actor==a && support312.slot==93 &&
       byte(a,AREA)==support312.area && (role==9||role==10) &&
       (support312.model==1||support312.model==2)){
        float f=real(a,FRAME);
        if(f>=0.f&&f<=52.001f){
            unsigned ix318=role-9;
            unsigned select=ix318?(f>=36.0f||(support312.model==1&&f<3.75f)):(f>=42.0f);
            joint=ix318?(select?2:12):(select?12:8);
            float t=f*4.f;
            unsigned j=t<208.f?(unsigned)t:207;
            float frac=t-j;
            unsigned which=fit319(a);
            const float (*src)[2][7]=which?mount319[which-1][support312.model-1][ix318]:support318[support312.model-1][ix318];
            const float *one=src[j][select],*two=src[j+1][select];
            float dot=0.f,len=0.f;
            for(unsigned i=0;i<3;i++)pose[i]=one[i]+frac*(two[i]-one[i]);
            for(unsigned i=3;i<7;i++)dot+=one[i]*two[i];
            for(unsigned i=3;i<7;i++){
                float z=(1.f-frac)*one[i]+(dot<0.f?-frac:frac)*two[i];
                pose[i+1]=z;len+=z*z;
            }
            if(len>.001f){
                float inv=1.f/att_sqrt(len);
                for(unsigned i=4;i<8;i++)pose[i]*=inv;
            }
            if(ix318){
                float in=support312.model==1?enhanced_sheathe_ease(f,1.4f,4.4f):1.f;
                float size=.8f+.2f*in*(1.f-enhanced_sheathe_ease(f,32.5f,37.5f));
                for(unsigned i=8;i<11;i++)pose[i]=size;
            }
        }
    }
#endif
    attachment_native[ix].object=(u32)(uptr)object;attachment_native[ix].owner=owner;
    for(unsigned i=0;i<12;++i)attachment_native[ix].pose[i]=word(object,0x40+4*i);
    attachment_native[ix].previous=word(object,0x13c8);
    attachment_native[ix].joint=word(object,0x13cc);
    attachment_native[ix].kind=word(object,0x13d4);
    attachment_native[ix].cache=word(object,0x1408);attachment_native[ix].active=1;
    for(u32 i=0;i<12;++i)*(float *)((uptr)object+0x40+4*i)=pose[i];
    put(object,0x13c8,word(object,0x13cc));put(object,0x13cc,joint);
    u32 kind=role==10||closed?2:1;
#if ML_ASCENDANCE_PROTOTYPE
    if(role==9&&motion==0x57f&&joint==12&&attachment_native[ix].kind==0)kind=0;
#endif
    put(object,0x13d4,kind);put(object,0x1408,0);
    ((void (*)(void *,void *,u32))(*(uptr **)object)[0x48/4])(object,a,joint);
    /* The outer native update still owns weapon animation, visibility,
     * matrix evaluation and its base update. Never run those twice. */
    return result;
}
static u32 preview_equipment_motion(void *object,u32 owner,u32 c,u32 d)
{
    void *a=(void *)(uptr)owner;
    if(word(object,0x13d0)==9&&local_supported(a)){
        unsigned motion=u16(a,MOTION);float frame=real(a,FRAME);
#if ML_WORLD_COMBAT && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
        if(world_valor_sheathe_grip(a)){
            /* Independent equipment animation: keep only the drawn blade
             * layer. Do not sample the native closed-weapon event track. */
            NativeLayer bind=(NativeLayer)(main_base+0x954640);
            if(u16(object,0x5f4)!=0xffffu)bind(object,1,0xffffu,0,0,0,1);
            if(u16(object,MOTION)!=1u)bind(object,0,1u,0,0,0,1);
            put(object,0x13c4,5001u);
            return 0;
        }
#endif
#if ML_WILDS_MOVES
        if(ported_round_motion(motion)||motion==0x500+127){
            /* The native blade layers still use GU's uncut animation. */
            float *clock=(float *)((uptr)a+FRAME);
            if(motion!=0x500+148&&frame>=W_ROUND_TAIL_FRAME&&shortened_round(a,motion))
                *clock=frame+W_ROUND_CUT_FRAMES;
            *(uint16_t *)((uptr)a+MOTION)=0x500+127;
            u32 result=original_equipment_motion(object,owner,c,d);
            *(uint16_t *)((uptr)a+MOTION)=(uint16_t)motion;
            *clock=frame;
            return result;
        }
        unsigned wilds=0;
        for(unsigned i=0;i<sizeof(wilds_clips)/sizeof(*wilds_clips);++i)
            if(motion==0x500+wilds_clips[i].slot){wilds=1;break;}
#if ML_ASCENDANCE_PROTOTYPE
        wilds|=musou_clip(motion)!=0||radiance_pursuit_pose(motion)||double_draw_motion(motion);
#endif
        if(wilds||focus_walk_clip(motion)||(motion>=0x51a&&motion<=0x51d&&u16(a,STATE)==16)){
            unsigned closed=(motion==0x500+250&&frame>=W_RELEASE_SHEATHE_FRAME)||
                (motion==0x500+219&&frame>=W_DEMO_ROUND_SEAT);
#if ML_ASCENDANCE_PROTOTYPE
            closed|=motion==0x500+DOUBLE_DRAW_RETURN&&frame>=18;
#endif
            if(u16(object,0x5f4)!=0xffffu)
                ((NativeLayer)(main_base+0x954640))(object,1,0xffffu,0,0,0,1);
            if(u16(object,MOTION)!=(closed?0:1))
                ((NativeLayer)(main_base+0x954640))(object,0,closed?0:1,0,0,0,1);
            put(object,0x13c4,5000u+motion-0x500);return 0;
        }
#endif
#if ML_ASCENDANCE_PROTOTYPE
        if(motion==0x500+RADIANCE_WALK_SLOT){
            /* Frames below the stance carry the sheathe entry, so the attachment
             * must follow the entry instead of snapping to the finished stance. */
            motion=0x500+RADIANCE_HOLD_SLOT;
            if(frame>=RADIANCE_HOLD_FRAME||!(frame>=0))frame=RADIANCE_HOLD_FRAME;
        }
        else if(motion==0x500+ENHANCED_SHEATHE_SLOT)motion=0x500+RADIANCE_HOLD_SLOT;
        else if(motion==0x500+RADIANCE_FLASH_SLOT){motion=0x500+RADIANCE_FLASH_DONOR;frame=radiance_flash_sample(frame);}
#endif
        if((motion>>8)==5&&frame>=0&&frame<10000)
        for(unsigned i=0;i<sizeof(ml_attachment_clips)/sizeof(*ml_attachment_clips);++i){
            const MLAttachmentClip *clip=ml_attachment_clips+i;
            if(clip->slot!=motion-0x500)continue;
            unsigned n=(unsigned)frame;if(n>=clip->frames)n=clip->frames-1;
            int source=ml_attachment_weapon_motion[clip->offset+n];
            if(source<0||source>3)break;
            unsigned target=source<2?(unsigned)source:220u+(unsigned)source-2u;
            if(!((u32 (*)(void *,u32))(main_base+0x953b10))(object,target))break;
            /* Native fallback keeps a second layer101 (drawn pose). Leaving
             * it active overrides our blade scale even when layer0 advances.
             * Match native308d10's missing-secondary handling for private clips;
             * ordinary body motion will restore its own secondary layer. */

            if(u16(object,0x5f4)!=0xffffu)
                ((NativeLayer)(main_base+0x954640))(object,1,0xffffu,0,0,0,1);
            unsigned body=5000u+clip->slot;
            if(source>=2||u16(object,MOTION)!=target||word(object,0x13c4)!=body){
                float age=source<2?0:(float)ml_attachment_weapon_age[clip->offset+n]+frame-(float)n;
                if(age>10)age=10;
                if(u16(object,MOTION)!=target||word(object,0x13c4)!=body)
                    ((NativeLayer)(main_base+0x954640))(object,0,target,0,0,age,1);
                /* Native308bf4 synchronizes a weapon by writing requested
                 * frame4fc and setting4bc bit4, retaining normal rate1.
                 * Source306[73,80) and307..311[0,8) have body/weapon rate1. */
                if(source>=2){
                    *(float *)((uptr)object+0x4fc)=age;
                    put(object,0x4bc,word(object,0x4bc)|0x10u);
                }
            }
            put(object,0x13c4,body);
            return 0;
        }
    }
    return original_equipment_motion(object,owner,c,d);
}
#endif
static u32 preview_equipment(void *object,u32 b,u32 c,u32 d)
{
    void *a=(void *)(uptr)word(object,0x30);u32 role=word(object,0x13d0);
    if((role!=9&&role!=10)||!local_supported(a))return original_equipment(object,b,c,d);
    u32 result=original_equipment(object,b,c,d);
#if ML_WORLD_COMBAT
    return result; /* Combat builds do not need per-bone preview telemetry. */
#else
    static void *objects[2];static u32 motions[2],bins[2];
    u32 ix=role-9,motion=u16(a,MOTION);float frame=real(a,FRAME);
    if((motion>>8)!=5||!(frame>=0&&frame<10000))return result;
    if(motion==0x501&&frame>=1)return result;
    u32 bin=(u32)frame/32;
    if(objects[ix]==object&&motions[ix]==motion&&bins[ix]==bin)return result;
    objects[ix]=object;motions[ix]=motion;bins[ix]=bin;
    log_event("equip_state",(u32)(uptr)object,role,motion,word(object,0x13cc));
    log_event("equip_clock",(u32)(uptr)object,word(a,FRAME),word(object,0x13d4),(u32)(uptr)a);
    log_event("equip_motion",(u32)(uptr)object,word(object,0x4b4),word(object,0x500),word(object,0x110));
    for(u32 i=0;i<4;++i)
        log_event("equip_pose",(u32)(uptr)object,word(object,0x40+i*12),word(object,0x44+i*12),word(object,0x48+i*12));
    if(motion==0x5e6&&bin==3){
        const void *parent=((const void *(*)(void *,u32))(*(uptr **)a)[0x54/4])(a,word(object,0x13cc));
        if(parent)for(u32 i=0;i<4;++i)
            log_event("equip_parent",(u32)(uptr)object,word(parent,i*16),word(parent,i*16+4),word(parent,i*16+8));
        log_event("equip_actor",(u32)(uptr)object,word(a,0x40),word(a,0x44),word(a,0x48));
    }
    return result;
#endif
}
#endif
static unsigned stick_world_heading(void *a)
{
    u32 target=word(a,TARGET);
    ((void (*)(void *))(main_base+0x27f678))(a);
    unsigned heading=u16(a,TARGET);
    put(a,TARGET,target);
    return heading;
}

static MLObservation observe(void *a,unsigned direction)
{
    MLObservation o={0};o.actor=(u32)(uptr)a;
    o.epoch=byte(a,AREA);o.sample_sequence=sample_sequence;
    o.bind_generation=a==bind_actor?bind_generation:0;
    o.native_action=u16(a,ACTION);o.motion=u16(a,MOTION);o.phase=byte(a,5);
    o.held=held;
#if ML_ASCENDANCE_PROTOTYPE
    if((o.held&ML_ZR)&&ascendance_uses_trigger(a))o.held&=~ML_ZR;
#endif
    o.gauge=word(a,0x2780);o.heading=u16(a,HEADING);o.input_heading=o.heading;
    o.animation_frame=real(a,FRAME);o.simulation_delta=real(a,0x1c);
    /* Native thrust f_139a5fc calls f_b50bcc(actor+0x4b0): byte6 bit2. */
    o.motion_finished=(byte(a,0x4b6)>>2)&1;
    o.magnitude=(unsigned)(int)(int16_t)u16(a,0x1410);
    if(o.magnitude>128)o.magnitude=0;
    o.eligible=pad_valid&&u16(a,STATE)==16&&(byte(a,DRAWN)&1)&&
        (int16_t)u16(a,HP)>0&&!(word(a,AIR)&0x400);
    if(direction&&o.magnitude>=50)o.input_heading=stick_world_heading(a);
    return o;
}
#if ML_WORLD_COMBAT
static struct {
 void *actor;
 unsigned area,gen,key,age,stamp,from,slot,action,main,second,reverse183,return183,linked184,pending184,step185;
 float end,start;
} basic171;
struct RootKey177 {float x,y,z;u32 duration;};
#include "roots177.h"
static struct {void *actor,*bank,*orig;unsigned slot; u32 desc[16],tr[21][9];} body177;
static void reset177(void *a){
 if(body177.actor!=a)return;
 void *r=(void *)(uptr)word(a,0xf18);
 void *l=r?(void *)(uptr)word(r,0x64):0;
 unsigned off=8+4*body177.slot;
 if(l&&l==body177.bank&&word(l,off)==(u32)(uptr)body177.desc)put(l,off,(u32)(uptr)body177.orig);
 body177.actor=0;
}
static unsigned ordinary177(void *a,unsigned n){
 unsigned act=u16(a,ACTION);
 return u16(a,STATE)==16&&((n==105&&act==4)||(n==107&&act==25)||(n==102&&act==5&&!basic171.second));
}
static void select177(void *a,unsigned n){
 reset177(a);
 if(!ordinary177(a,n))return;
 void *r=(void *)(uptr)word(a,0xf18);
 void *l=r?(void *)(uptr)word(r,0x64):0;
 if(!l||word(l,0)!=0x00544d4c||u16(l,6)<=n)return;
 void *d=(void *)(uptr)word(l,8+n*4);
 unsigned count=n==105?131:n==107?137:161;
 if(!d||word(d,4)!=21||word(d,8)!=count)return;
 void *t=(void *)(uptr)word(d,0);
 if(!t||word(t,0)!=0xff000404u)return;
 const struct RootKey177 *p=n==105?root105:n==107?root107:root102;
 for(unsigned i=0;i<16;i++)body177.desc[i]=word(d,i*4);
 for(unsigned i=0;i<21;i++)for(unsigned j=0;j<9;j++)body177.tr[i][j]=word(t,36*i+j*4);
 body177.desc[0]=(u32)(uptr)body177.tr;
 u32 *root=body177.tr[0];root[0]=0xff000403u;root[2]=count*16;root[3]=(u32)(uptr)p;root[8]=0;
 root[4]=root[5]=root[6]=root[7]=0;
 body177.desc[4]=word((void *)(p+count-1),0);body177.desc[6]=word((void *)(p+count-1),8);
 body177.actor=a;body177.bank=l;body177.orig=d;body177.slot=n;
 put(l,8+n*4,(u32)(uptr)body177.desc);
}
static void shape177(void *a){
 if(body177.actor!=a||!ordinary177(a,body177.slot)||u16(a,MOTION)!=0x500+body177.slot||!byte(a,0x3025))return;
 void *r=(void *)(uptr)word(a,0x319c);
 void *l=r?(void *)(uptr)word(r,0x64):0;
 if(l&&word(l,8)==20&&word(l,16+17*8)==4&&word(l,16+18*8)==4&&word(a,0x30a8)==0)
    put(a,0x30a8,body177.slot==107?18:17);
}

/* Transition clips have no collision of their own. Preserve the native
   attack row and flags, and arm only its destination animation. */
static struct {void *actor;unsigned area,action,row,flags,id;} strike176;
static void park176(void *a){
 if(basic171.slot&&basic171.actor==a&&strike176.actor==a&&
    basic171.area==byte(a,AREA)&&strike176.area==basic171.area&&
    strike176.action==basic171.action&&strike176.id==u16(a,0x3054))
    *(unsigned char *)((uptr)a+0x3025)=0;
}
static void basic_resume171(void *a){
 if(basic171.actor!=a)return;
 if(basic171.area!=byte(a,AREA)||u16(a,STATE)!=16){
    basic171.actor=0;basic171.key=basic171.slot=basic171.second=0;return;
 }
 if(!basic171.slot)return;
 if(u16(a,ACTION)!=basic171.action||u16(a,MOTION)!=0x500+basic171.slot){
    basic171.slot=0;return;
 }
 float f=real(a,FRAME);
 if(f+(basic171.slot==29?2.1f:1.1f)<basic171.end)return;
 park176(a);
 unsigned ready=strike176.actor==a&&strike176.area==basic171.area&&
    strike176.action==basic171.action&&strike176.id==u16(a,0x3054);
 basic171.slot=0;
 select177(a,basic171.main);
 original_layer(a,0,5000+basic171.main,0x81,0.f,basic171.start,1.f);
 if(ready&&u16(a,MOTION)==0x500+basic171.main&&u16(a,ACTION)==basic171.action&&
    u16(a,0x3054)==strike176.id){
    ((void (*)(void *,u32,u32,u32))(main_base+0x2b7240))(a,0,strike176.row,strike176.flags);
 }
 ++bind_generation;
}
#include "world_adapter.inc"
#if ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
static unsigned fit319(void *a){
    const PursuitBladeTip *b=pursuit_core_blade(a);
    if(!b)return 0;
    const char *s=(const char *)pursuit_tip_model+8;
    float z=b->tip[2],x=b->tip[0];
    if(z>266.7f&&z<267.1f&&x>39.4f&&x<39.9f&&world_resource_path(s,"weapon/w07/swo123/ken123"))return 1;
    if(z>264.8f&&z<265.3f&&x>46.1f&&x<46.6f&&world_resource_path(s,"weapon/w07/swo128/ken128"))return 2;
    if(z>235.6f&&z<236.1f&&x>34.3f&&x<34.9f&&world_resource_path(s,"weapon/w07/swo170/ken170"))return 3;
    return 0;
}
static unsigned route317(void *a){
    if(world.slot!=93||ascendance.valor_flash)return 0;
    if(lead52())return 1;
    return flash22_active()==15&&last238.actor==a&&last238.id==13&&last238.area==byte(a,AREA)&&sample_sequence-last238.stamp<=8u?2:0;
}
static unsigned release309(void){
    return world.slot==RADIANCE_FLASH_SLOT&&!ascendance.valor_flash ? flash22_active() : 0;
}
static unsigned finish_musou309(unsigned slot){
    return world.slot==slot&&((slot==40&&musou.phase==MUSOU_CUT)||(slot==41&&musou.phase==MUSOU_SEAT));
}
static unsigned arrival309(void){
    return world.slot==PURSUIT_BRAKE_SLOT&&!radiance_pursuit.brake_cancel;
}
#endif
#endif
static u32 request_hook(void *a,u32 state,u32 action,u32 flags)
{
    if(!installed||!local_supported(a))return original_request(a,state,action,flags);
    /* Requests can precede the post-poll hook. Refresh bits without adding
     * another simulation sample or advancing any buffered-key timer. */
#if ML_WORLD_COMBAT && ML_WILDS_MOVES
    valor_guard_sync(a);
    /* A queued native follow can re-enter through the submitting path. */
    if((w_valor_third_action(state,action)||w_valor_alternate_third_action(state,action))&&
       (valor_guard_second(a)||(valor_release_link.actor==a&&
        valor_release_link.stage==W_VALOR_RELEASE_SECOND))){
        ml_pad_read();
        MLObservation raw=observe(a,0);
        if(valor_release_input(a,&raw,0))return 0;
    }
#endif
    if(submitting)return original_request(a,state,action,flags);
    ml_pad_read();
#if ML_WORLD_COMBAT
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
    if(state==1&&action==85&&hunter_style(a)==5&&
       (byte(a,DRAWN)&1||world_valor_rise_active(a)))world_valor_item_begin(a);
    if(world_valor_rise_active(a)){
        unsigned old_state=u16(a,STATE),old=u16(a,ACTION),bits=ml_pad_raw_bits();
        unsigned evade=old_state==1&&old==VALOR_SHEATHE_EVADE;
        unsigned recovery=evade||(old_state==2&&old==48)||
            ((old_state==1||old_state==2)&&old<=5);
        unsigned fresh=(bits&~wilds_input_previous&PAD_Y)!=0;
        if(!evade&&(fresh||(bits&PAD_X)||(bits&PAD_A)||(bits&PAD_B)))
            valor_rise.actor=0;
        else if(recovery&&world_valor_rise_sheathe(state,action)){
            if(evade&&real(a,FRAME)<VALOR_SHEATHE_RECOVER_FRAME)return 0;
            log_event("valor_rise_keep_drawn",(u32)(uptr)a,old,action,old_state);
            if(byte(a,DRAWN)&1){
                if(old_state==1&&old==0)return 0;
                return original_request(a,1,0,0);
            }
            return 0;
        }
    }
#endif
    if(world_request(a,state,action,flags))return 0;
#if ML_WORLD_INPUT_VM
#if ML_WILDS_MOVES
    if(!world.move&&world_aerial_native_priority(a))return original_request(a,state,action,flags);
    if(world_focus_native_input(a,state,action,flags))return 0;
    unsigned aim;
    if(state==16&&w_guild_attack(action)&&(byte(a,DRAWN)&1)&&!(word(a,AIR)&0x400)&&
       world_focus_heading(a,&aim)){
        put(a,HEADING,aim);put(a,TARGET,aim);
    }
#endif
    return original_request(a,state,action,flags);
#endif
#endif
    MLObservation o=observe(a,0);
    if(o.eligible&&o.native_action==4&&o.motion==0x569&&state==16&&
       ((action>=8&&action<=14)||action==28||action==29))
        log_event("native_fade_offer",o.actor,action,(u32)o.animation_frame,word(a,0x2514));
    if(ml_should_filter(&controller,&o,state,action))return 0;
    /* No decisions, input consumption or delayed native requests here. */
    ml_reset(&controller);
    return original_request(a,state,action,flags);
}
#if ML_WORLD_COMBAT && ML_ASCENDANCE_PROTOTYPE
static void *ascendance_native_round_actor;
#endif
static uptr __attribute__((pcs("aapcs-vfp"))) layer_hook(void *a,u32 layer,u32 motion,u32 flags,float blend,float start,float speed)
{
#if ML_ANIMATION_PREVIEW
    /* Disposable visual experiment only. Never enabled in the normal build.
     * The native thrust handler is used as a playback host, not a combat
     * implementation. Only use with the matching event-free preview ARC. */
    static u32 preview_index;
    static const u32 preview_slots[]={224,225,226,227,228,229,230,238,239,240,241,242,243,244,245};
    if(layer==0&&motion!=0xffffu&&local_supported(a)){
        log_event("preview_layer_input",(u32)(uptr)a,motion,u16(a,ACTION),flags);
        if(motion==5105u&&u16(a,ACTION)==4){
            u32 slot=preview_slots[preview_index%15];
            void *resource=(void *)(uptr)word(a,0xf04+5*4);
            u32 bank=resource?word(resource,0x64):0;
            if(bank&&word((void *)(uptr)bank,0)==0x00544d4c&&
               u16((void *)(uptr)bank,6)>slot&&word((void *)(uptr)bank,8+4*slot)){
                motion=5000u+slot;++preview_index;blend=0;
                log_event("preview_bind",(u32)(uptr)a,slot,preview_index,motion);
            }
        }
    }
#endif
#if ML_WORLD_COMBAT
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
    /* Exit of the valor sheathe into the drawn idle: 7 was too stiff (the pose
     * snapped the last frames into idle instead of easing), so the tail now blends
     * over 12. */
    if(!layer&&motion==5001&&world_valor_sheathe_owned(a)&&valor_sheathe.recovery_sample&&
       sample_sequence-valor_sheathe.recovery_sample<=6&&u16(a,STATE)==1&&u16(a,ACTION)==0&&blend<12.f){
        flags|=0x81u;blend=12.f;
        valor_sheathe.recovery_sample=0;
    }
#endif
#if ML_WILDS_MOVES
    if(!layer&&motion!=0xffffu&&art_entry_blend.owner==a){
        unsigned valid=art_entry_blend.epoch==byte(a,AREA)&&sample_sequence-art_entry_blend.sample<=8u;
        if(valid&&u16(a,STATE)==art_entry_blend.group&&u16(a,ACTION)==art_entry_blend.action){
            art_entry_blend.owner=0;
            float previous_blend=blend;
            if(blend<6.f){flags|=0x81u;blend=6.f;}
            (void)previous_blend;
            log_event("hunter_art_entry_blend",(u32)(uptr)a,motion,(u32)previous_blend,(u32)blend);
        }else if(!valid)art_entry_blend.owner=0;
    }
#endif
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
    if(!layer&&motion!=0xffffu&&round_walk.actor==a){
        if(round_walk.area==byte(a,AREA)&&sample_sequence-round_walk.sample<=4&&
           u16(a,MOTION)==1u&&motion==3u)round_walk.active=1;
        else round_walk.actor=0;
    }
#endif
    if(!layer && world_idle_actor==a && motion!=0xffffu){
        world_idle_actor=0;
        if(world_idle_epoch==byte(a,AREA)&&u16(a,MOTION)==world_idle_motion){
            log_event("world_idle_bind",(u32)(uptr)a,motion,flags,(u32)blend);
            unsigned release_idle=world_idle_motion==0x500+250;
            unsigned round_idle=world_idle_motion==0x500+219&&motion==1u;
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
            if(round_idle)
                round_walk=(__typeof__(round_walk)){.actor=a,.area=byte(a,AREA),.sample=sample_sequence};
#endif
            float idle_blend=release_idle?((byte(a,DRAWN)&1)?VALOR_RELEASE_BODY_BLEND:12.f):round_idle?6.f:8.f;
            if((motion==5001u||(release_idle&&motion==1u)||round_idle)&&blend<idle_blend){
                flags|=0x81u;blend=idle_blend;
                if(round_idle)log_event("round_idle_blend",(u32)(uptr)a,motion,flags,(u32)blend);
            }
        }
    }
#endif
#if ML_WILDS_MOVES
    if(!layer&&motion==5004u&&u16(a,MOTION)==0x501&&valor_release_grip.actor==a&&
       valor_release_grip.area==byte(a,AREA)&&valor_release_grip.elapsed<VALOR_RELEASE_GRIP_HOLD&&blend<10.f){
        flags|=0x81u;blend=10.f;
        log_event("valor_release_walk_blend",(u32)(uptr)a,motion,flags,(u32)blend);
    }
#if ML_ASCENDANCE_PROTOTYPE
    if(!layer&&motion==42&&release_walk_turn.actor==(u32)(uptr)a&&
       release_walk_turn.epoch==byte(a,AREA)&&!release_walk_turn.source){
        release_run_join=(__typeof__(release_run_join)){.actor=(u32)(uptr)a,.epoch=byte(a,AREA)};
        if(blend<7){
            flags|=0x81u;blend=7;
            log_event("release_walk_blend",(u32)(uptr)a,motion,flags,(u32)blend);
        }
    }
    if(!layer&&motion==4&&u16(a,MOTION)==42&&u16(a,STATE)==2&&u16(a,ACTION)==5&&
       release_run_join.actor==(u32)(uptr)a&&release_run_join.epoch==byte(a,AREA)&&release_run_join.last_sample){
        if(blend<5){flags|=0x81u;blend=5;}
        log_event("release_run_blend",(u32)(uptr)a,motion,flags,(u32)blend);
    }
    if(!layer&&motion!=0xffffu&&step_foresight_round.actor==a){
        if(step_foresight_round.stage==1&&step_foresight_round.epoch==byte(a,AREA)&&
           motion==5127&&start==0&&u16(a,MOTION)==0x500+224&&
           u16(a,STATE)==16&&u16(a,ACTION)==30){
            step_foresight_round.stage=2;step_foresight_round.last_frame=-1;
        }else step_foresight_round.actor=0;
    }
    /* Blend the stepped return pose into the sweep while maintaining hand contact. */
    float round_blend=step_foresight_round.actor==a && step_foresight_round.stage==2 ? 5.f : 6.f;
    if(!layer&&motion==5127&&start==0&&u16(a,MOTION)==0x500+224&&
       u16(a,STATE)==16&&u16(a,ACTION)==30&&local_supported(a)&&blend<round_blend){
        log_event("foresight_round_blend",(u32)(uptr)a,(u32)blend,(u32)round_blend,(u32)real(a,FRAME));
        flags|=0x81;blend=round_blend;
    }
#endif
    /* GU rebinds its roundslash at the sheathing frame in action 31. */
    if(!layer&&motion==5127&&u16(a,STATE)==16&&u16(a,ACTION)==31&&
       start==W_ROUND_SHEATHE_FRAME+W_ROUND_CUT_FRAMES&&shortened_round(a,0x500+127))
        start=W_ROUND_SHEATHE_FRAME;
#if ML_ASCENDANCE_PROTOTYPE
    if(!layer&&motion==5127&&start==0&&u16(a,STATE)==16&&u16(a,ACTION)==30&&local_supported(a)){
        float boost=ascendance_attack_rate(a,109);
        ascendance_native_round_actor=boost>1.f?a:0;
        if(boost>1.f)log_event("ascendance_attack_speed",(u32)(uptr)a,109,127,(u32)(boost*100.f));
    }
#endif
#endif
#if ML_WORLD_COMBAT && ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
    if(!layer&&local_supported(a)&&world_valor_item_action(a))world_valor_item_begin(a);
    if(!layer&&motion!=0xffffu&&local_supported(a)&&world_valor_rise_active(a)){
        unsigned old=u16(a,ACTION),state=u16(a,STATE),current=u16(a,MOTION);
        unsigned crouch=(state==2&&old==48)||current==170;
        if(crouch){
            if(!valor_rise.crouch_seen){
                valor_rise.crouch_seen=1;
                valor_rise.until=world_elapsed+2.1f;
            }
        }
        /* GU's crouch exit actively binds the bare-handed 4/30 even when
         * its DRAWN flag is still set. Substitute the weapon's walk bind;
         * leave direction, movement simulation, crouch, and neutral rise alone. */
        if(state==2&&(old==0||old==3||old==48)&&(motion==4u||motion==30u)&&
           !(ml_pad_raw_bits()&PAD_R)){
            if(!(byte(a,DRAWN)&1))
                ((void (*)(void *,unsigned))(main_base+0x2a2560))(a,1);
            motion=5004u;
            if(blend<10.f){flags|=0x81u;blend=10.f;}
        }
        if((byte(a,DRAWN)&1)&&motion!=5000+VALOR_SHEATHE_EVADE_SLOT&&
           (crouch||current==0x500+VALOR_SHEATHE_EVADE_SLOT||
            (!valor_rise.blended&&(state==1||state==2)&&old<=5))){
            float rise=crouch||current==0x500+VALOR_SHEATHE_EVADE_SLOT?12.f:10.f;
            if(blend<rise){flags|=0x81u;blend=rise;}
            valor_rise.blended=1;
            log_event("valor_rise_blend",(u32)(uptr)a,current,motion,(u32)blend);
        }
    }
#endif
    /* Standing draw only: allow its clock to run through the native blend. */
    if(!layer&&motion==5002u&&local_supported(a)&&u16(a,STATE)==1&&u16(a,ACTION)==1&&start==0.f)
        flags|=0x81u;
    if(!layer&&motion==5115u&&local_supported(a)&&u16(a,STATE)==16&&u16(a,ACTION)==3&&start==0.f)
        flags|=0x81u;
    if(!layer&&motion!=0xffffu&&local_supported(a)){
        unsigned old=u16(a,MOTION),act=u16(a,ACTION);
        release202(a);
        if(((motion==5128&&act==29)||(motion==5129&&act==28))&&u16(a,STATE)==16){
            enter202(a,motion-5000);
            if(side202.actor==a)flags|=0x81;
        }
        release201(a);
        if(motion==5103&&act==8&&u16(a,STATE)==16&&!world.move){
            enter201(a);
            if(back201.actor==a)flags|=0x81;
        }
        release205(a);
        if(motion==5108&&act==26&&u16(a,STATE)==16){
            enter205(a);
            /* Retain native entry flags and blend. */
        }
        release194(a);
        if(motion==5106&&act==23&&u16(a,STATE)==16){
            enter194(a);
            if(second194.actor==a)flags|=0x81;
        }
        release191(a);
        if(old==0x501&&motion==5104&&act==16&&u16(a,STATE)==16&&!world.move){
            enter191(a);
            if(first191.actor==a){start=0;blend=4;flags|=0x81;}
        }
        release188(a);
        if((old==0x567||old==0x580||old==0x581)&&motion==5130&&u16(a,STATE)==16&&(act==48||act==49)&&!world.move){
            enter188(a);
            if(fade188.actor==a){
                unsigned side=old==0x580||old==0x581;
                handoff203.actor=a;handoff203.object=0;
                handoff203.duration=side?10.f:2.f;
                handoff203.area=byte(a,AREA);handoff203.stamp=sample_sequence;
                start=0;blend=side?12:4;flags|=0x81;
            }
        }
        if(basic171.actor==a&&basic171.area==byte(a,AREA)&&basic171.from&&sample_sequence-basic171.stamp<=3)old=basic171.from;
        basic171.actor=a;basic171.area=byte(a,AREA);basic171.slot=basic171.key=basic171.from=0;
        unsigned draw185=basic171.step185&&old==0x565&&motion==5102&&act==5;
        basic171.step185=motion==5101&&act==3&&start>=47.f&&start<=49.f&&u16(a,STATE)==16&&!world.move&&
            !crimson_available(a)&&((unsigned (*)(void *))(main_base+0x119ed80))(a)<3;
        unsigned reverse=basic171.reverse183&&(old==0x566||old==0x565)&&motion==5107&&act==25&&sample_sequence-basic171.stamp<=3;
        basic171.reverse183=0;
        basic171.second=(motion==5102&&(old==0x565||(old==0x566&&act==5&&basic171.return183)));
        unsigned second184=basic171.pending184&&old==0x566&&motion==5101&&act==0&&sample_sequence-basic171.stamp<=3;
        basic171.pending184=basic171.linked184=basic171.return183=0;
        if(u16(a,STATE)==16&&start<=10.f&&!world.move){
            /* Both direct thrust and the 310 transition lead to 201 I.
             * Preserve their original attack rows. 201 II restarts at zero. */
            basic171.linked184=motion==5102&&act==5&&(old==0x569||old==0x56b);
            if(draw185){motion=5101;start=0;flags|=0x81;}
            if(second184){
                basic171.second=1;motion=5102;start=0;flags|=0x81;
            }else if(old==0x501&&motion==5101&&act==0&&!(word(a,AIR)&0x400)&&
                     !crimson_available(a)&&((unsigned (*)(void *))(main_base+0x119ed80))(a)<3){
                basic171.return183=1;motion=5102;start=0;flags|=0x81;
            }
            basic171.return183|=old==0x51a&&motion==5101&&act==0;
            if(basic171.return183&&old==0x51a){motion=5102;start=10;flags|=0x81;}
            unsigned bridge=reverse?26:motion==5107&&act==25&&old==0x569?27:
                motion==5102&&act==5&&old==0x56b?28:
                motion==5105&&act==4&&old==0x56b?29:0;
            if(bridge){
                void *r=(void *)(uptr)word(a,0xf18);
                void *l=r?(void *)(uptr)word(r,0x64):0;
                if(l&&word(l,0)==0x00544d4c&&u16(l,6)>bridge&&word(l,8+4*bridge)){
                    basic171.slot=bridge==26?0:bridge;basic171.action=act;basic171.main=motion-5000;
                    basic171.end=bridge==26?30.f:bridge==27?21.f:bridge==28?27.f:14.f;
                    basic171.start=bridge==27?18.f:bridge==28?27.f:15.f;
                    motion=5000+bridge;start=0;blend=4;flags|=0x81;
                }
            }else if((motion==5102&&act==5)||(motion==5107&&act==25)||(motion==5105&&act==4)){
                flags|=0x81u;
                if(motion==5102&&(basic171.second||old==0x569))start=0;
            }
        }
    }
    if(!layer&&local_supported(a))select177(a,motion>=5000&&motion<5256?motion-5000:0);
    uptr result=original_layer(a,layer,motion,flags,blend,start,speed);
    if(!layer&&body177.actor==a)shape177(a);
    if(!layer&&basic171.slot&&motion==5000+basic171.slot)park176(a);
#if ML_WORLD_COMBAT && ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
    /* Only the actual enhanced evade retains a drawn weapon. */
    if(layer==0&&local_supported(a)&&motion==5000+VALOR_SHEATHE_EVADE_SLOT)
        world_valor_sheathe_keep_drawn(a);
#endif
    if(layer==0&&motion!=0xffffu&&local_supported(a)){
        if(bind_actor!=a){bind_actor=a;bind_generation=0;}
        ++bind_generation;
    }
    return result;
}
static u32 update(void *a,u32 b,u32 c,u32 d,NativeCall original)
{
    if(update_depth)return original(a,b,c,d);
    if(a==side202.actor&&(u16(a,MOTION)!=0x500+side202.slot||byte(a,AREA)!=side202.area||u16(a,STATE)!=16))release202(a);
    if(a==back201.actor&&(u16(a,MOTION)!=0x567||byte(a,AREA)!=back201.area||u16(a,STATE)!=16))release201(a);
    if(a==third205.actor&&(u16(a,MOTION)!=0x56c||byte(a,AREA)!=third205.area||u16(a,STATE)!=16))release205(a);
    if(a==second194.actor&&(u16(a,MOTION)!=0x56a||byte(a,AREA)!=second194.area||u16(a,STATE)!=16))release194(a);
    if(a==first191.actor&&(u16(a,MOTION)!=0x568||byte(a,AREA)!=first191.area||u16(a,STATE)!=16))release191(a);
    if(a==fade188.actor&&(u16(a,MOTION)!=0x582||byte(a,AREA)!=fade188.area||u16(a,STATE)!=16))release188(a);
    if(a==link185.actor&&(u16(a,MOTION)!=0x500+link185.slot||real(a,FRAME)>=34.f))reset185(a);
    if(a==support312.actor&&(u16(a,MOTION)!=0x500+support312.slot||byte(a,AREA)!=support312.area||u16(a,STATE)!=16))reset312(a);
    if(a==actor140&&(u16(a,MOTION)!=slot140+0x500||active_radiance_grip(a)!=id140||real(a,FRAME)>=(id140==13?121.f:82.f)))release140(a);
    if(!local_supported(a)){
#if ML_WORLD_PRESENTATION && ML_WILDS_MOVES && WORLD_AUDIO_WEAPON
        /* Native styles also share the replaced Long Sword weapon banks. */
        if(a&&word(a,0)==main_base+VT&&(word(a,0x13cc)&1)){
            world_audio_live_actor=(u32)(uptr)a;
            world_audio_live_epoch=byte(a,AREA);
            world_audio_load(a);
        }
#endif
        if(controller.actor==(u32)(uptr)a)ml_reset(&controller);
#if ML_WORLD_COMBAT
        if(world.actor==(u32)(uptr)a){
            world_physics_end(a);world_cleanup(a);world_follow_clear();
            world_normal_gauge_tenths=0;
            world_regen=world_helm_regen=world_regen_fraction=world_armor=0;w_reset(&world);
        }
#endif
        return original(a,b,c,d);
    }
    ++update_depth;
    if(body177.actor==a&&u16(a,MOTION)!=0x500+body177.slot)reset177(a);
    basic_resume171(a);
    shape177(a);range191(a);reach194(a);reach197(a);
    MLObservation o=observe(a,1);
    if(seen_actor!=(u32)(uptr)a){seen_actor=(u32)(uptr)a;
        seen_native=seen_motion=0xffffffffu;
        log_event("local_actor",o.actor,o.native_action,o.motion,o.epoch);}
    if(o.eligible&&(o.native_action!=seen_native||o.motion!=seen_motion)){
        seen_native=o.native_action;seen_motion=o.motion;
        log_event("native_state",o.actor,o.native_action,o.motion,o.bind_generation);
    }
#if ML_WORLD_COMBAT
    if(world_update(a,&o)){--update_depth;return 0;}
#if ML_WORLD_INPUT_VM
    /* The source input VM owns ground requests. Keep unowned native
     * actions updating without also running the legacy GU queue layer. */
    --update_depth;
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
    if(valor_rise.actor==a&&valor_rise.area==byte(a,AREA)){
        const unsigned state=u16(a,STATE),act=u16(a,ACTION),motion=u16(a,MOTION);
        const unsigned held=ml_pad_raw_bits();
        const unsigned moving=state==2&&
            ((act==48&&(motion==170u||motion==4u||motion==0x504u))||
             (act<=5&&(motion==0x504u||motion==4u||motion==30u)));
        if(moving&&(byte(a,DRAWN)&1)&&!(word(a,AIR)&0x400u)&&!(held&(PAD_R|PAD_B|PAD_X|PAD_A))){
            if(o.magnitude>=50&&world_valor_rise_active(a))valor_rise.steered=1;
            else if(o.magnitude<=15&&valor_rise.steered&&(motion!=170u||real(a,FRAME)>=20.f)){
                valor_rise.steered=0;
                original_request(a,1,0,0);

            }
        }else if(state!=1||act!=VALOR_SHEATHE_EVADE)valor_rise.steered=0;
    }
#endif
    u32 native_result=original(a,b,c,d);
#if ML_ASCENDANCE_PROTOTYPE
#if ML_WILDS_MOVES
    if(world_valor_item_action(a))world_valor_item_begin(a);
    else if(valor_item_actor==a)valor_item_actor=0;
    /* Long holds can leave native 377 sustaining even after Y is released.
     * That pose can swallow B/R. Once the genuine uneventful sheathe put
     * the blade away, submit ordinary idle without ever redrawing it. */
    if(world_valor_sheathe_owned(a)&&valor_sheathe.plain_sheathe_pending&&
       u16(a,STATE)==1&&u16(a,ACTION)==377u&&!(byte(a,DRAWN)&1)&&
       !(ml_pad_raw_bits()&PAD_Y)&&!world_valor_rise_active(a)){
        void *blade=(void *)(uptr)word(a,0x23a0);
        if(blade&&word(blade,0x13cc)==2&&word(blade,0x13d4)==2){
            valor_sheathe.plain_sheathe_pending=0;
            original_request(a,1,0,0);
        }
    }
    if(world_valor_rise_active(a)&&u16(a,STATE)==2){
        unsigned action=u16(a,ACTION),motion=u16(a,MOTION);
        if(action==48&&!valor_rise.crouch_seen){
            valor_rise.crouch_seen=1;
            valor_rise.until=world_elapsed+2.1f;
        }
        /* The full retreat is owned by GU (170). Only after its first
         * free locomotion bind, choose the ordinary drawn walk action. */
        if(!valor_rise.walk_joined&&((action==48&&motion==4u)||(action==3&&motion==30u))&&
           o.magnitude>=50&&!(ml_pad_raw_bits()&(PAD_R|PAD_B))){
            valor_rise.walk_joined=1;
            if(!(byte(a,DRAWN)&1))
                ((void (*)(void *,unsigned))(main_base+0x2a2560))(a,1);
            original_request(a,2,0,0);
        }
    }
#endif
    if(ascendance_native_round_actor==a){
        if(u16(a,MOTION)==0x500+127&&u16(a,STATE)==16&&u16(a,ACTION)==30&&ascendance_owner(a))
            ascendance_apply_attack_rate(a,1.1f);
        else ascendance_native_round_actor=0;
    }
#endif
#if ML_WILDS_MOVES
    /* Only the native LS stow actions. Leave other styles' rates,
     * interruptions, skill multipliers and the roundslash tail alone. */
    if(u16(a,STATE)==1&&((u16(a,ACTION)==3&&u16(a,MOTION)==0x509)||
       (u16(a,ACTION)==2&&u16(a,MOTION)==0x503))&&
       real(a,0x50c)>1.399f&&real(a,0x50c)<1.401f)
        ascendance_apply_attack_rate(a,u16(a,ACTION)==2?1.20f:1.52f);
    world_release_walk_step(a);
#endif
    return native_result;
#endif
#endif
    MLCommand command=ml_step(&controller,&o);
    if(command.kind==ML_COMMIT){
        log_event("commit",o.actor,command.semantic,command.native_action,command.transaction);
        log_event("direction_snapshot",o.actor,command.heading,command.input_heading,command.magnitude);
        log_event("source_clock",o.actor,o.motion,(u32)o.animation_frame,o.bind_generation);
        put(a,HEADING,command.heading);put(a,TARGET,command.heading);
        ++submitting;virtual_request(a,16,command.native_action,command.native_action>=16?0x8000u:0);--submitting;
    }else if(command.kind==ML_BIND_TIMEOUT)log_event("bind_timeout_released",o.actor,o.native_action,o.motion,o.bind_generation);
    unsigned pending_fade=controller.actor==(u32)(uptr)a&&
        ((controller.queued>=ML_FADE_BACK&&controller.queued<=ML_FADE_RIGHT)||
         (controller.phase==ML_WAIT_BIND&&controller.target>=ML_FADE_BACK&&controller.target<=ML_FADE_RIGHT));
    u32 anchor=command.kind==ML_COMMIT?command.heading:controller.queued_heading;
    if(pending_fade){put(a,HEADING,anchor);put(a,TARGET,anchor);}
    u32 value=original(a,b,c,d);
#if ML_WORLD_COMBAT
    world_loop_heading(a);
#endif
    if(pending_fade&&local_supported(a)&&u16(a,STATE)==16&&
       (u16(a,ACTION)==4||u16(a,ACTION)==8||u16(a,ACTION)==28||u16(a,ACTION)==29)){
        log_event("pending_heading",(u32)(uptr)a,anchor,u16(a,HEADING),u16(a,ACTION));
        put(a,HEADING,anchor);put(a,TARGET,anchor);
    }
    if(local_supported(a)){
        unsigned before=controller.phase;MLObservation after=observe(a,0);
        ml_observe(&controller,&after);
        if(before==ML_WAIT_BIND&&controller.phase==ML_PLAYING)
            log_event("binding_ack",after.actor,controller.current,after.motion,after.bind_generation);
    }
    --update_depth;return value;
}
static u32 weapon(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_weapon);}
static u32 common1(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common1);}
static u32 common2(void *a,u32 b,u32 c,u32 d){return update(a,b,c,d,original_common2);}
static void restore(void)
{
    for(u32 i=patch_count;i>0;--i){forge_patch_disable(&patches[i-1]);forge_patch_destroy(&patches[i-1]);}
    patch_count=0;
}
u32 ml_install(u32 base)
{
    if(installed)return 1;
    main_base=base;if(!base||(base&0xfff))return 0;
    volatile uptr *vt=(volatile uptr *)(main_base+VT);
    const u32 offsets[]={0x324,0x318,0x31c,0xc4,0x2f8};
    const u32 expected[]={0x11998b0,0x2cbfcc,0x2e5810,0x2a1d8c,0x119f7a0};
    for(u32 i=0;i<5;++i)
        if(!native_guard(VT+offsets[i],vt[offsets[i]/4],main_base+expected[i]))return 0;
    const u32 *action_entry=(const u32 *)(main_base+0x2ab670);
#if ML_SWITCH_GUARD_DIAGNOSTICS
    if(action_entry[0]==0xe51ff004u){
        extern void ml_switch_action_redirect(u32);
        ml_switch_action_redirect(action_entry[1]);
    }
#endif
    if(!native_guard(0x2ab670,action_entry[0],0xe92d47f0u)||
       !native_guard(0x2ab674,action_entry[1],0xe24dd018u))return 0;
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
    if(!native_guard(0x3078b8,*(u32 *)(main_base+0x3078b8),0xe92d4bf0u)||
       !native_guard(0x3078bc,*(u32 *)(main_base+0x3078bc),0xe28db018u)||
       !native_guard(0x308b3c,*(u32 *)(main_base+0x308b3c),0xe92d47f0u)||
       !native_guard(0x308b40,*(u32 *)(main_base+0x308b40),0xed2d8b02u))return 0;
#endif
#if ML_WORLD_COMBAT
    if(!world_preflight())return 0;
#endif
    original_weapon=(NativeCall)vt[0x324/4];original_common1=(NativeCall)vt[0x318/4];
    original_common2=(NativeCall)vt[0x31c/4];original_layer=(NativeLayer)vt[0xc4/4];virtual_request=(NativeCall)vt[0x2f8/4];
    uptr detours[]={(uptr)weapon,(uptr)common1,(uptr)common2,(uptr)layer_hook};
    for(u32 i=0;i<4;++i){
        patches[i]=forge_patch_create((void *)(vt+offsets[i]/4),&detours[i],4,0);patch_count=i+1;
        if(patches[i].address)forge_patch_enable(&patches[i]);
        if(!patches[i].enabled||vt[offsets[i]/4]!=detours[i]){restore();return 0;}
    }
#if ML_ANIMATION_PREVIEW || ML_WORLD_COMBAT
    volatile uptr *equipment_vt=(volatile uptr *)(main_base+0x1752088);
    if(!native_guard(0x1752088+0x28,equipment_vt[0x28/4],main_base+0x3077f0)){restore();return 0;}
    original_equipment=(NativeCall)equipment_vt[0x28/4];
    uptr equipment_detour=(uptr)preview_equipment;
    patches[4]=forge_patch_create((void *)(equipment_vt+0x28/4),&equipment_detour,4,0);patch_count=5;
    if(patches[4].address)forge_patch_enable(&patches[4]);
    if(!patches[4].enabled){restore();return 0;}
#endif
#if ML_WORLD_COMBAT && ML_WORLD_PRESENTATION
    volatile uptr *poly=(volatile uptr *)(main_base+0x1790c84+96);
    if(!native_guard(0x1790c84+96,*poly,main_base+0xab7f2c)){restore();return 0;}
    world_original_poly=(int (*)(void *))*poly;
    uptr poly_update=(uptr)world_poly_update;
    patches[5]=forge_patch_create((void *)poly,&poly_update,4,0);patch_count=6;
    if(patches[5].address)forge_patch_enable(&patches[5]);
    if(!patches[5].enabled){restore();return 0;}
#endif
    forge_hook_create((void *)(main_base+0x2ab670),(void *)request_hook,(void **)&original_request);
    if(!original_request){restore();return 0;}
#if ML_ATTACHMENT_PREVIEW || ML_WORLD_COMBAT
    forge_hook_create((void *)(main_base+0x3078b8),(void *)preview_placement,(void **)&original_placement);
    if(!original_placement){restore();return 0;}
    forge_hook_create((void *)(main_base+0x308b3c),(void *)preview_equipment_motion,(void **)&original_equipment_motion);
    if(!original_equipment_motion){restore();return 0;}
#endif
#if ML_WORLD_COMBAT
    if(!world_install()){restore();log_event("world_combat_guard_refused",0,0,0,0);return 0;}
#endif
#if ML_SWAP_R_ZR
    const u32 *input_entry=(const u32 *)(main_base+0x2a79cc);
    if(input_entry[0]==0xe92d4ff0u&&input_entry[1]==0xe24dd014u)
        forge_hook_create((void *)input_entry,(void *)quest_input,(void **)&original_quest_input);
    log_event("shoulder_swap",0,original_quest_input!=0,0,0);
#endif
    installed=1;log_event("clean_backend_installed",0,4,0x2ab670,8);return 1;
}

/* Freestanding C helpers; no allocator and no resource ownership. */
void *memset(void *p,int v,unsigned n){unsigned char *d=p;for(unsigned i=0;i<n;++i)d[i]=(unsigned char)v;return p;}
void *memcpy(void *p,const void *q,unsigned n){unsigned char *d=p;const unsigned char *s=q;for(unsigned i=0;i<n;++i)d[i]=s[i];return p;}
