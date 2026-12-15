use forge::imgui::{color::color, draw::DrawList};
use forge::sys::imgui::ImVec2;
use core::sync::atomic::Ordering;
#[cfg(ml_recomp_runtime)]
pub static SCAR299_TEXTURE: core::sync::atomic::AtomicU64=core::sync::atomic::AtomicU64::new(0);
#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static scar299_draw:[core::sync::atomic::AtomicU32;21]=[const{core::sync::atomic::AtomicU32::new(0)};21];

#[cfg(ml_recomp_runtime)]
fn skin_quad(dl:&DrawList,lo:ImVec2,hi:ImVec2,id:u64,a:ImVec2,b:ImVec2,c:ImVec2,d:ImVec2,
             s:ImVec2,t:ImVec2,e:ImVec2,f:ImVec2,col:u32){
    use forge::sys::imgui::{ImDrawList_AddImageQuad,ImTextureRef};
    // Clip in float space with interpolated UVs. Integer scissors may leave
    // one-pixel seams on a scaled Recomp viewport.
    let mut p=[(a,s);10];let mut tmp=p;
    p[1]=(b,t);p[2]=(c,e);p[3]=(d,f);
    let mut n=4usize;
    for axis in 0..4{
        let side=|x:ImVec2|match axis{0=>x.x-lo.x,1=>hi.x-x.x,2=>x.y-lo.y,_=>hi.y-x.y};
        let mut k=0;
        let mut prev=p[n-1];
        let mut h=side(prev.0);
        for j in 0..n{
            let cur=p[j];let g=side(cur.0);
            if (g>0.&&h<0.)||(g<0.&&h>0.){
                let u=h/(h-g);
                let mix=|x:ImVec2,y:ImVec2|ImVec2::new(x.x+(y.x-x.x)*u,x.y+(y.y-x.y)*u);
                let mut pt=mix(prev.0,cur.0);
                match axis{0=>pt.x=lo.x,1=>pt.x=hi.x,2=>pt.y=lo.y,_=>pt.y=hi.y}
                tmp[k]=(pt,mix(prev.1,cur.1));k+=1;
            }
            if g>=0.{tmp[k]=cur;k+=1;}
            h=g;prev=cur;
        }
        if k<3{return;}
        n=k;
        for j in 0..k{p[j]=tmp[j];}
    }
    let mut j=1;
    while j+1<n{
        let l=(j+2).min(n-1);
        unsafe{ImDrawList_AddImageQuad(dl.raw(),ImTextureRef{_TexData:core::ptr::null_mut(),_TexID:id},
          p[0].0,p[j].0,p[j+1].0,p[l].0,p[0].1,p[j].1,p[j+1].1,p[l].1,col)}
        j+=2;
    }
}

