/* Shared projected trail. All time windows are visual. No writes to player data. */
#include "shared32.h"
#include "motion33.h"
#include "secondary34.h"
volatile u32 fx33_trace[32];
volatile u32 sweep104[16],ribbon110[17];
typedef struct {float a[3],b[3],time;} Ly33Pose;
typedef struct {
    void *actor,*weapon;
    unsigned area,slot,action,source,kind,epoch,is_bound,serial,seen,n,active,seq;
    unsigned author,profile,part;
    float frame,until,born;
    Ly33Pose pose[6];
    float cue[5];
    unsigned pair[5],count;
    unsigned extra_seen,extra;
    Ly33Pose flash;
} Ly33Sweep;
static Ly33Sweep ly33;
static unsigned ly33_epoch,ly33_serial;
static struct {void *actor;unsigned action,motion,area,seq,id;float frame,time;} ly33_open;

static unsigned ly33_class(unsigned s) {
    if(s==904||s==918)return 2;
    if(s==913||s==914||(s>=927&&s<=929))return 3;
    if(s==901||s==906||s==907||s==920||s==921||s==930)return 2;
    if(s==902||s==903||(s>=910&&s<=912)||s==917||(s>=922&&s<=925)||w_spirit_charge_source(s))return 3;
    if(w_ordinary_charge_source(s)||s==112)return 1;
    return 0;
}
static unsigned ly33_covered(void *a){
    /* Only replace the loose white sweep. Native hit layers stay intact. */
    if(world_bound&&world_bound_actor==(u32)(uptr)a&&world.actor==(u32)(uptr)a&&
       ascendance.double_cut&&double_draw_slot(world.slot)&&hunter_style(a)!=5&&
       u16(a,MOTION)==0x500+world.slot&&ml_radiance_embers_ready()&&pursuit_core_blade(a)){
        ++ribbon110[16];
        return 1;
    }
    return world_bound&&world_bound_actor==(u32)(uptr)a&&world.source>=900&&ly33_class(world.source)&&
        ml_radiance_embers_ready()&&pursuit_core_blade(a)!=0;
}
static void ly33_note(void *a,unsigned row){
    ly33_open.actor=a;ly33_open.action=u16(a,ACTION);ly33_open.motion=u16(a,MOTION);
    ly33_open.area=byte(a,AREA);ly33_open.frame=real(a,FRAME);ly33_open.time=world_elapsed;
    ly33_open.id=u16(a,0x3054);++ly33_open.seq;
    ++fx33_trace[14];fx33_trace[15]=row;
}
static void ly33_reset(void){ly33.actor=0;++ly33_epoch;}
static unsigned ly33_blade(void *a,float *p,float *q){
    void *w=(void *)(uptr)word(a,0x23a0);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return 0;
    const PursuitBladeTip *blade=pursuit_core_blade(a);
    const float *m=(const float *)((uptr)w+0xb0);
    if(blade)pursuit_mesh_point(blade,m,0.f,q);
    float len=0,dist=0;
    for(unsigned k=0;k<3;++k){
        if(!blade)q[k]=m[12+k]+205.f*m[8+k];
        p[k]=m[12+k]+.16f*(q[k]-m[12+k]);
        float t=q[k]-p[k],v=p[k]-real(a,0x40+4*k);
        len+=t*t;dist+=v*v;
    }
    return len>=1600.f&&len<202500.f&&dist<250000.f;
}
static unsigned ly34_profile(unsigned src,unsigned mask){
    /* Bits are standard EPV row IDs 10-x. 005 has no VFX_Attack joint
       and is intentionally drained on its own clock. */
    if(mask==3)return 1;
    if(src==904&&mask==129)return 10;
    if(src==927)return mask==5?8:mask==17?9:0;
    if(src==914||src==928||src==929)return mask==4?6:mask==16?7:0;
    return 0;
}
static void ly33_lookup(Ly33Sweep *s){
    s->author=ly33_motion(s->source);
    if(!s->author)return;
    Ly32Cursor c;
    if(!ly32_begin(&c,"wp03_00",s->author,0.f))return;
    const Ly32Candidate *e;
    while((e=ly32_pop(&c,10000.f))){
        if(!ly32_equal(e->scope,"MOT")||!ly32_equal(e->joint,"VFX_Attack"))continue;
        unsigned mask=ly32_equal(e->effect_id,"10-0")?1:ly32_equal(e->effect_id,"10-1")?2:
            ly32_equal(e->effect_id,"10-2")?4:ly32_equal(e->effect_id,"10-4")?16:
            ly32_equal(e->effect_id,"10-7")?128:0;
        if(!mask)continue;
        unsigned j=0;
        while(j<s->count&&s->cue[j]!=e->frame)++j;
        if(j>=5)continue;
        if(j==s->count){s->cue[j]=e->frame;s->pair[j]=0;++s->count;}
        s->pair[j]|=mask;
    }
}
static void ly34_extra(Ly33Sweep *s,float f,float now,unsigned view){
    if(s->source!=904||s->author!=295)return;
    for(unsigned j=0;j<sizeof(secondary34)/sizeof(*secondary34);++j){
        const Ly34Key *a=secondary34+j;
        if(f<a->frame||(s->extra_seen&(1u<<j)))continue;
        s->extra_seen|=1u<<j;
        if(f-a->frame>5.f)continue;
        s->extra=j+1;
        /* Actor-relative authored offset and rotation, frozen at the event.
           The emitters have no weapon joint. Local lengths are an estimate. */
        float sn=world_sin(world.heading),cs=world_sin(world.heading+16384u);
        float p[3]={real(s->actor,0x40)+cs*a->pos[0]+sn*a->pos[2],
                    real(s->actor,0x44)+a->pos[1],
                    real(s->actor,0x48)-sn*a->pos[0]+cs*a->pos[2]};
        float u[3]={cs*a->axis[0]+sn*a->axis[2],a->axis[1],-sn*a->axis[0]+cs*a->axis[2]};
        s->flash.time=now;
        for(unsigned k=0;k<3;++k){
            float d=u[k]*(a->id==6?146.f:117.f);
            s->flash.a[k]=p[k]-d;s->flash.b[k]=p[k]+d;
        }
        ++fx33_trace[28+j];
    }
    if(!s->extra)return;
    float elapsed=(now-s->flash.time)*1000.f;
    if(!(elapsed>=0.f&&elapsed<(s->extra==3?165.f:111.f))){s->extra=0;return;}
    unsigned p=world_radiance_project(s->flash.a,view,1),q=world_radiance_project(s->flash.b,view,1);
    if(p&&q){
        ml_radiance_screen(1454,p,q,(s->extra<<12)|(unsigned)(elapsed+.5f));
        ++fx33_trace[31];
    }
}
volatile u32 handoff221,edge216[8],projection218[12];
static unsigned basis218(unsigned j,float b[3][3]){
    float len=0.f;
    for(unsigned k=0;k<3;k++){
        float d=framing218.aim[j][k]-framing218.eye[j][k];
        b[2][k]=d;len+=d*d;
    }
    if(!(len>25.f))return 0;
    len=att_sqrt(len);
    for(unsigned k=0;k<3;k++)b[2][k]/=len;
    float *z=b[2],*x=b[0],*y=b[1];
    float h=att_sqrt(z[0]*z[0]+z[2]*z[2]);
    if(!(h>.01f))return 0;
    x[0]=-z[2]/h;x[1]=0;x[2]=z[0]/h;
    y[0]=-x[2]*z[1];y[1]=h;y[2]=x[0]*z[1];
    // The orbit changes eye and aim but keeps the source camera up.
    // Reproject that up onto the new view plane before transporting FX.
    if(j==1&&orbitLog212[0]){
        float vx=framing218.aim[0][0]-framing218.eye[0][0];
        float vy=framing218.aim[0][1]-framing218.eye[0][1];
        float vz=framing218.aim[0][2]-framing218.eye[0][2];
        float up[3]={-vx*vy,vx*vx+vz*vz,-vz*vy};
        float sn=0,cs=0;
        for(unsigned k=0;k<3;k++){sn+=up[k]*x[k];cs+=up[k]*y[k];}
        float magnitude=att_sqrt(sn*sn+cs*cs);
        if(magnitude>1.f&&cs>.7f*magnitude){
            sn/=magnitude;cs/=magnitude;
            for(unsigned k=0;k<3;k++){
                float old=x[k];
                x[k]=cs*old-sn*y[k];
                y[k]=sn*old+cs*y[k];
            }
        }
    }
    return 1;
}
static void project218(float *v,float original[3][3],float rendered[3][3]){
    float w[3]={0};
    for(unsigned i=0;i<3;i++)
        for(unsigned k=0;k<3;k++)w[i]+=rendered[i][k]*(v[k]-framing218.eye[1][k]);
    for(unsigned k=0;k<3;k++){
        v[k]=framing218.eye[0][k];
        for(unsigned i=0;i<3;i++)v[k]+=original[i][k]*w[i];
    }
}
static unsigned off218(unsigned p){
    if(!p)return 0x7fffffffu;
    int x=(int)(p&4095)-2047,y=(int)(p>>12)-2047;
    return x*x+y*y;
}
// Cross sections of the equipped mesh. Only re-scan on a model change.
typedef struct {const void *model;unsigned gen,ok;float z,x[9],y[9],rx[9],ry[9];} Coat266;
static Coat266 coat266[2];
volatile u32 wrap266[16];
#include "sections319.h"
static unsigned planes319(const void *model,float z){
    const char *s=(const char *)model+8;
    static const struct {const char *name;float z;unsigned rows,n;} known[]={
        {"weapon/w07/swo026/ken026",255.73f,6,861},{"weapon/w07/swo026/saya026",238.11f,4,184},
        {"weapon/w07/swo128/ken128",265.04f,6,1059},{"weapon/w07/swo128/saya128",252.96f,4,650},
        {"weapon/w07/swo123/ken123",266.89f,6,1168},{"weapon/w07/swo123/saya123",253.42f,3,691},
        {"weapon/w07/swo170/ken170",235.87f,7,772},{"weapon/w07/swo170/saya170",243.51f,6,701}};
    for(unsigned j=0;j<8;j++){
        if(z<known[j].z-.10f||z>known[j].z+.10f||word(model,0x78)!=known[j].rows||!world_resource_path(s,known[j].name))continue;
        const void *rows=(const void *)(uptr)word(model,0x74);unsigned count=0;
        for(unsigned k=0;k<known[j].rows;k++)count+=u16(rows,48*k+2);
        if(count==known[j].n)return j+1;
    }
    return 0;
}
static unsigned profile266(Coat266 *s,const void *r){
    if(s->model==r&&s->gen==bind_generation)return s->ok;
    s->model=r;s->gen=bind_generation;s->ok=0;
    PursuitBladeTip tip;
    if(!r||word(r,0)!=main_base+0x1792f34||!(byte(r,0x50)&1)||!pursuit_scan_tip(r,&tip))return 0;
    // Use exactly the same rows and bounds validated by pursuit_scan_tip.
    const void *rest=(void *)(uptr)word(r,0x70),*rows=(void *)(uptr)word(r,0x74);
    const void *data=(void *)(uptr)word((void *)(uptr)word(r,0xa4),0x18);
    float sc=real(rest,0)/32767.f,ox=real(rest,0x30),oy=real(rest,0x34),oz=real(rest,0x38);
    float lo[9],hi[9],bot[9],top[9];s->z=tip.tip[2];
    for(unsigned i=0;i<9;i++){lo[i]=bot[i]=900;hi[i]=top[i]=-900;}
    for(unsigned i=0;i<word(r,0x78);i++){
        const void *row=(const void *)((uptr)rows+48*i);
        unsigned n=u16(row,2),stride=byte(row,10);
        const void *p=(void *)((uptr)data+word(row,16)+word(row,12)*stride);
        for(unsigned j=0;j<n;j++,p=(void *)((uptr)p+stride)){
            float z=oz+sc*(int16_t)u16(p,4);
            if(z<.035f*s->z)continue;
            unsigned k=(unsigned)(8.f*z/s->z+.5f);if(k>8)continue;
            float x=ox+sc*(int16_t)u16(p,0),y=oy+sc*(int16_t)u16(p,2);
            if(x<lo[k])lo[k]=x;if(x>hi[k])hi[k]=x;
            if(y<bot[k])bot[k]=y;if(y>top[k])top[k]=y;
        }
    }
    for(unsigned i=0;i<9;i++){
        unsigned k=i;
        for(unsigned j=1;j<=8&&hi[k]<lo[k];j++){
            if(i+j<=8&&hi[i+j]>=lo[i+j])k=i+j;
            else if(i>=j&&hi[i-j]>=lo[i-j])k=i-j;
        }
        if(hi[k]<lo[k])return 0;
        s->x[i]=.5f*(hi[k]+lo[k]);s->y[i]=.5f*(top[k]+bot[k]);
        float x=.5f*(hi[k]-lo[k]),y=.5f*(top[k]-bot[k]);
        s->rx[i]=x<2.f?2.f:x>24.f?24.f:x;s->ry[i]=y<2.f?2.f:y>24.f?24.f:y;
    }
    s->x[8]=tip.tip[0];s->y[8]=tip.tip[1];
    return s->ok=1;
}
// Estimate visibility in world space before any alternate-camera projection.
static unsigned cover269(void *actor,WWoundOccluder *out){
    const void *mgr=(const void *)(uptr)word((void *)main_base,0x1851fe0);
    if(!mgr)return 0;
    unsigned count=0;
    for(unsigned j=0;j<WOUND_MONSTERS&&count<64;++j){
        void *target=(void *)(uptr)word(mgr,0x1c+4*j);
        if(!target||!word(target,0x1428)||byte(target,AREA)!=byte(actor,AREA))continue;
        float dx=real(target,0x40)-real(actor,0x40),dz=real(target,0x48)-real(actor,0x48);
        if(dx*dx+dz*dz>1400.f*1400.f)continue;
        const void *table=world_wound_part_table(target);
        if(table)count+=wound_occluders(target,table,out+count,64-count);
    }
    return count;
}
// Two local companion slots observed in QA613. Estimate only the central
// torso and head, never the carried equipment. Keep monster budget intact.
volatile u32 pet274[5];
static unsigned companions274(void *actor,WWoundOccluder *out){
    const void *mgr=(const void *)(uptr)word((void *)main_base,0x1885468);
    if(!mgr||word(mgr,0)!=main_base+0x1746b88)return 0;
    unsigned n=0;
    for(unsigned j=0;j<2;++j){
        const void *pet=(const void *)(uptr)word(mgr,0x1c+j*4);
        if(!pet||word(pet,0)!=main_base+0x1746ff0||byte(pet,AREA)!=byte(actor,AREA))continue;
        float x=real(pet,0x40),y=real(pet,0x44),z=real(pet,0x48);
        float dx=x-real(actor,0x40),dy=y-real(actor,0x44),dz=z-real(actor,0x48);
        if(!(dx*dx+dy*dy+dz*dz<900.f*900.f))continue;
        out[n++]=(WWoundOccluder){{x,y+19.f,z},{x,y+62.f,z},17.f*17.f,65000+j};
        out[n++]=(WWoundOccluder){{x,y+78.f,z},{x,y+97.f,z},24.f*24.f,65100+j};
    }
    return n;
}
// Both parts use the same view, pose stamp, mesh rules and occluders.
// Only the main rail owns the handle, slash history and gameplay-facing output.
static unsigned sections320(void *a,unsigned view,Rail315 *rail,Coat266 *s,const float *m,
        unsigned plane319,unsigned use,unsigned fork288,const char *path288,unsigned slot,
        unsigned adj,const float *carry,WSurfaceVec eye,WWoundOccluder *zones,unsigned nz,
        WWoundOccluder *pets,unsigned np,unsigned *mask,unsigned stamp,unsigned primary){
    float (*b)[3]=rail->b,(*r)[3]=rail->r;
    float prev323[3]={0};unsigned last323=0,prior323=0;
    unsigned crop323=primary&&!fork288&&!use&&(slot==94||slot==96||slot==112||slot==113||slot==100);
    unsigned base=primary?1477u:1560u;
    for(unsigned i=0;i<9;i++){
        float p[3],x[3],y[3],z=s->z*(i?i*.125f:.015f);
        // Stock 131: sparse rows reverse the centre of the fifth and sixth
        // bins. Interpolate only this measured pattern, not replacement meshes.
        float cx=s->x[i],cy=s->y[i],rx=s->rx[i],ry=s->ry[i];
        if(plane319&&i>0&&i<8){
            const float *row=sections319[plane319-1][i-1];
            cx=row[0];cy=row[1];rx=row[2];ry=row[3];
        }
        if((slot==79||slot==230||slot==93)&&!use&&(i==5||i==6)&&
           s->z>241.f&&s->z<241.4f&&s->x[4]<-4.f&&s->x[5]>4.f&&s->x[6]<-3.f&&s->x[7]>7.f&&
           world_resource_path(path288+8,"weapon/w07/swo131/ken131"))
            cx=s->x[4]+(s->x[7]-s->x[4])*(i==5?.25f:.57f);
        for(unsigned k=0;k<3;k++){
            p[k]=m[12+k]-carry[k]+m[k]*cx+m[k+4]*cy+m[k+8]*z;
            if(!(p[k]-real(a,0x40+4*k)>-550.f&&p[k]-real(a,0x40+4*k)<550.f))return 0;
            x[k]=p[k]+m[k]*rx;y[k]=p[k]+m[k+4]*ry;
        }
        if(fork288){
            /* 159 has a short central sleeve and two long exposed tines.
               Send both projected rails instead of a single envelope. */
            static const float tine[9]={0,6,8,9,20,19,17,15,12.5f};
            for(unsigned k=0;k<3;++k){
                p[k]=m[12+k]-carry[k]+m[4+k]*1.3f+m[8+k]*z*.985f;
                x[k]=p[k]+m[k]*tine[i];y[k]=p[k]-m[k]*tine[i];
            }
        }
        WSurfaceVec pt={p[0],p[1],p[2]};
        float visible=wound_occlusion(pt,surface_sub(eye,pt),zones,nz,65535u);
        if(np){
            float cat=wound_occlusion(pt,surface_sub(eye,pt),pets,np,65535u);
            if(cat<visible){visible=cat;*mask|=1u<<i;}
        }
        unsigned vis=(unsigned)(255.f*visible+.5f);
        if(primary&&!(i%4))for(unsigned k=0;k<3;k++)rail->points[i/4][k]=p[k];
        if(adj){project218(p,b,r);project218(x,b,r);project218(y,b,r);}
        unsigned center=world_radiance_project(p,view,1),u=world_radiance_project(x,view,1),v=world_radiance_project(y,view,1);
        /* Clip only the distal end. A lost tip must not discard the live
           guard. Never substitute coordinates from an earlier frame. */
        if(crop323&&i>=5&&last323&&(!center||!u||!v)){
            unsigned edge=center;
            if(!edge){
                unsigned lx=last323&4095,ly=last323>>12;
                if(lx>800&&lx<3295&&ly>800&&ly<3295)return 0;
                float lo=0.f,hi=1.f;
                for(unsigned j=0;j<6;j++){
                    float t=.5f*(lo+hi),q[3];
                    for(unsigned k=0;k<3;k++)q[k]=prev323[k]+t*(p[k]-prev323[k]);
                    unsigned b323=world_radiance_project(q,view,1);
                    if(b323){lo=t;edge=b323;}else hi=t;
                }
                if(!edge)edge=last323;
            }
            unsigned safe323=prior323<vis?prior323:vis;
            for(unsigned j=i;j<9;j++){
                ml_radiance_screen(base+j*2,edge,edge,stamp);
                ml_radiance_screen(base+1+j*2,edge,1+(j==i?safe323:0),stamp);
            }
            wrap266[6]=rail->screen[2]=edge;
            return 1;
        }
        if(!center||!u||!v)return 0;
        if(crop323){
            last323=center;prior323=vis;
            for(unsigned k=0;k<3;k++)prev323[k]=p[k];
        }
        ml_radiance_screen(base+i*2,center,u,stamp);
        ml_radiance_screen(base+1+i*2,v,1+vis,stamp);
        if(primary&&(i==0||i==4||i==8))wrap266[4+i/4]=rail->screen[i/4]=center;
    }
    return 1;
}

