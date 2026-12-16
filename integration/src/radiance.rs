use core::sync::atomic::{AtomicU64, Ordering};
use forge::imgui::{color::color, draw::DrawList};
use forge::sys::imgui::ImVec2;

// Only the local test build requests packet tracing. Normal builds eliminate it.
#[cfg(ml_recomp_runtime)]
const RECORD32:bool=option_env!("LINGYUE_CAPTURE32").is_some();
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static fx32_paint:[Word;32]=[const { Word::new(0) };32];
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static fx32_ring:[Word;131072]=[const { Word::new(0) };131072];

#[inline(always)]
fn emit32(layer:u32,bits:u64){
    #[cfg(ml_recomp_runtime)]
    if RECORD32 {
        // One producer, the draw callback. Publish count after a complete record.
        let cursor=fx32_paint[1].load(Ordering::Relaxed);
        let i=(cursor as usize&32767)*4;
        fx32_ring[i].store(fx32_paint[0].load(Ordering::Relaxed),Ordering::Relaxed);
        fx32_ring[i+1].store(layer,Ordering::Relaxed);
        fx32_ring[i+2].store(bits as u32,Ordering::Relaxed);
        fx32_ring[i+3].store((bits>>32) as u32,Ordering::Relaxed);
        fx32_paint[1].store(cursor.wrapping_add(1),Ordering::Release);
        let k=match layer {
            0..=15=>2,16..=40=>3,41..=43=>4,44..=58=>5,59..=596=>6,597..=598=>7,
            599..=601=>8,602..=635=>9,636=>10,637..=1000=>11,1001..=1208=>12,
            1209..=1444=>13,1500..=1515=>14,_=>15
        };
        let a=&fx32_paint[k];
        a.store(a.load(Ordering::Relaxed).wrapping_add(1),Ordering::Relaxed);
    }
}
#[inline(always)]
fn take32(entry:&AtomicU64,ord:Ordering)->u64{
    let value=entry.swap(0,ord);
    if value!=0 {
        let i=(entry as *const AtomicU64 as usize-LAYERS.as_ptr() as usize)/8;
        emit32(i as u32,value);
    }
    value
}
#[inline(always)]
fn begin32(size:ImVec2,scale:f32){
    #[cfg(ml_recomp_runtime)]
    if RECORD32 {
        fx32_paint[0].fetch_add(1,Ordering::Relaxed);
        fx32_paint[16].store(size.x as u32,Ordering::Relaxed);
        fx32_paint[17].store(size.y as u32,Ordering::Relaxed);
        fx32_paint[18].store(scale.to_bits(),Ordering::Relaxed);
        fx32_paint[19].store(0x4c593332,Ordering::Release);
    }
}
// Only a few lit faces. Project from the tangent of each actual flying chip.
#[inline]
fn facet32(dl:&DrawList,p:ImVec2,v:ImVec2,l:f32,w:f32,k:f32){
    if k<0.035 {return;}
    let at=|x:f32,y:f32| ImVec2::new(p.x+x*v.x-y*v.y,p.y+x*v.y+y*v.x);
    let rim=[at(-l,-w*0.74),at(l*0.37,-w),at(l,w*0.67),at(-l*0.24,w)];
    crate::fill_overlay_polygon(dl,&rim,color(255,225,179,(k*205.0) as u8));
    let chip=[at(-l*0.68,-w*0.59),at(l*0.36,-w*0.81),at(l*0.75,w*0.42),at(-l*0.32,w*0.36)];
    crate::fill_overlay_polygon(dl,&chip,color(255,250,223,(k*237.0) as u8));
}


const HOLD_BLADE32:usize=0;
const RELEASE_BLADE32:usize=1;
const PARRY_GLINT32:usize=2;
const PURSUIT_RIBBON32:usize=3;
const PURSUIT_IMPACT32:usize=4;
const PURSUIT_ARC32:usize=5;
const PURSUIT_TAIL32:usize=6;
const CORE32:usize=7;
const OUTER_TRIM32:usize=8;
const OUTER_FACET32:usize=9;
const TAIL_HOLD32:usize=10;
const EDGE_TIPS32:usize=11;
const SIDE_EMISSION32:usize=12;
const SIDE_TRIM32:usize=13;
const PARRY_FACET32:usize=14;
const PURSUIT_FACET32:usize=15;
const PRESET32:[f32;16]=[1.0,1.0,1.0,1.0,1.0,1.0,1.0,1.0,0.48,0.96,0.74,0.91,0.84,0.36,0.43,0.43];
#[inline(always)] fn tune32(i:usize)->f32{PRESET32[i]}

static LAYERS: [AtomicU64; 1578] = [const { AtomicU64::new(0) }; 1578];

#[unsafe(no_mangle)]
extern "C" fn ml_radiance_screen(layer: u32, start: u32, end: u32, age: u32) {
    if let Some(entry) = LAYERS.get(layer as usize) {
        entry.store(u64::from(start) | u64::from(end) << 24 | u64::from(age) << 48, if layer==1495 {Ordering::Release} else {Ordering::Relaxed});
    }
}

fn point(bits: u32, size: ImVec2) -> ImVec2 {
    let x = ((bits & 4095) as f32 - 1.0) / 4093.0;
    let y = (((bits >> 12) & 4095) as f32 - 1.0) / 4093.0;
    ImVec2::new((1.5*x - 0.25)*size.x, (1.5*y - 0.25)*size.y)
}

fn smooth(t: f32) -> f32 {
    let t = t.clamp(0.0, 1.0);
    t*t*(3.0-2.0*t)
}

fn lens(dl: &DrawList, origin: ImVec2, axis: ImVec2, length: f32, width: f32, rgba: (u8,u8,u8,u8)) {
    streak(dl, origin, axis, length, width, 0.0, rgba);
}

fn streak(dl: &DrawList, origin: ImVec2, axis: ImVec2, length: f32, width: f32, bias: f32, rgba: (u8,u8,u8,u8)) {
    if rgba.3 == 0 { return; }
    let p = |along: f32, across: f32| ImVec2::new(
        origin.x + axis.x*along - axis.y*across,
        origin.y + axis.y*along + axis.x*across);
    // ImGui's antialias fringe requires clockwise vertices in screen coordinates.
    let shape = [
        p(-length,0.0), p(-0.55*length,-0.65*width), p(bias*length,-width),
        p(0.55*length,-0.65*width), p(length,0.0), p(0.55*length,0.65*width),
        p(bias*length,width), p(-0.55*length,0.65*width),
    ];
    crate::fill_overlay_polygon(dl, &shape, color(rgba.0,rgba.1,rgba.2,rgba.3));
}

#[cfg(ml_recomp_runtime)]
pub static PURSUIT_TEXTURE: AtomicU64=AtomicU64::new(0);
#[cfg(ml_recomp_runtime)]
include!("pursuit_atlas.inc");
#[cfg(ml_recomp_runtime)]
type Word=core::sync::atomic::AtomicU32;
#[cfg(ml_recomp_runtime)]
static SHEET: [[Word;16];2]=[const {[const {Word::new(0)};16]};2];
#[cfg(ml_recomp_runtime)]
static SHEET_AGE:[Word;2]=[const {Word::new(0)};2];
#[cfg(ml_recomp_runtime)]
static SHEET_SEQ:[Word;2]=[const {Word::new(0)};2];
#[cfg(ml_recomp_runtime)]
static SHEET_SEEN:[Word;2]=[const {Word::new(0)};2];
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
unsafe extern "C" fn ml_pursuit_sheet(points:*const u32,age:u32) {
    let kind=(age>>31) as usize;
    // Single render-packet producer; readers reject an in-flight buffer.
    SHEET_SEQ[kind].fetch_add(1,Ordering::SeqCst);
    for (i,p) in SHEET[kind].iter().enumerate() {
        p.store(unsafe{*points.add(i)},Ordering::SeqCst);
    }
    SHEET_AGE[kind].store(age&0x7fff_ffff,Ordering::SeqCst);
    SHEET_SEQ[kind].fetch_add(1,Ordering::SeqCst);
}

#[cfg(ml_recomp_runtime)]
fn draw_authored(dl:&DrawList,size:ImVec2,kind:usize) {
    use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
    let id=PURSUIT_TEXTURE.load(Ordering::Acquire);
    if id==0 {return;}
    let version=SHEET_SEQ[kind].load(Ordering::SeqCst);
    if version&1!=0 || version==SHEET_SEEN[kind].load(Ordering::Relaxed) {return;}
    let points:[u32;16]=core::array::from_fn(|i|SHEET[kind][i].load(Ordering::SeqCst));
    let age=SHEET_AGE[kind].load(Ordering::SeqCst) as f32/480.;
    if version!=SHEET_SEQ[kind].load(Ordering::SeqCst) {return;}
    SHEET_SEEN[kind].store(version,Ordering::Relaxed);
    if RECORD32 {
        let t=SHEET_AGE[kind].load(Ordering::SeqCst);
        for (j,&p) in points.iter().enumerate(){emit32(1500+kind as u32*16+j as u32,p as u64|((t as u64)<<32));}
    }
    if kind==0 {return;} // QA: separate second pursuit ribbon from other FX.
    let frame=age*60.;
    let opacity=if kind==1 {
        smooth((frame-14.)/1.4)*(1.-smooth((frame-26.)/14.))
    } else {
        smooth(age/0.025)*(1.-smooth((age-16./60.)/(16./60.)))
    };
    let softness=if kind==1 {0.7949848} else {0.75};
    let reveal=if kind==1 {((frame-14.)/10.).clamp(0.,1.)} else {(age/0.20).clamp(0.,1.)}
        *(1.+softness*0.5);
    let pp=|p:u32| {
        let x=(p&4095) as f32;
        let y=((p>>12)&4095) as f32;
        ImVec2::new(((x-1.)*5./4093.-2.)*size.x,((y-1.)*5./4093.-2.)*size.y)
    };
    let tex=ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id};
    for j in 0..16 {
        if points[j]==0 {continue;}
        let left=j.saturating_sub(1);
        let right=(j+1).min(15);
        let a=if points[left]==0 {j}else{left};
        let b=if points[right]==0 {j}else{right};
        if a==b {continue;}
        let v=pp(points[j]);let p=pp(points[a]);let q=pp(points[b]);
        let dx=q.x-p.x;let dy=q.y-p.y;let major=dx.abs().max(dy.abs());
        if major<0.25 {continue;}
        let square=dx*dx+dy*dy;
        let mut len=major+0.414*dx.abs().min(dy.abs());
        for _ in 0..3 {len=0.5*(len+square/len);}
        let px=(len*(15./(b-a) as f32)).min(size.x*2.)/512.;
        let lx=dx/len*px;let ly=dy/len*px;
        let [x,y,w,h,ox,oy]=TILES[j].map(|n|n as f32);
        let alpha=(255.*tune32(PURSUIT_RIBBON32)*opacity*smooth((reveal-j as f32/15.+softness*0.5)/softness)) as u32;
        if alpha==0 {continue;}
        let centre=j as f32*511./15.-255.5;
        let at=|a:f32,b:f32|ImVec2::new(v.x+lx*(a-centre)-ly*b,v.y+ly*(a-centre)+lx*b);
        let uv=|a:f32,b:f32|ImVec2::new(a/320.,b/480.);
        unsafe {
            ImDrawList_AddImageQuad(dl.raw(),tex,at(ox,oy),at(ox+w,oy),at(ox+w,oy+h),at(ox,oy+h),
                uv(x,y),uv(x+w,y),uv(x+w,y+h),uv(x,y+h),(alpha<<24)|0xff_ffff);
        }
    }
}

#[cfg(ml_recomp_runtime)]
pub static EMBER_TEXTURE:AtomicU64=AtomicU64::new(0);
#[cfg(ml_recomp_runtime)]
pub static STEEL296_TEXTURE:AtomicU64=AtomicU64::new(0);
#[cfg(ml_recomp_runtime)]
pub static ARC14_TEXTURE:AtomicU64=AtomicU64::new(0);
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
extern "C" fn ml_radiance_embers_ready()->u32 { (EMBER_TEXTURE.load(Ordering::Acquire)!=0) as u32 }

#[cfg(ml_recomp_runtime)]
fn ember(dl:&DrawList,center:ImVec2,axis:ImVec2,scale:f32,span:f32,key:u32) {
    use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
    let id=EMBER_TEXTURE.load(Ordering::Acquire);
    if id==0 {return;}
    let ix=(key>>8)&15;
    let variant=(key>>12)&1;
    let kind=(key>>13)&7;
    let alpha=(key&255) as u8;
    if kind==7 {
        // Brown, irregular fragments do not use the emissive spark texture.
        let life=ix as f32/15.0;
        let theta=life*(if variant==0 {4.7} else {-4.1});
        // Approximate the changing silhouette with a bounded shear instead
        // of a new texture or trigonometry per particle.
        let s=(theta*0.38).clamp(-0.75,0.75);
        let unit=(span*0.31).clamp(1.7*scale,4.1*scale)*(1.0-0.38*life);
        let p=|x:f32,y:f32|ImVec2::new(center.x+unit*(x+s*y),center.y+unit*y);
        let shape=[p(-1.1,-0.22),p(-0.18,-0.80),p(0.74,-0.47),p(0.93,0.25),p(0.12,0.77),p(-0.67,0.45)];
        crate::fill_overlay_polygon(dl,&shape,color(115,82,58,alpha));
        let facet=[p(-0.18,-0.80),p(0.74,-0.47),p(0.42,0.14),p(-0.24,-0.03)];
        crate::fill_overlay_polygon(dl,&facet,color(175,130,85,((alpha as u16*3)/4) as u8));
        return;
    }
    let len=(span*1.7).clamp(5.*scale,match kind {0=>21.,1=>24.,2=>28.,4=>23.,5=>24.,6=>13.,_=>27.}*scale);
    let wid=len*if kind==3{0.16}else if kind==1||kind==4||kind==5{0.23}else{0.30};
    let major=axis.x.abs().max(axis.y.abs()).max(0.01);
    let mut n=major;
    for _ in 0..3 {n=0.5*(n+(axis.x*axis.x+axis.y*axis.y)/n);}
    let x=axis.x/n;let y=axis.y/n;
    let p=|u:f32,v:f32| ImVec2::new(center.x+u*x-v*y,center.y+u*y+v*x);
    let uv=|x:f32,y:f32| ImVec2::new(x/512.,y/256.);
    let tx=(variant*256+(ix%4)*64) as f32;
    let ty=((ix/4)*64) as f32;
    let c=match kind {0=>(255,187,111),1=>(255,213,158),2=>(255,112,69),4=>(255,190,102),5=>(255,156,75),6=>(255,219,157),_=>(255,233,169)};
    unsafe {ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id},
        p(-len,-wid),p(len,-wid),p(len,wid),p(-len,wid),
        uv(tx+1.,ty+1.),uv(tx+63.,ty+1.),uv(tx+63.,ty+63.),uv(tx+1.,ty+63.),
        color(c.0,c.1,c.2,alpha));}
}

#[cfg(ml_recomp_runtime)]
pub static SMOKE_TEXTURE:AtomicU64=AtomicU64::new(0);

#[cfg(ml_recomp_runtime)]
fn draw_parry_smoke(dl:&DrawList,size:ImVec2,scale:f32) {
    use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
    let id=SMOKE_TEXTURE.load(Ordering::Acquire);
    for (j,entry) in LAYERS[41..44].iter().enumerate() {
        let state=take32(entry,Ordering::Relaxed);
        if state==0||id==0 {continue;}
        let p=point(state as u32,size);
        let q=point((state>>24) as u32 & 0xff_ffff,size);
        let age=(state>>48) as f32/480.;
        let ramp=smooth(age/0.07)*(1.0-smooth((age-0.12)/0.26));
        let alpha=(ramp*[44.,36.,29.][j]) as u8;
        if alpha==0||p.x<0.26*size.x||p.x>0.75*size.x||p.y<0.32*size.y||p.y>0.73*size.y {continue;}
        let span=(q.x-p.x).abs().max((q.y-p.y).abs());
        let r=(span*0.52).clamp(10.*scale,29.*scale)*(0.72+1.3*age);
        let x0=j as f32/3.;
        let x1=(j+1) as f32/3.;
        let v=|x:f32,y:f32|ImVec2::new(p.x+x*r,p.y+y*r);
        unsafe {ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id},
            v(-1.,-0.82),v(1.,-0.82),v(1.,0.82),v(-1.,0.82),
            ImVec2::new(x0+0.004,0.012),ImVec2::new(x1-0.004,0.012),ImVec2::new(x1-0.004,0.988),ImVec2::new(x0+0.004,0.988),
            color(145,133,119,alpha));}
    }
}

// During a second impact, lay wound art under the flash, never over its white core.
pub fn finisher_flash_active() -> bool {
    let impact = LAYERS[187].load(Ordering::Relaxed);
    impact != 0 && (impact >> 48) < 275
}

// FX23. The blade, its midpoint and the trailing pose come from the
// equipped mesh. No cached screen-space position or full-screen texture.
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static radiance23_drawn:[Word;7]=[const {Word::new(0)};7];