fn norm(x:f32,y:f32)->f32 {
    let a=x.abs();let b=y.abs();
    let m=a.max(b)+0.414*a.min(b)+0.0001;
    (m+(x*x+y*y)/m)*0.5
}
fn smooth(x:f32)->f32{let u=x.clamp(0.,1.);u*u*(3.-2.*u)}
// Soft lobes sharing the decal tangent. The profile is stable across aiming,
// the release flash and the detached particles.
fn plume(dl:&DrawList,at:impl Fn(f32,f32)->ImVec2,form:u32,alpha:f32){
    cloud(dl,ImVec2::new(-1e6,-1e6),ImVec2::new(1e6,1e6),at,form,alpha);
}
fn cloud(dl:&DrawList,lo:ImVec2,hi:ImVec2,at:impl Fn(f32,f32)->ImVec2,form:u32,alpha:f32){
    if alpha<0.005{return;}
    let alpha=alpha.min(1.);
    #[cfg(ml_recomp_runtime)]
    {

        let id=SCAR299_TEXTURE.load(Ordering::Acquire);
        if id!=0{
            let x=0.5+128.*(form&1)as f32;
            let y=(if form&4!=0{512.5}else{384.5})+64.*((form>>1)&1)as f32;
            let uv=|u:f32,v:f32|ImVec2::new((x+127.*u)/256.,(y+63.*v)/704.);
            {skin_quad(dl,lo,hi,id,
                at(-1.,-1.),at(1.,-1.),at(1.,1.),at(-1.,1.),
                uv(0.,0.),uv(1.,0.),uv(1.,1.),uv(0.,1.),color(255,255,255,(255.*alpha)as u8))}
            return;
        }
    }
    let bends=[[-0.25,0.02,0.30],[0.29,-0.28,-0.08],[-0.22,0.28,-0.17],[0.15,-0.18,0.26]];
    for (i,y) in bends[(form&3)as usize].iter().enumerate(){
        let x=(i as f32-1.)*0.38;
        for (w,k) in [(0.53,47.),(0.35,81.),(0.20,107.)]{
            crate::fill_overlay_polygon(dl,&[at(x-w,*y),at(x-0.4*w,*y-w),at(x+0.48*w,*y-w),
                at(x+w,*y),at(x+0.32*w,*y+w),at(x-0.4*w,*y+w)],if form&4!=0{color(250,81,58,(alpha*k*0.87)as u8)}else{color(249,24,16,(alpha*k)as u8)});
        }
    }
}
// Local motes drift away from two small groups. The envelope is cyclic
// in simulation time, including the 63 -> 0 transition at every frame rate.
fn glints(dl:&DrawList,lo:ImVec2,hi:ImVec2,at:impl Fn(f32,f32)->ImVec2,seed:u32,phase:u32,opacity:f32,unit:f32){
    let islands=[
        [(0.21,-0.39),(-0.31,0.49)], [(-0.51,0.29),(0.47,-0.29)],
        [(-0.50,-0.42),(0.47,0.56)], [(0.15,-0.63),(-0.27,0.44)]
    ][seed as usize];
    for j in 0..22u32{
        let (u,v)=if j>=20{(0.,0.)}else{islands[((j%4==0)as usize)^((seed&1)as usize)]};
        let h=j*53+seed*37+j*j*7+seed*j*11;
        let t=((phase*(2+j%3)+j*17+seed*11)&63)as f32/64.;
        let alpha=opacity*smooth(t*4.)*smooth((1.-t)*2.4);
        if alpha<0.04{continue;}
        let dx=((h*11%31)as f32-15.)/52.;
        let dy=((h*17%37)as f32-18.)/49.;
        let m=at(u+dx*(0.6+t),v+dy*(0.6+t)+v*t*0.32);
        let r=unit*(0.126+0.050*((h+j)%5)as f32)*(0.85+0.25*t);
        if m.x+r<lo.x||m.x-r>hi.x||m.y+r<lo.y||m.y-r>hi.y{continue;}
        #[cfg(ml_recomp_runtime)]
        {

            let id=SCAR299_TEXTURE.load(Ordering::Acquire);
            if id!=0{
                let pt=|x:f32,y:f32|ImVec2::new(m.x+x*r,m.y+y*r);
                let uv=|x:f32,y:f32|ImVec2::new((0.5+63.*x)/256.,(640.5+63.*y)/704.);
                {skin_quad(dl,lo,hi,id,
                    pt(-1.,-1.),pt(1.,-1.),pt(1.,1.),pt(-1.,1.),
                    uv(0.,0.),uv(1.,0.),uv(1.,1.),uv(0.,1.),color(255,255,255,(255.*alpha)as u8))}
                continue;
            }
        }
        dl.add_circle_filled(m,r*0.55,color(255,91,60,(110.*alpha)as u8),7);
        dl.add_circle_filled(m,r*0.21,color(255,220,181,(253.*alpha)as u8),6);
    }
}
fn cut(dl:&DrawList,lo:ImVec2,hi:ImVec2,rim:f32,center:ImVec2,size:ImVec2,scale:f32,axes:u32,style:u32,phase:u32,scuff:f32){
    let component=|shift| ((axes>>shift) as u8 as i8) as f32*0.25;
    let mut a=ImVec2::new(component(0),component(8));
    let mut b=ImVec2::new(component(16),component(24));
    let length=norm(a.x,a.y);
    if length<0.75{return;}
    let focused=style&3==2;
    let seed=(style>>2)&3;
    let opacity=rim*((style>>4)&7) as f32/7.;
    let pulse=smooth(1.-(((phase+seed*13)&63)as f32-32.).abs()/32.);
    let gain=if scuff>0.{scuff}else if focused{0.87+0.13*pulse}else{0.93};
    let sx=size.x/640.;let sy=size.y/360.;
    let zoom=(length*1.28).clamp(if focused{10.0}else{7.0},23.0)/length;
    a.x*=sx*zoom;a.y*=sy*zoom;
    b.x*=sx*zoom*1.46;b.y*=sy*zoom*1.46;
    if a.x*b.y-a.y*b.x<0.{b.x= -b.x;b.y= -b.y;}
    let along=norm(a.x,a.y);
    let height=(a.x*b.y-a.y*b.x)/along;
    if height<0.26*scale{return;}
    // Preserve foreshortening, and cap the reach of nearly edge-on triangles.
    let lim=(along*0.94/norm(b.x,b.y)).min(1.);
    b.x*=lim;b.y*=lim;
    // At a grazing angle a long tangent can extend beyond a small limb.
    // Use the projected perpendicular span, not the skewed length of b.
    // Keep the whole focused decal, including glints, in the same frame.
    let narrow=if focused{1.-smooth(((a.x*b.y-a.y*b.x)/(along*along)-0.19)/0.32)}else{0.};
    a.x*=1.-0.44*narrow;a.y*=1.-0.44*narrow;
    b.x*=1.-0.12*narrow;b.y*=1.-0.12*narrow;
    let along=along*(1.-0.44*narrow);
    let point=|u:f32,v:f32| ImVec2::new(center.x+a.x*u+b.x*v,center.y+a.y*u+b.y*v);
    let alpha=opacity*gain;
    let ink=|r,g,b,k:f32|color(r,g,b,(alpha*k)as u8);
    if scuff==0. {
        let w=if focused{2.01+0.12*pulse}else{1.25};
        let h=if focused{2.55+0.27*pulse}else{1.25};
        cloud(dl,lo,hi,|x,y|point(w*x,h*y),if focused{seed|4}else{seed},opacity*if focused{0.52+0.20*pulse}else{0.11+0.04*pulse});
    }else{
        // A hot mottled edge cools to the much longer-lived dark scuff.
        let seconds=phase as f32*(1.20/127.);
        let warm=1.-smooth((seconds-0.04)/0.43);
        cloud(dl,lo,hi,|x,y|point((1.15+0.36*warm)*x,(1.02+0.75*warm)*y),seed,0.81*warm*opacity);
    }
    #[cfg(ml_recomp_runtime)]
    {

        let id=SCAR299_TEXTURE.load(Ordering::Acquire);
        if id!=0{
            let x=0.5+128.*(seed&1)as f32;
            let v=(seed>>1) as f32;
            let stamp=|row:f32,w:f32,h:f32,tint| {
                let uv=|i:f32,j:f32|ImVec2::new((x+127.*i)/256.,(0.5+64.*row+63.*j)/704.);
                {skin_quad(dl,lo,hi,id,
                    point(-w,-h),point(w,-h),point(w,h),point(-w,h),
                    uv(0.,v),uv(1.,v),uv(1.,1.-v),uv(0.,1.-v),tint)}
            };
            if focused{
                stamp(1.,1.31,1.58,ink(255,161,146,9.+12.*pulse));
            }
            let heat=if scuff>0.{1.-smooth((phase as f32-9.)/34.)}else{0.};
            let tint=if scuff>0.{ink((93.+162.*heat)as u8,84,79,224.)}else if focused{ink(255,255,255,200.)}else{ink(255,255,255,255.)};
            stamp(if focused{1.}else{0.},1.19,1.34,tint);
            // Project a soft upper-left key into the decal's tangent frame.
            // Mirroring the atlas reverses the slope along the second axis.
            let dx=(-0.49*a.x-0.87*a.y)/along;
            let dy=(0.49*a.y-0.87*a.x)/along*(1.-2.*v);
            let strength=if focused{201.}else if scuff>0.{154.}else{248.};
            for (row,d) in [(2.,dx),(4.,dy)] {
                if d.abs()>0.01 {
                    stamp(if d<0.{row+1.}else{row},1.19,1.34,ink(255,255,255,strength*d.abs()));
                }
            }
            if focused{glints(dl,lo,hi,point,seed,phase,opacity,along.max(12.*scale));}
            return;
        }
    }
    // Non-textured Forge builds keep the same pose, palette and timing.
    let outline=if seed&1==0 {[-0.04,0.14,-0.20,-0.04,0.18,0.01,-0.15,0.09,0.0]}
        else {[-0.17,-0.09,0.12,-0.13,-0.05,0.21,-0.02,0.12,0.25]};
    let widths=[0.01,0.08,0.19,0.13,0.24,0.21,0.10,0.08,0.01];
    let at=|i:usize,k:f32|point((i as f32-4.)*0.22,outline[i]*if seed&2!=0{-1.}else{1.}+k*widths[i]);
    let dull=scuff>0.;
    let key=(0.49*a.y-0.87*a.x)/along;
    for i in 1..7 {
        for side in [-1.,1.] {
            let shade=if key*side>0.{ink(237,198,151,91.*key.abs())}else{ink(25,10,16,132.*key.abs())};
            let w=if i%3==0{2.65}else{2.05};
            crate::fill_overlay_polygon(dl,&[at(i,1.35*side),at(i+1,1.35*side),at(i+1,w*side),at(i,w*side)],shade);
            dl.add_line(at(i,w*side),at(i+1,w*side),ink(84,44,39,74.),scale*0.79);
        }
    }
    for (w,c) in [(2.9,if focused{ink(255,41,15,110.+45.*pulse)}else{ink(77,7,13,61.)}),
                  (1.66,ink(43,12,17,225.)),(1.0,if dull{ink(62,22,18,170.)}else{ink(201,25,24,246.)}),
                  (0.43,if focused{ink(217,127,91,194.)}else{ink(244,68,26,if dull{0.}else{157.})})]{
        for i in 0..8{crate::fill_overlay_polygon(dl,&[at(i,-w),at(i+1,-w),at(i+1,w),at(i,w)],c);}
    }
    for (i,v) in [(2,-0.57),(4,0.62),(5,-0.47)]{
        let k=if seed&2!=0{-v}else{v};
        dl.add_line(at(i,0.),point((i as f32-3.)*0.22,k),ink(100,12,9,211.),scale*0.72);
    }
    if focused{glints(dl,lo,hi,point,seed,phase,opacity,along.max(12.*scale));}
}

