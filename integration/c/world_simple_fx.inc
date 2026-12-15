/* World event layers rendered by GU native particles. */
#include "world_simple_fx_assets.h"
static void *world_sfx_archive,*world_sfx_handle,*world_sfx_manager;
static unsigned world_sfx_ready,world_sfx_failed,world_sfx_seen;
volatile u32 pursuit_native_probe[8];
volatile u32 double103[8];
volatile u32 accent104[6];
volatile u32 pursuit_fan_receipts[6];
volatile u32 pursuit_light_receipts[6];
#if ML_RECOMP_RUNTIME == 1
enum { PURSUIT_CONTACT_STRANDS=3 };
static const struct {unsigned yaw;float rise,speed;} pursuit_contact_profile[PURSUIT_CONTACT_STRANDS]={
    {3300u,.28f,408.f},{25600u,.61f,327.7f},{48300u,.36f,381.6f}
};
static const float pursuit_contact_life=.094f;
#endif
volatile u32 pursuit_contact_shape_receipts[7]; /* draw mask, three authored yaws, would-be old root yaw, largest travel x1000, emitted bursts */
static unsigned pursuit_first_emission;
volatile u32 pursuit_edge_probe[4]; /* draws, leading span, tip span, trailing span (GU x1000) */
static int world_sfx_hit;
static float world_sfx_origin[3],world_blade_anchor[3];
static void *world_blade_resource,*world_thrust_resources[2];
static void *world_foresight_resources[3];

static float world_big_started,world_big_line_birth;
typedef struct {
    void *effect;
    void **vtable;
    u32 identity,resource;
    float until;
} WIaiLineTail;
static WIaiLineTail world_iai_tails[24];

static void world_iai_track_tail(void *effect,unsigned uid)
{
    if(!effect||world.move!=W_BIG)return;
    if(uid!=0x3f6b&&uid!=0x3f70&&uid!=0x3f71&&uid!=0x3fc4&&
       !(uid>=0x3f75&&uid<=0x3f7b))return;
    void **vtable=*(void ***)effect;
    if(!vtable)return;
    WIaiLineTail *available=0;
    for(unsigned i=0;i<sizeof(world_iai_tails)/sizeof(*world_iai_tails);++i){
        WIaiLineTail *line=world_iai_tails+i;
        if(line->effect==effect){available=line;break;}
        if(!available&&!line->effect)available=line;
    }
    if(available)*available=(WIaiLineTail){effect,vtable,word(effect,8),word(effect,244),world_elapsed+.90f};
}

static void world_iai_expire_tails(void *a)
{
    unsigned manager_valid=world_sfx_manager&&*(void **)(main_base+0x18509e8)==world_sfx_manager;
    for(unsigned i=0;i<sizeof(world_iai_tails)/sizeof(*world_iai_tails);++i){
        WIaiLineTail *line=world_iai_tails+i;
        void *effect=line->effect;
        if(!effect)continue;
        if(!manager_valid){line->effect=0;continue;}
        if(world_elapsed+.0001f<line->until)continue;
        line->effect=0;
        if(*(void ***)effect!=line->vtable||word(effect,8)!=line->identity||
           word(effect,244)!=line->resource)continue;
        /* The native effect vtable ends emission and releases live geometry. */
        ((void (*)(void *))line->vtable[0xa4/4])(effect);
        ((void (*)(void *))line->vtable[0x40/4])(effect);
        log_event("world_iai_tail_end",(u32)(uptr)a,(u32)(uptr)effect,0,0);
    }
}
#include "world_iai_stroke.h"
static void world_fx_begin(void *a){
    (void)a;world_sfx_seen=0;world_sfx_hit=-1;
    if(world.move==W_BIG)world_big_started=world_elapsed;
}
volatile u32 pursuit_crescent_probe[5];
static void world_sfx_oriented(void *a,const float *point,unsigned uid,const float *blade)
{
    if(!world_sfx_ready||*(void **)(main_base+0x18509e8)!=world_sfx_manager)return;
    unsigned char request[0x110] __attribute__((aligned(16)));
    ((void (*)(void *))(main_base+0x40b10))(request);put(request,8,2);
    put(request,20,word(request,20)|1);
    for(unsigned k=0;k<3;++k)set_real(request,32+4*k,point[k]);put(request,44,0);
    unsigned counter_line=(uid>=0x3f6b&&uid<=0x3f7b)||(uid>=0x3f90&&uid<=0x3fb3)||uid==0x3fc3||uid==0x3fc4;
    unsigned upright=uid==0x3f81||uid==0x3f82||uid==0x3f84;
    unsigned line=(uid>=0x3fd3&&uid<=0x3fd5)||uid==0x3f64||counter_line||blade||upright;
    if(line){
        put(request,20,word(request,20)|2);
        unsigned yaw=counter_line?((world.heading+6007u)&65535u):u16(a,HEADING);
        set_real(request,48,0);set_real(request,52,(float)yaw*(360.0f/65536));set_real(request,56,upright?90.0f:0);
        if(blade){
            float x=blade[8],y=blade[9],z=blade[10],hor;
            float sum=x*x+z*z;
            __asm__("vsqrt.f32 %0, %1":"=t"(hor):"t"(sum));
            /* Geometry starts on local X, rotate it onto the posed blade axis. */
            unsigned az=world_direction(x,z),el=world_direction(y,hor);
            set_real(request,52,((int)az-16384)*(360.0f/65536));
            set_real(request,56,(float)(short)el*(360.0f/65536));
        }
    }
    uptr *vt=*(uptr **)a;
    switch_guard_stage(9,uid);
    uptr effect=((uptr (*)(void *,void *,u32,u32,void *,uptr))vt[0x138/4])
        (a,world_sfx_handle,2,uid,request,word(a,0x3310));
#if ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE
    if(uid==0x3f61&&musou.demo_route){
        ++accent104[0];if(effect)++accent104[musou.phase];
    }
    if(uid==0x3f61&&ascendance.double_cut&&double_draw_slot(world.slot)){
        unsigned ix=real(a,FRAME)<(double_draw_offset(world.slot)?45.f:26.f)?0:4;
        ++double103[ix];if(effect)++double103[ix+1];
        double103[ix+2]=world.slot;double103[ix+3]=(unsigned)(real(a,FRAME)*100.f+.5f);
    }
    if(uid>=0x3fd6&&uid<=0x3fd8&&world.move==W_SMALL&&world.slot==PURSUIT_SECOND_SLOT){
        ++pursuit_native_probe[0];
        if(effect)++pursuit_native_probe[1];
    }
#endif
    if(uid>=0x3fe0&&uid<=0x3fe4&&effect)++pursuit_crescent_probe[1];
    if(uid>=0x3fe8&&uid<=0x3fee){
        ++(pursuit_first_emission?pursuit_light_receipts:pursuit_fan_receipts)[1];
        if(effect)++(pursuit_first_emission?pursuit_light_receipts:pursuit_fan_receipts)[2];
    }
    switch_guard_stage(10,uid);
    world_iai_track_tail((void *)effect,uid);
    ((void (*)(void *))(main_base+0x40b50))(request);
    log_event("world_simple_fx_emit",(u32)(uptr)a,uid,world.source,effect!=0);
    if(uid==0x3f81)log_event("world_helm_line_direction",(u32)(uptr)a,word(world_helm_blade,32),word(world_helm_blade,36),word(world_helm_blade,40));
    if(uid==0x3f64||uid==0x3f6b||uid==0x3f70||uid==0x3f71)
        log_event(uid==0x3f64?"world_iai_line":"world_iai_counter_line",(u32)(uptr)a,(u32)effect,u16(a,HEADING),(u32)(real(a,FRAME)*1000));
}
static void world_sfx_emit(void *a,const float *p,unsigned uid){world_sfx_oriented(a,p,uid,0);}
/* Update the private blade stroke after GU evaluates its native particle. */
static void *world_white_resource,*world_counter_core[3];
enum {PURSUIT_ROOT_LANES=9};
static void *pursuit_root_depth_resources[PURSUIT_ROOT_LANES];
static const unsigned pursuit_root_depth_ids[PURSUIT_ROOT_LANES]={0x3fe5,0x3fe6,0x3fe7,0x3fb4,0x3fb5,0x3fb6,0x3fb7,0x3fb8,0x3fb9};
static void *crimson_ribbons[3],*pursuit_core[3],*release_cuts[3],*pursuit_crescent_resources[5];
typedef struct { float frame,base[3],tip[3]; } WBladeEdge;
static WBladeEdge crimson_edges[24];
static unsigned crimson_generation,crimson_cursor,crimson_count;
static struct {void *actor;unsigned generation,area;float born;} pursuit_rim_tail;
volatile u32 pursuit_rim_fade_receipts[8]; /* main births, tail births, visible tail draws, zero tail draws, peak reach, peak alpha, latest visible age, total tail draws */
static void crimson_record_edge(void *a,float frame)
{
    void *weapon=(void *)(uptr)word(a,0x23a0);
    if(!weapon||word(weapon,0x30)!=(u32)(uptr)a)return;
    if(crimson_generation!=bind_generation){
        crimson_generation=bind_generation;crimson_count=crimson_cursor=0;
    }
    if(crimson_count&&crimson_edges[crimson_cursor].frame==frame)return;
    crimson_cursor=(crimson_cursor+1)%24;
    if(crimson_count<24)++crimson_count;
    WBladeEdge *edge=crimson_edges+crimson_cursor;
    const float *m=world_bone(weapon,0);
    if(!m)m=(const float *)((uptr)weapon+0xb0);
    edge->frame=frame;
    for(unsigned k=0;k<3;++k){
        edge->base[k]=m[12+k]+m[8+k]*58;
        edge->tip[k]=m[12+k]+m[8+k]*205;
    }
}
static const WBladeEdge *crimson_edge(float age)
{
    unsigned cursor=crimson_cursor;
    float at=crimson_edges[cursor].frame-age;
    for(unsigned i=1;i<crimson_count&&crimson_edges[cursor].frame>at;++i)
        cursor=(cursor+23)%24;
    return crimson_edges+cursor;
}
/* A narrow world-space ribbon on the actual weapon axis. Rotate its
 * cross-section toward the eye, but let the native material depth-test it. */