#[cfg(ml_recomp_runtime)]
fn draw_radiance23(dl:&DrawList,size:ImVec2,scale:f32,vis:&[f32;9],glow:&Option<Rail281>) {
    let s=take32(&LAYERS[599],Ordering::Acquire);
    let handle=take32(&LAYERS[1496],Ordering::Relaxed);
    let aux=take32(&LAYERS[600],Ordering::Acquire);
    let old=take32(&LAYERS[601],Ordering::Acquire);
    if s==0 || aux==0 {return;}
    let phase=(s>>60) as usize;
    if !(1..=5).contains(&phase) {return;}
    let f=((s>>48)&4095) as f32*0.1;
    let t=(aux>>48) as u32;
    let active313=((aux>>24)&512)!=0;
    let flare=(((aux>>24)&511) as f32-1.0)/255.0;
    let a=point(s as u32,size);let b=point((s>>24) as u32,size);
    let Some(rail)=glow.as_ref() else {return;};
    let matches=|p:ImVec2,q:ImVec2| (p.x-q.x).abs().max((p.y-q.y).abs())<0.01;
    if !matches(a,rail.points[0]) || !matches(b,rail.points[8]) ||
        !matches(point(aux as u32,size),rail.points[4]) {return;}
    let dx=b.x-a.x;let dy=b.y-a.y;
    let mut len=dx.abs().max(dy.abs());
    if len<2.0*scale || len>size.y*1.2 {return;}
    let sq=dx*dx+dy*dy;
    for _ in 0..3 {len=0.5*(len+sq/len);}
    let v=ImVec2::new(dx/len,dy/len);
    let z=ImVec2::new(-v.y,v.x);
    let unit=(len/135.0).clamp(0.55*scale,1.48*scale);
    let xy=|u:f32,w:f32| {
        let t=8.0*u.clamp(0.0,1.0);
        let i=(t as usize).min(7);
        let p=rail.points[i];let q=rail.points[i+1];let k=t-i as f32;
        ImVec2::new(p.x+(q.x-p.x)*k+z.x*w,p.y+(q.y-p.y)*k+z.y*w)
    };
    let pulse=1.0-(((t%43) as f32/21.0)-1.0).abs();
    let cut=phase==5;
    let gain=match phase {
        1 => 0.30+0.32*smooth((f-36.4)/18.0),
        4 => 0.85+0.15*smooth(f/7.0),
        5 if ((aux>>24)&1024)!=0 => 1.0-0.56*smooth((f-12.0)/6.9)-0.44*smooth((f-21.0)/13.0),
        5 => 1.0-smooth((f-12.0)/6.9),
        _ => 0.77+0.10*pulse+0.13*flare,
    };
    let gain=gain*tune32(if cut { RELEASE_BLADE32 } else { HOLD_BLADE32 })*if active313 {1.12+0.37*flare} else {1.0};
    if gain<=0.01 {return;}
    radiance23_drawn[phase-1].fetch_add(1,Ordering::Relaxed);
    if RECORD32 {
        // Post-filter screen coordinates, in 1/16 px at the native viewport.
        for (j,p) in rail.points.iter().enumerate() {
            let x=(p.x*20480.0/size.x) as i32 as u32;
            let y=(p.y*11520.0/size.y) as i32 as u32;
            emit32(1540+j as u32,x as u64|((y as u64)<<32));
        }
    }
    let mix=|q:ImVec2,r:ImVec2,w:f32|ImVec2::new(q.x+(r.x-q.x)*w,q.y+(r.y-q.y)*w);
    // Short sweep from the last physical pose. Reject a teleport or
    // camera cut. The two blade edges never span the whole screen.
    if cut && old!=0 && (old>>48)==(aux>>48) {
        let c=point(old as u32,size);let d=point((old>>24) as u32,size);
        let dist=(d.x-b.x).abs().max((d.y-b.y).abs());
        if dist>scale && dist<1.5*len && (a.x-c.x).abs()+(a.y-c.y).abs()<0.88*len {
            radiance23_drawn[5].fetch_add(1,Ordering::Relaxed);
            // Connect consecutive tip positions on the sweep, with both
            // ends fixed to this weapon. Never continue it through occlusion.
            let mut last=b;
            let bow=((b.x-a.x)*(d.y-c.y)-(b.y-a.y)*(d.x-c.x))/(len*len);
            let visibility=vis[8].min(vis[7])*gain;
            for j in 1..=13 {
                let k=j as f32/13.0;
                let p=mix(a,c,k);let q=mix(b,d,k);
                let bend=0.48*k*(1.0-k)*bow.clamp(-1.0,1.0);
                let edge=ImVec2::new(q.x+(d.y-b.y)*bend,q.y-(d.x-b.x)*bend);
                let dx=edge.x-last.x;let dy=edge.y-last.y;
                let length=dx.abs().max(dy.abs())+0.414*dx.abs().min(dy.abs());
                if length>0.3*scale && visibility>0.025 && dist>6.0*scale {
                    let mid=mix(edge,last,0.5);
                    let axis=ImVec2::new(dx/length,dy/length);
                    let alpha=visibility*(1.0-0.85*k);
                    streak(dl,mid,axis,length*1.22,unit*4.7,0.0,(255,92,53,(105.0*alpha)as u8));
                    streak(dl,mid,axis,length*0.94,unit*1.36,0.0,(255,230,186,(199.0*alpha)as u8));
                }
                last=edge;
                if j==13{break;}
                let rx=q.x-p.x;let ry=q.y-p.y;
                let span=rx.abs().max(ry.abs())+rx.abs().min(ry.abs())*0.414;
                if span<6.0*scale {continue;}
                let axis=ImVec2::new(rx/span,ry/span);
                let w=(1.0-k)*(1.0-k)*gain*(vis[2]+vis[4]+vis[6])/3.0;
                streak(dl,mix(p,q,0.59),axis,span*0.44,unit*2.4+dist*0.054,0.22,
                    (255,168,133,(50.0*w) as u8));
                streak(dl,mix(p,q,0.78),axis,span*0.21,unit*1.55,0.2,
                    (255,226,197,(42.0*w) as u8));
            }
        }
    }
    // Share section centers with the texture. The two faces meet at each
    // sample, including the tip; no extrapolation beyond the fitted mesh.
    let width=unit*if cut {3.15} else {1.65};
    let vertex=|j:usize,w:f32| {
        let u=j as f32*0.125;
        let taper=1.0-0.58*smooth((u-0.78)/0.22);
        let local=(width*taper).min(rail.widths[j]*0.78+0.26*unit);
        xy(u,w*local)
    };
    for j in 0..8 {
        let u=(j as f32+0.5)*0.125;
        let g=gain*(if cut{0.84}else{0.42})*(0.74+u*0.16)*vis[j].min(vis[j+1]);
        if g<=0.001 {continue;}
        let strip=|lo:f32,hi:f32,c:u32| {
            crate::fill_overlay_polygon(dl,&[vertex(j,lo),vertex(j+1,lo),
                vertex(j+1,hi),vertex(j,hi)],c);
        };
        for (r,alpha) in [(5.0,11.0),(3.0,23.0),(1.55,54.0)] {
            strip(-r,r,color(255,139,119,(alpha*g) as u8));
        }
        for side in [-0.82,0.82] {
            strip(side-0.26,side+0.26,color(255,220,198,(155.0*g) as u8));
        }
        strip(-0.58,0.58,color(255,244,228,
              (g*if cut {200.0} else if active313 {112.0} else {72.0}) as u8));
    }
    // A soft asymmetric glow at the guard, a smaller violet glint
    // and drifting grains. No ring. The guard follows the blade in 3D.
    let mut anchor=a;
    let mut tail=ImVec2::new(a.x-dx*0.185,a.y-dy*0.185);
    if handle!=0 && handle>>48==aux>>48 {
        let g=point(handle as u32,size);
        let h=point((handle>>24)as u32,size);
        let d=(h.x-g.x).abs().max((h.y-g.y).abs());
        if d>2.0*scale && d<0.5*size.y && (a.x-g.x).abs().max((a.y-g.y).abs())<0.23*len+6.0*scale {
            anchor=g;tail=h;
        }
    }
    let hx=anchor.x-tail.x;let hy=anchor.y-tail.y;
    let mut hl=hx.abs().max(hy.abs()).max(0.01);
    for _ in 0..3{hl=0.5*(hl+(hx*hx+hy*hy)/hl);}
    let axis279=ImVec2::new(hx/hl,hy/hl);
    let grip=|u:f32,h:f32| ImVec2::new(anchor.x-hx*u-axis279.y*h*unit,anchor.y-hy*u+axis279.x*h*unit);
    let core=grip(0.08,0.0);
    if active313 && flare>0.0 && vis[0]>0.0 {
        let flash=flare*vis[0]*gain;
        for j in (1..=6).rev(){
            let r=j as f32*unit;
            lens(dl,core,v,6.8*r,4.8*r,(255,190,121,(flash*39.0) as u8));
            lens(dl,core,v,4.2*r,2.6*r,(255,249,216,(flash*66.0) as u8));
        }
        let mut dir=v;
        for j in 0..31 {
            dir=ImVec2::new(-0.73737*dir.x-0.67549*dir.y,0.67549*dir.x-0.73737*dir.y);
            let k=((j*19+7)%31)as f32/31.0;
            let r=unit*(5.0+(1.0-flare*flare)*(23.0+51.0*k));
            let p=ImVec2::new(core.x+r*dir.x,core.y+r*dir.y);
            lens(dl,p,dir,unit*(0.95+3.5*flare*k),unit*(0.48+0.43*k),
                 (255,219,148,(flash*(116.0+137.0*k))as u8));
        }
    }
    let heat=gain*vis[0]*(0.88+0.41*pulse+0.73*flare)*if cut {0.6} else {1.0};
    let pull=if phase==4 {smooth((f-2.5)/5.0)}else{0.0};
    let focus=heat*(if cut{0.30}else{0.93+0.32*pull});
    let reach=0.78;
    for i in (1..=8).rev(){
        let r=i as f32*unit;
        lens(dl,core,v,4.1*r,3.0*r,(255,153,112,(heat*24.0) as u8));
        lens(dl,grip(reach*0.44,0.0),axis279,3.25*r,1.95*r,(255,184,152,(focus*24.0) as u8));
        lens(dl,grip(reach*0.82,0.3),axis279,2.15*r,1.52*r,(189,139,255,(focus*38.0) as u8));
    }
    // A wide sparse intake near the grip, with shorter, faster warm grains
    // at the guard. Vary lifetime so the two streams never reset together.
    if focus>0.01 {
        for j in 0..24u32 {
            let seed=(j+11).wrapping_mul(0x9e3779b9);
            let life=13+(seed>>13)%17;
            let age=((t+seed%103)%life) as f32/life as f32;
            let h=if j%2==0{1.0}else{-1.0};
            let k=((seed>>16)&255) as f32/255.0;
            let warm=j%3==0;
            let start=if warm {-0.13+0.21*k}else{0.63+0.30*k};
            let end=if warm {0.30}else{0.21+0.16*k};
            let u=start+(end-start)*age*(0.5+0.5*age);
            let spread=(1.0-age)*(5.0+14.0*k)*(1.0-0.31*pull);
            let q=grip(u,h*spread);
            let slope=h*(if warm{0.58}else{-0.34})*(0.5+k);
            let axis=ImVec2::new(axis279.x-axis279.y*slope,axis279.y+axis279.x*slope);
            let energy=focus*smooth(age/0.18)*(1.0-smooth((age-0.68)/0.32))*(0.63+0.48*k);
            let span=unit*(1.2+age*(1.6+2.3*k))*(1.0+0.45*pull);
            let (red,green,blue)=if warm {(255,152,86)}else{(204,132,255)};
            lens(dl,q,axis,span*1.8,unit*(1.2+k),(red,green,blue,(energy*103.0) as u8));
            lens(dl,q,axis,span,unit*(0.55+0.55*k),(255,240,224,(energy*243.0) as u8));
        }
        let hub=grip(0.30,0.0);
        for i in (1..=4).rev(){
            let r=unit*i as f32;
            lens(dl,hub,axis279,3.4*r,1.65*r,(255,206,171,(focus*(25.0+26.0*pull))as u8));
        }
    }
    lens(dl,grip(reach*0.53,0.0),axis279,reach*hl*0.50,unit*1.35,(255,222,203,(focus*161.0)as u8));
    for j in 0..21u32 {
        let seed=(j+3).wrapping_mul(0x9e3779b9);
        let life=14+(seed%18);
        let age=((t+seed%113)%life) as f32/life as f32;
        let dir=if j%3==0 {-1.0} else {1.0};
        let k=((seed>>12)&255) as f32/255.0;
        let base=xy(0.24*k*k,0.0);
        let drift=dir*(9.0+51.0*k);
        let height=-9.0-((seed>>21)&31) as f32;
        let axis=ImVec2::new(drift*0.024,height*0.024);
        let q=ImVec2::new(base.x+age*unit*drift,base.y+age*unit*(height+13.0*age));
        let fade=heat*smooth(age/0.16)*(1.0-smooth((age-0.32)/0.68));
        lens(dl,q,axis,unit*(1.8+2.4*k),unit*1.1,(255,139,82,(fade*130.0) as u8));
        lens(dl,q,axis,unit*(1.3+1.4*k),unit*0.93,(255,242,205,(fade*232.0) as u8));
    }
    lens(dl,core,v,unit*14.0,unit*3.0,(255,217,159,(heat*148.0) as u8));
    lens(dl,core,z,unit*(5.0+15.0*flare),unit*0.72,(255,232,208,(heat*180.0) as u8));
    lens(dl,core,v,unit*8.5,unit*2.5,(255,255,242,(heat*237.0) as u8));
}

#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash24_paint:[Word;5]=[const {Word::new(0)};5];

#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash25_paint:[Word;4]=[const {Word::new(0)};4];

#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash26_paint:[Word;6]=[const {Word::new(0)};6];

#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash27_paint:[Word;12]=[const {Word::new(0)};12];

#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash28_paint:[Word;33]=[const {Word::new(0)};33];

// Eight ages at 30 Hz, with summed weights in 1/256 units and packet tick.
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash29_paint:[Word;40]=[const {Word::new(0)};40];
 
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash30_paint:[Word;32]=[const {Word::new(0)};32];

#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static flash31_paint:[Word;32]=[const {Word::new(0)};32];