static void wrap_project266(void *a,unsigned view,void *cam,Rail315 *rail){
    unsigned motion=u16(a,MOTION),slot=motion-0x500;
    if(u16(a,STATE)!=16||motion<0x500||motion>=0x700||!(byte(a,DRAWN)&1)||slot<=1)return;
    if(!pursuit_core_blade(a))return;
    void *w=(void *)(uptr)word(a,0x23a0),*h=(void *)(uptr)word(a,0x23a4);
    // Basic cuts also use joint 8. Seat only when the socket transforms
    // agree in model space, including the right-hand flash release.
    unsigned closed=0;
    if(h&&word(h,0x30)==(u32)(uptr)a){
        const float *wm=(const float *)((uptr)w+0xb0),*hm=(const float *)((uptr)h+0xb0);
        float dist=0,dot=0,nw=0,nh=0;
        for(unsigned k=0;k<3;k++){
            float diff=wm[12+k]-hm[12+k];dist+=diff*diff;
            dot+=wm[8+k]*hm[8+k];nw+=wm[8+k]*wm[8+k];nh+=hm[8+k]*hm[8+k];
        }
        closed=dist<26.f*26.f&&dot>0.f&&dot*dot>.94f*nw*nh;
    }
    /* Some models have no saya mesh. Their empty socket mirrors the
       sword on basic cuts. This is not insertion, even with zero delta. */
    if(closed&&!word(h,0xf0)&&(slot==102||slot==105||slot==107||slot==101))closed=0;
    const char *path288=(const char*)(uptr)word(w,0xf0);
    unsigned fork288=path288&&world_resource_path(path288+8,"weapon/w07/swo159/ken159");
    unsigned use=closed&&!fork288&&profile266(coat266+1,(void *)(uptr)word(h,0xf0));
    if(!use&&!profile266(coat266,(void *)(uptr)word(w,0xf0)))return;
    Coat266 *s=coat266+use;
    const float *m=(const float *)((uptr)(use?h:w)+0xb0);
    rail->saya319=use;
    unsigned plane319=slot==93?planes319(s->model,s->z):0;
    float (*b)[3]=rail->b,(*r)[3]=rail->r;
    unsigned adj=framing218.actor==a&&byte(a,AREA)==framing218.area&&sample_sequence-framing218.seq<=4&&
        off218(world_radiance_project(framing218.aim[0],view,1))<off218(world_radiance_project(framing218.aim[1],view,1))&&basis218(0,b)&&basis218(1,r);
    WSurfaceVec eye={real(cam,0x40),real(cam,0x44),real(cam,0x48)};
    WWoundOccluder zones[64];
    unsigned nz=cover269(a,zones);
    WWoundOccluder pets[4];
    unsigned np=companions274(a,pets),mask=0;
    if(adj&&orbitLog212[0]){
        const float *e=framing218.eye[1];
        eye=(WSurfaceVec){e[0],e[1],e[2]};
    }
    // Across both straight and orbit views, the hot core and all nine mesh sections must refer to the
    // same hunter position sampled by the view. Do not change attack poses.
    float carry[3]={0};
    if(adj&&sample_sequence!=framing218.seq&&(slot==94||slot==96)){
        float len=0.f;
        for(unsigned k=0;k<3;k++){
            carry[k]=real(a,0x40+4*k)-framing218.hunter[k];
            len+=carry[k]*carry[k];
        }
        if(!(len<2304.f))carry[0]=carry[1]=carry[2]=0.f;
    }
    unsigned stamp=sample_sequence&65535u;
    if(!sections320(a,view,rail,s,m,plane319,use,fork288,path288,slot,adj,carry,
            eye,zones,nz,pets,np,&mask,stamp,1))return;
    rail->adj=adj;rail->valid=1;
    unsigned glow=slot==230||slot==79||slot==93||slot==94||slot==96||slot==112||slot==113||slot==100||slot==109;
    // Keep the pose and the projected mesh in the same packet, including during hit stop.
    float pose276=real(a,FRAME);
    unsigned phase276=(pose276>=0.f&&pose276<4095.f)?(unsigned)(pose276*16.f):65535u;
    // Bits 3 and 4 identify a supported release and a complete free-sheath packet.
    // Never reconstruct the sheath by mirroring the blade or using a previous pose.
    unsigned dual=slot==93&&support312.actor==a&&support312.slot==93&&
        byte(a,AREA)==support312.area&&(support312.model==1||support312.model==2)&&
        !fork288&&pose276>=0.f&&pose276<34.f;
    unsigned free320=0;
    if(dual&&!closed&&pose276>5.f&&h&&h!=w&&word(h,0x30)==(u32)(uptr)a&&
       word(h,0xf0)&&word(h,0xf0)!=word(w,0xf0)&&
       profile266(coat266+1,(void *)(uptr)word(h,0xf0))){
        Coat266 *sc=coat266+1;
        unsigned unused=0;
        free320=sections320(a,view,rail,sc,(const float *)((uptr)h+0xb0),
            planes319(sc->model,sc->z),1,0,path288,slot,adj,carry,
            eye,zones,nz,pets,np,&unused,stamp,0);
    }
    ml_radiance_screen(1495,slot+1,(1+closed+2*glow+4*fork288+8*dual+16*free320)|(phase276<<8),stamp);
    pet274[0]=np;pet274[1]=mask;pet274[2]=slot;if(mask)++pet274[3];++pet274[4];
    ++wrap266[0];wrap266[1]=slot;wrap266[2]=closed;wrap266[3]=use+(plane319<<8);wrap266[7]=(unsigned)s->z;
    for(unsigned i=0;i<8;i++)wrap266[8+i]=((unsigned)(s->rx[i]*10)<<16)|(unsigned)(s->ry[i]*10);
}