/* Read the drawn blade from the renderer, not the equipment ID. The
 * first inverse-bind matrix is the quantization transform for these MODs. */
typedef struct {float tip[3],heel279;} PursuitBladeTip;
static PursuitBladeTip pursuit_runtime_tip;
static const void *pursuit_tip_model;
static unsigned pursuit_tip_generation,pursuit_tip_valid;
volatile u32 pursuit_compat_receipts[7]; /* fallback main/tail births, late visible/zero draws, peak opacity, last visible ms, core draws */

static unsigned pursuit_blade_resource(const void *r)
{
    static const char prefix[]="weapon\\w07\\";
    for(unsigned i=0;i<sizeof(prefix)-1;++i){
        unsigned c=byte(r,8+i);
        if(c=='/')c='\\';
        if(c!=(unsigned char)prefix[i])return 0;
    }
    for(unsigned i=sizeof(prefix)-1;i+4<64&&byte(r,8+i);++i){
        unsigned c=byte(r,8+i);
        if((c=='\\'||c=='/')&&byte(r,9+i)=='k'&&byte(r,10+i)=='e'&&byte(r,11+i)=='n')return 1;
    }
    return 0;
}

static unsigned pursuit_mesh_layout(unsigned type,unsigned stride)
{
    switch(type){
    case 0xa8fab:case 0xcbf6c:case 0x0cb68:case 0xb0983:case 0x01cb8:
    case 0x667b1:case 0xc9cfc:case 0xd8778:case 0x707fb:
    case 0xdb7da:case 0xb3921:case 0x1b9a2:case 0xc31f2:case 0x6a2e1:
    case 0xa0135:case 0x0d9e8:case 0x14d40:case 0xbde53:case 0x77d87:
    case 0xd86ca:case 0xda55a:case 0x64593:case 0xcc510:case 0xa320c:
    case 0xbb424:case 0x12737:case 0x75c3e:case 0xd84e3:case 0xcbcf7:
        return stride>=8&&stride<=96;
    default:return 0;
    }
}

static unsigned pursuit_scan_tip(const void *r,PursuitBladeTip *out)
{
    const void *rest=(const void *)(uptr)word(r,0x70),*rows=(const void *)(uptr)word(r,0x74);
    const void *buffer=(const void *)(uptr)word(r,0xa4);
    unsigned count=word(r,0x78),bones=word(r,0x68);
    if(!rest||!rows||!buffer||!count||count>64||!bones||bones>32)return 0;
    const void *data=(const void *)(uptr)word(buffer,0x18);
    unsigned bytes=word(buffer,0x14);
    if(!data||bytes<24||bytes>0x200000)return 0;
    float scale=real(rest,0);
    if(!(scale>100.f&&scale<700.f))return 0;
    for(unsigned i=0;i<3;++i){
        float origin=real(rest,0x30+4*i);
        if(!(origin>-400.f&&origin<100.f))return 0;
        for(unsigned j=0;j<3;++j){
            float v=real(rest,16*j+4*i)-(i==j?scale:0.f);
            if(!(v>=-.015f&&v<=.015f))return 0;
        }
    }
    int bestz=-32769,bestx=-32769,besty=0,min279=32768;
    unsigned total=0;
    for(unsigned i=0;i<count;++i){
        const void *row=(const void *)((uptr)rows+48*i);
        unsigned n=u16(row,2),stride=byte(row,10),first=word(row,12),off=word(row,16);
        if(!n||!pursuit_mesh_layout(word(row,20)>>12,stride)||
           off>bytes||first>65535||first+n>(bytes-off)/stride||n>24576-total)return 0;
        total+=n;
        const void *p=(const void *)((uptr)data+off+first*stride);
        for(unsigned j=0;j<n;++j,p=(const void *)((uptr)p+stride)){
            int z=(int16_t)u16(p,4);
            if(z<min279)min279=z;
            if(z<bestz)continue;
            int x=(int16_t)u16(p,0);
            if(z>bestz||(z==bestz&&x>bestx)){bestz=z;bestx=x;besty=(int16_t)u16(p,2);}
        }
    }
    out->heel279=real(rest,0x38)+min279*(scale/32767.f);
    const int best[3]={bestx,besty,bestz};
    for(unsigned i=0;i<3;++i)out->tip[i]=real(rest,0x30+4*i)+best[i]*(scale/32767.f);
    return total>=20&&out->tip[0]>-180.f&&out->tip[0]<180.f&&
           out->tip[1]>-100.f&&out->tip[1]<100.f&&out->tip[2]>110.f&&out->tip[2]<550.f;
}

static const PursuitBladeTip *pursuit_core_blade(const void *a)
{
    if(!a)return 0;
    const void *w=(const void *)(uptr)word(a,0x23a0);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return 0;
    const void *r=(const void *)(uptr)word(w,0xf0);
    if(!r||word(r,0)!=main_base+0x1792f34||!(byte(r,0x50)&1))return 0;
    if(pursuit_tip_model!=r||pursuit_tip_generation!=bind_generation){
        pursuit_tip_model=r;pursuit_tip_generation=bind_generation;
        pursuit_tip_valid=pursuit_blade_resource(r)&&pursuit_scan_tip(r,&pursuit_runtime_tip);
        if(pursuit_tip_valid)
            log_event("pursuit_live_tip",(u32)(uptr)r,(u32)(int)(pursuit_runtime_tip.tip[0]*1000.f),
                      (u32)(int)(pursuit_runtime_tip.tip[1]*1000.f),(u32)(int)(pursuit_runtime_tip.tip[2]*1000.f));
    }
    return pursuit_tip_valid?&pursuit_runtime_tip:0;
}