#[cfg(ml_recomp_runtime)]
fn draw_flash24(dl:&DrawList,size:ImVec2) {
    let msg=take32(&LAYERS[636],Ordering::Acquire);
    if msg==0 {return;}
    let px=size.y/540.0;
    let center=point(msg as u32,size);
    let projected=point((msg>>24) as u32,size);
    let age=(msg>>48) as f32/480.0;
    let dx=projected.x-center.x;let dy=projected.y-center.y;
    let mut length=dx.abs().max(dy.abs());
    if length<3.0*px || length>size.y*1.25 {return;}
    let sq=dx*dx+dy*dy;
    for _ in 0..3 {length=0.5*(length+sq/length);}
    let axis=ImVec2::new(dx/length,dy/length);
    let radius=length.clamp(55.0*px,157.0*px);
    let shift=|s:f32,z:f32|ImVec2::new(center.x+s*axis.x-z*axis.y,center.y+s*axis.y+z*axis.x);
    // The first complete lobe in the existing 512 x 256 ember atlas
    // is centred at (54,27), offset from its nominal cell. Its vertical
    // axis follows velocity. Sample the full falloff down to alpha 1..2.
    use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
    let id=EMBER_TEXTURE.load(Ordering::Acquire);
    let soft=|p:ImVec2,d:ImVec2,l:f32,w:f32,rgb:(u8,u8,u8),strength:f32| {
        if id==0||strength<1.0 {return;}
        let at=|u:f32,v:f32|ImVec2::new(p.x+d.x*u-d.y*v,p.y+d.y*u+d.x*v);
        let uv=|x:f32,y:f32|ImVec2::new(x/512.0,y/256.0);
        unsafe{ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id},
            at(-l,-w),at(l,-w),at(l,w),at(-l,w),
            uv(27.5,0.5),uv(27.5,55.5),uv(81.5,55.5),uv(81.5,0.5),
            color(rgb.0,rgb.1,rgb.2,strength as u8));}
    };
    // Use a smaller subregion of the same gradient for a defined facet.
    // Shared UV orientation and texture keep the soft and bright layers batched.
    let chip27=|p:ImVec2,d:ImVec2,l:f32,w:f32,alpha:f32| {
        if id==0 || alpha<1.0 {return;}
        let at=|u:f32,v:f32|ImVec2::new(p.x+d.x*u-d.y*v,p.y+d.y*u+d.x*v);
        let uv=|x:f32,y:f32|ImVec2::new(x/512.0,y/256.0);
        unsafe{ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id},
            at(-l,-0.65*w),at(0.69*l,-w),at(l,0.76*w),at(-0.69*l,w),
            uv(47.5,11.5),uv(47.5,43.5),uv(60.5,43.5),uv(60.5,11.5),
            color(255,235,202,alpha as u8));}
    };
    let warm=0.87*(1.0-smooth((age-0.028)/0.12))+0.97*smooth((age-0.094)/0.074)*(1.0-smooth((age-0.18)/0.13));
    let open=smooth((age-0.118)/0.104);
    let after=1.0-smooth((age-0.259)/0.184);
    let peak=open*(1.0-smooth((age-0.253)/0.101));
    let gain=open*after*tune32(CORE32);
    let bloom=smooth((age-0.092)/0.118)*(1.0-smooth((age-0.236)/0.122));
    // Soft reflected light follows the projected cut. Keep the core exposure
    // separate, so the warm spray survives after the main streak shrinks.
    if bloom>0.01 {
        let up=shift(-radius*0.14,-radius*0.59);
        for j in (1..=20).rev(){
            let v=j as f32*0.05;
            let f=1.0-v;
            lens(dl,up,axis,radius*(0.42+1.52*v),radius*(0.29+1.24*v),
                (255,(237.0-24.0*v) as u8,(199.0-38.0*v) as u8,(bloom*(1.8+8.5*f)) as u8));
            lens(dl,center,axis,radius*(0.40+1.0*v),radius*(0.23+0.68*v),
                (255,231,193,(bloom*(1.2+7.8*f*f)) as u8));
        }
        flash25_paint[0].fetch_add(1,Ordering::Relaxed);
    }
    flash24_paint[0].fetch_add(1,Ordering::Relaxed);
    if warm>0.01 {
        for i in (1..=22).rev(){
            let t=(i as f32)/22.0;
            lens(dl,center,axis,radius*(0.11+0.81*t*t),radius*(0.065+0.55*t*t),
                (255,(240.0-78.0*t) as u8,(215.0-90.0*t) as u8,(warm*(42.0-38.0*t)) as u8));
        }
    }
    // Early short hot edge at the collision, before the longer sweep.
    let ignite=smooth(age/0.035)*(1.0-smooth((age-0.05)/0.078));
    if ignite>0.0 {
        let short=axis;
        let pos=ImVec2::new(center.x+radius*0.14*short.x,center.y+radius*0.14*short.y);
        for i in (1..=16).rev(){
            let s=i as f32/16.0;
            lens(dl,pos,short,radius*(0.46+0.16*s),px*(3.0+16.0*s*s),
                (255,(243.0-80.0*s) as u8,(223.0-78.0*s) as u8,(ignite*(108.0-96.0*s)) as u8));
        }
    }
    // Under the thinning cut, carry warm light independently of the
    // release blur, bright core and early cloud. Use the same projected
    // collision anchor and axis, including while the camera is moving.
    // Let the soft bridge under the edge disappear before the narrow glints.
    let broken31=smooth((age-0.369)/0.071);
    let residue=smooth((age-0.291)/0.076)*(1.0-smooth((age-0.364)/0.137))*(1.0-0.52*broken31);
    let reach=(radius*(1.13+1.99*open+0.29*smooth((age-0.225)/0.153))).min(size.y*0.691);
    if residue>0.025 && id!=0 {
        let drift=smooth((age-0.315)/0.173);
        let o=shift(reach*(0.034+0.049*drift),0.0);
        let scatter=px*(1.0-0.46*drift);
        // A broad shoulder and a slim reflection fade at different rates.
        soft(o,axis,reach*1.09,98.0*scatter,(255,199,147),residue*136.0);
        soft(o,axis,reach*1.01,57.0*scatter,(255,216,182),residue*188.0);
        soft(o,axis,reach*0.97,25.0*scatter,(255,231,209),residue*178.0);
        soft(shift(0.44*reach,0.0),axis,reach*0.54,83.0*scatter,(255,221,175),residue*154.0);
        soft(shift(-0.46*reach,0.0),axis,reach*0.40,55.0*scatter,(255,200,174),residue*114.0);
        let filament=residue*(1.0-smooth((age-0.390)/0.067))*(1.0-0.79*broken31);
        if filament>0.03 {
            // Small separation between lobes keeps the dying edge uneven.
            soft(o,axis,reach*1.11,11.4*scatter,(255,245,221),filament*224.0);
            soft(shift(0.39*reach,0.15*px),axis,reach*0.60,7.2*scatter,(255,249,229),filament*225.0);
            flash26_paint[2].fetch_add(1,Ordering::Relaxed);
        }
        flash26_paint[0].fetch_add(1,Ordering::Relaxed);
        flash26_paint[1].store((age*1000.0+0.5) as u32,Ordering::Relaxed);
    }
    if gain>0.012 {
        let crest=smooth((age-0.177)/0.054)*(1.0-smooth((age-0.244)/0.042));
        let width=px*(0.91+30.8*peak+3.55*gain+3.85*crest);
        let o=shift(reach*(-0.092+0.18*smooth((age-0.17)/0.21)),0.0);
        // Two soft lobes, with a narrow coral edge above and a
        // warmer, rounded end below. They do not change the inner white.
        let halo=gain*(0.52+0.48*bloom);
        for j in (1..=20).rev(){
            let u=j as f32*0.05;
            let k=1.0-u;
            let spread=px*(5.8+7.0*crest+7.0*bloom)*u;
            streak(dl,o,axis,reach*(0.93+0.13*u),width*(1.0+2.58*u*u)+spread,0.36,
                (255,(243.0-44.0*u) as u8,(229.0-57.0*u) as u8,(halo*(1.5+15.0*k*k)) as u8));
            lens(dl,shift(0.64*reach,0.0),axis,reach*(0.255+0.165*u),
                width*(0.88+1.49*u)+spread,(255,216,184,(halo*(1.0+16.0*k)) as u8));
            lens(dl,shift(-0.44*reach,0.23*width),axis,reach*(0.13+0.19*u),
                width*(0.59+1.29*u)+spread,(255,155,116,(halo*(1.0+12.0*k)) as u8));
        }
        // Overlap translucent, tapered contours. The lower third blooms
        // wider and warmer, with a short red fringe above the center.
        for i in (1..=32).rev(){
            let u=i as f32/32.0;
            let v=1.0-u;
            let alpha=gain*(3.0+60.0*v*v);
            streak(dl,o,axis,reach*(0.95+0.11*u),width*(0.21+2.82*u*u),0.29,
                (255,(239.0-79.0*u) as u8,(235.0-86.0*u) as u8,alpha as u8));
            if i%2==0 {
                lens(dl,shift(-reach*0.43,-width*0.08),axis,reach*(0.16+0.21*u),width*(0.75+1.48*u),
                     (255,106,80,(gain*(3.0+27.0*v*v)) as u8));
                lens(dl,shift(reach*0.53,0.0),axis,reach*(0.33+0.16*u),width*(0.46+1.78*u),
                     (255,202,185,(gain*(4.0+24.0*v*v)) as u8));
            }
        }
        for i in (1..=12).rev(){
            let s=i as f32/12.0;
            streak(dl,o,axis,reach*(0.89+0.095*s),width*(0.18+0.97*s),0.27,
                (255,(255.0-18.0*s) as u8,(249.0-13.0*s) as u8,(gain*(92.0-72.0*s)) as u8));
        }
        flash24_paint[1].fetch_add(1,Ordering::Relaxed);
        if peak>0.8 {flash24_paint[2].store((age*1000.0) as u32,Ordering::Relaxed);}
    }
    // A projected, interrupted hairline and point highlights at the edge of
    // the fading cut. All dimensions follow the same world contact as above.
    let edge30=smooth((age-0.331)/0.034);
    let advance30=smooth((age-0.366)/0.133);
    let retain30=1.0-smooth((age-0.447)/0.072);
    let side30=smooth((age-0.333)/0.034)*(1.0-smooth((age-0.429)/0.086));
    let mut profile30=[0u32;4];
    let mut profile31=[0u32;4];
    if id!=0 && age>0.31 && age<0.518 {
        let seed30=|i:u32| {
            let v=(i+239).wrapping_mul(0x9e3779b9);
            let v=(v^(v>>16)).wrapping_mul(0x7feb352d);
            let v=(v^(v>>15)).wrapping_mul(0x846ca68b);
            let v=v^(v>>16);
            ((v&1023) as f32/1023.0,((v>>10)&1023) as f32/1023.0,((v>>20)&1023) as f32/1023.0)
        };
        // Slight early warmth at the thinning shoulder. Never increase the
        // broad glow for the last four updates.
        let shoulder=smooth((age-0.286)/0.045)*(1.0-smooth((age-0.334)/0.045));
        if shoulder>0.03 {
            soft(shift(0.41*reach,0.0),axis,reach*0.62,px*47.0,(255,198,161),shoulder*126.0);
            soft(shift(-0.38*reach,0.0),axis,reach*0.56,px*42.0,(255,202,185),shoulder*103.0);
        }
        for i in 0..34 {
            let (speed,depth,heat)=seed30(i);
            let along=(i as f32-16.5+0.38*(speed-0.5))*0.055*reach;
            // Shorten from the trailing end first. Use a stable rank so a
            // segment that has faded cannot flicker back in on the next tick.
            let rear=along<0.0;
            let split=smooth((age-(if rear {0.350} else {0.391}))/0.061);
            let rank=seed30(i+52).2;
            let taper=1.0-split*((if rear {0.411} else {0.15})+0.115*speed);
            let fade=1.0-split*smooth(((if rear {0.39} else {0.195})-rank)/0.25);
            let half=(1.74-0.55*advance30+0.25*depth)*0.0275*reach*taper;
            let k=edge30*retain30*(1.0-smooth((age-0.439-heat*0.052)/0.047))*fade;
            if k<0.03 {continue;}
            if split>0.03 {profile31[0]+=1;}
            let p=shift(along,(depth-0.5)*px*(0.42+1.24*advance30));
            let w=px*(4.58-2.54*advance30)*(0.89+0.22*heat);
            soft(p,axis,half*1.43,w*2.47,(255,151,126),k*116.0);
            soft(p,axis,half,w,(255,248,237),k*247.0);
            soft(p,axis,half*0.86,w*0.72,(255,253,245),k*204.0);
            let extra=fade*split*smooth((age-0.365)/0.051)*(1.0-smooth((age-0.459-0.018*heat)/0.046));
            if extra>0.04 {
                soft(p,axis,half*0.91,w*0.58,(255,247,226),extra*225.0);
                // A narrow highlight, fading before the final update.
                let hot=extra*(if rear {0.38} else {0.56})*smooth((age-0.408)/0.054)*(1.0-smooth((age-0.469)/0.035));
                if hot>0.03 {
                    chip27(p,axis,half*1.05,w*0.69,hot*244.0);
                    // Bright local faces separated by short dark gaps, mainly at the moving tip.
                    if !rear {
                        let gain=tune32(EDGE_TIPS32)*hot*(0.88+0.63*rank);
                        let tip=shift(along+(speed-0.5)*half*0.45,(depth-0.5)*w*0.45);
                        facet32(dl,tip,axis,half*(0.52+0.47*depth),w*(0.43+0.17*heat),gain);
                        soft(tip,axis,half*1.32,w*2.3,(255,186,144),gain*189.0);
                    }
                    profile31[3]+=1;
                }
                profile31[1]+=1;
            }
            profile30[0]+=1;
            profile30[1]+=(k*256.0+0.5) as u32;
        }
        // Give formerly unbroken edges sparks with different exit times.
        if side30>0.055 {
            for i in 0..166 {
                let (slide,jitter,energy)=seed30(i+98);
                let along=(((i as f32+slide)/166.0-0.5)*1.77+(slide-0.39)*0.099*advance30)*reach;
                let r=(jitter-0.5)*2.0;
                let off=r*(13.0+14.0*advance30+9.0*slide)+(if r<0.0 {-3.0}else{3.0});
                let light=side30*(0.73+0.27*energy)*(1.0-smooth((age-0.437-0.055*slide)/0.05));
                if light<0.06 {continue;}
                let p=shift(along,off*px);
                let tilt=(slide-0.5)*0.36+r*0.33;
                let d=ImVec2::new(axis.x-tilt*axis.y,axis.y+tilt*axis.x);
                let chip=px*(1.66+3.92*energy)*(1.0-0.19*advance30)*(1.0-0.18*broken31);
                let w=px*(0.78+0.82*jitter);
                soft(p,d,chip*2.05,w*4.03,(255,174,135),light*138.0);
                soft(p,d,chip*1.38,w*2.4,(255,237,202),light*238.0);
                chip27(p,d,chip,w,light*252.0);
                if energy>0.47 {chip27(p,d,chip*0.89,w*0.86,light*221.0);}
                profile30[2]+=1;
            }
        }
    }
    // The existing 49 flecks can outlive the core. Let separate groups
    // cool at slightly different times and drift along the same cut.
    let flecks=smooth((age-0.226)/0.068)*(1.0-smooth((age-0.391)/0.12));
    if flecks>0.018 && id!=0 {
        for j in 0..49 {
            let seed=((j+11) as u32).wrapping_mul(0x9e3779b9);
            let v=(seed^(seed>>11)).wrapping_mul(0x85ebca6b);
            let along=((v&1023) as f32/511.5-1.0)*reach;
            let off=(((v>>10)&1023) as f32/511.5-1.0)*px;
            let energy=0.54+((v>>20)&255) as f32/510.0;
            let a=shift(along*(0.81+1.02*(age-0.21)),off*(4.5+52.0*(age-0.21)));
            let light=flecks*energy*(1.0-smooth((age-0.375-energy*0.045)/0.09))*(1.0-0.58*broken31);
            soft(a,axis,px*energy*29.0,px*energy*14.0,(255,171,116),light*148.0);
            soft(a,axis,px*energy*15.4,px*energy*5.8,(255,243,216),light*252.0);
        }
        flash26_paint[3].fetch_add(1,Ordering::Relaxed);
    }
    // Reduce only the overlapping broad footprint at the burst.
    // Keep distant tails and the cut's independent warm reflection.
    let burst=smooth((age-0.066)/0.066)*(1.0-smooth((age-0.265)/0.078));
    let mut trimmed=0u32;
    let mut diffused=0u32;
    let mut veiled=0u32;
    let mut upper=0u32;
    let mut lower=0u32;
    let mut tails=0u32;
    for (i,entry) in LAYERS[637..1001].iter().enumerate() {
        let s=take32(entry,Ordering::Relaxed);
        if s==0 {continue;}
        let a=point(s as u32,size);let b=point((s>>24) as u32,size);
        let vx=b.x-a.x;let vy=b.y-a.y;
        let len=vx.abs().max(vy.abs())+0.414*vx.abs().min(vy.abs());
        if len<0.3*px || len>size.y*0.16 {continue;}
        let dir=ImVec2::new(vx/len,vy/len);
        let life=(s>>48) as f32/255.0;
        let rx=b.x-center.x;
        let ry=b.y-center.y;
        let d2=(rx*rx+ry*ry)/(radius*radius);
        let near=burst*(1.0-smooth((d2-0.15)/2.70));
        let veil_scale=1.0-0.73*near;
        let trim=1.0-0.32*near;
        if near>0.25 && i<316 {trimmed+=1;}
        if i>=172 {
            let low=i>=316;
            let seed=(i as u32).wrapping_mul(0x85ebca6b);
            let mix=((seed^(seed>>16))&255) as f32/255.0;
            let hot=smooth(life/0.13)*(1.0-smooth((life-0.51)/0.49));
            if hot<0.016 {continue;}
            let light=hot*(0.58+0.42*mix);
            let width=px*(if low {0.68+0.55*mix} else {0.88+1.18*mix})*(1.0-0.34*life);
            let size_long=(len*(0.33+0.34*mix)).clamp(px*1.4,px*11.0);
            let head=ImVec2::new(b.x-0.21*vx,b.y-0.21*vy);
            if low {
                // A short-lived cloud under the blade. Small off-axis chips
                // remain visible when the brighter spray leaves the target.
                lens(dl,head,dir,size_long*2.45,3.6*width,(255,182,117,(light*61.0) as u8));
                lens(dl,head,dir,size_long*1.26,width,(255,237,191,(light*213.0) as u8));
                lens(dl,a,dir,1.33*width,0.79*width,(255,255,231,(light*197.0) as u8));
                lower+=1;
            } else {
                // Feather the upper spray all the way through the tail.
                // Use several falloff radii, keeping one glint per path.
                let tip=ImVec2::new(b.x-0.91*vx,b.y-0.91*vy);
                let volume=light*(0.68+0.32*bloom);
                let r=width*(1.0+0.43*bloom)*trim;
                let end=smooth((age-0.262)/0.108);
                let face=if i%3==0 {1.34-0.25*end} else {0.95};
                soft(tip,dir,4.30*size_long+6.8*px,14.9*r,(255,207,151),volume*56.0*veil_scale);
                soft(tip,dir,3.38*size_long+3.3*px,8.08*r,(255,225,186),volume*96.0*veil_scale);
                soft(head,dir,2.17*size_long,5.35*r*face,(255,234,196),volume*195.0*(1.0-0.26*near));
                soft(b,dir,(1.02*size_long+px)*face,r*4.13*face,(255,248,222),volume*(226.0-40.0*end));
                // A small bright leading edge stays distinct within the
                // feathered tip, without restoring the old opaque chips.
                if near>0.08 {
                    soft(b,dir,(size_long+px)*0.83*face,r*2.98*face,
                        (255,252,227),near*volume*124.0);
                    if i%3!=1 {
                        chip27(b,dir,0.69*size_long+0.48*px,1.09*r*face,near*light*182.0);
                    }
                }
                diffused+=1;
                upper+=1;
            }
            continue;
        }
        let late=i>=47;
        let energy=0.72+((i*37)%43) as f32*0.011;
        let hot=energy*(1.0-smooth((life-0.46)/0.54));
        let w=px*(if late {1.76} else {1.92})*energy*(1.0-0.56*life);
        let off=px*((i*53)%19) as f32-8.5*px;
        let trail=if i%4==0 {1.25}else{0.86};
        let speck=ImVec2::new(a.x-off*dir.y-0.69*vx,a.y+off*dir.x-0.69*vy);
        let fade=energy*(1.0-smooth((life-0.59)/0.41));
        let upper_ray=late && b.y<center.y;
        let cool=if upper_ray {1.0-0.16*smooth((age-0.265)/0.110)} else {1.0};
        let chip=fade*cool;
        soft(speck,dir,(0.32*len+1.6*px)*trail,3.1*w,(255,235,202),chip*217.0);
        if late {
            let h=(i as u32).wrapping_mul(0x9e3779b9);
            let r=(h^(h>>16)).wrapping_mul(0x85ebca6b);
            let drift=0.18+0.48*((r>>5)&255) as f32/255.0;
            let dust=ImVec2::new(center.x+(a.x-center.x)*drift+0.4*off,center.y+(a.y-center.y)*drift+0.5*off);
            let tip=ImVec2::new(b.x+off*2.4*dir.y+0.46*vx,b.y-off*2.4*dir.x+0.46*vy);
            soft(dust,dir,3.9*w,4.25*w,(255,228,184),chip*201.0);
            soft(tip,dir,4.65*w,4.3*w,(255,241,210),chip*214.0);
            if i%3==0 {
                soft(a,dir,1.39*len+2.0*px,11.5*w,(255,222,173),fade*98.0*veil_scale);
            } else {
                let dot=ImVec2::new(b.x+off*dir.y,b.y-off*dir.x);
                soft(dot,dir,2.6*w,3.1*w,(255,247,223),chip*224.0);
            }
        }
        let head=ImVec2::new(a.x+0.78*vx,a.y+0.78*vy);
        let tail=ImVec2::new(a.x+0.44*vx,a.y+0.44*vy);
        let veil=bloom.max(residue*0.57);
        if upper_ray && veil>0.0 && len>1.4*px {
            let weight=veil*hot*veil_scale;
            let p=ImVec2::new(a.x-0.26*vx,a.y-0.26*vy);
            soft(p,dir,len*2.27,16.8*w,(255,217,159),weight*76.0);
            soft(p,dir,len*1.80,8.18*w,(255,233,192),weight*135.0);
            tails+=1;
        }
        soft(tail,dir,len*1.55+px,14.2*w*trim,(255,184,129),hot*86.0*veil_scale);
        soft(tail,dir,len*1.01+px,6.15*w*trim,(255,209,158),hot*205.0*(1.0-0.31*near));
        soft(head,dir,len*0.54+1.9*px,4.72*w*trim,(255,240,215),hot*cool*243.0);
        soft(b,dir,4.33*w,4.47*w*trim,(255,251,235),hot*cool*(203.0+38.0*near));
        veiled+=1;
        radiance23_drawn[6].fetch_add(1,Ordering::Relaxed);
        flash24_paint[if late {4}else{3}].fetch_add(1,Ordering::Relaxed);
    }
    if id!=0 {
        flash26_paint[4].fetch_add(diffused,Ordering::Relaxed);
        flash26_paint[5].fetch_add(veiled,Ordering::Relaxed);
    }
    if trimmed!=0 {flash27_paint[0].fetch_add(trimmed,Ordering::Relaxed);}
    // Projected late fragments. Their quiet, staggered arrival leaves
    // the white peak unchanged. Last update fades before contact expires.
    let shower=smooth((age-0.268)/0.071)*(1.0-smooth((age-0.443)/0.071));
    let mut weights29=[0u32;4];
    let overlap=smooth((age-0.304)/0.056);
    let mut count=[0u32;3];
    for (i,entry) in LAYERS[1001..1209].iter().enumerate() {
        let s=take32(entry,Ordering::Relaxed);
        if id==0 || s==0 || shower<0.02 {continue;}
        let p=point(s as u32,size);
        let q=point((s>>24) as u32,size);
        let v=ImVec2::new(q.x-p.x,q.y-p.y);
        let l=v.x.abs().max(v.y.abs())+0.414*v.x.abs().min(v.y.abs());
        if l<0.24*px||l>0.087*size.y {continue;}
        let d=ImVec2::new(v.x/l,v.y/l);
        let age_life=(s>>48) as f32/255.0;
        let seed=((i+381) as u32).wrapping_mul(0x85ebca6b);
        let rand=seed^(seed>>16);
        let e=(rand&1023) as f32/1023.0;
        let tail=((rand>>12)&255) as f32/255.0;
        let life=smooth(age_life/0.155)*(1.0-smooth((age_life-0.725)/0.275));
        // Stagger the old small lateral trails under the larger falling pieces.
        let shade=if i<120 {1.0-smooth((age-0.291)/0.050)*(0.46-0.12*tail)*(1.0-0.72*smooth((age-0.373)/0.069))} else {1.0};
        let a=shower*life*(0.80+0.20*e)*shade;
        if i<120 {weights29[3]+=(a*256.0+0.5) as u32;}
        if a<0.052 {continue;}
        let zone=if i<120 {0} else if i<172 {1} else {2};
        let hue=if zone==2 {(255,197,158)}else{(255,208,149)};
        let r=px*(0.77+0.89*e)*(1.0-0.25*age_life);
        let w=r*[1.10,0.72,0.93][zone];
        let trim=if zone==0 {1.0-(0.31+tune32(SIDE_TRIM32)*0.35)*broken31} else {1.0};
        let coast32=smooth((age-0.409)/0.056)*(1.0-smooth((age-0.474)/0.031));
        let a=if zone==0 {a*(1.0+0.64*tune32(SIDE_EMISSION32)*coast32*e)}else{a};
        let span=(l*(0.36+0.38*tail)+0.91*w).clamp(px*1.25,px*8.4)*trim;
        let middle=ImVec2::new(q.x-0.41*trim*v.x,q.y-0.41*trim*v.y);
        soft(middle,d,span*2.55,6.7*w,hue,a*86.0*trim);
        soft(middle,d,span*1.71,3.98*w,(255,238,202),a*238.0);
        soft(q,d,span*0.92+0.4*px,3.11*w,(255,250,230),a*238.0);
        let glint=(0.76+0.24*tail)*a;
        let along=span*(if zone==2 {1.12} else {0.87});
        chip27(q,d,along,1.02*w,glint*246.0);
        // Keep isolated glints in the lateral fan when the larger faces
        // start turning away, then leave the old terminal fade untouched.
        if zone==0 && i%3!=0 {
            let twinkle=smooth((age-0.334)/0.031)*(1.0-smooth((age-0.366)/0.064))*life;
            if twinkle>0.04 {
                soft(q,d,span*1.15,3.07*w,(255,234,196),twinkle*146.0);
                chip27(q,d,along*1.06,1.28*w,twinkle*231.0);
                profile30[3]+=1;
            }
        }
        if zone!=2 && i%3==0 {
            let side=if i%2==0 {1.0}else{-1.0};
            let dist=side*px*(3.0+12.0*tail)*age_life;
            let dust=ImVec2::new(p.x-d.y*dist-v.x*0.74,p.y+d.x*dist-v.y*0.74);
            soft(dust,d,span*0.93,3.1*w,(255,226,187),glint*151.0);
            chip27(dust,d,along*0.48,0.68*w,glint*224.0);
        }
        count[zone]+=1;
    }
    let total=count[0]+count[1]+count[2];
    if total>0 {
        for (z,n) in count.into_iter().enumerate(){flash27_paint[z+1].fetch_add(n,Ordering::Relaxed);}
        let bin=((age*30.0+0.5) as usize).saturating_sub(8).min(7);
        flash27_paint[4+bin].fetch_add(total,Ordering::Relaxed);
    }
    // Compact below-cut shower and two bands of broken light. Use a
    // narrow ember UV crop for the faces, on the existing texture batch.
    let facet=|p:ImVec2,d:ImVec2,l:f32,w:f32,a:f32| {
        if a<1.0 {return;}
        let at=|x:f32,y:f32|ImVec2::new(p.x+d.x*x-d.y*y,p.y+d.y*x+d.x*y);
        let uv=|x:f32,y:f32|ImVec2::new(x/512.0,y/256.0);
        unsafe{ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id},
            at(-l,-w*0.25),at(0.33*l,-w),at(l,w*0.21),at(-l*0.28,w),
            uv(50.5,21.5),uv(57.5,21.5),uv(57.5,34.5),uv(50.5,34.5),
            color(255,246,221,a as u8));}
    };
    let dust_win=smooth((age-0.146)/0.069)*(1.0-smooth((age-0.330)/0.126));
    let plate_win=smooth((age-0.164)/0.080)*(1.0-smooth((age-0.347)/0.133));
    let mut bands=[0u32;3];
    for (i,entry) in LAYERS[1209..1445].iter().enumerate() {
        let s=take32(entry,Ordering::Relaxed);
        if s==0||id==0 {continue;}
        let p=point(s as u32,size);
        let q=point((s>>24) as u32,size);
        let t=(s>>48) as f32/255.0;
        let v=ImVec2::new(q.x-p.x,q.y-p.y);
        let len=v.x.abs().max(v.y.abs())+0.414*v.x.abs().min(v.y.abs());
        if len<0.18*px||len>0.085*size.y {continue;}
        let dir=ImVec2::new(v.x/len,v.y/len);
        let zone=if i<148 {0} else if i<204 {1} else {2};
        let seed=(i as u32+92).wrapping_mul(0x9e3779b9);
        let rand=(seed^(seed>>16)).wrapping_mul(0x7feb352d);
        let scale=(rand&1023) as f32/1023.0;
        let phase=((rand>>10)&1023) as f32/1023.0;
        let hue=((rand>>20)&1023) as f32/1023.0;
        // Preserve motion and peak exposure. A few broad faces hold until
        // the end of their trajectory. No new particles or late relighting.
        let ordinary=(if zone==0 {dust_win} else {plate_win})*smooth(t/0.17)*(1.0-smooth((t-0.62)/0.38));
        let held=zone!=0 && (scale>0.81 || (zone==2 && scale>0.40 && phase<0.32));
        let strength=if zone==0 {
            ordinary
        } else if held {
            smooth((age-0.164)/0.080)*smooth(t/0.17)*(1.0-0.23*overlap)
                *(1.0-smooth((age-0.430)/0.060))*(1.0-smooth((t-0.849)/0.151))
        } else {
            ordinary*(1.0-overlap*(0.31+0.40*(1.0-scale)))
        };
        if zone!=0 {weights29[if held {2}else{1}]+=(strength*256.0+0.5) as u32;}
        if strength<0.055 {continue;}
        // Soft tails stop at the bright facet. Keep the space between sparks dark.
        if zone==0 {
            let fade=strength*(0.79+0.21*hue);
            let w=(0.69+0.60*scale)*px;
            let l=(1.08+1.49*phase)*px;
            let m=ImVec2::new(q.x-0.43*v.x,q.y-0.43*v.y);
            soft(m,dir,l+0.76*len,2.15*w,(255,206,145),fade*163.0);
            soft(q,dir,l*1.77,2.41*w,(255,241,210),fade*246.0);
            facet(q,dir,l,w,fade*255.0);
            if i%4!=0 {facet(q,dir,l*0.72,w*0.84,fade*238.0);}
            // Small secondaries stay in the local tangent frame of the moving trail.
            // Avoid a large, shared bloom across the cluster.
            if i%5!=0 {
                let strength=strength*(1.0-0.95*smooth((age-0.269-0.065*hue)/0.061));
                weights29[0]+=(strength*256.0+0.5) as u32;
                let gap=(if i%2==0 {1.0} else {-1.0})*(5.0+14.0*hue)*(0.46+0.95*t)*px;
                let back=(3.0+11.0*scale)*px;
                let dot=ImVec2::new(q.x-dir.y*gap-dir.x*back,q.y+dir.x*gap-dir.y*back);
                let d=ImVec2::new(dir.x-0.28*dir.y,dir.y+0.28*dir.x);
                soft(dot,d,2.52*l,2.55*w,(255,218,160),strength*202.0);
                facet(dot,d,l*0.82,w*0.99,strength*242.0);
                facet(dot,d,l*0.52,w*0.78,strength*238.0);
            }
        } else {
            // Independent tumble and lateral speed keep the far band from forming a ring.
            let cycle=phase+t*(0.67+0.81*hue);
            let frac=cycle-(cycle as u32) as f32;
            let face=smooth((2.0*frac-1.0).abs());
            let tilt=(0.44*hue-0.22)+(0.58*frac-0.29)*(if i%2==0 {1.0}else{-1.0});
            let tilt=tilt*(1.0-(2.0*frac-1.0).abs());
            let d=ImVec2::new(dir.x-dir.y*tilt,dir.y+dir.x*tilt);
            let fade=strength*(0.71+0.29*face);
            // Keep the same trajectories. Make the face easier to read
            // once clear of the impact, with less of a long luminous tail.
            let outside=smooth(((q.x-center.x).abs().max((q.y-center.y).abs())/radius-0.97)/0.59)
                *smooth((age-0.29)/0.072);
            let lift=if held {outside*(0.68+0.32*face)*(0.52+0.48*smooth((age-0.410)/0.048))} else {0.0};
            let brake=tune32(OUTER_TRIM32)*outside*smooth((age-0.32)/0.072);
            let trim=(1.0-outside*(0.28+0.20*broken31))*(1.0-0.64*brake);
            // Rebalance intermediate smears into discrete bright faces on the same path.
            let disperse=smooth((age-0.393)/0.054)*(1.0-smooth((age-0.467)/0.035));
            let fade=fade*(1.0-0.39*brake*(1.0-disperse));
            let w=px*(1.45+1.52*scale)*(0.71+0.48*face)*(1.0+0.20*lift);
            let l=px*(3.26+3.92*scale)*(1.0-0.51*brake)*(if zone==1 {1.0}else{0.84})*(1.0-outside*(0.10+0.16*broken31));
            let trail=ImVec2::new(q.x-0.45*trim*v.x,q.y-0.45*trim*v.y);
            soft(trail,dir,len*1.09*trim+l,2.92*w,(255,202,139),fade*140.0*trim);
            soft(q,d,l*1.77,2.42*w,(255,224,176),fade*215.0);
            facet(q,d,l,w,fade*219.0);
            facet(q,d,l*0.88,w*0.81,fade*186.0);
            if lift>0.10 {
                facet(q,d,l*0.70,w*0.65,fade*lift*172.0);
                profile31[2]+=1;
                let k=tune32(OUTER_FACET32)*outside*(0.72+0.28*face);
                let kept=tune32(TAIL_HOLD32)*disperse*smooth(strength*4.0);
                let d=ImVec2::new(dir.x+dir.y*(phase-0.5)*0.83,dir.y-dir.x*(phase-0.5)*0.83);
                facet32(dl,q,d,l*0.92,w*0.90,k*(fade*0.57+kept*0.83));
                if phase>0.42 && kept>0.035 {
                    let u=px*(5.0+phase*19.0);
                    let pp=ImVec2::new(q.x-dir.y*u-v.x*0.64,q.y+dir.x*u-v.y*0.64);
                    facet32(dl,pp,dir,l*0.54,w*0.48,k*kept);
                }
            }
        }
        bands[zone]+=1;
    }
    let slot29=(age*30.0+0.5) as usize;
    if (8..16).contains(&slot29) {
        let idx=slot29-8;
        for (j,n) in profile31.into_iter().enumerate(){
            if n!=0 {flash31_paint[8*j+idx].fetch_add(n,Ordering::Relaxed);}
        }
        for (i,w) in weights29.iter().enumerate() {
            flash29_paint[i*8+idx].fetch_add(*w,Ordering::Relaxed);
        }
        flash29_paint[32+idx].fetch_add((msg>>48) as u32,Ordering::Relaxed);
        for (j,n) in profile30.into_iter().enumerate(){
            if n!=0 {flash30_paint[8*j+idx].fetch_add(n,Ordering::Relaxed);}
        }
    }
    for (i,n) in bands.into_iter().enumerate() {
        if n==0 {continue;}
        flash28_paint[i].fetch_add(n,Ordering::Relaxed);
        let bin=((age*30.0+0.5) as usize).saturating_sub(5).min(9);
        flash28_paint[3+i*10+bin].fetch_add(n,Ordering::Relaxed);
    }
    for (j,n) in [upper,lower,tails].into_iter().enumerate() {
        if n>0 {flash25_paint[j+1].fetch_add(n,Ordering::Relaxed);}
    }
}