fn burst(dl:&DrawList,o:ImVec2,scale:f32,axes:u32,style:u32,seconds:f32){
    let age=seconds/0.92;
    let x=axes as u8 as i8 as f32;let y=(axes>>8)as u8 as i8 as f32;
    let length=norm(x,y);
    let (tx,ty)=if length<2.{(1.,0.)}else{(x/length,y/length)};
    let px=scale*(length/45.).clamp(0.66,1.32);
    let p=|a:f32,b:f32|ImVec2::new(o.x+px*(tx*a-ty*b),o.y+px*(ty*a+tx*b));
    let visibility=((style>>4)&7)as f32/7.;
    let ink=|r,g,b,k:f32|color(r,g,b,(k*visibility)as u8);
    let seed=(style>>2)&3;
    let spark=1.-smooth(seconds/0.135);
    let red=1.-smooth((seconds-0.045)/0.255);
    if red>0.{
        let swell=smooth(seconds/0.108);
        plume(dl,|x,y|p((26.+15.*swell)*x,(18.+18.*swell)*y),seed,visibility*0.86*red);
        plume(dl,|x,y|p(16.*x-6.*swell,26.*y+6.*swell),(seed+1)&3,visibility*0.49*red);
    }
    for i in 0..7u32{
        let h=(i*333+seed*83)%719;
        let t=(seconds-(h%5)as f32*0.012)/(0.35+(h%263)as f32*0.001);
        if !(t>0.&&t<1.){continue;}
        let dx=((i*47+seed*17)%127)as f32/63.-1.;
        let dy=if i&1==0{-0.62}else{0.72};
        let dist=(19.+(h%27)as f32)*t*(2.-t);
        let radius=(6.+(h%9)as f32)*smooth(t/0.19)*(1.+0.42*t);
        let fade=(1.-smooth((t-0.12)/0.88))*visibility;
        plume(dl,|x,y|p(dx*dist+radius*(x*dx-y*dy),dy*dist+radius*(x*dy+y*dx)*0.86),
              (seed+i)&3,0.69*fade);
    }
    if spark>0.{
        for (r,c) in [(13.,ink(255,53,14,39.*spark)),(9.,ink(255,96,20,62.*spark)),
                      (6.,ink(255,146,37,91.*spark)),(3.2,ink(255,218,124,158.*spark))]{
            dl.add_circle_filled(o,r*px,c,16);
        }
        let w=1.32*spark;
        crate::fill_overlay_polygon(dl,&[p(-11.,0.),p(-1.,-w),p(12.,0.),p(1.,w)],ink(255,243,205,248.*spark));
    }
    if age>=0.72{return;}
    for i in 0..47u32 {
        let h=(i*1877+i*i*157+seed*2731+317)%7919;
        let dust=i>=42;
        let chip=i<11;
        let delay=if dust{0.07}else if i<23{0.}else{0.016+0.001*(h%77)as f32};
        let life=(if dust{0.43}else if chip{0.39}else{0.26})+(h%109)as f32*0.0013;
        let t=(age-delay)/life;
        if t<0.||t>=1.{continue;}
        let fade=1.-smooth(t);
        let u=((h*23%151)as f32-75.)/75.;
        let v=(if i&1==0{-1.}else{1.})*(0.16+(h*53%88)as f32/91.);
        let speed=if dust{14.}else{16.+(h*37%43)as f32};
        let d=speed*t*(2.-t);
        let a=u*d+((h*13%15)as f32-7.);let b=v*d;
        let mut at=p(a,b);
        at.y+=px*(if dust{-9.*t}else{17.*t*t});
        if dust{
            dl.add_circle_filled(at,(2.+5.*t)*px,ink(119,63,40,43.*fade),9);
        }else if chip{
            let width=(0.45+(h%9)as f32*0.11)*fade*px;
            let pt=|x:f32,y:f32| ImVec2::new(at.x+width*x,at.y+width*y);
            let col=if i%3==0{ink(224,161,97,222.*fade)}else{ink(104,23,24,231.*fade)};
            crate::fill_overlay_polygon(dl,&[pt(-u-v,-v+u),pt(u*2.,v*2.),pt(v,-u)],col);
        }else{
            let (du,dv)=(tx*u-ty*v,ty*u+tx*v);
            let len=px*(2.+(h%9)as f32)*(1.-t);
            let tail=ImVec2::new(at.x-du*len,at.y-dv*len);
            let w=px*(0.18+0.36*fade);
            let mid=|f:f32|ImVec2::new(at.x-du*len*0.16+dv*f*w,at.y-dv*len*0.16-du*f*w);
            let hot=i%3!=0;
            let trail=[tail,mid(-1.),at,mid(1.)];
            dl.add_line(tail,at,ink(255,44,18,55.*fade),w*3.5);
            crate::fill_overlay_polygon(dl,&trail,if hot{ink(255,141,57,244.*fade)}else{ink(248,56,18,215.*fade)});
            dl.add_circle_filled(at,w*0.90,if hot{ink(255,228,152,239.*fade)}else{ink(255,106,40,231.*fade)},5);
        }
    }
}