static void pursuit_mesh_point(const PursuitBladeTip *blade,const float *m,float extra,float *point)
{
    for(unsigned k=0;k<3;++k)
        point[k]=m[12+k]+m[k]*blade->tip[0]+m[4+k]*blade->tip[1]+m[8+k]*(blade->tip[2]+extra);
}
static void pursuit_core_normal(void *a,const float *m,float *normal)
{
    void *camera=world_player_view_camera;
    float x=m[0],y=m[1],z=m[2];
    if(camera&&word(camera,0x85c)==(u32)(uptr)a){
        float ex=real(camera,0x40)-m[12],ey=real(camera,0x44)-m[13],ez=real(camera,0x48)-m[14];
        float nx=m[9]*ez-m[10]*ey,ny=m[10]*ex-m[8]*ez,nz=m[8]*ey-m[9]*ex;
        if(nx*nx+ny*ny+nz*nz>16.f){x=nx;y=ny;z=nz;}
    }
    float len,ls=x*x+y*y+z*z;
    __asm__("vsqrt.f32 %0, %1":"=t"(len):"t"(ls));
    if(!(len>0.f)){normal[0]=0;normal[1]=1;normal[2]=0;return;}
    normal[0]=x/len;normal[1]=y/len;normal[2]=z/len;
}
static float world_white_anchor[3];
static unsigned world_white_generation;
static unsigned world_blade_trail_move(void){return world.move==W_CHIJIN||world.move==W_SLIDE;}
static unsigned pursuit_native_trail(void)
{
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES && ML_RECOMP_RUNTIME == 1
    return world_bound && world.move==W_SMALL && world.slot==PURSUIT_SECOND_SLOT &&
           radiance_pursuit.independent && ascendance.radiance==RADIANCE_FOLLOW;
#else
    return 0;
#endif
}
/* Artist's second-cut curve, in the strike's world frame. Keeping it in
 * the native pass lets terrain and monsters occlude it. */
static struct {
    unsigned generation,renew,pose_generation,pose_latched;
    float birth,origin[3],sine,cosine;
} pursuit_crescent;

static void pursuit_crescent_basis(float u,const float *origin,float sine,float cosine,float *q,float *width)
{
    const float x[3]={11.1617f,.3475f,-13.2198f};
    const float y[3]={-.3049f,5.65f,2.6867f};
    const float z[3]={-3.0076f,7.9182f,.1539f};
    float t=1.f-u,A=t*t,B=2.f*t*u,C=u*u;
    float dx=(A*x[0]+B*x[1]+C*x[2])*17.f;
    float dz=(A*z[0]+B*z[1]+C*z[2])*17.f;
    q[0]=origin[0]+dx*cosine+dz*sine;
    q[1]=origin[1]+84.f+(A*y[0]+B*y[1]+C*y[2])*14.f;
    q[2]=origin[2]-dx*sine+dz*cosine;
    *width=1.2f+17.f*(4.f*u*t);
}
static void pursuit_crescent_point(float u,float *q,float *width)
{
    pursuit_crescent_basis(u,pursuit_crescent.origin,pursuit_crescent.sine,pursuit_crescent.cosine,q,width);
}
static float pursuit_crescent_curve(float t)
{
    if(t<=0.f)return 0.f;
    if(t>=1.f)return 1.f;
    return t*t*(3.f-2.f*t);
}
static void pursuit_crescent_vertices(void *g,void *p,unsigned segment,float age)
{
    /* Reveal across overlapping endpoints, not five disconnected sprites.
     * Native texture supplies soft edges while the center left behind fades. */
    float reveal=.08f+.92f*pursuit_crescent_curve(age/.20f);
    float a=segment*.2f,b=(segment+1)*.2f;
    if(segment)a-=.006f;
    if(a>reveal)a=reveal;
    if(b>reveal)b=reveal;
    float alpha=pursuit_crescent_curve(age/.025f)*(1.f-pursuit_crescent_curve((age-.267f)/.267f));
    unsigned opacity=(unsigned)(218.f*alpha);
    for(unsigned c=0x60;c<0x70;c+=4){
        u32 rgba=word(p,c);
        unsigned native=rgba>>24;
        if(native>opacity)native=opacity;
        put(p,c,(native<<24)|0x00a78fffu);
    }
    const unsigned order[4]={0,2,1,3};
    float *buf=(float *)((uptr)p+u16(g,212));
    for(unsigned i=0;i<4;++i){
        unsigned corner=order[i];
        float u=corner>=2?b:a,q[3],w;
        pursuit_crescent_point(u,q,&w);
        /* The shared edge is the same for adjacent quads. This also gives
         * a slanted edge rather than a circular foreground plume. */
        float side=corner&1?-w:w;
        q[0]+=side*.14f*pursuit_crescent.sine;
        q[1]+=side;
        q[2]+=side*.14f*pursuit_crescent.cosine;
        for(unsigned k=0;k<3;++k)buf[4*i+k]=q[k]-pursuit_crescent.origin[k];
    }
    ++pursuit_crescent_probe[2];pursuit_crescent_probe[3]|=1u<<segment;
}
static void pursuit_crescent_pose(void *a)
{
    if(pursuit_crescent.pose_latched&&pursuit_crescent.pose_generation==bind_generation)return;
    pursuit_crescent.pose_generation=bind_generation;
    pursuit_crescent.pose_latched=1;
    for(unsigned k=0;k<3;++k)pursuit_crescent.origin[k]=real(a,0x40+4*k);
    unsigned yaw=u16(a,HEADING);
    pursuit_crescent.sine=world_sin(yaw);
    pursuit_crescent.cosine=world_sin(yaw+16384);
}
static void pursuit_crescent_tick(void *a,float frame)
{
    if(!pursuit_crescent_resources[0])return; /* the world arc uses swing origin, not the blade mesh */
    if(pursuit_crescent.generation!=bind_generation){
        pursuit_crescent.generation=bind_generation;
        pursuit_crescent.birth=world_elapsed;pursuit_crescent.renew=0;
        pursuit_crescent_pose(a);
        pursuit_crescent_probe[4]=(u32)(1000.f*frame);
    }
    const float age=world_elapsed-pursuit_crescent.birth;
    if(!(age>=0.f&&age<.48f))return;
    unsigned pass=1+(unsigned)(age/.12f);
    if(pass<=pursuit_crescent.renew)return;
    pursuit_crescent.renew=pass;
    ++pursuit_crescent_probe[0];
    for(unsigned i=0;i<5;++i)world_sfx_emit(a,pursuit_crescent.origin,0x3fe0+i);
}

#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES && ML_RECOMP_RUNTIME == 1
/* Independent world-space cues for the first confirmed contact and finisher.
 * Keep their native resource IDs disjoint so one can finish while the other starts. */
static void *pursuit_fan_resource[7];
typedef struct {
    void *actor;
    unsigned generation,area,yaw,ready,slot,waves;
    float birth,pulse,point[3],hit_clock;
} PursuitContactFx;
static PursuitContactFx pursuit_fan,pursuit_finisher;

static void world_pursuit_fan_begin(void *a,const void *target,const float *point,unsigned first)
{
    if(first&&(!world_sfx_ready||!pursuit_fan_resource[2]||!pursuit_fan_resource[3]||!pursuit_fan_resource[4]))return;
    PursuitContactFx *fx=first?&pursuit_fan:&pursuit_finisher;
    const unsigned area=byte(a,AREA);
    if(fx->actor==a&&fx->generation==bind_generation&&fx->area==area&&fx->slot==world.slot)return;
    for(unsigned k=0;k<3;++k){
        float d=point[k]-real(a,0x40+4*k);
        if(!(d>-750.f&&d<750.f))return;
    }
    float dx=point[0]-real(target,0x40),dz=point[2]-real(target,0x48);
    *fx=(PursuitContactFx){.actor=a,.generation=bind_generation,.area=area,.ready=1,.slot=world.slot,
        .yaw=dx*dx+dz*dz>36.f?world_direction(dx,dz):u16(a,HEADING)+32768u,
        .hit_clock=world_elapsed,.birth=world_fx_now(),.point={point[0],point[1],point[2]}};
    if(first){
        pursuit_contact_shape_receipts[4]=fx->yaw&65535u;
        ++pursuit_contact_shape_receipts[6];
    }
#if ML_RADIANCE_IMPACT_FX
    if(!first&&radiance_pursuit.independent&&world.slot==PURSUIT_SECOND_SLOT)
        world_radiance_view_cue(a,W_RAD_VIEW_FINISH);
#endif
    ++(first?pursuit_light_receipts:pursuit_fan_receipts)[0];
}

