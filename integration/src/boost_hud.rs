use forge::log::prelude::*;
extern crate alloc;

use alloc::{ffi::CString, format};
use core::sync::atomic::{AtomicI32, AtomicU32, Ordering::Relaxed};
use forge::{
    fs::{file_exists, savedata},
    imgui::{color::color, draw::DrawList, font::ImFont, item, layout, slider, tree, widgets},
    mt::{fs::{MtFile, OpenMode}, object::Object},
    sys::imgui::{ImDrawFlags, ImGuiSliderFlags, ImGuiTreeNodeFlags, ImTextureRef, ImVec2},
};



// Coordinates are in the shared 640 × 360 HUD space. A single word keeps
// a render snapshot consistent with the settings shown in the Forge panel.
const DEFAULT_LAYOUT: u32 = pack(242, 324, 100);
const MHGU_LAYOUT: u32 = pack(137, 46, 100);
static PLACEMENT: AtomicU32 = AtomicU32::new(DEFAULT_LAYOUT);
static SAVED: AtomicU32 = AtomicU32::new(DEFAULT_LAYOUT);
static STORAGE: AtomicU32 = AtomicU32::new(0);
static PREVIEW_FRAME: AtomicI32 = AtomicI32::new(i32::MIN);

const fn pack(x: i32, y: i32, percent: i32) -> u32 {
    x as u32 | (y as u32) << 10 | (percent as u32) << 19
}

fn unpack(word: u32) -> (i32, i32, i32) {
    ((word & 1023) as i32, ((word >> 10) & 511) as i32, (word >> 19) as i32)
}

fn clamp_placement(word: u32) -> u32 {
    let (x, y, percent) = unpack(word);
    let percent = percent.clamp(50, 175);
    let scale = 0.0082 * percent as f32;
    let max_x = (638.0 - 118. * scale) as i32;
    let max_y = (358.0 - 42. * scale) as i32;
    pack(x.clamp(2, max_x), y.clamp(2, max_y), percent)
}

fn with_storage<T>(access: impl FnOnce(&CString) -> T) -> Option<T> {
    if !savedata::mount() { return None; }
    let path = CString::new(format!("{}:/lingyue_bracer.bin", savedata::mount_point()));
    let result = path.ok().map(|path| access(&path));
    savedata::unmount();
    result
}

fn load_placement() {
    if STORAGE.load(Relaxed) != 0 { return; }
    let value = with_storage(|path| {
        if !path.to_str().is_ok_and(file_exists) { return None; }
        let file = MtFile::open(path, OpenMode::Read).ok()?;
        let mut bytes = [0; 8];
        let count = file.read(&mut bytes);
        file.close();
        file.destroy();
        let [b0, b1, b2, b3, a, b, c, d] = bytes;
        if count == 8 && [b0, b1, b2, b3] == *b"LYH1" {
            Some(clamp_placement(u32::from_le_bytes([a, b, c, d])))
        } else {
            None
        }
    });
    if let Some(value) = value {
        if let Some(value) = value {
            PLACEMENT.store(value, Relaxed);
            SAVED.store(value, Relaxed);
        }
        STORAGE.store(1, Relaxed);
    }
}

fn save_placement(word: u32) -> bool {
    with_storage(|path| {
        let Ok(file) = MtFile::open(path, OpenMode::Write) else { return false; };
        let mut bytes = *b"LYH1\0\0\0\0";
        bytes[4..].copy_from_slice(&word.to_le_bytes());
        let written = file.write(&bytes);
        file.close();
        file.destroy();
        written == bytes.len()
    }).unwrap_or(false)
}

#[forge::imgui_render]
fn settings() {
    if !tree::collapsing_header(c"Lingyue - Boost bracer", ImGuiTreeNodeFlags::None) {
        PREVIEW_FRAME.store(i32::MIN, Relaxed);
        return;
    }
    load_placement();
    PREVIEW_FRAME.store(item::get_frame_count(), Relaxed);
    let (mut x, mut y, mut percent) = unpack(PLACEMENT.load(Relaxed));
    let flags = ImGuiSliderFlags::AlwaysClamp;
    slider::slider_int(c"Scale (%)", &mut percent, 50, 175, flags);
    (x, y, percent) = unpack(clamp_placement(pack(x, y, percent)));
    let (max_x, max_y, _) = unpack(clamp_placement(pack(640, 360, percent)));
    slider::slider_int(c"Horizontal position", &mut x, 2, max_x, flags);
    slider::slider_int(c"Vertical position", &mut y, 2, max_y, flags);
    let mut value = clamp_placement(pack(x, y, percent));
    let size = ImVec2::new(0.0, 0.0);
    if widgets::button(c"Restore defaults", size) { value = DEFAULT_LAYOUT; }
    layout::same_line(0.0, -1.0);
    if widgets::button(c"MHGU placement", size) { value = MHGU_LAYOUT; }
    layout::same_line(0.0, -1.0);
    if widgets::button(c"Save bracer layout", size) {
        if save_placement(value) {
            SAVED.store(value, Relaxed);
            STORAGE.store(1, Relaxed);
        } else {
            STORAGE.store(2, Relaxed);
        }
    }
    PLACEMENT.store(value, Relaxed);
    if STORAGE.load(Relaxed) == 2 {
        widgets::text("Could not save the bracer layout.");
    } else if value != SAVED.load(Relaxed) {
        widgets::text("Layout changes are unsaved.");
    }
}