// Six real poses projected by one camera. The strip follows the swept edge.
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static after115:[Word;4]=[const {Word::new(0)};4];
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static fx33_paint:[Word;16]=[const {Word::new(0)};16];
#[cfg(ml_recomp_runtime)]
const BLADE33:[f32;10]=[1.0;10];
#[cfg(ml_recomp_runtime)]
fn tune33(i:usize)->f32{BLADE33[i]}
#[cfg(ml_recomp_runtime)]
struct Rail281 { fork:bool, slot:u32, points:[ImVec2;9], widths:[f32;9] }
#[cfg(ml_recomp_runtime)]
fn draw_shared33(dl:&DrawList,size:ImVec2,scale:f32,rail:&Option<Rail281>){
    use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
    let header=take32(&LAYERS[1445],Ordering::Acquire);
    if header==0{return;}
    let _event=take32(&LAYERS[1452],Ordering::Relaxed);
    let style=take32(&LAYERS[1453],Ordering::Relaxed);
    let supplemental=take32(&LAYERS[1454],Ordering::Relaxed);
    let source=(header&0xffffff) as usize;
    if ((header>>24)&0xffffff)==109 {fx33_paint[2].fetch_add(1,Ordering::Relaxed);}
    let mode=((style>>24)&0xffffff) as usize;
    let edge_only=mode==6||mode==7||mode==11;
    let finish=mode==10;
    let focus=mode>=6&&mode<=9;
    let bits:[u64;6]=core::array::from_fn(|i|take32(&LAYERS[1446+i],Ordering::Relaxed));
    let c=(header>>48) as usize;
    if !(1..=3).contains(&c)||bits[0]==0{return;}
    let (r,g,b,lifetime,glow)=match c{
        _ if mode==11=>(226,230,255,94.0,0.76),
        _ if finish=>(255,128,72,179.0,1.15),
        _ if source==904=>(255,90,52,139.0,1.01),
        _ if source==918=>(255,55,36,145.0,1.03),
        _ if focus=>(255,171,122,106.0,0.98),
        2=>(255,74,43,137.0,1.08),
        3=>(255,158,125,154.0,1.02),
        _=>(186,220,255,134.0,0.90),
    };
    let power=smooth((style>>48) as f32/78.0)*glow*tune33(c-1);
    let fade_ms=(lifetime*tune33(c+2)*if edge_only{1.19}else{1.24}).min(198.0);
    if power<0.004||fade_ms<1.0{return;}
    let id=ARC14_TEXTURE.load(Ordering::Acquire);
    let dry=STEEL296_TEXTURE.load(Ordering::Acquire);
    let mix=|a:ImVec2,b:ImVec2,t:f32|ImVec2::new(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t);
    let len=|a:ImVec2,b:ImVec2|{
        let x=(a.x-b.x).abs();let y=(a.y-b.y).abs();
        let m=x.max(y)+0.414*x.min(y)+0.0001;
        (m+(x*x+y*y)/m)*0.5
    };
    let px=(size.y/900.0).max(scale*0.64);
    let uv=|x,y|ImVec2::new(x,y);
    let mut a=point(bits[0] as u32,size);
    let mut t=point((bits[0]>>24) as u32,size);
    let length=len(a,t);
    if length<6.0*px||length>size.y*0.85{return;}
    let axis=ImVec2::new((t.x-a.x)/length,(t.y-a.y)/length);
    if mode==15 && source==550 && ((header>>24)&0xffffff)!=109 && rail.as_ref().map_or(false,|r|r.fork){return;}
    let sweep230=mode==15 && source==550 && ((header>>24)&0xffffff)==109;
    if sweep230 {fx33_paint[3].fetch_add(1,Ordering::Relaxed);}
    if sweep230 || (mode==15 && source==550) {
        // Use only this frame's projected grip and tip, no retained screen location.
        let gain=((style&0xffffff) as f32*0.001).min(1.0)*smooth(length/(64.0*px))*if sweep230{1.0}else{0.56};
        let width=(length*0.055).clamp(3.1*px,13.2*px);
        let width=if sweep230 {width*1.32}else{width*0.76};
        let span=1.0;
        let end=mix(a,t,span);
        let center=mix(a,t,0.5);
        let m=if bits[1]&0xffffff!=0{point(bits[1] as u32,size)}else{center};
        let bend=((m.y-center.y)*axis.x-(m.x-center.x)*axis.y).clamp(-length*0.119,length*0.119);
        let normal=ImVec2::new(-axis.y,axis.x);
        let mesh=rail.as_ref().filter(|r|r.slot==((header>>24)&0xffffff) as u32 && len(t,r.points[8])<2.0*px);
        let segment=|u:f32|{let f=1.28+6.72*u.clamp(0.0,1.0);let i=(f as usize).min(7);(i,f-i as f32)};
        let path=|u:f32|{
            if let Some(r)=mesh {
                let (i,f)=segment(u);
                return mix(r.points[i],r.points[i+1],f);
            }
            let base=mix(a,end,u);
            let curve=4.0*u*(1.0-u)*bend;
            ImVec2::new(base.x+curve*normal.x,base.y+curve*normal.y)
        };
        for (w,r,g,b,opacity) in [(3.65,255,108,48,21.0),(2.42,255,145,75,40.0),
            (1.49,255,149,78,79.0),(0.91,255,176,110,131.0),
            (0.56,255,220,174,192.0),(0.30,255,250,235,241.0)]{
            let border=|u:f32,k:f32|{
                let c=path(u);
                let local=if let Some(r)=mesh {
                    let (i,f)=segment(u);
                    let extent=r.widths[i]+f*(r.widths[i+1]-r.widths[i]);
                    width.min((extent*1.12).max(1.5*px))
                }else{width};
                let v=k*local*w*(0.24+0.76*smooth(u*5.0)*smooth((1.0-u)*6.0));
                ImVec2::new(c.x+normal.x*v,c.y+normal.y*v)
            };
            for i in 0..10{
                let x=i as f32*0.1;let y=x+0.1;
                let poly=[border(x,-1.0),border(y,-1.0),border(y,1.0),border(x,1.0)];
                crate::fill_overlay_polygon(dl,&poly,color(r,g,b,(opacity*gain)as u8));
            }
        }
        if sweep230 {
            let ms=(bits[1]>>48)as f32;
            let hits=((bits[1]>>24)&0xffffff)as usize;
            let energy=((style&0xffffff)as f32*0.001).min(1.0);
            fx33_paint[5].fetch_add(1,Ordering::Relaxed);
            if hits>0 {
                fx33_paint[4].fetch_add(1,Ordering::Relaxed);
                for j in 0usize..6 {
                    let pair=take32(&LAYERS[1471+j],Ordering::Relaxed);
                    let loc=(pair&0xffffff)as u32;
                    let dt=ms-((pair>>24)&0xffffff)as f32;
                    if loc==0 || dt<0.0 || dt>516.0 {continue;}
                    let origin=point(loc,size);
                    let unit=px*(length/(px*210.0)).clamp(0.65,1.15);
                    let flash=energy*smooth(1.0-dt/115.0);
                    lens(dl,origin,axis,unit*61.0,unit*34.0,(255,187,105,(flash*139.0)as u8));
                    lens(dl,origin,axis,unit*27.0,unit*11.0,(255,246,203,(flash*224.0)as u8));
                    for i in 0usize..(if j==5 {162}else{104}) {
                        let s=(i*1877+j*3637+173)%8111;
                        let t=dt/(226.0+(s*41%289)as f32);
                        if t>=1.0 {continue;}
                        let x=((s*73%211)as f32-105.0)/105.0;
                        let y=((s*139%233)as f32-141.0)/129.0;
                        let far=i%5<3;
                        let spread=if far {170.0+(s*79%325)as f32}else{49.0+(s*79%218)as f32};
                        let r=unit*spread*t*(1.95-0.95*t);
                        let ray=ImVec2::new(x,y+0.21*t);
                        let p=ImVec2::new(origin.x+x*r,origin.y+y*r+unit*37.0*t*t);
                        let k=energy*smooth((1.0-t)*1.64);
                        let w=unit*(if far {0.74}else{0.94}+0.16*(s%8)as f32);
                        let l=w*(2.3+(1.0-t)*(s%11)as f32);
                        lens(dl,p,ray,l*1.45,w*3.1,(255,191,114,(k*131.0)as u8));
                        streak(dl,p,ray,l,w,0.16,(255,231,155,(k*254.0)as u8));
                        lens(dl,p,ray,w*1.4,w,(255,255,237,(k*249.0)as u8));
                    }
                }
                let blaze=if hits>=6 {1.0}else{0.0};
                let u=((ms-40.0)/580.0).clamp(0.0,1.0);
                let horizontal=if axis.x<0.0 {-1.0}else{1.0};
                let tilt=0.19+0.16*u;
                let d=ImVec2::new(0.96*horizontal,-tilt*horizontal);
                let center=path(0.72);
                let pulse=0.92+0.08*(1.0-((ms%67.0)/67.0));
                let rise=smooth((ms-405.0)/218.0);
                let heat=energy*pulse*(1.0+rise*0.18);
                let reach=(length*0.79).clamp(px*162.0,px*240.0)*(1.0+0.11*rise+0.33*blaze);
                // A bank of overlapping light samples softens both ends of the slash.
                for j in 0..15 {
                    let v=(j as f32-7.0)/7.0;
                    let k=heat*(1.0-v*v*0.81);
                    let o=v*0.84*reach;
                    let p=ImVec2::new(center.x+d.x*o,center.y+d.y*o);
                    let w=px*(1.0+0.32*rise+0.27*blaze);
                    for (span,h,g,b,alpha) in [(0.45,61.0,191,153,12.0),(0.36,37.0,205,168,21.0),
                        (0.31,22.0,219,187,38.0),(0.25,12.0,234,216,77.0),(0.21,6.2,247,234,152.0)] {
                        lens(dl,p,d,span*reach,h*w,(255,g,b,(alpha*k)as u8));
                    }
                }
                for i in 0usize..117 {
                    let life=175.0+((i*19)%120)as f32;
                    let t=((ms+(i*83%301)as f32)%life)/life;
                    let s=i*37+13+(((ms+(i*83%301)as f32)/life)as usize)*151;
                    let dx=(s*17%181)as f32/90.0-1.0;
                    let dy=(s*59%191)as f32/95.0-1.10;
                    let ray=ImVec2::new(dx,dy);
                    let r=px*t*(2.0-t)*(124.0+(s%53)as f32*4.1+rise*29.0+blaze*115.0);
                    let a=((s%61)as f32/60.0-0.5)*reach;
                    let p=ImVec2::new(center.x+dx*r+d.x*a,center.y+dy*r+d.y*a+px*t*t*15.0);
                    let k=energy*smooth(t*8.0)*smooth((1.0-t)*1.8);
                    let w=px*(0.95+(s%7)as f32*0.25);
                    let l=w*(1.65+(1.0-t)*(s%7)as f32);
                    lens(dl,p,ray,l*1.7,w*3.4,(255,206,154,(121.0*k)as u8));
                    lens(dl,p,ray,l,w,(255,250,224,(252.0*k)as u8));
                    lens(dl,p,ray,w*2.2,w*1.3,(255,255,237,(249.0*k)as u8));
                }
            }
            let mut last=(a,t);
            for j in 2..6 {
                let old=bits[j];
                if old&0xffffff==0 || (old>>24)&0xffffff==0 {break;}
                let h=point(old as u32,size);
                let tip=point((old>>24)as u32,size);
                let fade=energy*(1.0-(old>>48)as f32/168.0).max(0.0);
                if len(tip,last.1)>size.y*0.56 || len(h,last.0)>size.y*0.28 {break;}
                for (u,v,red,green,blue,k) in [(0.12,0.60,255,119,38,24.0),(0.60,0.89,255,163,68,64.0),(0.89,1.0,255,223,155,112.0)] {
                    let p=mix(last.0,last.1,u);let q=mix(last.0,last.1,v);
                    let r=mix(h,tip,v);let s=mix(h,tip,u);
                    let col=color(red,green,blue,(k*fade)as u8);
                    crate::fill_overlay_polygon(dl,&[p,q,r],col);
                    crate::fill_overlay_polygon(dl,&[p,r,s],col);
                }
                last=(h,tip);
            }
            if hits>0 {
                let fin=if hits>=6 {1.0}else{0.0};
                let peak=energy*(1.0+fin*0.46);
                let contact=path(0.68);
                lens(dl,contact,axis,length*0.71,px*38.0,(255,181,122,(64.0*peak)as u8));
                lens(dl,contact,axis,length*0.53,px*15.0,(255,221,168,(102.0*peak)as u8));
                lens(dl,contact,axis,length*0.40,px*4.8,(255,255,235,(212.0*peak)as u8));
                for i in 0usize..91 {
                    let life=154.0+((i*37)%161)as f32;
                    let age=ms+(i*79%283)as f32;
                    let u=(age%life)/life;
                    let n=i*97+(age/life)as usize*31;
                    let vx=((n*41%199)as f32-99.0)*0.0101;
                    let vy=((n*67%193)as f32-106.0)*0.0103;
                    let dir=ImVec2::new(vx,vy);
                    let p=path(0.36+(n%61)as f32*0.01);
                    let dist=(0.25+(n*19%85)as f32*0.01)*px*(219.0+fin*107.0)*u*(1.6-u*0.6);
                    let spot=ImVec2::new(p.x+vx*dist,p.y+vy*dist+px*18.0*u*u);
                    let k=peak*smooth(u*7.0)*smooth((1.0-u)*1.7);
                    let w=px*(0.75+(n%8)as f32*0.18);
                    let l=w*(2.0+((n*13)%7)as f32*(1.0-u));
                    lens(dl,spot,dir,l*1.85,w*3.6,(255,192,130,(106.0*k)as u8));
                    streak(dl,spot,dir,l,w,0.18,(255,247,212,(250.0*k)as u8));
                    lens(dl,spot,dir,w*1.6,w,(255,255,241,(235.0*k)as u8));
                }
            }
            return;
        }
        let tick=(bits[1]>>48)as usize;
        for i in 0usize..29 {
            let life=11+(i*7)%13;
            let h=tick+i*31;
            let u=(h%life)as f32/life as f32;
            let seed=i*47+(h/life)*17;
            let side=if seed&1==0{1.0}else{-1.0};
            let along=0.1+(seed%89)as f32*0.009;
            let c=path(along);
            let d=side*width*(0.65+u*(1.65+(seed%7)as f32*0.60));
            let pos=ImVec2::new(c.x+d*normal.x-u*width*axis.x,c.y+d*normal.y-u*width*(1.0+u));
            let light=smooth(u*4.0)*smooth((1.0-u)*1.6)*gain;
            let size=px*(1.19+(seed%5)as f32*0.42);
            lens(dl,pos,axis,size*2.55,size*1.67,(182,62,18,(154.0*light)as u8));
            lens(dl,pos,axis,size*3.6,size*2.2,(255,130,52,(64.0*light)as u8));
            lens(dl,pos,axis,size*1.84,size,(255,248,206,(342.0*light)as u8));
        }
        return;
    }
    let core=mix(a,t,0.55);
    let mut spans=0;
    let mut age=0.0;
    // Keep the current endpoint exact. Limit the kink on the historical
    // section when the tip changes direction by a large angle in one tick.
    let relax=|i:usize|{
        let here=point((bits[i]>>24) as u32,size);
        if i==0||i==5||bits[i+1]==0{return here;}
        let before=point((bits[i-1]>>24) as u32,size);
        let after=point((bits[i+1]>>24) as u32,size);
        let midpoint=mix(before,after,0.5);
        let residual=len(midpoint,here);
        if residual>size.y*0.39{return here;}
        mix(here,midpoint,(tune33(9)*0.35*smooth(residual/(23.0*px))).min(30.0*px/residual))
    };
    // FX43: edge energy follows the projected blade. No contact sparks on whiff.
    let crimson43=matches!(source,901|906|907|918|920|921|930);
    let spirit43=matches!(source,902|903|910|911|912|917|922|923|924|925);
    let paired43=crimson43||spirit43;
    let tip43=t;
    let root43=a;
    let part43=(_event>>24)&0xffffff;
    let strong43=matches!((source,part43),(907,3)|(902,3)|(930,_)|(917,_));
    let hue43=if crimson43{(255,84,53)}else{(255,162,103)};
    let mut end39=0usize;
    let (mut ba,mut bt,mut before)=(a,t,0.0);
    for i in 1..bits.len(){
        let data=bits[i];
        let dt=(data>>48)as f32;
        if data==0||dt<=before||dt>fade_ms+24.0{break;}
        let h=point(data as u32,size);let q=relax(i);
        let z=len(h,q);
        if z<5.0*px||z>size.y*0.85||len(ba,h)>size.y*0.24||
            len(bt,q)>size.y*0.55||(bt.x-ba.x)*(q.x-h.x)+(bt.y-ba.y)*(q.y-h.y)< -0.35*len(ba,bt)*z{break;}
        ba=h;bt=q;before=dt;end39=i;
    }
    if mode==11{
        let dir=ImVec2::new((t.x-a.x)/length,(t.y-a.y)/length);
        let mid=mix(a,t,0.68);
        lens(dl,mid,dir,0.34*length,3.1*px,(223,227,255,(58.0*power)as u8));
        lens(dl,mid,dir,0.33*length,1.04*px,(255,246,228,(188.0*power)as u8));
    }
    let speed43=if paired43&&end39>0{
        let q=relax(1);
        let ms=((bits[1]>>48)as f32).max(12.0);
        smooth((len(t,q)/px*33.33/ms-3.0)/78.0)
    }else{0.0};
    let drive43=power*(0.26+0.74*speed43)*if strong43{1.12}else{1.0};
    let mut prev=t;
    for (j,data) in bits[1..].iter().copied().take(end39).enumerate(){
        if data==0{break;}
        let dt=(data>>48) as f32;
        if dt>fade_ms+24.0||dt<=age{break;}
        let h=point(data as u32,size);
        let q=relax(j+1);
        let z=len(h,q);
        let sweep=len(t,q);
        if z<5.0*px||z>size.y*0.85||len(a,h)>size.y*0.24||
            sweep>size.y*0.55||(t.x-a.x)*(q.x-h.x)+(t.y-a.y)*(q.y-h.y)< -0.35*len(a,t)*z{break;}
        let motion=smooth(sweep/(11.0*px));
        let damper=1.0-0.52*smooth((dt-55.0)/100.0);
        if id!=0&&motion*power>0.01{
            // Interpolate the actual recorded tip curve. Limit tangents near turns
            // and correct radial shrinkage between samples during a rapid rotation.
            let l0=len(a,t);
            let next=if j+2<=end39{
                relax(j+2)
            }else{mix(t,q,2.0)};
            let pre=if j==0{mix(q,t,2.0)}else{prev};
            let tangent=|start:ImVec2,end:ImVec2|{
                let gain=(sweep*1.14/len(start,end)).min(0.60);
                ImVec2::new((end.x-start.x)*gain,(end.y-start.y)*gain)
            };
            let left=tangent(pre,q);let right=tangent(t,next);
            let sample=|u:f32|{
                let base=mix(a,h,u);
                let p=mix(t,q,smooth(u));
                let l=u*(1.0-u)*(1.0-u);
                let rr=u*u*(1.0-u);
                let tip=ImVec2::new(p.x+l*left.x-rr*right.x,p.y+l*left.y-rr*right.y);
                let rat=(l0+(z-l0)*u)/len(base,tip);
                (base,mix(base,tip,1.0+(rat.clamp(0.80,1.23)-1.0)*(u*(1.0-u)*0.72)))
            };
            let slices=if sweep>160.0*px{16}else if sweep>70.0*px{10}else if sweep>28.0*px{6}else{4};
            let mut u0=a;let mut u1=t;let mut w0=age/fade_ms;
            for m in 1..=slices{
                let alpha=m as f32/slices as f32;
                let (v0,v1)=sample(alpha);
                let w1=(age+(dt-age)*alpha)/fade_ms;
                let k=power*motion*damper*smooth(1.0-(w0+w1)*0.5);
                let last=j+1==end39;
                let sub=alpha-0.5/slices as f32;
                let fade=if last{1.0-smooth(sub)}else{1.0};
                let k=k*fade;
                if k<0.006{break;}
                let strip=|lo:f32,hi:f32,tail:f32,col:u32,rim:bool|{
                    let (x,y,c,d)=if rim{
                        (uv(0.92-0.74*w0,0.0),uv(0.92-0.74*w0,1.0),
                         uv(0.92-0.74*w1,1.0),uv(0.92-0.74*w1,0.0))
                    }else{
                        (uv(0.0,0.50+0.41*w0),uv(1.0,0.50+0.41*w0),
                         uv(1.0,0.50+0.41*w1),uv(0.0,0.50+0.41*w1))
                    };
                    unsafe{ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id},
                        mix(u0,u1,lo+tail*w0),mix(u0,u1,hi),mix(v0,v1,hi),mix(v0,v1,lo+tail*w1),x,y,c,d,col)}
                };
                if mode==11{
                    strip(0.25,1.0,0.48,color(202,214,255,(45.0*k)as u8),false);
                    strip(0.68,1.01,0.21,color(255,239,228,(75.0*k)as u8),true);
                    strip(0.925,0.996,0.015,color(255,251,244,(198.0*k)as u8),true);
                }
                if !edge_only && !finish && dry!=0 {
                    // Brush breakup follows radius and trail age, never screen pixels.
                    let brush_uv=|x:f32,w:f32|uv(x,(96.5+30.0*w.clamp(0.0,1.0))/128.0);
                    unsafe{ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:dry},
                        mix(u0,u1,0.28),u1,v1,mix(v0,v1,0.28),
                        brush_uv(0.0,w0),brush_uv(1.0,w0),brush_uv(1.0,w1),brush_uv(0.0,w1),
                        color(r,g,b,(95.0*k)as u8))}
                }
                if !edge_only{
                    let k=k*if finish||dry==0{1.0}else{0.50};
                    strip(if finish{0.10}else{0.21},1.015,0.43,color(r,g,b,((if finish{65.0}else{40.0})*k) as u8),false);
                    strip(0.47,1.01,0.26,color(r,g,b,(48.0*k) as u8),true);
                    strip(0.71,1.025,0.16,color(255,163,108,(103.0*k) as u8),true);
                }
                if focus{
                    let mid=if mode==7||mode==9{0.71}else{0.80};
                    strip(mid-0.055,mid+0.055,0.02,color(255,136,90,(112.0*k*tune33(8))as u8),true);
                }
                if finish{
                    strip(0.69,0.80,0.02,color(255,134,65,(93.0*k)as u8),true);
                    strip(0.81,1.13,0.01,color(255,151,66,(120.0*k)as u8),true);
                }
                let k=k*if finish||edge_only{1.0}else{0.72};
                if mode!=11{strip(0.86,1.065,0.00,color(255,217,167,(129.0*k) as u8),true);}
                strip(0.952,0.99,0.00,color(255,247,222,(175.0*k) as u8),true);
                // Shared edge positions join adjacent cells exactly, including at pose boundaries.
                if w0<1.0{
                    let band=|radius:f32,half:f32,tint:u32|{
                        let pair=|base:ImVec2,tip:ImVec2,w:f32|{
                            let w=w.min(1.0);
                            let m=radius-0.022*w*w;
                            let d=(half*px/len(base,tip)).min(0.19)*(1.0-w*w)*(1.0-0.28*w);
                            (mix(base,tip,m-d),mix(base,tip,m+d))
                        };
                        let (p,q)=pair(u0,u1,w0);let (r,s)=pair(v0,v1,w1);
                        let cross=|a:ImVec2,b:ImVec2,c:ImVec2|(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
                        let det=cross(p,q,s);
                        if det*cross(p,s,r)<0.0{return;}
                        let shape=if det>0.0{[p,q,s,r]}else{[r,s,q,p]};
                        crate::fill_overlay_polygon(dl,&shape,tint);
                    };
                    let glow=k.min(1.0)*if mode==11{0.27}else if edge_only{0.76}else if finish{1.0}else{0.65};
                    if paired43{
                        // Faint inner brush and narrow hot edge. Both use the actual blade spans.
                        let v=k*(0.36+0.64*smooth(sweep/(44.0*px)));
                        let line=if crimson43{0.745}else{0.823};
                        band(line,9.5,color(hue43.0,hue43.1,hue43.2,(34.0*v)as u8));
                        band(line,1.15,color(255,196,120,(66.0*v)as u8));
                        band(0.927,14.0,color(hue43.0,hue43.1,hue43.2,(43.0*v)as u8));
                    }
                    band(0.967,34.0,color(255,151,92,(6.0*glow)as u8));
                    band(0.967,25.0,color(255,173,106,(11.0*glow)as u8));
                    band(0.967,18.0,color(255,187,122,(18.0*glow)as u8));
                    band(0.967,12.0,color(255,199,143,(29.0*glow)as u8));
                    band(0.967,8.0,color(255,211,163,(43.0*glow)as u8));
                    band(0.967,5.0,color(255,225,185,(58.0*glow)as u8));
                    band(0.967,2.8,color(255,237,208,(86.0*glow)as u8));
                    band(0.967,1.15,color(255,250,234,(147.0*glow)as u8));
                }
                u0=v0;u1=v1;w0=w1;
            }
            spans+=1;
        }
        age=dt;prev=t;a=h;t=q;
    }
    if source==904&&supplemental!=0{
        let idx=(supplemental>>60)as usize;
        let age=((supplemental>>48)&4095)as f32;
        let p=point(supplemental as u32,size);
        let q=point((supplemental>>24)as u32,size);
        let l=len(p,q);
        let last=idx==3;
        let phase=age/if last{165.0}else{111.0};
        let gain=power*smooth(1.0-phase)*tune33(6);
        // 005 has no provider joint. Project the independent position
        // and orientation sampled once at its own key. No contact implied.
        if (1..=3).contains(&idx)&&gain>0.001&&l>7.0*px&&l<size.y*0.85{
            let e=ImVec2::new((q.x-p.x)/l,(q.y-p.y)/l);
            let normal=ImVec2::new(-e.y,e.x);
            let pos=|along:f32,side:f32|ImVec2::new(p.x+l*(e.x*along+normal.x*side),p.y+l*(e.y*along+normal.y*side));
            let noise=|n:usize|(((n*317+idx*73)%101)as f32-50.0)*0.02;
            let side=if idx==2{-1.0}else{1.0};
            for band in 0..(if last{3}else{2}){
                let mut left=pos(0.26+band as f32*0.065,0.0);
                for z in 1..=7{
                    let t=z as f32/7.0;
                    let n=noise(z+band*9);
                    let right=pos(0.26+0.79*t+phase*0.11,side*t*(1.0-t)*(n*0.18+(band as f32-0.6)*(0.31+phase*0.24)));
                    let ll=len(left,right);
                    let v=ImVec2::new((right.x-left.x)/ll,(right.y-left.y)/ll);
                    let mid=mix(left,right,0.5);
                    let k=gain*(1.0-0.22*band as f32);
                    streak(dl,mid,v,ll*0.77,3.7*px,0.0,(255,80,32,(67.0*k)as u8));
                    streak(dl,mid,v,ll*0.64,0.98*px,0.0,(255,227,162,(157.0*k)as u8));
                    left=right;
                }
            }
            for i in 0..(if last{18}else{10}){
                let n=noise(i*2+4);let h=noise(i*7+9);
                let f=0.33+0.60*(i as f32/(if last{18.0}else{10.0}));
                let at=pos(f+phase*(0.15+0.15*n),side*(0.07+phase*0.32)*h);
                let v=ImVec2::new(e.x*0.68+normal.x*h*side,e.y*0.68+normal.y*h*side);
                let s=gain*tune33(7)*(0.72+0.27*n);
                streak(dl,at,v,(4.8+n*2.8)*px,1.5*px,0.1,(255,93,38,(152.0*s)as u8));
                streak(dl,at,v,(3.1+n*2.2)*px,0.75*px,0.1,(255,237,188,(238.0*s)as u8));
            }
            fx33_paint[5+idx].fetch_add(1,Ordering::Relaxed);
        }
    }
    let width=(length*0.042).clamp(2.6*px,9.5*px);
    if paired43{
        let left=(style>>48)as f32;
        let duration=match source{918=>196.0,_ if crimson43=>171.0,_=>211.0};
        let phase=smooth(1.0-left/duration);
        let peak=mix(root43,tip43,0.46+phase*0.46);
        for i in 0..5{
            let u=i as f32*0.25;
            let at=mix(core,peak,u*0.62);
            lens(dl,at,axis,length*(0.48-u*0.22),width*(3.65-u*2.82),
                (255,hue43.1+(u*65.0)as u8,hue43.2,(drive43*(9.0+17.0*u))as u8));
        }
        let len=length*(0.12+0.08*speed43);
        lens(dl,peak,axis,len,width*0.78,(255,204,146,(drive43*89.0)as u8));
        lens(dl,peak,axis,len*0.72,width*0.29,(255,250,216,(drive43*178.0)as u8));
    }
    streak(dl,core,axis,length*0.51,width*1.45,0.16,(r,g,b,(52.0*power) as u8));
    streak(dl,core,axis,length*0.49,width*0.61,0.20,(r,g,b,(132.0*power) as u8));
    streak(dl,core,axis,length*0.47,width*0.22,0.24,(255,249,224,(211.0*power) as u8));
    fx33_paint[c-1].fetch_add(1,Ordering::Relaxed);
    fx33_paint[c+2].fetch_add(spans,Ordering::Relaxed);
}