fn number(dl:&DrawList,center:ImVec2,scale:f32,age:f32,mut amount:u32){
    if amount == 0 { return; }
    let mut digits = [b'0'; 10];
    let mut start = digits.len();
    while amount > 0 {
        start -= 1;
        digits[start] += (amount % 10) as u8;
        amount /= 10;
    }
    if let Ok(label) = core::str::from_utf8(&digits[start..]) {
        let alpha = ((1.0 - age) * 4.0).clamp(0.0, 1.0);
        let pos = ImVec2::new(center.x + 6.0 * scale, center.y - (17.0 + 9.0 * age) * scale);
        dl.add_text(ImVec2::new(pos.x + scale, pos.y + scale), color(32, 14, 6, (235.0 * alpha) as u8), label);
        dl.add_text(pos, color(255, 208, 99, (255.0 * alpha) as u8), label);
    }
}

#[cfg(ml_recomp_runtime)]
#[unsafe(no_mangle)]
pub static scar302_clip:[core::sync::atomic::AtomicU32;6]=[const{core::sync::atomic::AtomicU32::new(0)};6];

// Convert the union into disjoint scissors. Splitting only at cell boundaries
// prevents overlapping translucent passes from doubling up at triangle seams.
fn masks(mut bits:[u64;64], mut emit:impl FnMut(usize,usize,usize,usize))->u32{
    let mut count=0;
    for top in 0..64{
        while bits[top]!=0{
            let l=bits[top].trailing_zeros() as usize;
            let w=(bits[top]>>l).trailing_ones() as usize;
            let line=(!0u64>>(64-w))<<l;
            let mut end=top;
            while end<64 && bits[end]&line==line{bits[end]&=!line;end+=1;}
            emit(l,top,l+w,end);
            count+=1;
        }
    }
    count
}
fn on_skin(dl:&DrawList,slot:usize,raw:u32,center:ImVec2,size:ImVec2,paint:impl Fn(ImVec2,ImVec2,f32)){
    let state=&crate::SKIN_BITS[slot];
    let first=state[128].load(Ordering::Acquire);
    let mut bits=[0u64;64];
    for (i,b) in bits.iter_mut().enumerate(){
        *b=state[i*2].load(Ordering::Relaxed)as u64|((state[i*2+1].load(Ordering::Relaxed)as u64)<<32);
    }
    core::sync::atomic::fence(Ordering::Acquire);
    if first!=raw||state[128].load(Ordering::Relaxed)!=raw{
        #[cfg(ml_recomp_runtime)]
        scar302_clip[0].fetch_add(1,Ordering::Relaxed);
        return;
    }
    let xy=|x:usize,y:usize|ImVec2::new(
        center.x+(x as f32-32.)*size.x*(3./1280.),
        center.y+(y as f32-32.)*size.y*(3./720.));
    let mut cells=0u32;
    // Feather only inwards. Each cell is painted once. The outside of
    // the local working window is not necessarily a silhouette.
    let mut count=0u32;
    for layer in 0..3{
      let mut next=[0u64;64];
      let mut band=[0u64;64];
      for j in 0..64usize{
          let strip=bits[j.saturating_sub(1)]&bits[j]&bits[(j+1).min(63)];
          if layer<2{next[j]=strip&((strip<<1)|1)&((strip>>1)|(1u64<<63));}
          band[j]=bits[j]^next[j];
      }
      let rim=[0.22,0.61,1.0][layer];
      count+=masks(band,|l,t,r,b|{
        cells+=((r-l)*(b-t))as u32;
        let lo=xy(l,t);let hi=xy(r,b);
        #[cfg(ml_recomp_runtime)]
        let scissor=SCAR299_TEXTURE.load(Ordering::Acquire)==0;
        #[cfg(not(ml_recomp_runtime))]
        let scissor=true;
        if scissor{
            let snap=|v:ImVec2|ImVec2::new((v.x+0.5)as i32 as f32,(v.y+0.5)as i32 as f32);
            dl.push_clip_rect(snap(lo),snap(hi),true);
        }
        paint(lo,hi,rim);
        if scissor{dl.pop_clip_rect();}
      });
      bits=next;
    }
    #[cfg(ml_recomp_runtime)]
    if option_env!("LINGYUE_CAPTURE32").is_some(){

        scar302_clip[1].fetch_add(1,Ordering::Relaxed);
        if count==0{scar302_clip[2].fetch_add(1,Ordering::Relaxed);}
        if cells<4096{scar302_clip[3].fetch_add(1,Ordering::Relaxed);}
        scar302_clip[4].store(count,Ordering::Relaxed);
        scar302_clip[5].store(cells,Ordering::Relaxed);
    }
}

