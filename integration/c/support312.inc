/* Only the unsheathed mesh variants with measured left arm curves.
 * Keep original descriptors intact. Two buffers allow the outgoing pose
 * to participate in the engine's normal blend. */
struct key312 {float wrist[3];unsigned long long q[3];};
#include "support312.h"
static struct {void *actor,*bank,*orig,*live;unsigned slot,first,last,model,area;const struct key312 *keys;} support312;
static struct {u32 desc[16],tracks[22][9],data[3][450];} clone312[2];
static unsigned next312;
static unsigned model312(void *a){
    void *w=(void *)(uptr)word(a,0x23a0),*s=(void *)(uptr)word(a,0x23a4);
    if(!w||word(w,0x30)!=(u32)(uptr)a)return 0;
    const char *res=(const char *)(uptr)word(w,0xf0);
    const char *sc=s?(const char *)(uptr)word(s,0xf0):0;
    if(!res||(sc&&sc[8]))return 0;
    if(world_resource_path(res+8,"weapon/w07/swo178/ken178"))return 178;
    if(world_resource_path(res+8,"weapon/w07/swo095/ken095"))return 95;
    return 0;
}
static void *lmt312(void *a){
    void *r=(void *)(uptr)word(a,0xf18);
    void *bank=r?(void *)(uptr)word(r,0x64):0;
    return bank&&word(bank,0)==0x00544d4c?bank:0;
}
static void reset312(void *a){
    if(support312.actor!=a)return;
    if(support312.bank){
        unsigned n=support312.slot;
        void *b=lmt312(a);
        if(b==support312.bank&&u16(b,6)>n&&word(b,8+4*n)==(u32)(uptr)support312.live)
            put(b,8+4*n,(u32)(uptr)support312.orig);
    }
    support312.actor=0;support312.bank=0;support312.keys=0;
}
static void offset312(void *a,float *v){
    if(!support312.keys||support312.actor!=a||u16(a,MOTION)!=0x500+support312.slot||byte(a,AREA)!=support312.area)return;
    float f=real(a,FRAME);
    if(!(f>=(float)support312.first&&f<300.f))return;
    if(f>support312.last)f=(float)support312.last;
    unsigned j=(unsigned)f;
    const struct key312 *p=support312.keys+(j-support312.first);
    for(unsigned k=0;k<3;++k)v[k]+=p->wrist[k]+(j<support312.last?(f-j)*(p[1].wrist[k]-p->wrist[k]):0.f);
}
static void arm312(void *a,unsigned n,u32 (*tracks)[9],void *desc){
    unsigned m=model312(a),first=80,last=0,ix=m==95;
    if(!m)return;
    const struct key312 *key;
    if(n==41){first=7;last=61;key=arm41_312[ix];}
    else if(n==32){last=178;key=arm32_312[ix];}
    else if(n==31){last=224;key=arm31_312[ix];}
    else if(n==30){last=118;key=arm30_312[ix];}
    else if(n==230){first=35;last=80;key=arm230_312[ix];}
    else return;
    unsigned frames=n==230?272:last+1;
    for(unsigned j=0;j<3;j++){
        u32 *r=tracks[9+j];
        if((r[0]&255)!=6||r[2]!=frames*8||!r[3])return;
    }
    void *bank=0,*orig=0,*live=0;
    if(desc){
        bank=lmt312(a);if(!bank||n>=u16(bank,6))return;
        __typeof__(clone312[0]) *c=clone312+(next312++&1);
        orig=desc;live=c->desc;
        for(unsigned i=0;i<16;i++)c->desc[i]=word(desc,i*4);
        for(unsigned i=0;i<22;i++)for(unsigned j=0;j<9;j++)c->tracks[i][j]=tracks[i][j];
        c->desc[0]=(u32)(uptr)c->tracks;
        for(unsigned i=0;i<3;i++){
            u32 *src=(u32 *)(uptr)tracks[9+i][3];
            for(unsigned j=0;j<frames*2;j++)c->data[i][j]=src[j];
            c->tracks[9+i][3]=(u32)(uptr)c->data[i];
        }
        tracks=c->tracks;
    }
    for(unsigned i=0;i<3;i++){
        u32 *dst=(u32 *)(uptr)tracks[9+i][3];
        for(unsigned j=first;j<frames;j++){
            unsigned long long q=key[(j>last?last:j)-first].q[i];
            dst[2*j]=(u32)q;
            dst[2*j+1]=(dst[2*j+1]&0xff000000u)|(u32)(q>>32);
        }
    }
    support312.actor=a;support312.bank=bank;support312.orig=orig;support312.live=live;
    support312.slot=n;support312.model=m;support312.area=byte(a,AREA);
    support312.first=first;support312.last=last;support312.keys=key;
    if(bank)put(bank,8+4*n,(u32)(uptr)live);
}
#include "action317.h"
static unsigned route317(void *a);
static struct {u32 desc[16],tracks[22][9],data[19][106];} clone317[2];
static void enter317(void *a){
    unsigned kind=route317(a);if(!kind||model312(a))return;
    void *b=lmt312(a);if(!b||u16(b,6)<=93)return;
    void *d=(void *)(uptr)word(b,8+4*93);
    if(!d||word(d,4)!=22||word(d,8)!=53)return;
    u32 (*t)[9]=(void *)(uptr)word(d,0);if(!t)return;
    for(unsigned i=0;i<19;i++){
        u32 *r=t[i?i+3:2];
        if((r[0]&255)!=6||(r[0]>>24)!=(i<13?i:i+1)||r[2]!=424||!r[3])return;
    }
    __typeof__(clone317[0]) *c=clone317+(next312++&1);
    for(unsigned i=0;i<16;i++)c->desc[i]=word(d,i*4);
    for(unsigned i=0;i<22;i++)for(unsigned j=0;j<9;j++)c->tracks[i][j]=t[i][j];
    c->desc[0]=(u32)(uptr)c->tracks;
    for(unsigned i=0;i<19;i++){
        unsigned r=i?i+3:2;
        u32 *p=(u32 *)(uptr)t[r][3],*o=c->data[i];
        for(unsigned j=0;j<106;j++)o[j]=p[j];
        for(unsigned j=0;j<53;j++){
            unsigned long long v=action317[kind-1][j][i];
            o[2*j]=(u32)v;o[2*j+1]=(p[2*j+1]&0xff000000u)|(u32)(v>>32);
        }
        c->tracks[r][3]=(u32)(uptr)o;
    }
    support312.actor=a;support312.bank=b;support312.orig=d;support312.live=c->desc;
    support312.slot=93;support312.model=kind;support312.area=byte(a,AREA);support312.keys=0;
    put(b,8+4*93,(u32)(uptr)c->desc);
}
static void enter312(void *a,unsigned n,float start){
    reset312(a);
    if(n==93&&start==0.f){enter317(a);return;}
    if(n!=41&&n!=32&&n!=31&&n!=30)return;
    if(n!=41&&start<79.9f)return;
    void *bank=lmt312(a);if(!bank||n>=u16(bank,6))return;
    void *d=(void *)(uptr)word(bank,8+4*n);
    if(!d||word(d,4)!=22||word(d,8)!=(n==41?62:n==32?179:n==31?225:119))return;
    u32 (*t)[9]=(void *)(uptr)word(d,0);
    if(t)arm312(a,n,t,d);
}