#[cfg(ml_recomp_runtime)]
#[inline(always)]
fn ember42(dl:&DrawList,o:ImVec2,v:ImVec2,l:f32,w:f32,bias:f32,rgba:(u8,u8,u8,u8)){
    if rgba.3==0{return;}
    let p=|x:f32,y:f32|ImVec2::new(o.x+v.x*x*l-v.y*y*w,o.y+v.y*x*l+v.x*y*w);
    let tint=color(rgba.0,rgba.1,rgba.2,rgba.3);
    if w<1.10{
        let shape=[p(-1.0,0.0),p(bias,-1.25),p(1.0,0.0),p(bias,1.25)];
        crate::fill_overlay_polygon(dl,&shape,tint);
    }else{
        let left=bias*0.56-0.43;
        let right=bias*0.56+0.43;
        let shape=[p(-1.0,0.0),p(left,-0.925),p(right,-0.925),p(1.0,0.0),p(right,0.925),p(left,0.925)];
        crate::fill_overlay_polygon(dl,&shape,tint);
    }
}
#[cfg(ml_recomp_runtime)]
fn draw35(dl:&DrawList,size:ImVec2){
    fx33_paint[15].fetch_add(1,Ordering::Relaxed);
    let px=size.y/900.0;
    for j in 0..8{
        let pair=take32(&LAYERS[1456+j*2],Ordering::Acquire);
        if pair==0{continue;}
        let pos=take32(&LAYERS[1455+j*2],Ordering::Relaxed);
        if pos==0{continue;}
        let src=(pair&0xffffff) as u32;
        let seed=((pair>>24)&0xffffff) as u32;
        let center=point(pos as u32,size);
        let tip=point((pos>>24)as u32,size);
        let mut dx=tip.x-center.x;let mut dy=tip.y-center.y;
        if (pos>>24)&0xffffff==0||dx.abs()+dy.abs()<2.0{dx=0.83;dy=-0.52;}
        let norm=dx.abs().max(dy.abs())+0.414*dx.abs().min(dy.abs());
        let axis=ImVec2::new(dx/norm,dy/norm);
        let echo=src==4||src==1000;
        let heavy=src==904||src==914||src==930;
        let power=if echo{0.53}else if heavy{1.13}else{0.92};
        let ms=(pos>>48)as f32;
        if (450..=452).contains(&src){
            let last=src==452;
            let line=if last{ImVec2::new(1.0,-0.036)}else{axis};
            let scale=px*if last{1.25}else if src==451{0.93}else{1.0};
            let u=(ms/if last{560.0}else{410.0}).min(1.0);
            let tail=smooth(1.0-u);
            let flash=smooth(1.0-ms/if last{205.0}else{127.0});
            let tint=if last{(225,224,255)}else{(255,207,161)};
            for i in 0..22{
                let k=i as f32/22.0;
                lens(dl,center,line,scale*(if last{306.0-172.0*k}else{137.0*(1.0-0.76*k)}),
                     scale*(if last{167.0-129.0*k}else{66.0*(1.0-k)}),
                     (tint.0,tint.1,tint.2,((flash*if last{17.0}else{14.0}+tail*if last{2.1}else{3.6})*(0.08+1.65*k))as u8));
            }
            for i in 1..6{
                let k=i as f32;
                lens(dl,center,line,scale*(if last{322.0}else{115.0})*(1.0-0.12*k),
                     scale*(if last{4.6+2.4*k*k}else{2.4+1.55*k*k}),
                     (255,250,243,((if last{flash*102.0+tail*12.0}else{flash*169.0+tail*17.0})/k)as u8));
            }
            let rand=|i:u32|{let mut z=i.wrapping_mul(2654435761)^seed.wrapping_mul(2246822519);z^=z>>16;z=z.wrapping_mul(2246822519);(z>>16)as f32/65535.0};
            if last{
                // A short white pressure front, then uneven rising pockets of dust.
                for j in 0..34{
                    let z=900+j*7;
                    let x=rand(z)*2.0-1.0;
                    let y=rand(z+1)*2.0-1.0;
                    let drift=rand(z+2);
                    let outer=j>=21;
                    let age=(u*(0.83+0.63*drift)).min(1.0);
                    let spread=age*(2.0-age);
                    let wind=(rand(z+4)-0.5)*age*71.0;
                    let p=ImVec2::new(center.x+scale*(x*((if outer{158.0}else{119.0})+173.0*spread)+wind),
                        center.y+scale*(y*(87.0+55.0*spread)-age*(24.0+116.0*drift)+wind*x));
                    let size=scale*(74.0+92.0*rand(z+3)+spread*82.0);
                    let power=if outer{0.74*smooth(1.0-age*1.35)*smooth(0.18+age*6.0)}
                        else{0.74*smooth(1.0-age*1.94)+0.16*smooth(1.0-age)};
                    let tilt=rand(z+5)-0.5;
                    let dir=ImVec2::new(1.0-0.5*tilt*tilt,tilt);
                    let h=0.47+0.50*rand(z+6);
                    for n in 0..8{
                        let k=n as f32/8.0;
                        let alpha=(power*(2.2+20.0*k)*(1.0-0.4*k*k))as u8;
                        lens(dl,p,dir,size*(1.0-k*0.88),size*h*(1.0-k*0.86),
                            if outer{(232,222,205,alpha)}else{(240,238,249,alpha)});
                    }
                }
                for j in 0..33{
                    let z=1200+j*4;
                    let t=(u*(1.0+0.36*rand(z))).min(1.0);
                    let x=rand(z+1)*2.0-1.0;
                    let y=rand(z+2)*1.55-1.15;
                    let r=scale*(28.0+285.0*t*(1.85-t));
                    let p=ImVec2::new(center.x+x*r,center.y+y*r+scale*81.0*t*t);
                    let alpha=smooth(1.0-t*t)*smooth(t*8.0);
                    let w=scale*(1.1+1.65*rand(z+3));
                    lens(dl,p,line,w*2.9,w*2.45,(226,218,255,(58.0*alpha)as u8));
                    lens(dl,p,line,w*1.2,w,(255,252,242,(244.0*alpha)as u8));
                }
            }
            if src==451{
                let kick=smooth(1.0-ms/151.0);
                for j in 0..16{
                    let k=j as f32/16.0;
                    lens(dl,center,line,scale*(157.0-119.0*k),scale*(85.0-69.0*k),
                         (255,222,181,(kick*(4.0+51.0*k))as u8));
                }
                // Uneven fans of fast metal chips and late, slower flecks.
                for j in 0..55{
                    let z=1500+j*7;
                    let s=rand(z);
                    let t=((ms-32.0*rand(z+1)*s)/(133.0+rand(z+2)*183.0)).clamp(0.0,1.0);
                    if t<=0.0||t>=1.0{continue;}
                    let x=rand(z+3)*2.0-1.0;
                    let y=rand(z+4)*1.34-1.08;
                    let v=ImVec2::new(x*0.81+line.x*0.38*x,y+line.y*0.37*x);
                    let r=scale*(9.0+21.0*rand(z+5)+(57.0+159.0*s)*t*(1.9-0.9*t));
                    let p=ImVec2::new(center.x+v.x*r,center.y+v.y*r+scale*(51.0*t*t-24.0*t));
                    let w=scale*(0.85+1.52*rand(z+6))*(1.0-0.38*t);
                    let l=scale*(2.0+(5.0+19.0*s*s)*(1.0-t)*(1.0-t));
                    let alpha=smooth(1.0-t)*(0.57+0.43*rand(z+5));
                    ember42(dl,p,v,l*1.31,w*2.7,0.32,(255,199,133,(111.0*alpha)as u8));
                    ember42(dl,p,v,l,w,0.3,(255,249,228,(255.0*alpha)as u8));
                }
            }
            for i in 0..(if last{47}else if src==451{94}else{126}){
                let x=rand(i*5)*2.0-1.0;
                let y=(rand(i*5+1)-0.51)*if i%3==0{2.1}else{0.79};
                let d=x.abs().max(y.abs())+0.414*x.abs().min(y.abs())+0.0001;
                let v=ImVec2::new((line.x*x-line.y*y)/d,(line.y*x+line.x*y)/d);
                let s=rand(i*5+2);
                let t=(u*(1.0+rand(i*5+3)*0.65)).min(1.0);
                if t>=1.0{continue;}
                let f=smooth(1.0-t)*(0.56+0.44*rand(i*5+4));
                let r=scale*((if last{17.0+31.0*rand(800+i)}else{15.0+22.0*rand(700+i)})+(52.0+191.0*s*s)*t*(2.0-t));
                let p=ImVec2::new(center.x+v.x*r,center.y+v.y*r+scale*(52.0*t*t-71.0*t));
                let l=scale*(1.4+if i%4==0{1.1}else{(3.2+15.0*s)*(1.0-t)*(1.0-t)});
                let w=scale*(if i%4==0{1.25}else{2.75})*(1.0-0.47*t);
                ember42(dl,p,v,l*1.36,w*2.9,0.32,(tint.0,tint.1,tint.2,(127.0*f)as u8));
                ember42(dl,p,v,l,w,0.35,(255,249,229,(325.0*f)as u8));
            }
            continue;
        }
        if (440..=442).contains(&src){
            // One accepted reaction only. Existing smoke, guard timing and audio remain intact.
            let parry=src==440;
            let cool=src==441;
            let u=(ms/300.0).min(1.0);
            let power=smooth(1.0-u);
            let peak=smooth(1.0-ms/126.0);
            let edge=if cool{(139,213,255)}else{(255,178,92)};
            let size=px*if parry{1.05}else{0.83};
            for i in 0..5{
                let a=i as f32/5.0;
                lens(dl,center,axis,size*(94.0-64.0*a),size*(39.0-34.0*a),
                    (edge.0,edge.1,edge.2,(peak*(13.0+22.0*a))as u8));
            }
            let rand=|i:u32|{let mut z=i.wrapping_mul(2654435761)^seed.wrapping_mul(2246822519);z^=z>>16;z=z.wrapping_mul(2246822519);(z>>16)as f32/65535.0};
            if parry {
                // Offset only. Follow the projected sweep, tapering the hot core before the spray.
                // An accepted parry can overlap the first strike. Keep the
                // continuous cut visible without restarting its full exposure.
                let linked=(pair>>49)&1!=0;
                // The base contact is already fading at success. Sustain its projected axis
                // across the first recoil without replaying the initial strike.
                let hot=if linked{0.69*smooth(1.0-(ms-28.0)/166.0)}else{smooth(1.0-(ms-52.0)/164.0)};
                let held=(pair>>48)&1!=0;
                let life=if held{540.0}else{440.0};
                let t=(ms/296.0).min(1.0);
                after115[1].store(ms as u32,Ordering::Relaxed);
                after115[2].store(held as u32,Ordering::Relaxed);
                after115[3].store(seed,Ordering::Relaxed);
                after115[0].fetch_add(1,Ordering::Relaxed);
                let slope=if linked{axis}else if axis.x.abs()<0.45{ImVec2::new(0.84,0.54)}else{ImVec2::new(axis.x.abs(),axis.y.abs())};
                let gain=0.92+0.08*smooth(ms/42.0);
                // Lengthen the longitudinal highlight only on the joined hit.
                // Let it settle back to the original envelope as the core dies.
                let reach322=if linked{1.0+(if held{0.50}else{0.44})*(1.0-smooth((ms-70.0)/118.0))}else{1.0};
                // Layer the diffuse shoulder behind the blade, easing out both in radius and time.
                let haze=smooth(1.0-(ms-28.0)/(if held{265.0}else{235.0}));
                // Keep the held exit's fill independent of the narrow blade and distant grains.
                let fill=if held{
                    0.74*smooth((ms-65.0)/92.0)*smooth((410.0-ms)/193.0)
                }else{smooth((ms-55.0)/87.0)*smooth((365.0-ms)/152.0)};
                // Keep the outgoing ordinary offset legible as the original core dies.
                // Fade the wide shoulder independently from the narrow streak.
                let late=if held{0.0}else{smooth((ms-128.0)/104.0)*smooth((437.0-ms)/153.0)};
                // Fade the diffuse shoulder independently of the blade.
                let shoulder=if held{0.0}else{smooth((ms-174.0)/111.0)*smooth((437.0-ms)/126.0)};
                if haze>0.001 || late>0.001 || shoulder>0.001 {
                    let drift=(0.94+0.16*smooth(ms/124.0))*if linked{1.0+0.18*haze}else{1.0};
                    // Only the narrow sheath-release streak should retire before the diffuse glow.
                    let trim=if held{smooth((ms-112.0)/178.0)}else{0.0};
                    for j in 0..28 {
                        let k=(j as f32+0.5)/28.0;
                        let w=1.0-k;
                        let a=haze*(0.6+7.5*smooth(k))+fill*(0.47+2.0*k)+late*(0.28+1.3*k)+shoulder*(0.63+2.0*k);
                        lens(dl,center,slope,size*drift*(375.0-225.0*k+18.0*fill),size*drift*(212.0-148.0*k+14.0*fill),
                            (255,(225.0+15.0*k+9.0*fill)as u8,(190.0+24.0*k+13.0*fill)as u8,a as u8));
                        lens(dl,center,slope,size*gain*(1.0+0.78*(reach322-1.0))*(508.0-192.0*k)*(1.0-0.29*trim),size*(21.0+125.0*w*w)*(0.32+0.68*haze),
                            (255,(190.0+61.0*k)as u8,(164.0+73.0*k)as u8,(haze*(1.0-0.78*trim)*(2.0+49.0*k*k)*if linked{0.54}else{0.95})as u8));
                    }
                }
                // Add independent fast flecks so the old mid-distance grains stay in place.
                let extra=if linked{smooth((ms-10.0)/66.0)}else{smooth((ms-38.0)/62.0)};
                if extra>0.0 {
                    let n=396u32;
                    for j in 0..n {
                        // Keep the previous seed range intact for both mid-distance profiles.
                        if !held && (260..316).contains(&j){continue;}
                        let x=rand(5200+j*6)*2.0-1.0;
                        let y=rand(5201+j*6)*2.0-1.0;
                        let d=x.abs().max(y.abs())+0.414*x.abs().min(y.abs())+0.0001;
                        // Irregular spray biased along the slash, keeping part of
                        // the scatter isotropic. Apply the same vector to trails.
                        let side=if linked{0.64+0.44*rand(21000+j)}else{0.45+0.55*rand(21000+j)};
                        let v=if j%3==0{ImVec2::new(x/d,y/d)}else{
                            ImVec2::new((1.16*x*slope.x-y*side*slope.y)/d,(1.16*x*slope.y+y*side*slope.x)/d)
                        };
                        let k=rand(5202+j*6);
                        let h=rand(5203+j*6);
                        let g=rand(5204+j*6);
                        let far=j<136||j>=316;
                        let span=life*(0.79+0.21*rand(5205+j*6));
                        let time=(ms/span).min(1.0);
                        let alpha=extra*smooth((1.0-time)/0.54)*(0.79+0.21*h);
                        let sustain=if far{0.0}else{late*(0.78+0.20*k)*smooth((span-ms)/74.0)};
                        // Cool the flecks separately from the broad flash. Keep the original launch.
                        // Keep the launch intact. Slow cooling separately from the continuing fall.
                        // Keep already airborne coals drifting. No second emission or new flash.
                        let late_age=(ms-630.0).max(0.0);
                        let cooling=ms-0.40*(ms-500.0).max(0.0)-0.21*late_age;
                        let fine=smooth(late_age/295.0);
                        // Limit the fall of the lowest grains, preserving the same path for their trails.
                        let drag=if held{0.0}else{0.28*smooth((v.y+0.15)/1.05)};
                        let flight=|age:f32| ((age-212.0-0.24*(age-580.0).max(0.0)-0.35*(age-700.0).max(0.0)-drag*(age-630.0).max(0.0))/300.0).clamp(0.0,2.25);
                        let coast=if held{0.0}else{flight(ms)};
                        // Keep the launch trajectory. Split hot flecks from dim grains using an independent seed.
                        let cool=rand(10400+j);
                        let end=361.0+208.0*cool;
                        let bright=smooth((cool-0.32)/0.30);
                        let grain=if held{0.0}else{smooth((ms-212.0)/88.0)*smooth((end-ms)/(88.0+42.0*h))*(0.22+bright*(0.55+0.22*g))};
                        // Maintain a small hot point while the broad flash dies away.
                        let release=smooth((ms-354.0)/96.0);
                        // A separate lifetime seed avoids synchronizing the brightest particles.
                        let tail_end=558.0+176.0*rand(11900+j);
                        let base=smooth((tail_end-cooling)/(88.0+38.0*h));
                        let keep=smooth(late_age/125.0);
                        let tip_light=base+keep*base*(1.0-base)*(2.0-base);
                        let ember=if held{0.0}else{release*bright*tip_light};
                        let alpha=alpha.max(sustain).max(grain).max(ember*(0.86+0.14*g))*(0.51+0.49*rand(28000+j));
                        if alpha<0.02{continue;}
                        let u=time*(2.0-time);
                        let r=if j>=316{55.0+132.0*h+(237.0+148.0*k)*u}
                              else if far{51.0+158.0*h+(211.0+182.0*k)*u}
                              else if held{82.0+82.0*h+(90.0+111.0*k)*u}
                              else{59.0+91.0*h+(94.0+120.0*k)*u};
                        // Preserve high-speed sparks while giving the slower chips a
                        // range of launch radii. Carry that speed into motion blur.
                        // Move a fraction of the dense inner spray out along its existing ray.
                        // Scale particle and trail together. Keep late embers on their original clocks.
                        let speed=if far && j%4==0{1.04}else if linked{0.24+0.95*rand(23000+j)}else{0.13+0.95*rand(23000+j)};
                        let r=r*speed;
                        let slip=(g-0.5)*48.0;
                        let drop=15.0+35.0*k;
                        let p=ImVec2::new(center.x+v.x*r*size+size*coast*coast*slip,center.y+size*(v.y*r+time*time*(29.0+35.0*h)+coast*coast*drop));
                        let l=size*(2.4+(4.0+10.0*g)*(1.0-time)+3.2*sustain+grain*(0.7+1.85*h)+ember*(0.95+1.05*g)*(1.0-0.64*fine));
                        let w=size*(0.93+0.62*h+0.27*sustain+grain*0.22+ember*(0.30+0.34*keep));
                        // Integrate over the previous exposure in motion time, including vertical drift.
                        if far||j%3==0 {
                            let reach=if j>=316{237.0+148.0*k}else if far{211.0+182.0*k}
                                      else if held{90.0+111.0*k}else{94.0+120.0*k};
                            let exposure=(28.0+25.0*g)*smooth((ms-35.0)/65.0)*(1.0-0.42*fine);
                            let old=(time-exposure/span).max(0.0);
                            let dr=reach*speed*(u-old*(2.0-old));
                            let prior=flight(ms-exposure);
                            let delta=if held{0.0}else{coast*coast-prior*prior};
                            let dx=size*v.x*dr+size*delta*slip;
                            let dy=size*(v.y*dr+(time*time-old*old)*(29.0+35.0*h)+delta*drop);
                            let len=dx.abs().max(dy.abs())+0.414*dx.abs().min(dy.abs());
                            if len>2.0*size {
                                let dir=ImVec2::new(dx/len,dy/len);
                                let a=ImVec2::new(p.x-0.5*dx,p.y-0.5*dy);
                                let b=ImVec2::new(p.x-0.22*dx,p.y-0.22*dy);
                                ember42(dl,a,dir,0.52*len,0.94*w,0.57,(255,186,112,(105.0*alpha)as u8));
                                ember42(dl,b,dir,0.30*len,0.66*w,0.41,(255,242,198,(181.0*alpha)as u8));
                            }
                        }
                        if !far {
                            let edge=fill.max(late)*alpha;
                            if sustain>0.01 {
                                let tip=ImVec2::new(p.x+v.x*l*0.4,p.y+v.y*l*0.4);
                                ember42(dl,tip,v,l*0.74,w*1.14,0.13,(255,248,211,(238.0*sustain)as u8));
                            }
                            if held {
                                let tip=ImVec2::new(p.x+v.x*l*0.48,p.y+v.y*l*0.48);
                                ember42(dl,tip,v,l*0.58,w*1.12,0.08,(255,253,232,(238.0*edge)as u8));
                            }
                            ember42(dl,p,v,l*1.94,w*2.05,0.28,(255,227,174,(110.0*edge)as u8));
                        }
                        if ember>0.02 {
                            ember42(dl,p,v,l*1.44,w*2.0,0.24,(255,194,116,(98.0*ember)as u8));
                            let bead=ImVec2::new(p.x+v.x*l*0.34,p.y+v.y*l*0.34);
                            ember42(dl,bead,v,l*0.56,w*1.06,0.10,(255,251,225,(244.0*ember)as u8));
                        }
                        ember42(dl,p,v,l*1.46,w*1.85,0.32,(255,201,123,(192.0*alpha)as u8));
                        ember42(dl,p,v,l,w,0.23,(255,252,228,(255.0*alpha)as u8));
                    }
                }
                if !held && ms>=440.0 {continue;}
                for j in 0..354u32{
                    let x=rand(810+4*j)*2.0-1.0;
                    let y=rand(811+4*j)*2.0-1.0;
                    let d=x.abs().max(y.abs())+0.414*x.abs().min(y.abs())+0.0001;
                    let across=y*(0.48+0.62*rand(25000+j));
                    let v=ImVec2::new((x*slope.x-across*slope.y)/d,(x*slope.y+across*slope.x)/d);
                    let k=rand(812+4*j);
                    let h=rand(813+4*j);
                    let outer=j>=138;
                    let t=if outer {
                        let coast=((ms-98.0)/(life-98.0)).clamp(0.0,1.0);
                        if ms<98.0{t}else{98.0/296.0+0.669*coast}
                    }else{t};
                    let r=if outer {
                        {
                            // Use independent launch speed and height, so the late spray does not form a ring.
                            let spread=smooth((ms-54.0)/154.0);
                            let flight=rand(3200+j);
                            size*((92.0+110.0*h)+(118.0+139.0*k)*t*(2.0-t)
                                +spread*(148.0*flight*flight-32.0))
                        }
                    }else{size*((26.0+55.0*h)+(134.0+184.0*k)*t*(2.0-t))};
                    let r=r*(0.12+0.99*rand(26000+j));
                    let p=ImVec2::new(center.x+v.x*r,center.y+v.y*r+size*(18.0+49.0*rand(27000+j))*t*t);
                    let f=smooth(1.0-t)*(0.42+0.58*k);
                    if outer {
                        // Short, bright airborne flecks interspersed with slower, dimmer grains.
                        let g=rand(2600+j);
                        let tail=size*(1.65+(1.0-t)*(2.1+6.2*g*g)+1.4*smooth((ms-92.0)/120.0));
                        let light=smooth((ms-55.0)/91.0);
                        let width=size*(0.69+0.50*h)*(1.0+0.24*light);
                        let tail=tail*(1.0+light*(0.12+0.25*g));
                        let delay=if held{186.0}else{145.0};
                        let a=smooth(1.0-(ms-delay)/((life-delay)*(1.0-0.26*g)))*(0.81+0.19*k);
                        let a=(a*(1.0+light*0.36)).min(1.0);
                        ember42(dl,p,v,tail*1.43,width*1.72,0.23,(255,204,128,((166.0+30.0*light)*a)as u8));
                        if light>0.0 && a>0.02 {
                            let tip=ImVec2::new(p.x+v.x*tail*0.48,p.y+v.y*tail*0.48);
                            ember42(dl,tip,v,tail*0.62,width*1.14,0.08,(255,252,228,(222.0*light*a)as u8));
                        }
                        ember42(dl,p,v,tail,width,0.19,(255,251,228,(255.0*a)as u8));
                        continue;
                    }
                    let l=size*(1.7+(1.0-t)*(4.0+12.0*k*h));
                    if j%4==0{
                        ember42(dl,p,v,size*(35.0+63.0*k),size*(2.5+4.5*h),0.25,(255,223,177,(58.0*hot) as u8));
                    }
                    ember42(dl,p,v,l*1.25,size*(1.6+1.4*h),0.28,(255,178,79,(166.0*f)as u8));
                    ember42(dl,p,v,l,size*(0.7+0.74*h),0.3,(255,250,221,(255.0*f)as u8));
                }
                if hot>0.001 {
                    // Draw the bright center last so translucent gold cannot tint the blade brown.
                    for j in 0..10 {
                        let k=j as f32/9.0;
                        lens(dl,center,slope,size*gain*reach322*(461.0-111.0*k)*if linked{0.96}else{1.0},size*hot*(76.0-57.0*k),
                            (255,(209.0+45.0*k) as u8,(192.0+54.0*k) as u8,(hot*(19.0+129.0*k*k))as u8));
                    }
                }
            }
            for i in 0..(if parry{43}else{28}){
                let x=rand(i*4)*2.0-1.0;let y=(rand(i*4+1)-0.5)*if i%3==0{1.92}else{0.85};
                let d=x.abs().max(y.abs())+0.414*x.abs().min(y.abs())+0.0001;
                let v=ImVec2::new((axis.x*x-axis.y*y)/d,(axis.y*x+axis.x*y)/d);
                let s=rand(i*4+2);let t=(u*(1.0+0.76*rand(i*4+3))).min(1.0);
                let fade=power*(1.0-t);
                let radius=size*(11.0+(64.0+149.0*s*s)*t*(1.85-0.85*t));
                let p=ImVec2::new(center.x+v.x*radius,center.y+v.y*radius+size*(36.0*t*t-17.0*t));
                let l=size*(1.8+(6.0+19.0*s)*(1.0-t));
                ember42(dl,p,v,l,2.55*size,0.32,(edge.0,edge.1,edge.2,(145.0*fade)as u8));
                ember42(dl,p,v,l*0.72,1.03*size,0.31,(255,249,222,(240.0*fade)as u8));
            }
            fx33_paint[9].fetch_add(1,Ordering::Relaxed);
            continue;
        }
        let f=ms/if echo{150.0}else{300.0};
        let k=smooth(1.0-ms/if echo{82.0}else{128.0})*power;
        let gain=1.0_f32;
        let spread=gain*if echo{0.27}else if src==914{1.17}else{1.0};
        let width=px*power*(1.0+spread*0.29);
        let k=k+spread*0.52*smooth(1.0-ms/175.0)*power;
        let rnd=|i:u32|{let mut z=i.wrapping_mul(2654435761)^seed.wrapping_mul(2246822519);z^=z>>16;z=z.wrapping_mul(3266489917);(z>>16)as f32/65535.0};
        if !echo{
            let tail=smooth(1.0-ms/262.0);
            let bloom=tail*(0.69+0.31*smooth(ms/50.0))*power;
            let wave=smooth(ms/162.0);
            for i in 0..9{
                let u=i as f32/8.0;
                let drift=width*(wave*14.0+u*3.0);
                let at=ImVec2::new(center.x+drift*axis.x,center.y+drift*axis.y-wave*px*7.0);
                lens(dl,at,axis,width*(119.0+wave*24.0)*(1.0-u*0.84),
                    width*(62.0+wave*15.0)*(1.0-u*0.82),
                    (255,(164.0+u*61.0)as u8,(93.0+u*97.0)as u8,(bloom*(3.0+9.0*u))as u8));
            }
            // Small irregular flares follow the slash, apart from the white core.
            for i in 0..6{
                let along=(rnd(4230+i)-0.5)*width*(104.0+wave*75.0);
                let across=(rnd(4250+i)-0.5)*width*(25.0+wave*44.0);
                let at=ImVec2::new(center.x+along*axis.x-across*axis.y,center.y+along*axis.y+across*axis.x);
                let extent=width*(11.0+22.0*rnd(4210+i));
                lens(dl,at,axis,extent,extent*0.46,(255,197,143,(bloom*13.0)as u8));
            }
        }
        if spread>0.0 && !echo && k>0.02{
            let l=width*(94.0+38.0*spread);
            let glow=(k*spread).min(1.0);
            for j in 0..4{
                let t=j as f32/4.0;
                lens(dl,center,axis,l*(1.0-t*0.4),width*(21.0-t*23.0),(255,178,91,(glow*(15.0+20.0*t))as u8));
            }
        }
        if k>0.01{
            for b in 0..7{
                let a=b as f32/6.0;
                lens(dl,center,axis,(46.0-32.0*a)*width,(31.0-26.0*a)*width,(255,(82.0+114.0*a)as u8,46,(k*(19.0+24.0*a))as u8));
            }
            streak(dl,center,axis,69.0*width,(5.2+3.9*spread)*width,0.13,(255,161,68,(169.0*k)as u8));
            lens(dl,center,axis,39.0*width,(2.7+1.6*spread)*width,(255,250,215,(221.0*k)as u8));
        }
        for i in 0..((if echo{17}else if heavy{58}else{41})+(spread*66.0)as u32){
            // Correlated fans plus independent embers, stable across draws.
            let rand=|n:u32|rnd(i*13+n);
            let group=3000+(i%9)*3;
            let fan=rand(0)<0.64;
            let x=if fan{rnd(group)*2.0-1.0+0.44*(rand(1)-0.5)}else{rand(1)*2.0-1.0};
            let y=if fan{rnd(group+1)*1.48-0.74+0.36*(rand(2)-0.5)}else{rand(2)*2.0-1.0};
            let speed=rand(3);let band=rand(4);
            let lag=if i%4==0{0.0}else{rand(5)*rand(5)*0.29};
            if f<lag{continue;}
            let tick=((f-lag)/(0.62+band*0.55)).min(1.0);
            // Each seed keeps the same temperature class for its full flight.
            let heat=rand(6)*0.74+speed*0.26;
            let white=smooth((heat-0.49)/0.34);
            let hot=smooth(1.0-tick)*power*(0.65+heat*0.89+white*0.36)
                *if src==4{1.47}else if echo{1.09}else{1.0};
            if hot<0.015{continue;}
            let d=x.abs().max(y.abs())+0.414*x.abs().min(y.abs())+0.001;
            let vx=(axis.x*x-axis.y*y)/d;
            let vy=(axis.y*x+axis.x*y)/d-0.22;
            let reach=width*(15.0+speed*speed*214.0+spread*21.0);
            let travel=reach*(0.035+tick*(1.79-0.79*tick));
            let fall=width*(24.0+rand(7)*56.0);
            let start=width*(rand(8)-0.5)*33.0;
            let at=ImVec2::new(center.x+axis.x*start+vx*travel,center.y+axis.y*start+vy*travel+fall*tick*tick);
            let dy=vy+2.0*tick*fall/(reach*(1.79-1.58*tick)+0.1);
            let norm=vx.abs().max(dy.abs())+0.414*vx.abs().min(dy.abs())+0.001;
            let v=ImVec2::new(vx/norm,dy/norm);
            let flake=rand(9);
            let len=px*(1.2+(0.16+rand(10)*0.84)*speed*16.0)*(1.0-0.72*tick);
            let w=px*(0.72+flake*flake*1.32+0.51*white)*if src==4{1.16}else{1.0};
            let gold=(149.0+rand(11)*40.0+heat*55.0-50.0*tick)as u8;
            let tint=(54.0+white*82.0+heat*36.0)as u8;
            // Short exposure trails on the fastest sparks. Never extend behind the origin.
            if speed>0.52 && heat>0.37 && (!echo||heat>0.65){
                let trail=(travel*0.42).min(width*(4.0+speed*19.0)*(1.0-tick));
                if trail>px*1.5{
                    let mid=ImVec2::new(at.x-v.x*trail,at.y-v.y*trail);
                    let amount=hot*(0.38+white*0.62)*if echo{0.54}else{1.0};
                    ember42(dl,mid,v,trail+len*0.47,w*1.65,0.48,(255,158,74,(47.0*amount)as u8));
                    ember42(dl,mid,v,trail,w*0.52,0.5,(255,221,159,(59.0*amount)as u8));
                }
            }
            ember42(dl,at,v,len*1.65,w*2.75,-0.18,(255,126,47,(76.0*hot)as u8));
            ember42(dl,at,v,len,w,0.22,(255,gold,tint,(218.0*hot)as u8));
            if heat>0.30{
                let head=ImVec2::new(at.x+v.x*len*0.26,at.y+v.y*len*0.26);
                let core=hot*(0.71+white*0.57)*(1.0-0.40*tick);
                ember42(dl,head,v,len*0.55,w*0.69,0.15,(255,251,223,(223.0*core)as u8));
                if heat>0.70{
                    ember42(dl,head,v,px*(2.1+white),w*0.93,0.0,(255,255,244,(187.0*core)as u8));
                }
            }
        }
        fx33_paint[if echo{10}else{9}].fetch_add(1,Ordering::Relaxed);
    }
}

