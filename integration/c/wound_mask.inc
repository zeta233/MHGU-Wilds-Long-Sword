/* A local screen-space coverage map. Each set bit covers a 3 x 3 pixel
 * cell in 720p coordinates. Cache topology only, never posed positions. */
enum { PATCH_FACES=448 };
typedef struct {
    const void *model,*indices;
    unsigned mesh,count;
    unsigned short root[3],tri[PATCH_FACES][3];
    unsigned char group[PATCH_FACES];
} WoundPatch;
static WoundPatch wound_patches[WOUND_MARKERS];
static unsigned patch_bits[65][3],patch_out[128];
static unsigned patch_stamp[8192],patch_serial;
static float patch_xy[8192][2];

static void patch_triangle(const float *a,const float *b,const float *c)
{
    /* Scan half-open spans. Adjacent triangles share exactly one edge. */
    const float *t;
    if(a[1]>b[1]){t=a;a=b;b=t;}
    if(b[1]>c[1]){t=b;b=c;c=t;}
    if(a[1]>b[1]){t=a;a=b;b=t;}
    if(c[1]<=0||a[1]>64||c[1]-a[1]<.0001f)return;
    int first=a[1]<=0?0:(int)a[1];
    float slope=(c[0]-a[0])/(c[1]-a[1]);
    for(int j=first;j<=64&&j<c[1];++j){
        if(j<a[1])continue;
        const float *p=j<b[1]?a:b,*q=j<b[1]?b:c;
        if(!(q[1]>p[1]))continue;
        float x=a[0]+(j-a[1])*slope,y=p[0]+(j-p[1])*(q[0]-p[0])/(q[1]-p[1]);
        if(x>y){float z=x;x=y;y=z;}
        if(y<0||x>64)continue;
        unsigned l=x<=0?0:(unsigned)x+(x>(unsigned)x),r=y>=64?64:(unsigned)y;
        if(l>r)continue;
        for(unsigned k=l>>5;k<=(r>>5);++k){
            unsigned lo=k==(l>>5)?l&31:0,hi=k==(r>>5)?r&31:31;
            patch_bits[j][k]|=(~0u<<lo)&(~0u>>(31-hi));
        }
    }
}
static unsigned patch_cells(void)
{
    unsigned any=0;
    for(unsigned j=0;j<64;++j){
        unsigned both[3];
        for(unsigned k=0;k<3;++k)both[k]=patch_bits[j][k]&patch_bits[j+1][k];
        for(unsigned k=0;k<2;++k){
            unsigned bits=both[k]&((both[k]>>1)|(both[k+1]<<31));
            patch_out[2*j+k]=bits;any|=bits;
        }
    }
    return any;
}