static unsigned pursuit_contact_fx_active(const PursuitContactFx *fx,void *a)
{
    return a&&fx->actor==a&&fx->generation==bind_generation&&fx->area==byte(a,AREA)&&
        fx->slot==world.slot&&u16(a,MOTION)==0x500+world.slot;
}

static void pursuit_fan_tick(void *a)
{
    /* Hit-stop may rebind the first pose; the confirmed hit owns both poses. */
    if(pursuit_fan.actor==a&&pursuit_fan.area==byte(a,AREA)&&radiance_pursuit.independent&&
       radiance_pursuit.rewarded&&pursuit_fan.hit_clock==radiance_pursuit.first_hit_time&&
       (world.slot==PURSUIT_FIRST_SLOT||world.slot==PURSUIT_SECOND_SLOT)){
        pursuit_fan.generation=bind_generation;
        pursuit_fan.slot=world.slot;
    }
    if(pursuit_contact_fx_active(&pursuit_fan,a)&&pursuit_fan.waves<6&&
       world_fx_now()-pursuit_fan.birth<.52f&&(!pursuit_fan.waves||world_fx_now()-pursuit_fan.pulse>=.095f)){
        pursuit_fan.pulse=world_fx_now();
        ++pursuit_fan.waves;
        pursuit_first_emission=1;
        for(unsigned i=2;i<=4;++i)world_sfx_emit(a,pursuit_fan.point,0x3fe8+i);
        pursuit_first_emission=0;
    }
    if(pursuit_contact_fx_active(&pursuit_finisher,a)&&pursuit_finisher.waves<5&&
       world_fx_now()-pursuit_finisher.birth<.56f&&
       (!pursuit_finisher.waves||world_fx_now()-pursuit_finisher.pulse>=.12f)){
        pursuit_finisher.pulse=world_fx_now();
        if(!pursuit_finisher.waves){
            world_sfx_emit(a,pursuit_finisher.point,0x3fe8);
            world_sfx_emit(a,pursuit_finisher.point,0x3fe9);
        }
        ++pursuit_finisher.waves;
        world_sfx_emit(a,pursuit_finisher.point,0x3fed);
        world_sfx_emit(a,pursuit_finisher.point,0x3fee);
    }
}

static int pursuit_fan_draw(void *g,void *particle,u32 res,void *a)
{
    unsigned i=0;
    while(i<7&&res!=(u32)(uptr)pursuit_fan_resource[i])++i;
    if(i==7)return 0;
    const unsigned first=i>=2&&i<=4,core=i<2;
    const PursuitContactFx *fx=first?&pursuit_fan:&pursuit_finisher;
    volatile u32 *receipts=first?pursuit_light_receipts:pursuit_fan_receipts;
    const float age=world_fx_now()-fx->birth;
    const float pulse_age=world_fx_now()-(core?fx->birth:fx->pulse);
    const float life=core?.14f:first?.15f:.19f;
    const unsigned visible=pursuit_contact_fx_active(fx,a)&&fx->waves&&
        pulse_age>=0.f&&pulse_age<life&&age<.65f;
    const float t=visible?pulse_age/life:1.f;
    const unsigned yaw=fx->yaw+(first?(i-2)*21845u:i*9540u)+(core?0:fx->waves*13007u);
    const float dx=world_sin(yaw),dz=world_sin(yaw+16384u);
    const float lift=first?2.9f+(i-2)*.62f:core?.28f:.66f;
    const float speed=first?375.f:core?1150.f:540.f;
    const float step=visible?pulse_age*speed:0.f;
    const float trail=first?52.f:core?138.f:36.f;
    const float from=step>trail?step-trail:0.f,to=step+(core?38.f:12.f);
    const float fall=visible&&!core&&!first?620.f*pulse_age*pulse_age:0.f;
    const float front[3]={dx*to,lift*to-fall,dz*to};
    const float behind[3]={dx*from,lift*from-fall,dz*from};
    float normal[3]={-dz,0.f,dx};
    void *view=world_player_view_camera;
    if(visible&&view&&word(view,0x85c)==(u32)(uptr)a){
        float eye[3];
        for(unsigned k=0;k<3;++k)eye[k]=real(view,0x40+4*k)-fx->point[k]-front[k];
        float nx=lift*eye[2]-dz*eye[1],ny=dz*eye[0]-dx*eye[2],nz=dx*eye[1]-lift*eye[0];
        float len,ls=nx*nx+ny*ny+nz*nz;
        __asm__("vsqrt.f32 %0, %1":"=t"(len):"t"(ls));
        if(len>4.f){normal[0]=nx/len;normal[1]=ny/len;normal[2]=nz/len;}
    }
    const unsigned order[4]={0,2,1,3};
    const u32 tint[7]={0x00e4f7ff,0x00b5e7ff,0x00b0e6ff,0x00e7f8ff,0x008dcbff,0x008ed1ff,0x00b4e6ff};
    const float tail=core?1.f:1.f-age/.82f;
    unsigned fade=visible?(unsigned)((core?255.f:232.f)*(1.f-t*t)*tail):0;
    for(void *p=particle;p;p=(void *)(uptr)word(p,4)){
        if(byte(p,125)!=2)continue;
        for(unsigned b=0x60;b<0x70;b+=4){
            unsigned alpha=word(p,b)>>24;
            put(p,b,((alpha>fade?fade:alpha)<<24)|tint[i]);
        }
        if(!visible)continue;
        float *buf=(float *)((uptr)p+u16(g,212));
        for(unsigned j=0;j<4;++j){
            unsigned c=order[j],head=c>=2;
            const float *point=head?front:behind;
            const float width=first?(head?6.5f:1.2f):core?(head?18.f:3.f):(head?4.2f:.9f);
            const float offset=width*(1.f-.72f*t)*(c&1?-1.f:1.f);
            for(unsigned k=0;k<3;++k)buf[4*j+k]=point[k]+offset*normal[k];
        }
        if(first){
            pursuit_contact_shape_receipts[0]|=1u<<(i-2);
            pursuit_contact_shape_receipts[1+i-2]=yaw&65535u;
            if((u32)(to*1000.f)>pursuit_contact_shape_receipts[5])
                pursuit_contact_shape_receipts[5]=(u32)(to*1000.f);
        }
        ++receipts[3];receipts[4]|=1u<<i;
        receipts[5]=(u32)(1000.f*age);
    }
    return 1;
}
#endif