#[cfg(ml_recomp_runtime)]
fn feather321(vis:&mut [f32;9],edge:bool){
    // Only attenuate on the visible side of a silhouette. Never illuminate
    // a hidden sample or bridge two disjoint patches with a continuous strip.
    let old=*vis;
    for j in 0..9 {
        if old[j]<=0.0 {continue;}
        let mut lo=j;
        let mut hi=j;
        while lo>0 && old[lo-1]>0.1 {lo-=1;}
        while hi<8 && old[hi+1]>0.1 {hi+=1;}
        let cut_l=lo>0;
        let cut_r=hi<8;
        if !cut_l && !cut_r {continue;}
        // Two attenuations used to multiply even on short visible spans.
        // Preserve the covered section at zero, soften only the visible lip.
        if edge {
            let lip=if (cut_l && j==lo)||(cut_r && j==hi){0.69}else{1.0};
            let span=if cut_l && cut_r {smooth((hi-lo)as f32/3.5)}else{1.0};
            vis[j]=old[j]*lip*span;
            continue;
        }
        let mut gain=1.0f32;
        if cut_l {gain*=smooth((j-lo)as f32*0.46+0.34);}
        if cut_r {gain*=smooth((hi-j)as f32*0.46+0.34);}
        if cut_l && cut_r {gain*=smooth((hi-lo)as f32/5.0);}
        vis[j]=old[j]*gain;
    }
}

#[cfg(ml_recomp_runtime)]
fn warmth320(dl:&DrawList,p:&[ImVec2;9],w:&[f32;9],vis:&[f32;9],scale:f32,frame:f32,sheath:bool,free:bool){
    let dx=p[8].x-p[0].x;let dy=p[8].y-p[0].y;
    let mut len=dx.abs().max(dy.abs());
    if !(len>9.0*scale && len<1000.0*scale) {return;}
    for _ in 0..3 {len=0.5*(len+(dx*dx+dy*dy)/len);}
    let nx= -dy/len;let ny=dx/len;
    let unit=(len/162.0).clamp(0.42*scale,1.58*scale);
    let fade=1.0-smooth((frame-23.0)/11.0);
    let attack=if free {smooth((frame-5.0)/5.5)}else{smooth((frame-2.0)/5.0)};
    let light=fade*attack*smooth((len/scale-9.0)/21.0);
    if light<0.003 {return;}
    // Keep the sheath lip distinct from the grip and avoid filling its dark lacquer.
    // All strips share the actual nine points. There is no previous-frame fallback.
    for i in 0..8 {
        let span=((p[i+1].x-p[i].x)*dx+(p[i+1].y-p[i].y)*dy)/len;
        if !(span>0.1*unit && span<0.46*len+2.0*unit) {continue;}
        let u=(i as f32+0.5)*0.125;
        let wave=1.0-smooth(((frame-9.0)*0.073-u).abs()*2.6);
        let mask=vis[i].min(vis[i+1]).clamp(0.0,1.0);
        let gain=mask*light*(0.87+0.13*wave)*if i==0 {0.73}else{1.0};
        if gain<0.006 {continue;}
        let strip=|lo:f32,hi:f32,rgb:(u8,u8,u8),alpha:f32| {
            let a=(gain*alpha) as u8;
            if a<2 {return;}
            let v=|j:usize,k:f32|{
                let radial=if sheath {w[j].clamp(1.6*unit,13.0*unit)}
                    else{(w[j]*0.89+0.32*unit).clamp(0.35*unit,5.2*unit)};
                ImVec2::new(p[j].x+nx*k*radial,p[j].y+ny*k*radial)
            };
            crate::fill_overlay_polygon(dl,&[v(i,lo),v(i+1,lo),v(i+1,hi),v(i,hi)],color(rgb.0,rgb.1,rgb.2,a));
        };
        if sheath {
            strip(-1.50,1.50,(255,147,99),30.0);
            strip(-1.10,1.10,(255,157,107),42.0);
            for side in [-0.80,0.80] {
                strip(side-0.30,side+0.30,(255,172,120),94.0);
                strip(side-0.16,side+0.16,(255,241,221),220.0);
            }
        }else{
            let hold=smooth((frame-10.0)/8.0);
            strip(-1.74,1.74,(255,158,97),29.0);
            strip(-1.07,1.07,(255,196,132),63.0+hold*28.0);
            strip(-0.73,0.73,(255,230,193),98.0+hold*57.0);
            strip(-0.37,0.37,(255,251,233),129.0+hold*86.0);
        }
    }
}

#[cfg(ml_recomp_runtime)]
fn sheath320(dl:&DrawList,size:ImVec2,scale:f32,key:u64){
    let mut p=[ImVec2::new(0.0,0.0);9];let mut x=p;let mut y=p;
    let mut vis=[0.0;9];
    for i in 0..9 {
        let a=take32(&LAYERS[1560+2*i],Ordering::Relaxed);
        let b=take32(&LAYERS[1561+2*i],Ordering::Relaxed);
        if a==0 || b==0 || a>>48!=key>>48 || b>>48!=key>>48 {return;}
        vis[i]=(((b>>24)&511) as f32-1.0)/255.0;
        p[i]=point(a as u32,size);x[i]=point((a>>24) as u32,size);y[i]=point(b as u32,size);
    }
    feather321(&mut vis,false);
    let dx=p[8].x-p[0].x;let dy=p[8].y-p[0].y;
    let mut len=dx.abs().max(dy.abs());
    if !(len>9.0*scale && len<size.y*1.25) {return;}
    for _ in 0..3 {len=0.5*(len+(dx*dx+dy*dy)/len);}
    let unit=(len/162.0).clamp(0.42*scale,1.58*scale);
    let mut w=[0.0;9];
    for i in 0..9 {
        let project=|q:ImVec2| ((q.y-p[i].y)*dx-(q.x-p[i].x)*dy).abs()/len;
        let a=project(x[i]);let b=project(y[i]);
        w[i]=(a.max(b)+0.25*a.min(b)+0.42*unit).clamp(1.6*unit,13.0*unit);
        if i>0 && (p[i].x-p[i-1].x).abs().max((p[i].y-p[i-1].y).abs())>len*0.46+3.0*unit {return;}
    }
    w[0]=w[0].min(w[1]);w[8]=w[8].clamp(0.60*w[7],w[7]);
    let raw=w;
    for i in 1..8 { w[i]=0.19*(raw[i-1]+raw[i+1])+0.62*raw[i]; }
    warmth320(dl,&p,&w,&vis,scale,((key>>32)&65535) as f32/16.0,true,true);
}