pub fn draw(dl: &DrawList, size: ImVec2, scale: f32, wounds: &[u64]) {

    for (i,&wound) in wounds.iter().enumerate() {
        if wound==0{continue;}
        let center=ImVec2::new((wound&4095)as f32/4094.*size.x,
            (1.-((wound>>12)&4095)as f32/4094.)*size.y);
        let raw=wound as u32;let style=raw>>24;
        let detail=(wound>>32)as u32;
        let extra=crate::WOUND_SURFACES[i].load(Ordering::Relaxed);
        let valid=(extra as u32^raw)&0x80ff_ffff==0;
        let more=if valid{(extra>>32)as u32}else{0};
        let broken=style&128!=0;
        let meta=if valid{((extra>>24)&127)as u32}else{0};
        let air=broken&&meta&1!=0;
        #[cfg(ml_recomp_runtime)]
        if option_env!("LINGYUE_CAPTURE32").is_some(){
            let k=if air{3}else if broken{2}else if style&3==2{1}else{0};
            let j=k*5;
            scar299_draw[j+1].store(raw,Ordering::Relaxed);
            scar299_draw[j+2].store(detail,Ordering::Relaxed);
            scar299_draw[j+3].store(more,Ordering::Relaxed);
            scar299_draw[j+4].store(meta,Ordering::Relaxed);
            scar299_draw[j].fetch_add(1,Ordering::Relaxed);
            if !valid{scar299_draw[20].fetch_add(1,Ordering::Relaxed);}
        }
        if broken{
            let age=(style&127)as f32/127.;
            let seconds=age*1.20;
            if valid{
                let fade=1.-smooth((seconds-0.30)/0.90);
                if !air&&fade>0.{on_skin(dl,i,raw,center,size,|lo,hi,rim|cut(dl,lo,hi,rim,center,size,scale,more,meta&!3,style&127,fade));}
                if air||meta&2!=0{burst(dl,center,scale,more,meta,seconds);}
            }
        }else{if valid{on_skin(dl,i,raw,center,size,|lo,hi,rim|cut(dl,lo,hi,rim,center,size,scale,detail,style,more,0.));}}
    }
    // Plume markers carry zero damage. Keep the original popup above all plumes.
    for &wound in wounds {
        let kind=(wound>>24)as u8;
        let amount=(wound>>32)as u32;
        if kind<128||amount==0{continue;}
        let secs=(kind&127)as f32*(1.20/127.);
        if secs>=0.85{continue;}
        let center=ImVec2::new((wound&4095)as f32/4094.*size.x,
            (1.-((wound>>12)&4095)as f32/4094.)*size.y);
        number(dl,center,scale,secs/0.85,amount);
    }
}