pub fn render_state(state: u32) -> u32 {
    let age = item::get_frame_count().wrapping_sub(PREVIEW_FRAME.load(Relaxed));
    if (0..=1).contains(&age) { return if state != 0 { state } else { 1 | 2 | (72 << 8) | (240 << 16) }; }
    if state == 0 { motion_update(|m| *m=Motion::EMPTY); }
    if state != 0 && STORAGE.load(Relaxed) == 0 {
        load_placement();
        // Some runtimes do not expose a writable save mount.
        if STORAGE.load(Relaxed) == 0 { STORAGE.store(1, Relaxed); }
    }
    state
}


#[derive(Clone, Copy)]
struct Motion {
    live: bool, active: bool, lit: bool, expiry_id: u32, tick: u32,
    clock: f32, time: f32, remaining: f32, reserve: f32,
    ignite: f32, refill: f32, cooldown: f32, fill: f32, fill_from: f32,
    arrival: f32, expiry: f32, burst: [f32; 3],
}

impl Motion {
    const EMPTY: Self = Self {
        live: false, active: false, lit: false, expiry_id: 0, tick: 0,
        clock: 0., time: 0., remaining: 0., reserve: 0.,
        ignite: 0., refill: 0., cooldown: 0., fill: 0., fill_from: 0.,
        arrival: 0., expiry: 0., burst: [0.; 3],
    };

    fn advance(&mut self, active: bool, remaining: f32, reserve: f32, sample: u32) {
        let tick = (sample >> 11) & 0x1ffff;
        let expiry_id = sample >> 28;
        let lit = active || reserve >= 1.;
        if !self.live {
            *self = Self { live: true, active, lit, expiry_id, tick, time: remaining, remaining, reserve, ..Self::EMPTY };
            return;
        }
        let dt = (tick.wrapping_sub(self.tick) & 0x1ffff).min(12) as f32 / 120.;
        self.tick = tick;
        self.clock = (self.clock + dt) % 120.;
        let prior_reserve = self.reserve;
        self.reserve = reserve.min(prior_reserve + dt*6.);
        for x in [&mut self.ignite, &mut self.refill, &mut self.cooldown, &mut self.fill, &mut self.arrival, &mut self.expiry] {
            *x = (*x-dt).max(0.);
        }
        for i in 0..3 {
            self.burst[i] = (self.burst[i]-dt).max(0.);
            let target = (i+1) as f32;
            if prior_reserve < target && self.reserve >= target { self.burst[i] = 0.4; }
            if reserve < target { self.burst[i] = 0.; }
        }
        if active && !self.active {
            self.ignite = 0.45;
            self.fill = 0.35;
            self.fill_from = 0.;
            self.expiry = 0.;
            self.cooldown = 0.;
        } else if active && remaining > self.remaining+0.035 {
            self.refill = 0.3;
        } else if !active && self.active {
            self.cooldown = 0.35;
        }
        if !active && expiry_id != self.expiry_id {
            self.expiry = 0.6;
            self.cooldown = 0.;
        }
        if lit && !self.lit { self.arrival = 0.45; }
        if !lit { self.arrival = 0.; }
        if !active {
            self.time = 0.;
            self.fill = 0.;
            self.ignite = 0.;
            self.refill = 0.;
        } else if self.fill > 0. {
            let back = self.fill/0.35;
            self.time = remaining.min(self.fill_from+(1.-self.fill_from)*(1.-back*back));
        } else {
            self.time = remaining.min(self.time+dt*8.);
        }
        self.active = active;
        self.lit = lit;
        self.remaining = remaining;
        self.expiry_id = expiry_id;
    }
}

// Serialize render snapshots without blocking if the renderer is reentered.
struct RenderMotion(core::cell::UnsafeCell<Motion>);
unsafe impl Sync for RenderMotion {}
static MOTION: RenderMotion = RenderMotion(core::cell::UnsafeCell::new(Motion::EMPTY));
static MOTION_BUSY: core::sync::atomic::AtomicBool = core::sync::atomic::AtomicBool::new(false);

fn motion_update(f: impl FnOnce(&mut Motion)) -> Motion {
    use core::sync::atomic::Ordering::{Acquire, Release};
    if MOTION_BUSY.compare_exchange(false,true,Acquire,Relaxed).is_err() { return Motion::EMPTY; }
    struct Unlock;
    impl Drop for Unlock {
        fn drop(&mut self) { MOTION_BUSY.store(false,Release); }
    }
    let _lock=Unlock;
    let m=unsafe { &mut *MOTION.0.get() };
    f(m);
    *m
}


#[derive(Clone, Copy)]
struct Sprite { x: f32, y: f32, nx: f32, ny: f32, dx: f32, dy: f32, w: f32, h: f32 }
impl Sprite {
    const fn new(x: u16, y: u16, nx: u16, ny: u16, dx: f32, dy: f32, w: f32, h: f32) -> Self {
        Self {x:x as f32,y:y as f32,nx:nx as f32,ny:ny as f32,dx,dy,w,h}
    }
    #[allow(dead_code)]
    fn draw(self, dl: &DrawList, tex: ImTextureRef, origin: ImVec2, s: f32, x: f32, y: f32) {
        if self.nx==0. { return; }
        let (x,y)=(origin.x+s*(x+self.dx),origin.y+s*(y+self.dy));
        let (aw,ah)=(ATLAS_W as f32,ATLAS_H as f32);
        dl.add_image(tex, ImVec2::new(x,y), ImVec2::new(x+s*self.w,y+s*self.h),
            ImVec2::new(self.x/aw,self.y/ah),ImVec2::new((self.x+self.nx)/aw,(self.y+self.ny)/ah),0xffff_ffff);
    }
}
include!("boost_hud_frames.inc");