#[cfg(ml_recomp_runtime)]
fn coat266(dl:&DrawList,size:ImVec2,scale:f32,vis:&mut [f32;9],rail:&mut Option<Rail281>,glow:&mut Option<Rail281>){
    let key=take32(&LAYERS[1495],Ordering::Acquire);
    if key==0{return;}
    let mode=((key>>24)&255) as u32-1;
    let closed=mode&1!=0;
    let hot=mode&2!=0;
    let mut p=[ImVec2::new(0.0,0.0);9];let mut x=p;let mut y=p;
    for i in 0..9 {
        let a=take32(&LAYERS[1477+2*i],Ordering::Relaxed);
        let b=take32(&LAYERS[1478+2*i],Ordering::Relaxed);
        if a==0||b==0||a>>48!=key>>48||b>>48!=key>>48{return;}
        vis[i]=(((b>>24)&511) as f32-1.0)/255.0;
        p[i]=point(a as u32,size);x[i]=point((a>>24) as u32,size);y[i]=point(b as u32,size);
    }
    // A foreshortened sword does not make the separate sheath disappear.
    // Consume its current stamped rail before rejecting a short or folded blade.
    let dual320=(key&0xffffff)==94 && mode&8!=0;
    if dual320 {feather321(vis,!closed);}
    if dual320 && !closed && mode&16!=0 {
        sheath320(dl,size,scale,key);
    }
    let dx=p[8].x-p[0].x;let dy=p[8].y-p[0].y;
    let mut len=dx.abs().max(dy.abs());
    if len<8.0*scale||len>size.y*1.25{return;}
    for _ in 0..3{len=0.5*(len+(dx*dx+dy*dy)/len);}
    let nx= -dy/len;let ny=dx/len;
    let unit=(len/165.0).clamp(0.42*scale,1.65*scale);
    if mode&4!=0 {
        let metric288=|a:ImVec2,b:ImVec2|{let d=(a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y);let mut z=(a.x-b.x).abs().max((a.y-b.y).abs()).max(0.001);for _ in 0..3{z=0.5*(z+d/z);}z};
        let slot=(key&0xffffff) as u32-1;
        *rail=Some(Rail281{fork:true,slot,points:p,widths:[0.0;9]});
        for j in 0..8 {
            let fade=vis[j].min(vis[j+1]);
            if fade<0.01 {continue;}
            let gap=metric288(x[j+1],y[j+1]);
            let gain=fade*(0.63+0.16*(j%3)as f32)*(if hot {0.83}else{0.57})*(if gap<3.0*unit {0.53}else{1.0});
            for side in [&x,&y] {
                let a=side[j];let b=side[j+1];
                let span=metric288(a,b);
                if span<0.35*unit||span>len*0.6 {continue;}
                let u= -(b.y-a.y)/span;let v=(b.x-a.x)/span;
                for (radius,alpha,r,g,b1) in [(6.0,29.0,255,119,60),(3.7,59.0,255,164,87),(1.9,122.0,255,189,128),(0.77,219.0,255,244,220)] {
                    let w=radius*unit;
                    let at=|p:ImVec2,t:f32|ImVec2::new(p.x+u*t,p.y+v*t);
                    let tip=if j==7 {0.61*w}else{w};
                    crate::fill_overlay_polygon(dl,&[at(a,-w),at(b,-tip),at(b,tip),at(a,w)],color(r,g,b1,(alpha*gain)as u8));
                }
            }
        }
        return;
    }
    let slot281=(key&0xffffff) as u32-1;
    let ignition=matches!(slot281,79|230|93);
    let mut w=[0.0;9];
    let project=|a:ImVec2,b:ImVec2|((a.x-b.x)*nx+(a.y-b.y)*ny).abs();
    for i in 0..9 {
        let a=project(x[i],p[i]);let b=project(y[i],p[i]);
        w[i]=(a.max(b)+0.42*a.min(b)+1.4*unit).clamp(2.6*unit,21.0*unit);
        if i>0 {
            let sx=p[i].x-p[i-1].x;let sy=p[i].y-p[i-1].y;
            // A foreshortened curved tip can turn back on screen at draw.
            // Permit small reversals only. Reject a real projection discontinuity.
            if sx*dx+sy*dy<0.0 && (!ignition || sx.abs().max(sy.abs())>0.37*len+3.0*unit) {return;}
        }
    }
    // Smooth sparse vertex bins along the blade. Fix the guard and tip.
    let chord=|i:usize| (p[i].x-p[0].x)*nx+(p[i].y-p[0].y)*ny;
    let bend=((chord(2)+chord(3)+chord(4)+chord(5)+chord(6))*0.215).clamp(-0.095*len,0.095*len);

    let chase=!closed && matches!(slot281,94|96);
    let orig=p;
    for i in 1..8{
        let u=i as f32/8.0;
        let h=4.0*u*(1.0-u)*bend;
        p[i]=ImVec2::new(orig[0].x+dx*u+nx*h,orig[0].y+dy*u+ny*h);
    }
    // On hooked weapons the seated edge doubles as a sheath profile.
    // Do not force its elbow through the usual shallow quadratic.
    let hooked=closed && (1..8).any(|i| project(p[i],orig[i])>0.064*len);
    if !closed || hooked {
        // Preserve nonuniform perspective spacing. Smooth across neighbours
        // in the projected normal only, never extrapolate at guard or tip.
        let mut spans=[0.0f32;9];
        for i in 0..9 {
            let a=project(x[i],orig[i]);let b=project(y[i],orig[i]);
            spans[i]=(a.max(b)+0.18*a.min(b)).clamp(1.8*unit,20.0*unit);
        }
        for i in 1..8 {
            let l=orig[i-1];let c=orig[i];let r=orig[i+1];
            let dl=((c.x-l.x)*dx+(c.y-l.y)*dy)/len;
            let dr=((r.x-c.x)*dx+(r.y-c.y)*dy)/len;
            let t=if ignition && (dl<0.0 || dr<0.0){0.5}else{dl/(dl+dr).max(0.001)};
            let offset=((l.x+(r.x-l.x)*t-c.x)*nx+(l.y+(r.y-l.y)*t-c.y)*ny).clamp(-0.046*len,0.046*len);
            p[i]=ImVec2::new(c.x+nx*offset*0.52,c.y+ny*offset*0.52);
            let support=spans[i-1]+(spans[i+1]-spans[i-1])*t;
            let cap=if chase{0.036}else if hooked{0.07}else{0.05};
            let safe=spans[i].min(1.18*support+unit).min(cap*len+0.6*unit);
            w[i]=(safe+0.38*unit).max(1.8*unit);
        }
        w[0]=spans[0].min(w[1]);
    }
    w[0]=w[0].min(w[1]*0.83);
    // Keep the actual ferrule section when seated. Only a bare edge tapers.
    w[8]=if closed {w[8].clamp(0.64*w[7],1.08*w[7])} else {w[7]*0.29};
    for _ in 0..3 {
        let raw=w;
        for i in 1..8 {w[i]=0.26*(raw[i-1]+raw[i+1])+0.48*raw[i];}
    }
    for i in 0..9 {w[i]*=if closed{0.99}else if hot{0.78}else{0.91};}
    if chase {
        // Clip the narrow end before it flares at a sparse last vertex.
        w[7]=w[7].min(w[6]*0.84);
        w[8]=w[8].min(w[7]*0.20);
        *rail=Some(Rail281{fork:false,slot:slot281,points:p,widths:w});
    }
    if ignition {
        // Preserve perspective spacing on seated weapons, too. An equal
        // spacing parabola can move a glint onto the background.
        p=orig;
        *glow=Some(Rail281{fork:false,slot:slot281,points:p,widths:w});
    }
    // Each transverse sample belongs to the same view and weapon pose.
    // Reflect the highlight toward the convex face. At grazing angles blend
    // the two faces instead of switching UV orientation in one frame.
    use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
    let brush=STEEL296_TEXTURE.load(Ordering::Acquire);
    let face=smooth(0.5+bend/(0.043*len+unit));
    let frame=((key>>32)&65535) as f32/16.0;
    let flare=if slot281==93 {
        smooth((frame-5.5)/3.0)*(1.0-smooth((frame-9.5)/5.0))
    }else{0.0};
    let charge=if slot281==230 {smooth((frame-18.0)/45.0)}else{0.0};
    let gain=if closed {0.61+0.24*charge}else if chase{0.49}
        else if hot {0.76+0.22*flare}else{0.56};
    let vertex=|j:usize,k:f32| {
        let extent=1.65*w[j]+0.56*unit;
        let bias=if j==8 && closed{0.34*w[8]}else{0.0};
        ImVec2::new(p[j].x+nx*k*extent-dx/len*bias,p[j].y+ny*k*extent-dy/len*bias)
    };
    for i in 0..8 {
        let mask=vis[i].min(vis[i+1]);
        if mask<0.01 {continue;}
        let center=(i as f32+0.5)*0.125;
        let cycle=(frame/57.0+1.0-center*0.68)%1.0;
        let peak=1.0-smooth((cycle-0.5).abs()*6.0);
        let amount=mask*(gain+peak*if hot{0.16}else{0.08});
        if brush==0 {
            let poly=[vertex(i,-0.47),vertex(i+1,-0.47),vertex(i+1,0.47),vertex(i,0.47)];
            crate::fill_overlay_polygon(dl,&poly,color(255,170,96,(amount*63.0)as u8));
            continue;
        }
        let first=if closed{48.5}else{0.5};
        let uv=|j:usize,v:f32| ImVec2::new((0.5+j as f32*31.875)/256.0,(first+v*47.0)/128.0);
        for (side,g) in [(0.0,face),(1.0,1.0-face)]{
            if g<0.01 {continue;}
            unsafe{ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:brush},
                vertex(i,-1.0),vertex(i+1,-1.0),vertex(i+1,1.0),vertex(i,1.0),
                uv(i,side),uv(i+1,side),uv(i+1,1.0-side),uv(i,1.0-side),
                color(255,255,255,(amount*g*255.0)as u8))}
        }
    }
    // Live projected cross sections only. Keep the closed sheath, offset
    // reaction and the separate 109 multi-hit sweep on their own tracks.
    if !closed && matches!(slot281,112|113|94|96|100) {
        let power=match slot281 {
            112|113 => 0.46*smooth((frame-8.0)/13.0),
            94 => 0.46+0.54*smooth(frame/14.0),
            96 => 1.0-smooth((frame-22.0)/16.0),
            _ => 1.0-smooth((frame-7.0)/9.0)
        }*smooth((len-11.0*scale)/(39.0*scale));
        let phase=match slot281 {112|113=>frame,94=>frame+22.0,_=>frame+94.0};
        let pulse=1.0-smooth(((phase%13.0)-6.5).abs()/6.5);
        for j in 0..8 {
            let k=power*vis[j].min(vis[j+1]).clamp(0.0,1.0);
            let span=((p[j+1].x-p[j].x)*dx+(p[j+1].y-p[j].y)*dy)/len;
            if k<0.01 || span<0.2*unit || span>0.45*len+unit {continue;}
            // Keep the inner band continuous and let the bloom taper at both ends.
            let at=|i:usize,h:f32| {
                let r=if i==8 {0.38*unit}else{
                    (w[i]*1.03+1.8*unit).clamp(3.6*unit,7.6*unit)*if i==0 {0.70}else{1.0}
                };
                ImVec2::new(p[i].x+nx*r*h,p[i].y+ny*r*h)
            };
            for (r,g,b,c,h) in [(255,105,48,20.0,3.1),(255,152,79,48.0,2.0),
                (255,189,105,85.0,1.34),(255,205,133,147.0,0.99),
                (255,246,212,215.0,0.64),(255,253,239,194.0,0.32)]{
                let v=[at(j,-h),at(j+1,-h),at(j+1,h),at(j,h)];
                crate::fill_overlay_polygon(dl,&v,color(r,g,b,(k*c*(0.93+0.07*pulse))as u8));
            }
        }
        // The root is the guard end of this weapon, not a fixed screen point.
        // Two staggered blue-violet streamers run out from the hand.
        let grip=power*vis[0].min(vis[1]).clamp(0.0,1.0);
        if grip>0.01 {
            let dot=|along:f32,side:f32|ImVec2::new(
                p[0].x+unit*(ny*along+nx*side),p[0].y+unit*(-nx*along+ny*side));
            let facet=|x:ImVec2,y:ImVec2,h:f32,ink:u32|{
                let v=|p:ImVec2,k:f32|ImVec2::new(p.x+k*nx*unit,p.y+k*ny*unit);
                crate::fill_overlay_polygon(dl,&[v(x,-h),v(y,-h),v(y,h),v(x,h)],ink);
            };
            for side in [-1.0,1.0] {
                let mut last=dot(-3.0,0.0);
                for i in 1..=6 {
                    let u=i as f32/6.0;
                    let z=1.0-(((phase*0.105+u*2.05+if side<0.0{0.35}else{0.0})%2.0)-1.0).abs();
                    let next=dot(u*41.0,side*(3.5+12.0*z)*(1.0-0.55*u));
                    let g=grip*(1.0-u*0.79)*(0.69+0.31*pulse);
                    facet(last,next,6.8,color(101,88,255,(g*91.0)as u8));
                    facet(last,next,3.1,color(170,141,255,(g*178.0)as u8));
                    facet(last,next,1.23,color(236,226,255,(g*255.0)as u8));
                    last=next;
                }
            }
        }
    }
    if dual320 {
        warmth320(dl,&p,&w,vis,scale,frame,closed,false);
    }
}