#if ML_WORLD_PRESENTATION && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE && ML_RECOMP_RUNTIME == 1
static unsigned ly33_covered(void *);
#endif
static void world_white_stroke(void *a,unsigned strike){
#if ML_WORLD_PRESENTATION && ML_WILDS_MOVES && ML_ASCENDANCE_PROTOTYPE && ML_RECOMP_RUNTIME == 1
    if(ly33_covered(a))return;
#endif
    /* All ribbons from a multi-hit clip share one emission origin. */
    if(world_white_generation!=bind_generation||!(world_sfx_seen&(1u<<19))){
        for(unsigned k=0;k<3;++k)world_white_anchor[k]=real(a,0x40+4*k);
        world_white_generation=bind_generation;world_sfx_seen|=1u<<19;
    }
    if(world_blade_trail_move()){
        for(unsigned uid=0x3fd0;uid<=0x3fd2;++uid)world_sfx_emit(a,world_white_anchor,uid);
        /* The same GU emitter used by the Spirit ground combo, placed on
         * the blade at the start of the damaging sweep (also on a whiff). */
        void *weapon=(void *)(uptr)word(a,0x23a0);
        const float *blade=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
        if(blade&&strike){
            float point[3];
            for(unsigned k=0;k<3;++k)point[k]=blade[12+k]+blade[8+k]*70;
            world_sfx_emit(a,point,0x3f61);
        }
    }
    world_sfx_emit(a,world_white_anchor,0x3f85);
}
#include "world_thrust_foresight_fx.inc"
#include "world_particle_dynamics.inc"
static int (*world_original_poly)(void *);
volatile u32 pursuit_cancel_receipts[3]; /* hidden crescent draws, hidden calibrated blade draws, host lens clears */
static unsigned pursuit_second_drawn(void)
{
    void *a=(void *)(uptr)world_bound_actor;
    return pursuit_native_trail()&&a&&world.actor==(u32)(uptr)a&&
        world.epoch==byte(a,AREA)&&u16(a,STATE)==16&&u16(a,MOTION)==0x500+world.slot;
}
static void pursuit_hide_particles(void *p)
{
    for(;p;p=(void *)(uptr)word(p,4)){
        if(byte(p,125)!=2)continue;
        for(unsigned b=0x60;b<0x70;b+=4)put(p,b,word(p,b)&0xffffffu);
    }
}
#include "pursuit_fan_timeline.h"
static struct {void *actor;float origin[3],born,last_refresh,pass[PURSUIT_ROOT_LANES];void *owner[PURSUIT_ROOT_LANES];unsigned generation,live,next;} pursuit_root_depth;
volatile u32 pursuit_root_depth_receipts[8]; /* cues, emissions, geometry, max alpha, last age ms, killed, masked duplicates, center alpha */
static unsigned pursuit_root_depth_ready(void){
    for(unsigned i=0;i<PURSUIT_ROOT_LANES;++i)if(!pursuit_root_depth_resources[i])return 0;
    return 1;
}
static const float *pursuit_root_depth_base(void *a){
    void *w=(void *)(uptr)word(a,0x23a0);
    return w&&word(w,0x30)==(u32)(uptr)a?world_bone(w,0):0;
}
static void pursuit_root_depth_tick(void *a,float frame)
{
    if(!pursuit_root_depth_ready()||!pursuit_second_drawn())return;
    const float *base=pursuit_root_depth_base(a);
    if(!base)return;
    if(pursuit_root_depth.generation!=bind_generation||pursuit_root_depth.actor!=a){
        if(frame<PURSUIT_SECOND_HIT_BEGIN||frame>=PURSUIT_SECOND_HIT_END)return;
        pursuit_root_depth.actor=a;pursuit_root_depth.generation=bind_generation;
        pursuit_root_depth.live=1;pursuit_root_depth.next=0;pursuit_root_depth.born=world_elapsed;pursuit_root_depth.last_refresh=world_elapsed;
        for(unsigned i=0;i<PURSUIT_ROOT_LANES;++i)pursuit_root_depth.owner[i]=0;
        ++pursuit_root_depth_receipts[0];
    }
    float age=world_elapsed-pursuit_root_depth.born;
    if(!pursuit_root_depth.live||!(age>=0.f&&age<.85f)||!(frame>=0.f&&frame<11.30f))return;
    if(pursuit_root_depth.next==0){
        for(unsigned k=0;k<3;++k)pursuit_root_depth.origin[k]=base[12+k];
    }
    /* Native emitter retains its birth transform. Update its world-relative
     * strip vertices from the current blade pose instead of drawing over HUD. */
    if(pursuit_root_depth.next<10&&(!pursuit_root_depth.next||world_elapsed-pursuit_root_depth.last_refresh>=.083f)){
        ++pursuit_root_depth.next;pursuit_root_depth.last_refresh=world_elapsed;
        for(unsigned i=0;i<PURSUIT_ROOT_LANES;++i)world_sfx_emit(a,pursuit_root_depth.origin,pursuit_root_depth_ids[i]);
        pursuit_root_depth_receipts[1]+=PURSUIT_ROOT_LANES;
    }
}
static unsigned pursuit_root_depth_draw(void *g,void *particle,u32 res)
{
    unsigned i=0;
    while(i<PURSUIT_ROOT_LANES&&res!=(u32)(uptr)pursuit_root_depth_resources[i])++i;
    if(i==PURSUIT_ROOT_LANES)return 0;
    void *a=(void *)(uptr)world_bound_actor;
    float age=world_elapsed-pursuit_root_depth.born;
    const float *base=a&&pursuit_second_drawn()&&pursuit_root_depth.actor==a&&
        pursuit_root_depth.generation==bind_generation&&age>=0.f&&age<.85f?pursuit_root_depth_base(a):0;
    if(!base){pursuit_hide_particles(particle);++pursuit_root_depth_receipts[5];pursuit_root_depth_receipts[7]=0;return 1;}
    PursuitFanPose phase=pursuit_fan_pose(real(a,FRAME));
    if(phase.opacity<=0.f){pursuit_hide_particles(particle);++pursuit_root_depth_receipts[5];pursuit_root_depth_receipts[7]=0;return 1;}
    float opacity=phase.opacity;
    /* Fan directions measured from the reference effect's nine emitter
     * transforms. Keep GU scale compact; texture/material are approximate. */
    static const float across[PURSUIT_ROOT_LANES]={-.64422f,-.50121f,-.34290f,-.17411f,0.f,.17411f,.34290f,.50121f,.64422f};
    static const float forward[PURSUIT_ROOT_LANES]={.76484f,.86532f,.93937f,.98473f,1.f,.98473f,.93937f,.86532f,.76484f};
    static const unsigned gain[PURSUIT_ROOT_LANES]={56,73,93,110,154,110,93,73,56};
    unsigned alpha=(unsigned)(gain[i]*opacity+.5f);
    float lo[3],hi[3],near_rad=phase.near_radius,far_rad=phase.far_radius;
    for(unsigned k=0;k<3;++k){
        float p=base[12+k]-pursuit_root_depth.origin[k]+base[8+k]*12.f;
        float axis=base[8+k]*forward[i]+base[k]*across[i];
        lo[k]=p+axis*near_rad;
        hi[k]=p+axis*far_rad+base[4+k]*3.f;
    }
    /* Keep the flame cross-section facing the camera, without moving its
     * world-space centerline or disabling depth testing. */
    float facing[3]={base[4],base[5],base[6]};
    void *cam=world_player_view_camera;
    if(cam&&word(cam,0x85c)==(u32)(uptr)a){
        float dx=hi[0]-lo[0],dy=hi[1]-lo[1],dz=hi[2]-lo[2];
        float ex=real(cam,0x40)-base[12],ey=real(cam,0x44)-base[13],ez=real(cam,0x48)-base[14];
        float nx=dy*ez-dz*ey,ny=dz*ex-dx*ez,nz=dx*ey-dy*ex,len;
        __asm__("vsqrt.f32 %0, %1":"=t"(len):"t"(nx*nx+ny*ny+nz*nz));
        if(len>4.f){facing[0]=nx/len;facing[1]=ny/len;facing[2]=nz/len;}
    }
    const unsigned order[4]={0,2,1,3};
    for(void *p=particle;p;p=(void *)(uptr)word(p,4)){
        if(byte(p,125)!=2)continue;
        /* Two native emitters can coexist during a refresh. Both use the
         * same live blade pose, so paint at most one particle per lane/tick. */
        if(pursuit_root_depth.owner[i]&&pursuit_root_depth.pass[i]==world_elapsed&&pursuit_root_depth.owner[i]!=p){
            for(unsigned b=0x60;b<0x70;b+=4)put(p,b,word(p,b)&0xffffffu);
            ++pursuit_root_depth_receipts[6];
            continue;
        }
        if(!pursuit_root_depth.owner[i]||pursuit_root_depth.pass[i]!=world_elapsed){
            pursuit_root_depth.owner[i]=p;
            pursuit_root_depth.pass[i]=world_elapsed;
            ++pursuit_root_depth_receipts[2];
        }
        if(i==4)pursuit_root_depth_receipts[7]=alpha;
        float *buf=(float *)((uptr)p+u16(g,212));
        for(unsigned j=0;j<4;++j){
            unsigned c=order[j],front=c>=2;
            float width=phase.width*(front?9.0f:3.5f)*(c&1?-1.f:1.f);
            for(unsigned k=0;k<3;++k)buf[j*4+k]=(front?hi[k]:lo[k])+facing[k]*width;
        }
        for(unsigned b=0x60;b<0x70;b+=4)put(p,b,alpha<<24|0x00f3a72du);
        if(alpha>pursuit_root_depth_receipts[3])pursuit_root_depth_receipts[3]=alpha;
        pursuit_root_depth_receipts[4]=(u32)(age*1000.f);
    }
    return 1;
}
static int world_poly_update(void *g)
{
    int live=world_original_poly(g);
    if(!live)return live;
    void *effect=(void *)(uptr)word(g,8),*particle=(void *)(uptr)word(g,176);
    if(!effect||!particle)return live;
    unsigned res=word(effect,244);
    if(!res)return live;
    if(pursuit_root_depth_draw(g,particle,res))return live;
    if(res==(u32)(uptr)world_counter_core[0]||res==(u32)(uptr)world_counter_core[1]||res==(u32)(uptr)world_counter_core[2]){
        for(void *p=particle;p;p=(void *)(uptr)word(p,4)){
            if(byte(p,125)!=2)continue;
            unsigned frames=word(p,20);
            float age=(frames?frames-1:0)/60.0f;
            /* Particle age keeps fading after a follow-up changes motion. */
            world_iai_stroke((float *)((uptr)p+u16(g,212)),age);
            if(world.move==W_BIG&&world_bound&&!(world_sfx_seen&(1u<<18))){
                world_sfx_seen|=1u<<18;
                log_event("world_counter_ribbon",world_bound_actor,world.rank,frames,(u32)(1000*age));
            }
        }
        return live;
    }
    /* Fixed at the actual contact, including shells that land after the
     * player has already left the release animation. */
    for(unsigned cut=0;cut<3;++cut)if(res==(u32)(uptr)release_cuts[cut]){
        for(void *p=particle;p;p=(void *)(uptr)word(p,4)){
            if(byte(p,125)!=2)continue;
            float *buf=(float *)((uptr)p+u16(g,212));
            float age=(float)word(p,20);
            float fade=age<12?1.f-age/14.f:.12f;
            float length=cut==2?132.f:83.f,width=(cut==2?9.f:6.f)*fade;
            float tilt=cut==1?-.55f:cut==2?.20f:.80f;
            for(unsigned j=0;j<4;++j){
                float along=(j&1?length:-length),across=(j<2?width:-width);
                buf[j*4]=along-across*tilt;buf[j*4+1]=along*tilt+across;buf[j*4+2]=0;
            }
        }
        return live;
    }
    /* These resources are exclusive to the pursuit, unlike ordinary crimson
     * ribbons. Hide the cached packet when the actor changes action. */
    unsigned exclusive=0;
    for(unsigned i=0;i<5;++i)if(res==(u32)(uptr)pursuit_crescent_resources[i])exclusive=1;
    for(unsigned i=0;i<3;++i)if(res==(u32)(uptr)pursuit_core[i])exclusive=2;
    if(exclusive&&!pursuit_second_drawn()){
        pursuit_hide_particles(particle);
        ++pursuit_cancel_receipts[exclusive-1];
        return live;
    }
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES && ML_RECOMP_RUNTIME == 1
    if(pursuit_fan_draw(g,particle,res,world_bound?(void *)(uptr)world_bound_actor:0))return live;
#endif
    if(!world_bound)return live;
    world_particle_motion(g,(void *)(uptr)res);
    world_tf_follow(g,(void *)(uptr)res);
    unsigned white=res==(u32)(uptr)world_white_resource&&(world.move==W_SMALL||world.move==W_FORESIGHT||world.move==W_THRUST||world.move==W_DOWN||world.move==W_RISE);
#if ML_WILDS_MOVES
    white|=res==(u32)(uptr)world_white_resource&&wilds_clip(world.source)!=0;
#endif
    const unsigned own_pursuit=pursuit_native_trail();
    if(own_pursuit&&pursuit_crescent.generation==bind_generation&&byte(particle,125)==2){
        unsigned i=0;
        while(i<5&&res!=(u32)(uptr)pursuit_crescent_resources[i])++i;
        if(i<5){
            float age=world_elapsed-pursuit_crescent.birth;
            for(void *p=particle;p;p=(void *)(uptr)word(p,4))
                if(byte(p,125)==2)pursuit_crescent_vertices(g,p,i,age>=0.f?age:0.f);
            return live;
        }
    }
    const PursuitBladeTip *calibrated=own_pursuit?pursuit_core_blade((void *)(uptr)world_bound_actor):0;
    void **ribbons=calibrated?pursuit_core:crimson_ribbons;
    unsigned segment=0;
    while(segment<3&&res!=(u32)(uptr)ribbons[segment])++segment;
    unsigned crimson=segment<3&&(world_blade_trail_move()||own_pursuit)&&crimson_count&&crimson_generation==bind_generation;
    if(!white&&!crimson)return live;
    const unsigned pursuit_edge=crimson&&calibrated;
    if(!(world_sfx_seen&1024)){world_sfx_seen|=1024;log_event("world_blade_layout",(u32)(uptr)g,word(particle,124),u16(g,212),word(g,52));}
    if(byte(particle,125)!=2)return live;
    void *a=(void *)(uptr)world_bound_actor;
    if(!a||u16(a,MOTION)!=0x500+world.slot||world.epoch!=byte(a,AREA))return live;
    void *w=(void *)(uptr)word(a,0x23a0);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return live;
    const float *m=(const float *)((uptr)w+0xb0);
    float normal[3]; if(pursuit_edge)pursuit_core_normal(a,m,normal);
    const unsigned late_rim=own_pursuit&&crimson&&pursuit_rim_tail.actor==a&&
        pursuit_rim_tail.generation==bind_generation&&pursuit_rim_tail.area==byte(a,AREA);
    const float late_age=late_rim?world_fx_now()-pursuit_rim_tail.born:0.f;
    /* The late beat is a brief taper, never a second full-power beam.
     * Use elapsed seconds so the recovery shape matches at 30 and 60 FPS. */
    unsigned lit_edge=0;
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES && ML_RECOMP_RUNTIME == 1
    lit_edge=pursuit_edge&&pursuit_finisher.waves&&pursuit_contact_fx_active(&pursuit_finisher,a);
#endif
    // Keep the blade inside the same two mesh endpoints. Only an actual
    // contact widens the native ribbon. A missed cut keeps the old taper.
    const float taper=lit_edge?.133f:.050f;
    const float late_fade=late_rim?1.f-pursuit_crescent_curve((late_age-.017f)/taper):1.f;
    const float rim_length=late_rim?(.28f+.35f*late_fade):1.f;
    const float rim_alpha=late_rim?.64f*late_fade:1.f;
    if(pursuit_edge)++pursuit_compat_receipts[6];
    if(late_rim&&!pursuit_edge){
        unsigned alpha=(u32)(rim_alpha*1000.f);
        if(alpha){
            ++pursuit_compat_receipts[2];
            if(alpha>pursuit_compat_receipts[4])pursuit_compat_receipts[4]=alpha;
            pursuit_compat_receipts[5]=(u32)(1000.f*late_age);
        }else ++pursuit_compat_receipts[3];
    }
    if(late_rim&&pursuit_edge){
        unsigned reach=(u32)(0.f),alpha=(u32)(rim_alpha*1000.f);
        ++pursuit_rim_fade_receipts[7];
        if(alpha){
            ++pursuit_rim_fade_receipts[2];
            pursuit_rim_fade_receipts[6]=(u32)(1000.f*late_age);
            if(reach>pursuit_rim_fade_receipts[4])pursuit_rim_fade_receipts[4]=reach;
            if(alpha>pursuit_rim_fade_receipts[5])pursuit_rim_fade_receipts[5]=alpha;
        }else ++pursuit_rim_fade_receipts[3];
    }
    /* The old strip put vertices 0/2 and 1/3 at identical coordinates,
     * giving both triangles zero area even when the particle was live. */
    for(void *p=particle;p;p=(void *)(uptr)word(p,4)){
        if(byte(p,125)!=2)continue;
        float *buf=(float *)((uptr)p+u16(g,212));
        if((pursuit_edge&&segment==0)||late_rim){
            for(unsigned c=0x60;c<0x70;c+=4){
                u32 rgba=word(p,c),alpha=rgba>>24;
                unsigned ceiling=(u32)(255.f*rim_alpha);
                if(alpha>ceiling)alpha=ceiling;
                put(p,c,(alpha<<24)|(pursuit_edge&&segment==0?0x00b7b2ffu:rgba&0xffffffu));
            }
        }
        for(unsigned ix=0;ix<4;++ix){
            if(pursuit_edge){
                /* One full-width primitive. Segment ID selects traversal
                 * so captures can distinguish native strip vs corner order. */
                static const unsigned order[3][4]={{0,1,2,3},{0,2,1,3},{0,2,3,1}};
                unsigned corner=order[1][ix],end=corner>=2;
                float q[3];
                // Keep the native ribbon inside the blade instead of extrapolating past its end.
                float fraction=end?.93f:.93f-.68f*rim_length;
                for(unsigned k=0;k<3;++k)
                    q[k]=m[12+k]+fraction*(m[8+k]*calibrated->tip[2]+.55f*(m[k]*calibrated->tip[0]+m[4+k]*calibrated->tip[1]));
                float width=segment==0?(end?4.8f:8.6f):(end?1.8f:3.0f);
                if(lit_edge)width*=segment==0?1.30f:1.17f;
                float side=(corner&1)?-width:width;
                for(unsigned k=0;k<3;++k)
                    buf[ix*4+k]=q[k]-world_white_anchor[k]+normal[k]*side*(late_rim?late_fade:1.f);
                pursuit_edge_probe[1+segment]=(u32)(2000.f*width);
            }else if(crimson){
                const WBladeEdge *edge=crimson_edge((segment+(ix>=2))*2.5f);
                const float *end=(ix&1)?edge->tip:edge->base;
                if(late_rim){
                    /* Unknown models use the existing safe blade axis, not a
                     * guessed extended tip. Collapse both sides of the
                     * historical strip toward its newest base. */
                    const float *base=crimson_edges[crimson_cursor].base;
                    float scale=.55f*late_fade;
                    for(unsigned k=0;k<3;++k)
                        buf[ix*4+k]=base[k]+(end[k]-base[k])*scale-world_white_anchor[k];
                }else for(unsigned k=0;k<3;++k)buf[ix*4+k]=end[k]-world_white_anchor[k];
            }else for(unsigned k=0;k<3;++k)
                buf[ix*4+k]=m[12+k]-world_white_anchor[k]+m[8+k]*(ix&1?225.f:35.f)+m[k]*(ix<2?4.f:-4.f);
        }
    }
    if(crimson&&own_pursuit){
        if(pursuit_edge)++pursuit_edge_probe[0];
        ++pursuit_native_probe[2];
        pursuit_native_probe[3]|=1u<<segment;
        pursuit_native_probe[4]=word(particle,20);
        pursuit_native_probe[5]=(u32)(1000.f*world_elapsed);
        pursuit_native_probe[6]=(u32)(1000.f*real(a,FRAME));
    }
    if(!(world_sfx_seen&512)){world_sfx_seen|=512;log_event("world_blade_live",(u32)(uptr)a,(u32)(uptr)g,(u32)(uptr)particle,(u32)real(a,FRAME));}
    return live;
}
#include "world_helm_iai_fx.inc"
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES
#include "world_radiance_fx.inc"
#endif
static void world_fx_tick(void *a)
{
    world_iai_expire_tails(a);
    if(world_sfx_failed)return;
    world_helm_line_tick(a);
    if(!world_sfx_archive){
        void *manager=*(void **)(main_base+0x2126a64);if(!manager)return;
        uptr *vt=*(uptr **)manager;
        world_sfx_archive=((void *(*)(void *,void *,const char *,unsigned))vt[0x30/4])
            (manager,(void *)(main_base+0x2124df0),"arc/forge/world_simple_fx",1);
        if(!world_sfx_archive){world_sfx_failed=1;return;}
    }
    if(world_sfx_ready&&*(void **)(main_base+0x18509e8)!=world_sfx_manager){
        world_sfx_ready=0;
        world_sfx_handle=0;
        world_sfx_manager=0;
    }
    if(!world_sfx_ready){
        unsigned flags=byte(world_sfx_archive,0x50);
        if(flags&0x50){world_sfx_failed=1;log_event("world_simple_fx_failed",(u32)(uptr)a,flags,0,0);return;}
        if(!(flags&1))return;
        unsigned n=word(world_sfx_archive,0x68);void **objects=*(void ***)((uptr)world_sfx_archive+0x64);
        if(n!=WORLD_SIMPLE_FX_COUNT||!objects)return;
        void *pel=0;
        for(unsigned i=0;i<n;++i){
            if(!objects[i])return;unsigned child=byte(objects[i],0x50);
            if(child&0x50){world_sfx_failed=1;log_event("world_simple_fx_failed",(u32)(uptr)a,child,i,0);return;}
            if(!(child&1))return;
            if(world_resource_path((char *)objects[i]+8,"effect/world/iai_line_e11_0"))world_counter_core[0]=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/iai_line_e10_0"))world_counter_core[1]=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/iai_line_e10_rank3"))world_counter_core[2]=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/iai_line_helm_3f80"))world_blade_resource=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/tf_3d16"))world_thrust_resources[0]=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/tf_3d1c"))world_thrust_resources[1]=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/tf_3d04"))world_foresight_resources[0]=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/tf_3d05"))world_foresight_resources[1]=objects[i];
            if(world_resource_path((char *)objects[i]+8,"effect/world/tf_3d06"))world_foresight_resources[2]=objects[i];
            static const char *const ribbons[]={"effect/world/crimson_ribbon","effect/world/crimson_mid","effect/world/crimson_tail"};
            static const char *const pursuit[]={"effect/world/pursuit_core_0","effect/world/pursuit_core_1","effect/world/pursuit_core_2"};
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES && ML_RECOMP_RUNTIME == 1
            static const char *const fan[]={"effect/world/pursuit_fan_0","effect/world/pursuit_fan_1","effect/world/pursuit_fan_2","effect/world/pursuit_fan_3","effect/world/pursuit_fan_4","effect/world/pursuit_fan_5","effect/world/pursuit_fan_6"};
            for(unsigned j=0;j<7;++j)
                if(world_resource_path((char *)objects[i]+8,fan[j]))pursuit_fan_resource[j]=objects[i];