fn atlas() -> Option<ImTextureRef> {
    let handle = BRACER_TEXTURE.load(core::sync::atomic::Ordering::Acquire);
    (handle!=0).then_some(ImTextureRef { _TexData: core::ptr::null_mut(), _TexID: handle })
}

static BRACER_TEXTURE: core::sync::atomic::AtomicU64 = core::sync::atomic::AtomicU64::new(0);

#[repr(C, align(4096))]
struct NvnStorage([u8; 32*1024*1024]);
#[repr(C, align(64))]
struct NvnObject([u8; 1024]);
static mut BRACER_GPU_STORAGE: NvnStorage = NvnStorage([0;32*1024*1024]);
static mut BRACER_GPU_POOL: NvnObject = NvnObject([0;1024]);
static mut BRACER_GPU_TEXTURE: NvnObject = NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
#[repr(C,align(4096))]
struct PursuitStorage([u8;1024*1024]);
#[cfg(ml_recomp_runtime)]
static mut PURSUIT_STORAGE:PursuitStorage=PursuitStorage([0;1024*1024]);
#[cfg(ml_recomp_runtime)]
static mut PURSUIT_POOL:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut PURSUIT_GPU:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut EMBER_STORAGE:PursuitStorage=PursuitStorage([0;1024*1024]);
#[cfg(ml_recomp_runtime)]
static mut EMBER_POOL:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut EMBER_GPU:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
#[repr(align(4096))]
struct ParrySmokeStorage([u8; 256*1024]);
#[cfg(ml_recomp_runtime)]
static mut SMOKE_STORAGE:ParrySmokeStorage=ParrySmokeStorage([0;256*1024]);
#[cfg(ml_recomp_runtime)]
static mut SMOKE_POOL:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut SMOKE_GPU:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
#[repr(align(4096))]
struct BladeLightStorage([u8;256*1024]);
#[cfg(ml_recomp_runtime)]
static mut ARC14_STORAGE:BladeLightStorage=BladeLightStorage([0;256*1024]);
#[cfg(ml_recomp_runtime)]
static mut ARC14_POOL:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut ARC14_GPU:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut STEEL296_STORAGE:BladeLightStorage=BladeLightStorage([0;256*1024]);
#[cfg(ml_recomp_runtime)]
static mut STEEL296_POOL:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut STEEL296_GPU:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
#[repr(align(4096))]
struct ScarStorage([u8;768*1024]);
#[cfg(ml_recomp_runtime)]
static mut SCAR299_STORAGE:ScarStorage=ScarStorage([0;768*1024]);
#[cfg(ml_recomp_runtime)]
static mut SCAR299_POOL:NvnObject=NvnObject([0;1024]);
#[cfg(ml_recomp_runtime)]
static mut SCAR299_GPU:NvnObject=NvnObject([0;1024]);