pub fn draw(dl: &DrawList, size: ImVec2, scale: f32) {
    begin32(size,scale);
    #[cfg(ml_recomp_runtime)] let mut vis269=[1.0f32;9];
    #[cfg(ml_recomp_runtime)] let mut rail281=None;
    #[cfg(ml_recomp_runtime)] let mut glow315=None;
    #[cfg(ml_recomp_runtime)] coat266(dl,size,scale,&mut vis269,&mut rail281,&mut glow315);
    #[cfg(ml_recomp_runtime)] draw_shared33(dl,size,scale,&rail281);
    #[cfg(ml_recomp_runtime)] draw35(dl,size);
    // Isolated QA only: cyan = weapon transform, magenta = posed bone,
    // orange = equipment bone 1, white = effect origin, yellow = player root.
    for (j, entry) in LAYERS[44..56].iter().enumerate() {
        let bits=take32(entry,Ordering::Relaxed) as u32;
        if bits==0{continue;}
        let p=point(bits,size);
        let r=if j==2 {6.0} else if j==3 {5.2} else {3.4};
        let ink=match j {0..=5 => color(28,247,255,255),6..=8=>color(255,54,228,255),
                         9=>color(255,142,22,255),10=>color(246,246,255,255),_=>color(255,240,21,255)};
        dl.add_circle_filled(p,r+1.0,color(15,20,25,255),12);
        dl.add_circle_filled(p,r,ink,12);
    }
    #[cfg(ml_recomp_runtime)]
    {draw_authored(dl,size,1);draw_authored(dl,size,0);}
    #[cfg(ml_recomp_runtime)]
    draw_parry_smoke(dl,size,scale);
    #[cfg(ml_recomp_runtime)]
    draw_radiance23(dl,size,scale,&vis269,&glow315);
    #[cfg(ml_recomp_runtime)]
    draw_flash24(dl,size);
    #[cfg(ml_recomp_runtime)]
    for (i,entry) in LAYERS[602..636].iter().enumerate() {
        let s=take32(entry,Ordering::Relaxed);
        if s==0 {continue;}
        let a=point(s as u32,size);let b=point((s>>24) as u32,size);
        let dx=b.x-a.x;let dy=b.y-a.y;
        let l=dx.abs().max(dy.abs())+0.414*dx.abs().min(dy.abs());
        if l<0.5*scale || l>size.y*0.25 {continue;}
        radiance23_drawn[6].fetch_add(1,Ordering::Relaxed);
        let v=ImVec2::new(dx/l,dy/l);
        let p=ImVec2::new(a.x+0.55*dx,a.y+0.55*dy);
        let age=(s>>48) as f32/255.0;
        let g=1.0-smooth((age-0.31)/0.69);
        let w=scale*(0.74+0.16*(i%5) as f32)*(1.0-age*0.57);
        lens(dl,p,v,0.96*l,3.8*w,(255,136,73,(g*58.0) as u8));
        lens(dl,p,v,0.66*l,1.55*w,(255,195,133,(g*186.0) as u8));
        lens(dl,b,v,0.36*l,w,(255,249,228,(g*245.0) as u8));
    }

    #[cfg(ml_recomp_runtime)]
    for entry in &LAYERS[56..59] {
        let state=take32(entry,Ordering::Relaxed);
        if state==0 {continue;}
        let p=point(state as u32,size);
        let q=point((state>>24) as u32,size);
        let axis=ImVec2::new(q.x-p.x,q.y-p.y);
        let span=axis.x.abs().max(axis.y.abs());
        if span<1.0 || p.x<0.25*size.x || p.x>0.75*size.x || p.y<0.25*size.y || p.y>0.73*size.y {continue;}
        ember(dl,ImVec2::new((p.x+q.x)*0.5,(p.y+q.y)*0.5),axis,scale,span*0.55,(state>>48) as u32);
    }
    #[cfg(ml_recomp_runtime)]
    for (lane, entry) in (128..130).chain(0..128).chain(130..540).map(|i| (i,&LAYERS[59+i])) {
        let state = take32(entry,Ordering::Relaxed);
        if state == 0 { continue; }
        let start = point(state as u32, size);
        let end = point((state >> 24) as u32, size);
        let dx = end.x - start.x;
        let dy = end.y - start.y;
        let span = dx.abs().max(dy.abs()) + 0.414 * dx.abs().min(dy.abs());
        if span < 0.2 * scale { continue; }
        let axis = ImVec2::new(dx / span, dy / span);
        if lane==538 || lane==539 {
            let after=lane==539;
            use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
            let squared=dx*dx+dy*dy;
            let length=0.5*(span+squared/span);
            let length=0.5*(length+squared/length);
            if length<8.0*scale || length>size.y*1.15 {continue;}
            let axis=ImVec2::new(dx/length,dy/length);
            let bend=(((state>>48)&255) as f32-128.0)/1100.0;
            let heat=tune32(PURSUIT_ARC32)*(state>>56) as f32/255.0*smooth((length/scale-8.0)/16.0);
            let width=if after { (length*0.077).clamp(5.5*scale,15.5*scale) }
                else {(length*0.460).clamp(16.0*scale,34.0*scale).min(0.56*length)};
            let id=ARC14_TEXTURE.load(Ordering::Acquire);
            if id==0 {
                streak(dl,ImVec2::new(start.x+0.5*dx,start.y+0.5*dy),axis,
                    length*0.46,width*0.3,0.0,(255,201,135,(heat*81.0) as u8));
                continue;
            }
            let tex=ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id};
            // Share the same edge positions at adjacent UV segments. Broad
            // falloff and the white strip bend together through the live arc.
            let point_at=|u:f32,side:f32|{
                // Extend the taper along the existing projected blade. The
                // tangent, curve and overlap checks stay pose dependent.
                let u=if after {u*1.015-0.008} else {u*1.080-0.054};
                let z=4.0*bend*length*u*(1.0-u)+side*width;
                ImVec2::new(start.x+u*dx-axis.y*z,start.y+u*dy+axis.x*z)
            };
            let alpha=(heat*255.0) as u8;
            if alpha<=2 {continue;}
            for i in 0..16 {
                let a=i as f32/16.0;
                let b=(i+1) as f32/16.0;
                let uv=|x:f32,y:f32|ImVec2::new((0.5+255.0*x)/256.0,(0.5+127.0*y)/128.0);
                unsafe{ ImDrawList_AddImageQuad(dl.raw(),tex,point_at(a,-1.0),point_at(b,-1.0),
                    point_at(b,1.0),point_at(a,1.0),uv(a,0.0),uv(b,0.0),uv(b,1.0),uv(a,1.0),
                    if after {color(255,121,115,alpha)} else {color(255,233,221,alpha)}); }
            }
            continue;
        }
        if lane == 128 {
            // Impact plume. The bright leading edge expands in the first 90ms;
            // a much narrower spray continues travelling after the flash.
            let age = (state >> 48) as f32 * 0.001;
            let onset = smooth(age/0.092);
            let flash = tune32(PURSUIT_IMPACT32)*(0.66+0.34*onset)*(1.0-smooth((age-0.120)/0.155));
            let spray = smooth(age/0.107)*(1.0-smooth((age-0.343)/0.257));
            // The contact plume has volume. Its thickness should change
            // far less than its projected length when seen end-on.
            // Both still shrink at distance. Direction, tip, and spark
            // positions remain driven by the projected world axes.
            let raw = span * 1.17;
            let unit = (0.35*raw + 0.65*109.0*scale).min(1.62*raw).min(158.0*scale)*1.18;
            let thickness = (0.20*raw + 0.80*129.0*scale).min(2.02*raw).min(148.0*scale) * 1.29;
            let pos = |x:f32,y:f32| ImVec2::new(start.x+unit*(axis.x*x-axis.y*y),
                                                   start.y+unit*(axis.y*x+axis.x*y));
            // Keep the projected edge and filaments. Reduce the optical
            // density in the middle where the two hot lobes overlap.
            for j in (1..=25).rev() {
                let k = j as f32/25.0;
                let w = (1.0-k)*(1.0-k);
                let len = unit*(0.56+onset*0.535)*(0.52+1.46*k);
                let width = thickness*(0.192+2.04*k*k)*(0.70+0.30*onset);
                streak(dl,pos(-0.37+0.36*age,0.0),axis,len,width,0.12,
                       (255,(255.0-46.0*k) as u8,(252.0-92.0*k) as u8,(flash*(4.1+79.0*w)) as u8));
                streak(dl,pos(0.29+age*2.1,-0.04),axis,len*0.78,width*0.53,-0.18,
                       (255,228,182,((flash*0.20+spray*0.38)*(2.0+48.0*w)) as u8));
            }
            // Fine, low-contrast filaments with independent break-up times.
            for j in 0..123u32 {
                let mut seed=(j+53).wrapping_mul(0x9e3779b9);
                seed=(seed^(seed>>16)).wrapping_mul(2246822519);
                let u=(seed&255) as f32/255.0;
                let v=((seed>>8)&255) as f32/255.0;
                let z=((seed>>16)&255) as f32/255.0;
                let slope=(v-0.5)*if j%4==0 {2.72} else {1.05};
                let sign=if j%5<2 {-1.0} else {1.0};
                let dir=ImVec2::new((axis.x-axis.y*slope)*sign,(axis.y+axis.x*slope)*sign);
                let travel=(0.23+u*0.74)*(0.3+age*4.9);
                let at=pos(sign*travel,sign*travel*slope+(z-0.5)*0.36);
                let len=unit*(0.25+u*1.32)*(0.5+0.44*onset)*(1.0-0.7*smooth((age-0.12)/0.20));
                let width=unit*(0.011+0.054*z);
                let light=flash*(0.74+0.26*z)+spray*(if j%5<2 {0.23} else {0.69})*z;
                streak(dl,at,dir,len*1.25,width*3.3,-0.18,(255,228,191,(light*14.0) as u8));
                streak(dl,at,dir,len*1.24,width*0.77,-0.1,(255,248,231,(light*57.0) as u8));
            }
            // Terminal contact only. Decelerating scatter retains the live world
            // projection while the camera pulls out. No persistent screen anchors.
            for j in 0..143u32 {
                let mut a=(j+211).wrapping_mul(2654435761);
                a=(a^(a>>16)).wrapping_mul(2246822519);
                let r=|shift:u32|((a>>shift)&255)as f32/255.0;
                let t=(age-0.045*r(24))/(0.28+0.265*r(0));
                if t<=0.0 || t>=1.0 {continue;}
                let x=if j%3==0 {-1.0}else{1.0};
                let y=(r(8)-0.52)*if j%5==0{3.9}else{1.48};
                let norm=1.0/(1.0+0.43*y.abs());
                let travel=(0.48+2.44*r(16))*t*(1.93-0.93*t)*norm;
                let mut at=pos(x*travel,y*travel);
                at.y+=unit*(0.34*t*t-0.16*t);
                let ray=ImVec2::new((axis.x*x-axis.y*y)*norm,(axis.y*x+axis.x*y)*norm+0.22*t);
                let gain=smooth(t*9.0)*smooth((1.0-t)*1.8)*(0.53+0.47*r(24));
                let l=unit*(0.022+0.108*r(12))*(1.0-0.74*t);
                let w=scale*(0.62+0.82*r(5));
                streak(dl,at,ray,l*1.6,w*2.65,0.23,(255,171,87,(101.0*gain)as u8));
                streak(dl,at,ray,l,w,0.16,(255,239,190,(250.0*gain)as u8));
            }
            // Restore the hot core after the translucent filaments. A cooling
            // gold spray then separates from the body of the flash.
            for j in (1..=14).rev(){
                let k=j as f32/14.0;
                let w=1.0-k;
                let h = thickness*(0.132+0.792*k*k);
                let r = unit*(0.260+0.657*k)*(0.77+0.32*onset);
                let c=pos(-0.22+age*0.45,0.01);
                streak(dl,c,axis,r,h,0.12,(255,251,244,(flash*(9.6+101.0*w*w)) as u8));
                let q=pos(0.26+1.96*age,-0.03);
                streak(dl,q,axis,r*1.155,h*0.38,-0.12,(255,237,205,(spray*49.0*w) as u8));
            }
            continue;
        }
        if lane == 129 {
            let first = lane == 129;
            let progress = (state >> 48) as f32 / 240.0;
            let fade = 1.0 - smooth(progress);
            let length = span.min(180.0 * scale) * if first {0.78} else {1.72};
            // Feather the projected impact with uneven rays along the local cut.
            for j in 1..=85u32 {
                let seed = j.wrapping_mul(0x9e3779b9);
                let skew = ((seed >> 15) & 255) as f32 / 127.5 - 1.0;
                let k = skew * if j%4 == 0 {2.5} else {1.12};
                let norm = 1.0/(1.0 + 0.42*k.abs() + 0.17*k*k);
                let sign = if j%3 == 1 {-norm} else {norm};
                let dir = ImVec2::new((axis.x-axis.y*k)*sign,(axis.y+axis.x*k)*sign);
                let r = length * (0.30 + (seed & 255) as f32 / 252.0) * (0.56 + progress);
                let middle = ImVec2::new(start.x+dir.x*r*0.66,start.y+dir.y*r*0.66);
                let w = length * (0.009 + ((seed >> 8)&15) as f32 * 0.003);
                streak(dl,middle,dir,r*0.77,w*2.5,-0.25,(255,211,156,(fade*19.0) as u8));
                streak(dl,middle,dir,r*0.70,w,-0.27,(255,244,217,(fade*55.0) as u8));
            }
            if first {
                for j in 1..=9 {
                    let t = j as f32;
                    lens(dl,start,ImVec2::new(0.0,1.0),length*1.8,length*t*0.019,(255,232,211,(fade*33.0) as u8));
                }
            }
            // Unequal lengths keep the white core offset along the cut.
            let origin = ImVec2::new(start.x - dx * 0.18, start.y - dy * 0.18);
            for band in (1..=18).rev() {
                let t = band as f32 / 18.0;
                let reach = length * (0.29 + t) * (1.0 + 0.24 * progress);
                let width = length * (0.10 + 0.88 * t * t);
                streak(dl, origin, axis, reach, width, 0.27,
                       (255, (255.0 - 53.0*t) as u8, (255.0 - 115.0*t) as u8,
                        (fade * (134.0 - 128.0*t)) as u8));
            }
            continue;
        }
        let center = ImVec2::new(start.x + dx * 0.5, start.y + dy * 0.5);
        let progress = (state >> 48) as f32 / 255.0;
        // Split the plume into hot travelling slivers and a late
        // low-speed scatter. Their origins and directions come from
        // the world projection above, independent of the flash width.
        if lane >= 190 {
            let late=(238..274).contains(&lane);
            let seed=(lane as u32).wrapping_mul(0x9e3779b9);
            let energy=((seed>>12)&255) as f32/255.0;
            let glow=smooth(progress/0.16)*(1.0-smooth((progress-0.48)/0.52));
            let glow=glow*(0.64+0.36*energy);
            if (410..506).contains(&lane)||lane>=514 {
                // The warm point survives its trail. Avoid a second bright
                // plume by staggering cooling and delaying the visible core.
                let ember=smooth((progress-0.38)/0.55);
                let fade=0.723+0.103*energy;
                let onset=if (458..474).contains(&lane) {0.247} else if lane<434 {0.205} else if lane<506 {0.18} else {0.168};
                let heat=tune32(PURSUIT_TAIL32)*smooth(progress/onset)*(1.0-smooth((progress-fade)/(1.0-fade)));
                let tip=ImVec2::new(start.x+dx*0.81,start.y+dy*0.81);
                let r=scale*(0.70+0.415*energy)*(1.0-0.065*ember);
                if lane%5==2 && progress>0.30 {
                    facet32(dl,tip,axis,r*2.12,r*1.02,heat*tune32(PURSUIT_FACET32)*smooth((progress-0.30)/0.20));
                }
                // Broad, dim amber falloff behind the taper. Each head keeps
                // a small core rather than widening the initial impact.
                if progress>0.43 {
                    let coast=heat*smooth((progress-0.43)/0.24);
                    streak(dl,tip,axis,r*6.7,r*4.45,0.06,(255,154,88,(coast*22.0) as u8));
                    streak(dl,tip,axis,r*3.2,r*2.12,0.06,(255,198,139,(coast*35.0) as u8));
                }
                let line=(span*0.44).clamp(1.55*scale,6.1*scale);
                streak(dl,tip,axis,r*4.4,r*2.94,0.05,(255,155,88,(heat*(36.0+13.0*ember)) as u8));
                streak(dl,center,axis,line,r*0.6,0.17,(255,220,167,(heat*(171.0-14.0*ember)) as u8));
                streak(dl,tip,axis,r*1.81,r*0.94,0.05,(255,240,(211.0-19.0*ember) as u8,(heat*255.0) as u8));
                continue;
            }
            if lane>=474 {
                // Tiny separate heads stay luminous as the short tail cools.
                let ember=smooth((progress-0.52)/0.46);
                let heat=smooth(progress/0.31)*(1.0-smooth((progress-0.71)/0.29))*(0.88+0.12*energy);
                let r=scale*(0.615+0.41*energy)*(1.0-0.14*ember);
                let tip=ImVec2::new(start.x+dx*0.84,start.y+dy*0.84);
                let line=(span*0.435).clamp(1.4*scale,5.7*scale);
                streak(dl,tip,axis,3.35*r,2.2*r,0.08,(255,172,107,(heat*49.0) as u8));
                streak(dl,center,axis,line,r*0.56,0.21,(255,228,177,(heat*(180.0-102.0*ember)) as u8));
                streak(dl,tip,axis,1.86*r,1.02*r,0.05,(255,241,(208.0-43.0*ember) as u8,(heat*254.0) as u8));
                continue;
            }
            if lane>=390 {
                let fresh=smooth(progress/0.305);
                let ember=smooth((progress-0.52)/0.46);
                let heat=fresh*(1.0-smooth((progress-0.72)/0.28))*(0.85+0.15*energy);
                let span_px=(span*0.445).clamp(2.2*scale,8.4*scale);
                let r=scale*(0.64+0.45*energy)*(1.0-0.20*ember);
                let at=ImVec2::new(start.x+dx*0.78,start.y+dy*0.78);
                let alpha=heat*(1.0-0.51*ember);
                streak(dl,center,axis,span_px*1.38,r*1.7,0.18,(255,166,89,(alpha*65.0) as u8));
                streak(dl,center,axis,span_px,r*0.58,0.29,(255,221,150,(alpha*199.0) as u8));
                streak(dl,at,axis,r*3.45,r*2.38,0.08,(255,168,90,(heat*45.0) as u8));
                streak(dl,at,axis,r*1.82,r*0.88,0.12,(255,(245.0-21.0*ember) as u8,(205.0-52.0*ember) as u8,(heat*254.0) as u8));
                continue;
            }
            if lane>=378 {
                // Delay incandescence until each ember clears the hot core.
                // Shrink the wake faster than the bead, retaining a short
                // amber glint in recovery. No screen-anchored falloff.
                let onset=0.33;
                let tail=smooth((progress-0.58)/0.42);
                let heat=smooth(progress/onset)*(1.0-tail)*(0.83+energy*0.17);
                let warm=smooth((progress-0.43)/0.53);
                let r=scale*(1.01+0.61*energy)*(1.0-0.36*progress);
                let width=r*(1.0-0.50*warm);
                let len=(span*0.54).clamp(1.38*r,scale*10.0);
                let front=ImVec2::new(start.x+dx*0.87,start.y+dy*0.87);
                streak(dl,front,axis,r*4.1,r*3.4,0.1,(255,163,84,(heat*41.0) as u8));
                streak(dl,center,axis,len*1.4,width*1.65,0.3,(255,183,97,(heat*96.0) as u8));
                streak(dl,center,axis,len,width*0.68,0.38,(255,223,157,(heat*200.0) as u8));
                streak(dl,front,axis,r*1.83,r*0.91,0.09,(255,(242.0-27.0*warm) as u8,(201.0-57.0*warm) as u8,(heat*254.0) as u8));
                continue;
            }
            if lane>=334 {
                // A narrow luminous chip, then a much fainter cooling speck.
                // All endpoints come from the two world-space projections.
                let cool=smooth((progress-0.38)/0.60);
                let heat=smooth(progress/0.18)*(1.0-cool)*(0.83+0.17*energy);
                let slow=lane>=362;
                let head=ImVec2::new(start.x+0.84*dx,start.y+0.84*dy);
                let r=scale*(0.76+0.78*energy)*(1.0-progress*0.38);
                let l=(span*if slow {0.44} else {0.56}).clamp(r*1.2,scale*6.5);
                streak(dl,head,axis,4.1*r,3.3*r,0.12,(255,161,79,(heat*45.0) as u8));
                streak(dl,center,axis,l*1.35,r*1.34,0.34,(255,189,103,(heat*128.0) as u8));
                streak(dl,center,axis,l,r*0.65,0.29,(255,237,177,(heat*193.0) as u8));
                streak(dl,head,axis,r*1.91,r*1.04,0.16,(255,242,200,(heat*254.0) as u8));
                if lane%4==1 {
                    let fleck=ImVec2::new(start.x-dx*0.39,start.y-dy*0.39);
                    streak(dl,fleck,axis,1.28*r,0.76*r,0.13,(255,224,155,(heat*165.0) as u8));
                }
                continue;
            }
            if lane>=274 {
                let hot=smooth(progress/0.175)*(1.0-smooth((progress-0.52)/0.48));
                let hot=if (lane-274)%3==1 {
                    smooth(progress/0.145)*(1.0-smooth((progress-0.56)/0.44))
                } else {hot};
                let power=hot*(0.53+0.47*energy);
                let len=(span*(0.51+energy*0.34)).clamp(2.9*scale,40.0*scale);
                let w=scale*(0.84+energy*1.17)*(1.0-progress*0.56);
                let head=ImVec2::new(start.x+0.88*dx,start.y+0.88*dy);
                // Hot seeds, a continuous amber wake, then a faint detached speck.
                streak(dl,center,axis,len*1.28,w*4.6,0.14,(255,177,114,(power*53.0) as u8));
                streak(dl,center,axis,len,w,0.24,(255,219,167,(power*175.0) as u8));
                streak(dl,center,axis,len*0.88,w*0.62,0.25,(255,248,224,(power*213.0) as u8));
                streak(dl,head,axis,w*5.4,w*3.7,0.0,(255,214,149,(power*117.0) as u8));
                streak(dl,head,axis,w*2.36,w*1.22,0.0,(255,250,227,(power*252.0) as u8));
                if lane%3!=0 {
                    let dust=ImVec2::new(start.x-dx*0.44,start.y-dy*0.44);
                    streak(dl,dust,axis,w*1.96,w*0.76,0.0,(255,223,162,(power*192.0) as u8));
                }
                continue;
            }
            let bead=ImVec2::new(start.x+dx*0.84,start.y+dy*0.84);
            let radius=scale*(0.76+energy*0.92)*(1.0-0.37*progress);
            let len=if late {(span*0.61).clamp(radius*1.3,scale*8.0)}
                          else {(span*(0.56+energy*0.29)).clamp(radius*2.0,scale*37.0)};
            // Low-opacity corona around each head. Let the thin, warm
            // filament die back before the compact incandescent point.
            streak(dl,center,axis,len*1.29,radius*3.2,0.21,(255,174,96,(glow*42.0) as u8));
            streak(dl,center,axis,len,radius*0.69,0.23,(255,215,154,(glow*168.0) as u8));
            for band in (1..=3).rev() {
                let w=band as f32;
                streak(dl,bead,axis,radius*2.25*w,radius*1.39*w,0.0,
                       (255,202,137,(glow*(65.0-w*14.0)) as u8));
            }
            streak(dl,bead,axis,radius*2.22,radius,0.0,(255,241,205,(glow*250.0) as u8));
            continue;
        }
        let fade = 1.0 - smooth((progress - 0.57) / 0.43);
        let energy = ((lane * 37) % 13) as f32 / 12.0;
        let length = (span * (0.58 + 0.36 * energy)).clamp(2.6*scale, 72.0*scale);
        let length = if lane>=92 {length*0.84} else {length};
        let fade = fade * if (32..92).contains(&lane) {0.06+0.94*smooth((progress-0.16)/0.33)}
            else if lane>=92 {0.19+0.81*smooth(progress/0.34)} else {1.0};
        let width = scale * (if (32..92).contains(&lane) {1.3+energy*1.6} else if lane>=130 {0.83+energy*0.94} else if lane>=92 {0.83+energy*1.25} else {1.45+energy*2.45}) * (1.0 - 0.45 * progress);
        // Concentrate the radiance at the moving heads. Long tails are
        // fainter and less uniform, but keep the full world-space flight.
        if (32..92).contains(&lane) {
            let bead = ImVec2::new(start.x+0.83*dx, start.y+0.83*dy);
            streak(dl,bead,axis,5.3*width,width*3.2,0.1,(255,205,143,(fade*75.0) as u8));
            streak(dl,bead,axis,2.7*width,width*1.18,0.1,(255,253,229,(fade*235.0) as u8));
        }
        let fade = fade * if (32..92).contains(&lane) {0.63+0.35*energy} else {1.0};
        for band in (1..=4).rev() {
            let radius = band as f32;
            streak(dl, center, axis, length * (1.0 + 0.14 * radius), width * radius * 1.7,
                   0.18, (255, 202, 141, ((54.0 - 10.0 * radius) * fade) as u8));
        }
        streak(dl, center, axis, length, width, 0.18, (255, 222, 151, (194.0 * fade) as u8));
        streak(dl, center, axis, length * 0.78, width * 0.66, 0.18, (255, 253, 229, (211.0 * fade) as u8));
    }
    for (layer, entry) in LAYERS[..41].iter().enumerate() {
        let state = take32(entry,Ordering::Relaxed);
        if state == 0 { continue; }
        let age = (state >> 48) as f32 / 480.0;
        let center = point(state as u32, size);
        let end = (state >> 24) as u32 & 0xff_ffff;
        let tip = point(end, size);
        let mut axis = ImVec2::new(tip.x-center.x, tip.y-center.y);
        let major = axis.x.abs().max(axis.y.abs());
        let minor = axis.x.abs().min(axis.y.abs());
        let span = major + 0.414*minor;
        if end == 0 || span < 4.0*scale {
            axis = ImVec2::new(0.92,-0.39);
        } else {
            axis.x /= span;
            axis.y /= span;
        }
        let strength = |value: f32| value.clamp(0.0,255.0) as u8;
        match layer {
            0 => {
                #[cfg(ml_recomp_runtime)]
                if PURSUIT_TEXTURE.load(Ordering::Acquire)!=0 { continue; }
                // The right tip enters first and stays pinned while the left
                // tip crosses the view. Keep some camera-projected tilt.
                let projected_slope = (axis.y / axis.x.abs().max(0.40))
                    * if axis.x >= 0.0 { 1.0 } else { -1.0 };
                let slope = (0.36 + 0.13*projected_slope).clamp(0.27,0.47)
                    * size.y/size.x*(16.0/9.0);
                axis = ImVec2::new(-1.0, -slope);
                let right = (center.x + 0.44*size.x).clamp(0.87*size.x,1.04*size.x);
                let frame = age*60.0; let half = size.x*(0.19 + 0.43*smooth((frame-14.0)/10.0));
                let remaining = smooth((frame-14.0)/1.4)*(1.0-smooth((frame-26.0)/14.0));
                let weight = (0.42 + 0.58*smooth((frame-14.0)/10.0))*remaining;
                let origin = ImVec2::new(right-half,
                    center.y+(right-center.x-half)*-axis.y);
                streak(dl,origin,axis,half*1.04,25.0*scale,0.27,(244,32,54,strength(51.0*remaining)));
                streak(dl,origin,axis,half,16.5*scale,0.27,(255,25,48,strength(172.0*remaining)));
                streak(dl,origin,axis,half*0.99,13.5*weight*scale,0.27,(255,116,130,strength(222.0*remaining)));
                streak(dl,origin,axis,half*0.98,10.2*weight*scale,0.27,(255,248,238,strength(255.0*remaining)));
            }
            1 => {
                let fade = (1.0-smooth(age/0.24))*smooth((age+0.008)/0.023);
                let radius = (span*0.22).clamp(10.0*scale, 33.0*scale);
                for (reach,width,alpha) in [(1.0,0.62,38.0),(0.64,0.40,64.0),(0.34,0.22,84.0)] {
                    lens(dl,center,axis,radius*reach*(1.0+age),radius*width,
                         (255,164,102,strength(alpha*fade)));
                }
            }
            2 => {}, // QA: no procedural pursuit ribbon fallback.
            4..=15 if end != 0 => {
                let gain = (state >> 48) as f32 / 255.0;
                let length = (span*0.72).clamp(1.0*scale, 3.5*scale);
                lens(dl,center,axis,length,1.0*scale,(255,125,53,strength(88.0*gain)));
                lens(dl,center,axis,length*0.68,0.55*scale,(255,225,166,strength(224.0*gain)));
            }
            #[cfg(ml_recomp_runtime)]
            16..=39 if end!=0 => ember(dl,center,axis,scale,span,(state>>48) as u32),
            #[cfg(ml_recomp_runtime)]
            40 if end!=0 => {
                // Brief warm-white core; irregular needle sparks leave the
                // collision point instead of holding a solid symmetric cross.
                // The existing world-space ember particles provide the tail.
                let t=(age/0.105).clamp(0.,1.);
                let r=(span*0.51).clamp(9.*scale,33.*scale);
                let core=1.-smooth(age/0.050);
                let fade=tune32(PARRY_GLINT32)*(1.-smooth(t));
                lens(dl,center,axis,r*0.47,r*0.25,(255,176,88,strength(105.*core)));
                lens(dl,center,axis,r*0.24,r*0.12,(255,247,219,strength(247.*core)));
                for (x,y,reach,weight,warm) in [
                    (0.98,0.17,1.13,0.94,false),(0.42,0.91,0.75,0.73,true),
                    (-0.32,0.95,0.90,0.81,false),(-0.94,0.34,1.14,0.83,false),
                    (-0.86,-0.51,0.68,0.70,true),(0.10,-1.00,1.02,0.90,false),
                    (0.72,-0.69,0.83,0.77,true)
                ] {
                    let dir=ImVec2::new(axis.x*x-axis.y*y,axis.y*x+axis.x*y);
                    let travel=r*reach*(0.24+1.59*t);
                    let mid=ImVec2::new(center.x+dir.x*travel,center.y+dir.y*travel);
                    let half=r*reach*(0.31+0.18*t);
                    facet32(dl,mid,dir,half*0.51,1.53*scale,fade*tune32(PARRY_FACET32)*weight);
                    let w=(r*0.032).clamp(0.70*scale,1.18*scale);
                    let (g,b)=if warm {(181,110)} else {(236,207)};
                    lens(dl,mid,dir,half,w,(255,g,b,strength(221.*fade*weight)));
                }
            }
            _ => {}
        }
    }
}