#endif
            static const char *const crescent[]={"effect/world/pursuit_arc_0","effect/world/pursuit_arc_1","effect/world/pursuit_arc_2","effect/world/pursuit_arc_3","effect/world/pursuit_arc_4"};
            for(unsigned j=0;j<5;++j)
                if(world_resource_path((char *)objects[i]+8,crescent[j]))pursuit_crescent_resources[j]=objects[i];
            static const char *const root_depth[PURSUIT_ROOT_LANES]={"effect/world/pursuit_root_depth_0","effect/world/pursuit_root_depth_1","effect/world/pursuit_root_depth_2","effect/world/pursuit_root_depth_3","effect/world/pursuit_root_depth_4","effect/world/pursuit_root_depth_5","effect/world/pursuit_root_depth_6","effect/world/pursuit_root_depth_7","effect/world/pursuit_root_depth_8"};
            for(unsigned z=0;z<PURSUIT_ROOT_LANES;++z)
                if(world_resource_path((char *)objects[i]+8,root_depth[z]))pursuit_root_depth_resources[z]=objects[i];
            static const char *const cuts[]={"effect/world/release_cut_up","effect/world/release_cut_down","effect/world/release_cut_end"};
            for(unsigned j=0;j<3;++j){
                if(world_resource_path((char *)objects[i]+8,ribbons[j]))crimson_ribbons[j]=objects[i];
                if(world_resource_path((char *)objects[i]+8,pursuit[j]))pursuit_core[j]=objects[i];
                if(world_resource_path((char *)objects[i]+8,cuts[j]))release_cuts[j]=objects[i];
            }
            if(world_resource_path((char *)objects[i]+8,"effect/world/iai_line_blade_white"))world_white_resource=objects[i];
            if(*(uptr *)objects[i]==main_base+0x175261c&&world_resource_path((char *)objects[i]+8,"effect/pel/pl/world_simple"))pel=objects[i];
        }
        if(!pel)return;
        void *manager=*(void **)(main_base+0x18509e8);
        if(!manager||*(void **)(main_base+0x188a0d4)!=manager||*(uptr *)manager!=main_base+0x1731534)return;
        world_sfx_handle=((void *(*)(void *,void *))(main_base+0x3268d8))(manager,pel);
        if(!world_sfx_handle||word(world_sfx_handle,4)>=word(manager,0x5c)){world_sfx_failed=1;return;}
        world_sfx_manager=manager;world_particle_bind(objects,n);world_sfx_ready=1;
        log_event("world_simple_fx_ready",(u32)(uptr)a,word(world_sfx_handle,4),n,0);
    }
    if((world.move==W_GROUND && world.source!=363)||!world_bound||world.actor!=(u32)(uptr)a||world.epoch!=byte(a,AREA)||!world.move||
       (int16_t)u16(a,HP)<=0||u16(a,STATE)!=16||u16(a,MOTION)!=0x500+world.slot)return;
    float frame=real(a,FRAME),point[3];