unsafe extern "C" {
    fn forge_graphics_registerTexture(texture:*mut u8, view:*const u8) -> u64;
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn forge_onNvnInit(gpa:usize,device:*mut u8,_queue:*mut u8) {
    if gpa==0 || device.is_null() || BRACER_TEXTURE.load(Relaxed)!=0 { return; }
    type Gpa=unsafe extern "C" fn(*mut u8,*const core::ffi::c_char)->usize;
    let gpa:Gpa=unsafe {core::mem::transmute(gpa)};
    macro_rules! resolve {
        ($name:literal,$ty:ty) => {{
            let p=unsafe {gpa(device, core::ffi::CStr::from_bytes_with_nul_unchecked(concat!($name,"\0").as_bytes()).as_ptr())};
            if p==0 { return; }
            unsafe {core::mem::transmute::<usize,$ty>(p)}
        }};
    }
    type Reset=unsafe extern "C" fn(*mut u8);
    type Dev=unsafe extern "C" fn(*mut u8,*mut u8);
    type Set=unsafe extern "C" fn(*mut u8,u32);
    type Init=unsafe extern "C" fn(*mut u8,*mut u8)->u8;
    let defaults=resolve!("nvnTextureBuilderSetDefaults",Reset);
    let set_device=resolve!("nvnTextureBuilderSetDevice",Dev);
    let size2d=resolve!("nvnTextureBuilderSetSize2D",unsafe extern "C" fn(*mut u8,u32,u32));
    let format=resolve!("nvnTextureBuilderSetFormat",Set);
    let storage_size=resolve!("nvnTextureBuilderGetStorageSize",unsafe extern "C" fn(*const u8)->usize);
    let set_texture_store=resolve!("nvnTextureBuilderSetStorage",unsafe extern "C" fn(*mut u8,*mut u8,isize));
    let init_texture=resolve!("nvnTextureInitialize",Init);
    let write=resolve!("nvnTextureWriteTexels",unsafe extern "C" fn(*mut u8,*const u8,*const i32,*const u8));
    let pool_defaults=resolve!("nvnMemoryPoolBuilderSetDefaults",Reset);
    let pool_device=resolve!("nvnMemoryPoolBuilderSetDevice",Dev);
    let set_pool_store=resolve!("nvnMemoryPoolBuilderSetStorage",unsafe extern "C" fn(*mut u8,*mut u8,usize));
    let init_pool=resolve!("nvnMemoryPoolInitialize",Init);

    let mut pb=NvnObject([0;1024]);
    let mut tb=NvnObject([0;1024]);
    let p=pb.0.as_mut_ptr();
    let t=tb.0.as_mut_ptr();
    let gpu_pool=core::ptr::addr_of_mut!(BRACER_GPU_POOL).cast::<u8>();
    let gpu_texture=core::ptr::addr_of_mut!(BRACER_GPU_TEXTURE).cast::<u8>();
    let gpu_storage=core::ptr::addr_of_mut!(BRACER_GPU_STORAGE).cast::<u8>();
    unsafe {
        defaults(t);
        set_device(t,device);
        size2d(t,ATLAS_W as u32,ATLAS_H as u32);
        format(t,0x25); // Recomp NVN_FORMAT_RGBA8
        let padded=storage_size(t).saturating_add(4095)&!4095;
        if padded<ATLAS_RGBA.len() || padded>32*1024*1024 { return; }
        pool_defaults(p);
        pool_device(p,device);
        set_pool_store(p,gpu_storage,padded);
        if init_pool(gpu_pool,p)==0 { return; }
        set_texture_store(t,gpu_pool,0);
        if init_texture(gpu_texture,t)==0 { return; }
        let region=[0,0,0,ATLAS_W as i32,ATLAS_H as i32,1];
        write(gpu_texture,core::ptr::null(),region.as_ptr(),ATLAS_RGBA.as_ptr());
        let id=forge_graphics_registerTexture(gpu_texture,core::ptr::null());
        if id!=0 {
            BRACER_TEXTURE.store(id,core::sync::atomic::Ordering::Release);
            info!("Lingyue Bracer: NVN texture ready");
            #[cfg(ml_recomp_runtime)]
            {
                let st=core::ptr::addr_of_mut!(PURSUIT_STORAGE).cast::<u8>();
                let pool=core::ptr::addr_of_mut!(PURSUIT_POOL).cast::<u8>();
                let texture=core::ptr::addr_of_mut!(PURSUIT_GPU).cast::<u8>();
                let texels=include_bytes!("pursuit_atlas.rgba");
                defaults(t);set_device(t,device);size2d(t,320,480);format(t,0x25);
                let size=storage_size(t).saturating_add(4095)&!4095;
                if size>=texels.len() && size<=1024*1024 {
                    pool_defaults(p);pool_device(p,device);set_pool_store(p,st,size);
                    if init_pool(pool,p)!=0 {
                        set_texture_store(t,pool,0);
                        if init_texture(texture,t)!=0 {
                            let region=[0,0,0,320,480,1];
                            write(texture,core::ptr::null(),region.as_ptr(),texels.as_ptr());
                            let handle=forge_graphics_registerTexture(texture,core::ptr::null());
                            if handle!=0 {
                                crate::radiance::PURSUIT_TEXTURE.store(handle,core::sync::atomic::Ordering::Release);
                                info!("Lingyue Pursuit: original tile atlas ready");
                            }
                        }
                    }
                }
                let st=core::ptr::addr_of_mut!(EMBER_STORAGE).cast::<u8>();
                let pool=core::ptr::addr_of_mut!(EMBER_POOL).cast::<u8>();
                let texture=core::ptr::addr_of_mut!(EMBER_GPU).cast::<u8>();
                let texels=include_bytes!("pursuit_ember.rgba");
                defaults(t);set_device(t,device);size2d(t,512,256);format(t,0x25);
                let size=storage_size(t).saturating_add(4095)&!4095;
                if size>=texels.len() && size<=1024*1024 {
                    pool_defaults(p);pool_device(p,device);set_pool_store(p,st,size);
                    if init_pool(pool,p)!=0 {
                        set_texture_store(t,pool,0);
                        if init_texture(texture,t)!=0 {
                            let region=[0,0,0,512,256,1];
                            write(texture,core::ptr::null(),region.as_ptr(),texels.as_ptr());
                            let handle=forge_graphics_registerTexture(texture,core::ptr::null());
                            if handle!=0 {
                                crate::radiance::EMBER_TEXTURE.store(handle,core::sync::atomic::Ordering::Release);
                                info!("Lingyue Pursuit: original ember atlas ready");
                            }
                        }
                    }
                }
                let st=core::ptr::addr_of_mut!(SMOKE_STORAGE).cast::<u8>();
                let pool=core::ptr::addr_of_mut!(SMOKE_POOL).cast::<u8>();
                let texture=core::ptr::addr_of_mut!(SMOKE_GPU).cast::<u8>();
                let texels=include_bytes!("parry_smoke.rgba");
                defaults(t);set_device(t,device);size2d(t,192,64);format(t,0x25);
                let size=storage_size(t).saturating_add(4095)&!4095;
                if size>=texels.len() && size<=256*1024 {
                    pool_defaults(p);pool_device(p,device);set_pool_store(p,st,size);
                    if init_pool(pool,p)!=0 {
                        set_texture_store(t,pool,0);
                        if init_texture(texture,t)!=0 {
                            let region=[0,0,0,192,64,1];
                            write(texture,core::ptr::null(),region.as_ptr(),texels.as_ptr());
                            let handle=forge_graphics_registerTexture(texture,core::ptr::null());
                            if handle!=0 {
                                crate::radiance::SMOKE_TEXTURE.store(handle,core::sync::atomic::Ordering::Release);
                                info!("Lingyue Parry: soft dust texture ready");
                            }
                        }
                    }
                }
                let st=core::ptr::addr_of_mut!(ARC14_STORAGE).cast::<u8>();
                let pool=core::ptr::addr_of_mut!(ARC14_POOL).cast::<u8>();
                let texture=core::ptr::addr_of_mut!(ARC14_GPU).cast::<u8>();
                let texels=include_bytes!("pursuit_arc14.rgba");
                defaults(t);set_device(t,device);size2d(t,256,128);format(t,0x25);
                let size=storage_size(t).saturating_add(4095)&!4095;
                if size>=texels.len() && size<=256*1024 {
                    pool_defaults(p);pool_device(p,device);set_pool_store(p,st,size);
                    if init_pool(pool,p)!=0 {
                        set_texture_store(t,pool,0);
                        if init_texture(texture,t)!=0 {
                            let region=[0,0,0,256,128,1];
                            write(texture,core::ptr::null(),region.as_ptr(),texels.as_ptr());
                            let handle=forge_graphics_registerTexture(texture,core::ptr::null());
                            if handle!=0 {
                                crate::radiance::ARC14_TEXTURE.store(handle,core::sync::atomic::Ordering::Release);
                                info!("Lingyue Pursuit: ARC14 profile ready");
                            }
                        }
                    }
                }
                let st=core::ptr::addr_of_mut!(STEEL296_STORAGE).cast::<u8>();
                let pool=core::ptr::addr_of_mut!(STEEL296_POOL).cast::<u8>();
                let texture=core::ptr::addr_of_mut!(STEEL296_GPU).cast::<u8>();
                let texels=include_bytes!("steel296.rgba");
                defaults(t);set_device(t,device);size2d(t,256,128);format(t,0x25);
                let size=storage_size(t).saturating_add(4095)&!4095;
                if size>=texels.len() && size<=256*1024 {
                    pool_defaults(p);pool_device(p,device);set_pool_store(p,st,size);
                    if init_pool(pool,p)!=0 {
                        set_texture_store(t,pool,0);
                        if init_texture(texture,t)!=0 {
                            let region=[0,0,0,256,128,1];
                            write(texture,core::ptr::null(),region.as_ptr(),texels.as_ptr());
                            let handle=forge_graphics_registerTexture(texture,core::ptr::null());
                            if handle!=0 {
                                crate::radiance::STEEL296_TEXTURE.store(handle,core::sync::atomic::Ordering::Release);
                                info!("Lingyue Pursuit: STEEL296 profile ready");
                            }
                        }
                    }
                }
                let st=core::ptr::addr_of_mut!(SCAR299_STORAGE).cast::<u8>();
                let pool=core::ptr::addr_of_mut!(SCAR299_POOL).cast::<u8>();
                let texture=core::ptr::addr_of_mut!(SCAR299_GPU).cast::<u8>();
                let texels=include_bytes!("scar299.rgba");
                defaults(t);set_device(t,device);size2d(t,256,704);format(t,0x25);
                let size=storage_size(t).saturating_add(4095)&!4095;
                if size>=texels.len() && size<=768*1024 {
                    pool_defaults(p);pool_device(p,device);set_pool_store(p,st,size);
                    if init_pool(pool,p)!=0 {
                        set_texture_store(t,pool,0);
                        if init_texture(texture,t)!=0 {
                            let region=[0,0,0,256,704,1];
                            write(texture,core::ptr::null(),region.as_ptr(),texels.as_ptr());
                            let handle=forge_graphics_registerTexture(texture,core::ptr::null());
                            if handle!=0 {
                                crate::wound_fx::SCAR299_TEXTURE.store(handle,core::sync::atomic::Ordering::Release);
                                info!("Lingyue Wounds: SCAR299 profile ready");
                            }
                        }
                    }
                }
            }
        }
    }
}

fn frame(progress: f32, n: usize) -> usize {
    ((progress*n as f32+0.5) as usize).clamp(1,n)-1
}
fn event(left: f32, seconds: f32, n: usize) -> usize {
    (((1.-left/seconds)*n as f32) as usize).min(n-1)
}
fn warn_brightness(remaining: f32) -> f32 {
    // Original warning accelerates from .65 to 2.15 Hz through the final 30%.
    let d=(1.-remaining/0.30).clamp(0.,1.);
    let phase=(25.*0.30*(0.65*d+0.5*d*d*d))%1.;
    let a=phase.min(1.-phase)*core::f32::consts::TAU;
    let a=a*a;
    (0.5*a*(0.5-a/24.+a*a/720.-a*a*a/40320.+a*a*a*a/3628800.)).clamp(0.,1.)
}

pub fn draw(dl: &DrawList, left: f32, top: f32, scale: f32, state: u32) {
    let active=state & 2 != 0;

    let reserve=(state >> 16).min(300) as f32/100.;
    let settings_preview=super::ASCENDANCE_GAUGE.load(Relaxed)==0;
    let sample=super::ASCENDANCE_ART.load(Relaxed);
    let time=if settings_preview { ((state>>8)&255) as f32/100. } else if active {
        ((sample&2047) as f32/1500.).min(1.)
    } else { 0. };
    let m=if settings_preview {
        Motion {active, lit: true, time, remaining: time, reserve, clock:(item::get_time()%120.) as f32,..Motion::EMPTY}
    } else {
        motion_update(|m| m.advance(active,time,reserve,sample))
    };
    let (x,y,percent)=unpack(PLACEMENT.load(Relaxed));
    let origin=ImVec2::new(left+x as f32*scale,top+y as f32*scale);
    let s=scale*percent as f32*0.00232;
    let Some(tex)=atlas() else { return draw_light(dl,left,top,scale,state); };
    let p=|x:f32,y:f32| ImVec2::new(origin.x+x*s,origin.y+y*s*0.74);
    let tint=|r:Sprite,x:f32,y:f32,c:u32|{
        if r.nx==0. {return;}
        let (w,h)=(ATLAS_W as f32,ATLAS_H as f32);
        dl.add_image(tex,p(x+r.dx,y+r.dy),p(x+r.dx+r.w,y+r.dy+r.h),
            ImVec2::new(r.x/w,r.y/h),ImVec2::new((r.x+r.nx)/w,(r.y+r.ny)/h),c);
    };
    let art=|r,x,y|tint(r,x,y,0xffffffff);
    if active && time>0. && time<=0.30 {
        let brightness=warn_brightness(time);
        if brightness>0.015 { tint(FX_TIME_WARNING[frame(brightness,12)],0.,0.,color(255,235,181,154)); }
    }
    if active && m.time>0. {
        // Feathered radial ribbon. Its advancing edge follows the timer,
        // while a soft luminous band runs along the inside of the arc.
        let pulse=(m.clock*1.45)%1.;
        let alpha=1.-(2.*pulse-1.).abs()*0.18;
        let amount=m.time*32.;
        let mut dirs=[(0.0f32,0.0f32);33];
        dirs[0]=(-1.,0.);
        let mut n=0;
        for i in 0..32 {
            let part=(amount-i as f32).clamp(0.,1.);
            if part<=0. {break;}
            let v=dirs[i];
            let end=(v.0*0.99791+v.1*0.06461,v.1*0.99791-v.0*0.06461);
            dirs[i+1]=(v.0+(end.0-v.0)*part,v.1+(end.1-v.1)*part);
            n=i+1;
        }
        // Nested solid sectors avoid internal AA seams. The core covers the
        // centre, leaving only the leading arc and its graduated outer fringe.
        let q=|dir:(f32,f32),r:f32| p(121.+dir.0*r,135.-dir.1*r*0.87);
        let mut points=[p(121.,135.);34];
        for (r,g,b,a) in [(141.,78,22,22.),(135.,82,26,34.),(129.,89,29,46.),
            (124.,97,38,67.),(119.,111,47,82.),(114.,135,68,111.),
            (109.,160,82,128.),(104.,188,111,150.),(99.,212,148,176.),
            (94.,232,187,215.),(88.,249,224,242.),(81.,255,242,251.)] {
            for j in 0..=n {points[j+1]=q(dirs[j],r);}
            let op=(alpha*a) as u8;
            let c=if m.refill>0. && m.refill<0.29 {color(192,255,132,op)}else{color(255,g,b,op)};
            if n!=0 {crate::fill_overlay_polygon(dl,&points[..n+2],c);}
        }
        dl.add_line(q(dirs[n],58.),q(dirs[n],132.),color(255,250,228,244),3.4*s);
        dl.add_line(q(dirs[n],115.),q(dirs[n],144.),color(255,234,189,152),1.65*s);
    }
    if m.lit && m.arrival>0. {
        art(CORE_DARK[0],66.,74.);
        let f=event(m.arrival,0.45,18);
        art(if active { FX_ARRIVE_WARM[f] } else { FX_ARRIVE_COOL[f] },66.,74.);
    } else if m.lit {
        art(if active { CORE_WARM[0] } else { CORE_COOL[0] },66.,74.);
        if m.cooldown>0. {
            art(FX_COOLDOWN[event(m.cooldown,0.35,8)],66.,74.);
        } else {
            let f=(m.clock*10.) as usize%24;
            art(if active { FX_CORE_WARM[f] } else { FX_CORE_COOL[f] },66.,74.);
        }
        if m.ignite>0. || m.refill>0. {
            let f=if m.ignite>0. { event(m.ignite,0.45,8) } else { (3+event(m.refill,0.3,5)).min(7) };
            art(FX_IGNITE[f],66.,74.);
        }
    } else {
        art(CORE_DARK[0],66.,74.);
    }
    // Demo 136-170s: the warm colour crest repeats every two seconds.
    // Time is the animation clock, not the remaining boost duration.
    let cycle=(m.clock*0.5)%1.;
    let warm=(1.-(cycle-0.5).abs()*3.4).max(0.);
    let warm=warm*warm*(3.-2.*warm);
    let crystal=|cold:[u8;3],violet:[u8;3],gold:[u8;3],opacity:u8|{
        let channel=|k:usize|if active {
            (violet[k] as f32*(1.-warm)+gold[k] as f32*warm+0.5) as u8
        }else{cold[k]};
        color(channel(0),channel(1),channel(2),opacity)
    };
    let mut edge=FRAME[0];edge.w=190.;edge.nx=380.;
    art(edge,0.,0.);
    let line=|x,y,z,w| {
        dl.add_line(p(x,y),p(z,w),color(32,21,17,232),5.5*s);
        dl.add_line(p(x,y),p(z,w),color(244,219,166,244),2.25*s);
    };
    line(154.,88.,193.,16.);line(167.,89.,191.,45.);line(172.,89.,388.,89.);line(171.,89.,188.,104.);
    for i in 0..3 {
        let f=(m.reserve-i as f32).clamp(0.,1.);
        let x=193.+51.*i as f32;
        let q=|a:f32,b:f32|p(x+a,9.+b);
        let shape=[(1.,36.),(14.,19.),(31.,8.),(50.,4.),(44.,21.),(45.,32.),(51.,41.),(28.,67.),(1.,36.)];
        for pair in shape.windows(2) {
            let ((a,b),(c,d))=(pair[0],pair[1]);
            dl.add_triangle_filled(q(a,b),q(c,d),q(27.,34.),color(27,20,38,236));
            line(x+a,9.+b,x+c,9.+d);
        }
        line(x+2.,56.,x+28.,85.);line(x+28.,85.,x+53.,58.);
        if f>0. {
            let r=PIP[frame(f,64)];
            tint(r,x-4.,12.,crystal([189,239,255],[255,218,255],[255,220,147],if f>=1.{255}else{228}));
        }
        if f>=1. {
            let wave=(m.clock*0.85+i as f32*0.18)%1.;
            let gleam=(1.-(wave*2.-1.).abs())*98.;
            dl.add_triangle_filled(q(4.,36.),q(42.,9.),q(27.,51.),crystal([136,228,255],[231,172,255],[255,159,86],212));
            dl.add_triangle_filled(q(27.,56.),q(20.,34.),q(44.,39.),crystal([229,255,255],[255,240,255],[255,238,199],239));
            dl.add_line(q(9.,34.),q(38.,13.),crystal([209,253,255],[255,228,255],[255,248,176],(155.+gleam)as u8),4.5*s);
            // Bright facet over the original blue fill, without tinting empty space.
            dl.add_triangle_filled(q(11.,35.),q(38.,13.),q(43.,40.),
                crystal([230,252,255],[238,194,255],[255,186,118],(126.+gleam)as u8));
            if m.burst[i]>0. {tint(FX_READY[event(m.burst[i],0.4,8)],x-4.,12.,
                crystal([185,239,255],[247,211,255],[255,225,168],255));}
        }
    }
    if m.expiry>0. {
        // Anchor the cooldown to the core, never to the old pip spacing.
        tint(FX_COOLDOWN[event(m.expiry,0.6,8)],66.,74.,color(255,231,200,(m.expiry*360.)as u8));
    }
    bracer_keys(dl,origin,s,state);
}

fn bracer_keys(dl:&DrawList,o:ImVec2,s:f32,state:u32){
    let p=|x:f32,y:f32|ImVec2::new(o.x+x*s,o.y+y*s*0.74);
    let key=|x:f32,label:&str,button:bool,ink:u32|{
        let w=if label.len()>1 {23.}else{19.};
        let r=if button{18.*s}else{5.*s};
        dl.add_rect_filled(p(x-w,96.),p(x+w,138.),color(16,12,15,234),r);
        dl.add_rect(p(x-w,96.),p(x+w,138.),color(244,221,181,239),r,2.8*s,ImDrawFlags::None);
        dl.add_text_with_font(&ImFont::current(),32.*s,p(x-if label.len()==1 {10.}else{18.},96.),ink,label);
    };
    let white=color(255,246,226,255);
    let xcol=color(126,212,255,255);
    let plus=|x:f32|{dl.add_line(p(x-8.,117.),p(x+8.,117.),white,3.*s);dl.add_line(p(x,107.),p(x,127.),white,3.*s);};
    let slash=|x:f32|dl.add_line(p(x-6.,129.),p(x+6.,105.),white,3.*s);
    let tag=(state>>5)&3;
    let r=if cfg!(ml_swap_r_zr) {"ZR"}else{"R"};
    if tag==1 {key(226.,r,false,white);}
    else if tag==3||state&16!=0 {key(226.,r,false,white);slash(261.);key(294.,"X",true,xcol);
        if tag==3 {key(364.,"B",true,color(255,160,135,255));}
    } else if tag==0 && state>>16>=100 && state&8==0 {
        let trigger=if state&128==0 {"L3"}else if cfg!(ml_swap_r_zr) {"R"}else{"ZR"};
        key(226.,trigger,false,white);plus(261.);key(294.,"X",true,xcol);plus(326.);key(358.,"A",true,color(174,247,151,255));
    }
}

const RECESS:u32=0xf5272019;
fn stroke(dl: &DrawList, p: impl Fn(f32,f32)->ImVec2, points: &[(f32,f32)], scale:f32) {
    for pair in points.windows(2) {
        let [(x0,y0),(x1,y1)]=[pair[0],pair[1]];
        let a=p(x0,y0);
        let b=p(x1,y1);
        dl.add_line(a,b,color(45,35,25,230),2.1*scale);
        dl.add_line(a,b,color(224,195,147,242),0.78*scale);
    }
}

// Design coordinates use a 202 by 79 canvas. Horizontal bands form the
// curved facets without assuming that an ImGui filled polygon is convex.
const RESERVE_SLICE: [(f32,f32,f32);12]=[
    (7.5,26.5,30.0),(9.0,20.9,28.6),(12.0,15.0,27.0),
    (15.0,10.6,26.1),(18.0,7.5,25.8),(21.0,4.6,26.0),
    (24.5,1.5,27.3),(26.0,0.5,28.0),(29.5,5.0,24.6),
    (32.5,9.0,21.1),(35.0,12.3,18.4),(37.2,15.7,15.9),
];

fn bands(dl:&DrawList,p:impl Fn(f32,f32)->ImVec2,rows:&[(f32,f32,f32)],floor:f32,tint:u32) {
    for pair in rows.windows(2) {
        let (y0,l0,r0)=pair[0];
        let (y1,l1,r1)=pair[1];
        if y1 <= floor { continue; }
        let y=y0.max(floor);
        let k=(y-y0)/(y1-y0);
        let a=p(l0+(l1-l0)*k,y);
        let b=p(r0+(r1-r0)*k,y);
        let c=p(r1,y1);
        let d=p(l1,y1);
        dl.add_triangle_filled(a,b,c,tint);
        dl.add_triangle_filled(a,c,d,tint);
    }
}

fn draw_light(dl: &DrawList, left: f32, top: f32, scale: f32, state: u32) {
    let active=state & 2 != 0;
    let enhanced=state & 4 != 0;
    let charging=state & 8 != 0;
    let chase=state & 16 != 0;
    let musou=(state >> 5)&3;
    let fraction=((state >> 8)&255).min(100) as f32 /100.0;
    let reserve=(state >> 16).min(300) as f32/100.0;
    let ready=!active && reserve>=1.0;
    let warning=active && fraction<0.23;
    let phase=(item::get_time()*2.0) as f32;
    let wave=1.0-(2.0*(phase-phase as u32 as f32)-1.0).abs();
    let (x,y,percent)=unpack(PLACEMENT.load(Relaxed));
    let origin=ImVec2::new(left+x as f32*scale,top+y as f32*scale);
    let s=scale*percent as f32*0.00465;
    let p=|x:f32,y:f32| ImVec2::new(origin.x+x*s,origin.y+y*s*0.74);
    let shell=[(29.,66.),(30.,60.),(33.,53.),(38.,47.),(43.,42.),(50.,39.),(58.,37.5),(66.,37.5),(72.,39.),(77.,41.5),(102.,8.),(107.,7.)];
    let belly=[(4.,66.),(46.,66.),(53.,65.),(60.,62.5),(67.,58.),(73.,52.5),(78.,46.),(81.,43.),(101.,14.)];
    let core_rows=[(40.,62.,72.),(42.,53.,76.),(45.,47.,76.),(48.,43.,73.),(52.,39.,70.),(56.,36.,66.),(60.,34.,60.),(64.,34.,52.)];
    let signal=active||ready||enhanced||charging||chase||musou!=0;
    bands(dl,p,&core_rows,0.,if active {color(144,48,17,245)} else if signal {color(25,79,121,245)} else {color(33,36,41,237)});
    if active {
        // Original-style timer is in the curved left chamber, not under the reserve pips.
        let flames:[(f32,f32,f32);8]=[(39.,53.,69.),(41.,46.,75.),(45.,40.,75.),(49.,36.,71.),
            (53.,33.,67.),(57.,31.,64.),(61.,30.,56.),(65.,30.,48.)];
        let hot=if warning {color(234,34+(28.0*wave) as u8,24,218)}
            else {color(251,97+(28.0*wave) as u8,24,208)};
        for pair in flames.windows(2) {
            let (y0,l0,r0)=pair[0]; let (y1,l1,r1)=pair[1];
            let length=28.0+51.0*fraction;
            if length<=l0.min(l1) {continue;}
            let r0=r0.min(length).max(l0); let r1=r1.min(length).max(l1);
            let a=p(l0,y0);let b=p(r0,y0);let c=p(r1,y1);let d=p(l1,y1);
            dl.add_triangle_filled(a,b,c,hot);dl.add_triangle_filled(a,c,d,hot);
        }
    }
    if signal {
        let hi=if active {color(255,208,110,142)} else {color(143,213,254,159)};
        dl.add_triangle_filled(p(43.,57.),p(61.,45.),p(63.,51.),hi);
        dl.add_triangle_filled(p(49.,61.),p(60.,53.),p(70.,48.),hi);
    }
    stroke(dl,p,&shell,s);
    stroke(dl,p,&belly,s);
    stroke(dl,p,&[(31.8,65.),(33.1,58.),(38.,49.),(44.,44.),(50.,41.5),(58.,40.),(66.,40.),(74.,42.5)],s);
    stroke(dl,p,&[(4.,66.),(8.,61.3),(0.7,66.),(9.,69.2),(7.1,66.)],s);
    stroke(dl,p,&[(65.,64.8),(68.,66.5),(72.,63.),(75.,66.),(80.,59.5),(83.,62.),(86.,62.),(78.8,48.)],s);
    let warm=(1.-((phase*0.25)%1.-0.5).abs()*3.4).max(0.);
    let reserve_tint=if active {color((217.+38.*warm)as u8,171,(255.-125.*warm)as u8,244)} else {color(147,222,255,246)};
    for cell in 0..3 {
        let offset=97.0+31.1*cell as f32;
        let q=|x:f32,y:f32| p(x+offset,y);
        bands(dl,q,&RESERVE_SLICE,0.,RECESS);
        let f=(reserve-cell as f32).clamp(0.,1.);
        if f>0.0 { bands(dl,q,&RESERVE_SLICE,37.2-29.7*f,reserve_tint); }
        let mut perimeter=[(0.,0.);25];
        for (i,&(y,l,r)) in RESERVE_SLICE.iter().enumerate() {
            perimeter[i]=(l,y);
            perimeter[23-i]=(r,y);
        }
        perimeter[24]=perimeter[0];
        stroke(dl,q,&perimeter,s);
        stroke(dl,q,&[(-5.,37.8),(0.,33.),(16.,46.),(32.,32.8),(45.6,43.7)],s);
        stroke(dl,q,&[(0.,28.9),(16.,40.9),(30.6,29.6)],s);
        if f>=1.0 {
            let glint=if active {color(255,233,(255.-72.*warm)as u8,241)} else {color(178,232,255,230)};
            dl.add_triangle_filled(q(7.8,23.),q(19.,14.),q(12.,27.),glint);
        }
    }
    stroke(dl,p,&[(89.,43.7),(199.3,43.7)],s);
    if enhanced { dl.add_line(p(41.,64.),p(51.,64.),color(128,220,255,240),1.05*s); }
    bracer_keys(dl,origin,s*0.49,state);
}