static void ly33_project(void *a,unsigned view){

    Ly33Sweep *s=&ly33;
    unsigned motion=u16(a,MOTION),action=u16(a,ACTION),state=u16(a,STATE);
    if(state!=16||motion<0x500||motion>=0x700||!(byte(a,DRAWN)&1)){s->actor=0;return;}
    unsigned slot=motion-0x500,area=byte(a,AREA);
    unsigned own=world_bound&&world_bound_actor==(u32)(uptr)a&&world.actor==(u32)(uptr)a&&
        world.epoch==area&&slot==world.slot&&action==w_action(world.move);
    unsigned arc230=slot==109&&radiance_pursuit.rewarded&&!ascendance.double_cut;
    if(own&&radiance_pursuit.independent&&(
        (ascendance.radiance==RADIANCE_CHASE&&(slot==94||slot==96||radiance_pursuit_handoff_slot(slot)))||
        (ascendance.radiance==RADIANCE_FOLLOW&&(slot==100||arc230)))){
        s->actor=0;
        float age=radiance_pursuit.age,f=real(a,FRAME);
        float power=slot==100?1.f-ascendance_ease((f-12.f)/4.f):ascendance_ease((age-35.f)/12.f);
        float dt230=world_elapsed-join62;
        if(arc230)power=1.f-ascendance_ease((dt230-.67f)/.24f);
        if(!(power>.005f))return;
        ++edge216[0];
        float p[3],q[3];
        if(!ly33_blade(a,p,q))return;
        static Ly33Pose tail230[5];
        static unsigned count230,id230;
        if(arc230){
            if(id230!=radiance_flash_id||!count230||world_elapsed-tail230[0].time>.09f){
                count230=0;id230=radiance_flash_id;
            }
            if(!count230||world_elapsed-tail230[0].time>.023f){
                if(count230<5)++count230;
                for(unsigned i=count230-1;i;i--)tail230[i]=tail230[i-1];
                tail230[0].time=world_elapsed;
                for(unsigned k=0;k<3;k++){tail230[0].a[k]=p[k];tail230[0].b[k]=q[k];}
            }
        }
        unsigned start=world_radiance_project(p,view,1),end=world_radiance_project(q,view,1);
        if(!start||!end)return;
        unsigned gain=(unsigned)(power*1000.f);
        const PursuitBladeTip *blade=pursuit_core_blade(a);
        const float *m=(const float *)((uptr)word(a,0x23a0)+0xb0);
        float mid[3];
        for(unsigned k=0;k<3;k++){
            float side=blade?m[k]*blade->tip[0]+m[k+4]*blade->tip[1]:0.f;
            float sideView=orbitLog212[0]*.001f;
            if(sideView>1.f)sideView=1.f;
            if(slot==100)q[k]+=(p[k]-q[k])*.09f*sideView;
            mid[k]=.5f*(p[k]+q[k])-(.22f+.10f*sideView)*side;
        }
        projection218[0]=start;projection218[1]=end;projection218[2]=0;
        projection218[3]=sample_sequence-framing218.seq;
        if(framing218.actor==a&&area==framing218.area&&projection218[3]<=4){
            float b[3][3],r[3][3];
            unsigned n=world_radiance_project(framing218.aim[0],view,1);
            unsigned adj=world_radiance_project(framing218.aim[1],view,1);
            projection218[4]=n;projection218[5]=adj;
            if(off218(n)<off218(adj)&&basis218(0,b)&&basis218(1,r)){
                float move[3],len=0.f;
                for(unsigned k=0;k<3;k++){
                    move[k]=real(a,0x40+4*k)-framing218.hunter[k];
                    len+=move[k]*move[k];
                    projection218[9+k]=(unsigned)(int)(100.f*move[k]);
                }
                if(projection218[3]&&len<2304.f){
                    for(unsigned k=0;k<3;k++){
                        p[k]-=move[k];q[k]-=move[k];mid[k]-=move[k];
                    }
                }
                project218(p,b,r);project218(q,b,r);project218(mid,b,r);
                start=world_radiance_project(p,view,1);end=world_radiance_project(q,view,1);
                projection218[2]=1;
                if(!start||!end)return;
            }
        }
        projection218[6]=start;projection218[7]=end;
        projection218[8]=blade?(unsigned)blade->tip[2]:0;
        unsigned middle=world_radiance_project(mid,view,1);
        unsigned ticks=(unsigned)(world_elapsed*60.f)&65535u;
        if(arc230){
            float b[3][3],r[3][3];
            unsigned fix=projection218[2]&&basis218(0,b)&&basis218(1,r);
            for(unsigned j=1;j<5;j++){
                unsigned x=0,y=0,ms=0;
                if(j<count230){
                    float l[3],h[3];
                    for(unsigned k=0;k<3;k++){l[k]=tail230[j].a[k];h[k]=tail230[j].b[k];}
                    if(fix){project218(l,b,r);project218(h,b,r);}
                    x=world_radiance_project(l,view,1);y=world_radiance_project(h,view,1);
                    ms=(unsigned)((world_elapsed-tail230[j].time)*1000.f);
                }
                ml_radiance_screen(1447+j,x,y,ms);
            }
            unsigned hits=0;
            for(unsigned j=19;j<=24;j++)if(trace62[j])++hits;
            // Project each world contact again as the view turns.
            for(unsigned j=0;j<6;j++){
                unsigned loc=0;
                if(spray258[j]&&trace62[19+j]){
                    loc=world_radiance_project(spot258[j],view,1);
                    if(loc)spray258[j]++;
                }
                ml_radiance_screen(1471+j,loc,trace62[25+j],0);
            }
            ml_radiance_screen(1447,middle,hits,(unsigned)(dt230*1000.f+.5f));
            ml_radiance_screen(1446,start,end,0);
            ml_radiance_screen(1453,gain,15,100);
            ml_radiance_screen(1445,550,109,3);
            ++edge216[1];edge216[2]=start;edge216[3]=end;edge216[4]=gain;
            return;
        }
        ml_radiance_screen(1447,middle,0,ticks);
        ml_radiance_screen(1446,start,end,0);
        ml_radiance_screen(1453,gain,15,100);
        ml_radiance_screen(1445,550,slot,3);
        ++edge216[1];edge216[2]=start;edge216[3]=end;edge216[4]=gain;
        if(radiance_pursuit_handoff_slot(slot))++handoff221;
        else ++edge216[slot==100?6:slot==96?7:5];
        return;
    }
    unsigned src=own?world.source:w_guild_source(state,action,motion);
    unsigned phase104=own&&musou.demo_route?musou.phase:0;
    unsigned draw104=phase104==MUSOU_ENTRY||phase104==MUSOU_FLURRY||
        phase104==MUSOU_DASH||phase104==MUSOU_CUT;
    unsigned pair110=own&&ascendance.double_cut&&double_draw_slot(slot)&&hunter_style(a)!=5;
    unsigned kind=pair110?1:draw104?2:ly33_class(src);
    float f=real(a,FRAME);
    void *w=(void *)(uptr)word(a,0x23a0);
    if(!kind||!w||!(f>=0&&f<1000.f)){s->actor=0;return;}
    unsigned fresh=s->actor!=a||s->area!=area||s->slot!=slot||s->source!=src||
        s->weapon!=w||s->action!=action||s->is_bound!=own||f+2.f<s->frame||s->epoch!=ly33_epoch;
    float now=world_elapsed;
    if(fresh){
        s->actor=a;s->slot=slot;s->area=area;s->action=action;s->weapon=w;s->is_bound=own;
        s->kind=kind;s->source=src;s->epoch=ly33_epoch;
        s->active=s->n=s->seen=s->count=s->part=s->author=0;s->frame=-1.f;
        s->seq=s->extra_seen=s->extra=0;
        if(own&&!draw104&&!pair110)ly33_lookup(s);else s->author=0;
        ++fx33_trace[16];
    }
    Ly33Pose p;
    if(!ly33_blade(a,p.a,p.b)){s->n=s->active=0;++fx33_trace[17];return;}
    p.time=now;
    if(s->n){
        float d=0;
        for(unsigned k=0;k<3;++k){float v=p.a[k]-s->pose[0].a[k];d+=v*v;}
        if(d>48400.f||now-s->pose[0].time>.115f||now<s->pose[0].time){s->n=0;++fx33_trace[18];}
    }
    if(!s->n||now>s->pose[0].time+.0001f){
        if(s->n<6)++s->n;
        for(unsigned k=s->n-1;k>0;--k)s->pose[k]=s->pose[k-1];
    }
    s->pose[0]=p;
    unsigned trigger=0,authority=0;
    float duration=0.178f;
    unsigned opened=ly33_open.actor==a&&ly33_open.area==area&&ly33_open.motion==motion&&
        ly33_open.action==action&&now-ly33_open.time>=0.f&&now-ly33_open.time<.10f&&
        ly33_open.frame<=f+.25f&&ly33_open.frame+8.f>=f&&ly33_open.seq!=s->seq;
    if(opened)s->seq=ly33_open.seq;
    if(pair110){
        unsigned step=double_draw_offset(slot)!=0;
        for(unsigned j=0;j<2;++j){
            float cue=step?(j?53.f:31.5f):(j?31.f:12.f);
            if((s->seen&(1u<<j))||f<cue)continue;
            s->seen|=1u<<j;
            if(f>cue+5.f)continue;
            trigger=j+1;authority=11;duration=j?.145f:.128f;
            unsigned k=step*2+j;
            ++ribbon110[k];ribbon110[4+k]=(unsigned)(100.f*f+.5f);
        }
    }else if(draw104){
        /* Demo 10-0: 17 trails for 21 contacts. On each double spin
         * use the second sweep only. Stroke 17 has no trail key. */
        unsigned i=musou.stroke;
        float cue=phase104==MUSOU_ENTRY?11.5f:phase104==MUSOU_DASH?17.f:
            phase104==MUSOU_CUT?12.f:i==17?1000.f:
            (i==4||i==8||i==13)?14.f:i==18?8.f:5.f;
        if(!(s->seen&1)&&f>=cue&&f<cue+6.f){
            s->seen|=1;trigger=1;authority=6;
            duration=phase104==MUSOU_FLURRY?.132f:.167f;
            ++sweep104[phase104];sweep104[10]=slot;sweep104[11]=(unsigned)(f*100.f+.5f);
        }
    }else if(own&&src>=900){
        unsigned j=0;
        if(s->count){
            for(unsigned n=0;n<s->count;++n){
                unsigned style=ly34_profile(src,s->pair[n]);
                if(!style||(s->seen&(1u<<n))||f<s->cue[n])continue;
                s->seen|=1u<<n;
                if(f-s->cue[n]>6.f)continue; /* late entry: do not recreate prior sweeps */
                trigger=n+1;authority=style;duration=kind==2?.171f:.211f;
                if(src==904)duration=style==10?.260f:.235f;
                if(style==6||style==7)duration=.149f;
                if(src==918)duration=.196f;
            }
        }else for(unsigned i=0;i<sizeof(wilds_strikes)/sizeof(*wilds_strikes);++i){
            const WildsStrike *r=wilds_strikes+i;
            if(r->source!=src)continue;
            unsigned n=j++;
            if(n>=5||(s->seen&(1u<<n)))continue;
            float t=(float)r->begin;
            if(src==917&&n==0)t=27.f; /* same key in both candidates */
            if(f>=t&&f<(float)r->end){
                s->seen|=1u<<n;trigger=n+1;authority=src==917?5:2;
                duration=kind==2?.171f:.211f;
                break;
            }
        }
    }else{
        /* GU's open callback registers the whole attack as early as F0.
         * Arm there, then time each sweep from the old event table. The
         * one-tick lead covers measured acceleration, not a new hitbox. */
        const WClip *clip=w_clip(src);
        if(clip&&(own||s->seq)){
            unsigned n=0;
            for(unsigned i=0;i<clip->count&&n<5;++i){
                const WEvent *ev=world_events+clip->offset+i;
                if(ev->hit<0||(i&&ev[-1].hit==ev->hit))continue;
                unsigned j=n++;
                if((s->seen&(1u<<j))||f+2.001f<ev->frame)continue;
                s->seen|=1u<<j;
                if(f>ev->frame+5.f)continue;
                trigger=j+1;authority=own?4:3;
                duration=kind==3?.207f:.190f;
            }
        }
    }
    s->frame=f;
    if(trigger){
        s->serial=++ly33_serial;
        s->part=trigger;s->active=1;s->profile=authority;s->born=f;s->until=now+duration;
        ++fx33_trace[0];fx33_trace[2]=src;fx33_trace[3]=slot;fx33_trace[4]=kind;fx33_trace[5]=trigger;
        fx33_trace[6]=(unsigned)(100.f*f+.5f);++fx33_trace[7+kind];
        ++fx33_trace[authority>=6?20:authority==5?27:19+authority];fx33_trace[24]=s->author;fx33_trace[25]=s->serial;
        if(s->n>3)s->n=3;
    }
    if(!s->active||now>=s->until){s->active=0;return;}
    unsigned packets=0;
    for(unsigned i=0;i<s->n;++i){
        Ly33Pose *q=s->pose+i;
        unsigned b=world_radiance_project(q->a,view,1),t=world_radiance_project(q->b,view,1);
        if(!b||!t)break;
        unsigned age=(unsigned)((now-q->time)*1000.f+.5f);
        if(age>=200)break;
        ml_radiance_screen(1446+i,b,t,age);++packets;
    }
    if(!packets){++fx33_trace[19];return;}
    if(pair110){
        unsigned k=(double_draw_offset(slot)?2:0)+s->part-1;
        if(k<4){++ribbon110[8+k];if(packets>=2)++ribbon110[12+k];}
    }else if(draw104){++sweep104[5+phase104];if(packets>=2)++sweep104[12];}
    else if(own)ly34_extra(s,f,now,view);
    ml_radiance_screen(1452,(unsigned)(100.f*f+.5f),s->part,s->serial&65535u);
    ml_radiance_screen(1453,s->author,s->profile,(unsigned)((s->until-now)*1000.f+.5f));
    ml_radiance_screen(1445,src,slot,kind);
    ++fx33_trace[1];fx33_trace[7]=(unsigned)(f*100.f+.5f);++fx33_trace[10+kind];
    fx33_trace[26]=packets;
}