#if ML_WILDS_MOVES
    world_radiance_entry_fx(a,frame);
#endif
#if ML_ASCENDANCE_PROTOTYPE && ML_WILDS_MOVES && ML_RECOMP_RUNTIME == 1
    pursuit_fan_tick(a);
#endif
    if(pursuit_native_trail()){
        crimson_record_edge(a,frame);
        // Retire the static five-piece arc. Keep the mesh-bound native edge.
        static volatile unsigned draw_static_arc=0;
        if(draw_static_arc)pursuit_crescent_tick(a,frame);
        pursuit_root_depth_tick(a,frame);
        static unsigned emitted_generation, emitted_phase;
        static void *emitted_actor;
        if(emitted_generation!=bind_generation||emitted_actor!=a){
            emitted_generation=bind_generation;emitted_actor=a;emitted_phase=0;
            for(unsigned k=0;k<3;++k)world_white_anchor[k]=real(a,0x40+4*k);
            world_white_generation=bind_generation;world_sfx_seen|=1u<<19;
        }
        // Native ribbons only update for six ticks. Renew them over the
        // moving sweep, not during the early second-hit freeze.
        unsigned band=frame>=17.f?3:frame>=12.f?2:frame>=7.f?1:0;
        if(frame<=22.f&&band>emitted_phase&&crimson_count&&crimson_generation==bind_generation){
            emitted_phase=band;
            ++pursuit_native_probe[7];
            if(band==3){
                pursuit_rim_tail.actor=a;pursuit_rim_tail.generation=bind_generation;
                pursuit_rim_tail.area=byte(a,AREA);pursuit_rim_tail.born=world_fx_now();
            }
            if(pursuit_core_blade(a)){
                if(band==1||band==3){
                    ++pursuit_rim_fade_receipts[band==1?0:1];
                    world_sfx_emit(a,world_white_anchor,0x3fd6); /* red rim */
                    world_sfx_emit(a,world_white_anchor,0x3fd7); /* narrow white core */
                }
            }else{
                ++pursuit_compat_receipts[band==3?1:0];
                for(unsigned uid=0x3fd0;uid<=(band==3?0x3fd0:0x3fd2);++uid)
                    world_sfx_emit(a,world_white_anchor,uid);
            }
        }
    }
    if(world_blade_trail_move()){
        crimson_record_edge(a,frame);
        /* Start the trail during the approach, ahead of each collision. */
        unsigned lead=world.source==907?5:4;
        for(unsigned i=0;i<sizeof(wilds_strikes)/sizeof(*wilds_strikes);++i){
            const WildsStrike *stroke=wilds_strikes+i;
            if(stroke->source!=world.source)continue;
            if(frame+lead>=stroke->begin&&frame<stroke->begin&&world_sfx_hit!=(int)i){
                world_sfx_hit=(int)i;world_white_stroke(a,0);
            }
        }
    }
    /* Whiffs still draw the stroke at the source landing/cost delay. */
    if((world.move==W_DOWN||world.move==W_LAND)&&!world_helm_line_hit&&world_helm_tier&&
       ((world_helm_emitted&1u)||(!world_helm_count&&world.move==W_LAND&&world_elapsed-world_helm_landed>=.5f))){
        world_helm_line_hit=1;
        world_helm_line(a,(const float *)((uptr)a+0x40));
        log_event("world_helm_line_whiff",(u32)(uptr)a,(u32)(frame*1000),world_helm_count,world_helm_emitted);
    }
    world_tf_tick(a,frame);
    world_big_fx_tick(a,frame);
    unsigned flash=0;
    if(world.source==306){
        if(frame>=32&&!(world_sfx_seen&1)){world_sfx_seen|=1;flash=1;}
        else if(frame>=76&&!(world_sfx_seen&2)){world_sfx_seen|=2;flash=1;}
    }
    if(flash&&world_joint47(a,point)){
        world_sfx_emit(a,point,0x3f60);log_event("world_simple_fx_flash",(u32)(uptr)a,world.source,(u32)(frame*1000),0);
    }