static void patch_bind(WoundPatch *p,WSurfaceModel *m,void *target,WSurfaceMesh *mesh,const WSurfaceAnchor *s,WSurfaceVec center)
{
    p->model=0;p->count=0;
    if(!surface_vertices(m,mesh,0))return;
    /* Bucket by distance to the closest point. Keep the anchor face even
     * for coarse meshes or a strike on a shared edge. */
    unsigned short *root=p->root;
    for(unsigned k=0;k<3;++k)p->tri[0][k]=root[k]=s->vertex[k];
    p->count=1;p->group[0]=s->mesh;
    for(unsigned i=0;i<mesh->count;++i){
        WSurfaceVec d=surface_sub(wound_vertices[i].p,center);
        wound_vertices[i].affinity=surface_dot(d,d);
    }
    for(unsigned tier=0;tier<3&&p->count<252;++tier){
        for(unsigned n=0;n+2<mesh->indices_count&&p->count<252;++n){
            unsigned id[3];if(!surface_face(mesh,n,id))continue;
            float d=wound_vertices[id[0]].affinity;
            for(unsigned k=1;k<3;++k)if(wound_vertices[id[k]].affinity<d)d=wound_vertices[id[k]].affinity;
            if(d>21025.f||tier!=(unsigned)(d<1024.f?0:d<4900.f?1:2))continue;
            if(id[0]==root[0]&&(id[1]==root[1]||id[1]==root[2])&&(id[2]==root[1]||id[2]==root[2]))continue;
            for(unsigned k=0;k<3;++k)p->tri[p->count][k]=id[k];
            p->group[p->count++]=s->mesh;
        }
    }
    // Include close neighbours sharing a silhouette across material splits.
    for(unsigned g=0;g<m->mesh_count&&p->count<PATCH_FACES;++g){
        WSurfaceMesh other;
        if(g==s->mesh||!surface_mesh(m,target,g,&other)||!surface_vertices(m,&other,0))continue;
        unsigned close=0;
        for(unsigned i=0;i<other.count;++i){
            WSurfaceVec d=surface_sub(wound_vertices[i].p,center);
            wound_vertices[i].affinity=surface_dot(d,d);
            if(wound_vertices[i].affinity<6400.f)++close;
        }
        if(!close)continue;
        for(unsigned n=0;n+2<other.indices_count&&p->count<PATCH_FACES;++n){
            unsigned id[3];if(!surface_face(&other,n,id))continue;
            if(wound_vertices[id[0]].affinity>6400.f&&wound_vertices[id[1]].affinity>6400.f&&wound_vertices[id[2]].affinity>6400.f)continue;
            for(unsigned k=0;k<3;++k)p->tri[p->count][k]=id[k];
            p->group[p->count++]=g;
        }
    }
    p->model=m->model;p->mesh=s->mesh;p->indices=mesh->indices;
}
static const unsigned *wound_mask(unsigned slot,WSurfaceModel *m,void *target,const WSurfaceAnchor *s,
                                  WSurfaceVec center,unsigned view,unsigned sx,unsigned sy)
{
    WSurfaceMesh mesh;
    if(slot>=WOUND_MARKERS||s->mesh>=m->mesh_count||!surface_mesh(m,target,s->mesh,&mesh))return 0;
    WoundPatch *p=&wound_patches[slot];
    if(p->model!=m->model||p->indices!=mesh.indices||p->mesh!=s->mesh||
       p->root[0]!=s->vertex[0]||p->root[1]!=s->vertex[1]||p->root[2]!=s->vertex[2])
        patch_bind(p,m,target,&mesh,s,center);
    if(!p->model)return 0;
    for(unsigned j=0;j<65;++j)for(unsigned k=0;k<3;++k)patch_bits[j][k]=0;
    if(!++patch_serial){for(unsigned i=0;i<8192;++i)patch_stamp[i]=0;++patch_serial;}
    float cx=sx*(1280.f/4094.f),cy=720.f-sy*(720.f/4094.f);
    unsigned previous=s->mesh,visible=1;
    for(unsigned i=0;i<p->count;++i){
        unsigned group=p->group[i];
        if(group!=previous){
            previous=group;
            visible=group<m->mesh_count&&surface_mesh(m,target,group,&mesh);
            if(!++patch_serial){for(unsigned j=0;j<8192;++j)patch_stamp[j]=0;++patch_serial;}
        }
        if(!visible)continue;
        unsigned short *id=p->tri[i];
        unsigned k;
        for(k=0;k<3;++k){
            unsigned v=id[k];if(v>=mesh.count)break;
            if(patch_stamp[v]==patch_serial)continue;
            WSurfaceVec world;
            if(!surface_vertex(m,&mesh,v,&world,0,0))break;
            _Alignas(16) float pt[4];
            wound_project(pt,world,view);
            if(!(pt[3]>0&&pt[2]>0&&pt[0]>-8192.f&&pt[0]<8192.f&&pt[1]>-8192.f&&pt[1]<8192.f))break;
            patch_xy[v][0]=32.f+(pt[0]-cx)/3.f;
            patch_xy[v][1]=32.f+(pt[1]-cy)/3.f;
            patch_stamp[v]=patch_serial;
        }
        if(k==3)patch_triangle(patch_xy[id[0]],patch_xy[id[1]],patch_xy[id[2]]);
    }
    patch_cells();
    return patch_out;
}