#if ML_ASCENDANCE_PROTOTYPE
    if(ascendance_independent_flash()){
        if(frame>=RADIANCE_FLASH_HIT_BEGIN&&frame<RADIANCE_FLASH_HIT_END&&!(world_sfx_seen&(1u<<20))){
            void *weapon=(void *)(uptr)word(a,0x23a0);
            const float *blade=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
            if(blade){
                for(unsigned k=0;k<3;++k)point[k]=blade[12+k]+blade[8+k]*70;
                world_sfx_seen|=1u<<20;
                world_sfx_emit(a,point,0x3f60);
                log_event("radiance_flash_cut_fx",(u32)(uptr)a,(u32)(1000*frame),bind_generation,0);
#if ML_WILDS_MOVES
                world_radiance_flash_fx(a,frame);
#endif
            }
        }
        return;
    }
#if ML_WILDS_MOVES
    world_radiance_sheath_fx(a);
#endif
    if(musou_clip(u16(a,MOTION))||ascendance.double_cut||radiance_pursuit_pose(u16(a,MOTION)))return;
#endif
    const WEvent *event=w_event(world.source,frame);
    if(!event||event->hit<0||event->hit==world_sfx_hit)return;
    world_sfx_hit=event->hit;
    void *weapon=(void *)(uptr)word(a,0x23a0);
    const float *matrix=weapon&&word(weapon,0x30)==(u32)(uptr)a?world_bone(weapon,0):0;
    if(matrix){for(unsigned k=0;k<3;++k)point[k]=matrix[12+k]+matrix[8+k]*70;}
    else {for(unsigned k=0;k<3;++k)point[k]=real(a,0x40+4*k);point[1]+=80;}
    if(world.move==W_GROUND&&world.ground_node==1&&!world.spirit_paid)return;
    if(world.move==W_SMALL||world.move==W_FORESIGHT){
        world_white_stroke(a,0);return;
    }
    if(world.move==W_GROUND)world_sfx_emit(a,point,0x3f61);
}
