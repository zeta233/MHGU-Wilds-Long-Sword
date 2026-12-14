use std::{env,path::PathBuf,process::Command};
fn main(){
    println!("cargo:rerun-if-env-changed=ML_PACKAGE_VERSION");
    let dir=env::var("CARGO_MANIFEST_DIR").unwrap();
    let out=PathBuf::from(env::var("OUT_DIR").unwrap());
    let gcc=env::var("ARM_GCC").unwrap_or_else(|_|"arm-none-eabi-gcc".into());
    let preview=env::var("ML_ANIMATION_PREVIEW").as_deref()==Ok("1");
    let attachments=env::var("ML_ATTACHMENT_PREVIEW").as_deref()==Ok("1");
    let combat=env::var("ML_WORLD_COMBAT").as_deref()==Ok("1");
    let debug_force=env::var("ML_DEBUG_FORCE").as_deref()==Ok("1");
    let wilds=env::var("ML_WILDS_MOVES").as_deref()==Ok("1");
    let shoulder_swap=env::var("ML_SWAP_R_ZR").as_deref()==Ok("1");
    assert!(!shoulder_swap||(combat&&wilds),"R/ZR swap requires Wilds combat");
    println!("cargo:rerun-if-env-changed=ML_SWAP_R_ZR");
    println!("cargo:rustc-check-cfg=cfg(ml_swap_r_zr)");
    if shoulder_swap { println!("cargo:rustc-cfg=ml_swap_r_zr"); }
    let runtime=env::var("ML_RECOMP_RUNTIME");
    let switch_viewport=runtime.as_deref()==Ok("0");
    let switch_no_overlay=env::var("ML_SWITCH_NO_OVERLAY").as_deref()==Ok("1");
    let switch_native_focus_pose=env::var("ML_SWITCH_NATIVE_FOCUS_POSE").as_deref()==Ok("1");
    let switch_guard_diagnostics=env::var("ML_SWITCH_GUARD_DIAGNOSTICS").as_deref()==Ok("1");
    assert!(!switch_no_overlay||(switch_viewport&&combat),"Switch overlay fallback requires the Switch combat build");
    assert!(!switch_native_focus_pose||switch_no_overlay,"Native Focus pose test requires the Switch overlay fallback");
    println!("cargo:rerun-if-env-changed=ML_SWITCH_NO_OVERLAY");
    println!("cargo:rustc-check-cfg=cfg(ml_switch_no_overlay)");
    if switch_no_overlay { println!("cargo:rustc-cfg=ml_switch_no_overlay"); }
    println!("cargo:rerun-if-env-changed=ML_SWITCH_NATIVE_FOCUS_POSE");
    println!("cargo:rustc-check-cfg=cfg(ml_switch_native_focus_pose)");
    if switch_native_focus_pose { println!("cargo:rustc-cfg=ml_switch_native_focus_pose"); }
    assert!(!switch_guard_diagnostics||switch_native_focus_pose,"Switch guard diagnostics require native Focus poses");
    println!("cargo:rerun-if-env-changed=ML_SWITCH_GUARD_DIAGNOSTICS");
    println!("cargo:rustc-check-cfg=cfg(ml_switch_guard_diagnostics)");
    if switch_guard_diagnostics { println!("cargo:rustc-cfg=ml_switch_guard_diagnostics"); }
    let recomp=!switch_viewport&&runtime.as_deref()!=Ok("android");
    println!("cargo:rerun-if-env-changed=ML_RECOMP_RUNTIME");
    println!("cargo:rustc-check-cfg=cfg(ml_recomp_runtime)");
    println!("cargo:rustc-check-cfg=cfg(ml_switch_viewport)");
    let android=runtime.as_deref()==Ok("android");
    println!("cargo:rustc-check-cfg=cfg(ml_android_recomp)");
    if android { println!("cargo:rustc-cfg=ml_android_recomp"); }
    if recomp { println!("cargo:rustc-cfg=ml_recomp_runtime"); }
    if switch_viewport { println!("cargo:rustc-cfg=ml_switch_viewport"); }
    let any_style=env::var("ML_TEST_ANY_STYLE").as_deref()==Ok("1");
    println!("cargo:rerun-if-env-changed=ML_TEST_ANY_STYLE");
    println!("cargo:rerun-if-env-changed=ML_WILDS_MOVES");
    println!("cargo:rustc-check-cfg=cfg(ml_wilds_moves)");
    if wilds { println!("cargo:rustc-cfg=ml_wilds_moves"); }
    let ascendance=env::var("ML_ASCENDANCE_PROTOTYPE").as_deref()==Ok("1");
    assert!(!ascendance||(combat&&wilds),"Ascendance prototype requires Wilds combat");
    println!("cargo:rerun-if-env-changed=ML_ASCENDANCE_PROTOTYPE");
    println!("cargo:rustc-check-cfg=cfg(ml_ascendance_prototype)");
    if ascendance { println!("cargo:rustc-cfg=ml_ascendance_prototype"); }
    println!("cargo:rerun-if-env-changed=ML_DEBUG_FORCE");
    let input_vm=env::var("ML_WORLD_INPUT_VM").as_deref()==Ok("1");
    assert!(!input_vm||combat,"World input VM requires the combat build");
    println!("cargo:rerun-if-env-changed=ML_WORLD_INPUT_VM");
    let audio_probe=env::var("ML_WORLD_AUDIO_PROBE").as_deref()==Ok("1");
    let fx_probe=env::var("ML_WORLD_FX_PROBE").as_deref()==Ok("1");
    let presentation=env::var("ML_WORLD_PRESENTATION").as_deref()==Ok("1");
    assert!(!presentation||(combat&&!fx_probe&&!audio_probe),"Presentation build is separate from probes");
    println!("cargo:rerun-if-env-changed=ML_WORLD_PRESENTATION");
    println!("cargo:rustc-check-cfg=cfg(ml_world_presentation)");
    if presentation {println!("cargo:rustc-cfg=ml_world_presentation");}
    assert!(!fx_probe||combat,"Effect probe requires World controller");
    assert!(!audio_probe||combat,"Audio probe requires World controller");
    assert!(!combat||!preview,"World controller and sequential preview are separate builds");
    assert!(!attachments||preview,"Attachment probe requires body preview");
    println!("cargo:rerun-if-env-changed=ML_ANIMATION_PREVIEW");
    println!("cargo:rerun-if-env-changed=ML_ATTACHMENT_PREVIEW");
    println!("cargo:rerun-if-env-changed=ML_WORLD_COMBAT");
    println!("cargo:rerun-if-env-changed=ML_WORLD_AUDIO_PROBE");
    println!("cargo:rerun-if-env-changed=ML_WORLD_FX_PROBE");
    println!("cargo:rustc-check-cfg=cfg(ml_world_fx_probe)");
    if fx_probe { println!("cargo:rustc-cfg=ml_world_fx_probe"); }
    println!("cargo:rustc-check-cfg=cfg(ml_world_combat)");
    println!("cargo:rustc-check-cfg=cfg(ml_world_audio_probe)");
    if combat { println!("cargo:rustc-cfg=ml_world_combat"); }
    if audio_probe { println!("cargo:rustc-cfg=ml_world_audio_probe"); }
    println!("cargo:rustc-check-cfg=cfg(ml_animation_preview)");
    println!("cargo:rustc-check-cfg=cfg(ml_attachment_preview)");
    if preview { println!("cargo:rustc-cfg=ml_animation_preview"); }
    if attachments { println!("cargo:rustc-cfg=ml_attachment_preview"); }
    let offset_test=env::var("ML_OFFSET_ALWAYS_STAGGER").as_deref()==Ok("1");
    assert!(!offset_test||ascendance,"Offset test requires Ascendance");
    println!("cargo:rerun-if-env-changed=ML_OFFSET_ALWAYS_STAGGER");
    let art_fixture=env::var("ML_ART_FIXTURE").as_deref()==Ok("1");
    println!("cargo:rerun-if-env-changed=ML_ART_FIXTURE");
    let trace_events=env::var("ML_TRACE_EVENTS").as_deref()==Ok("1");
    println!("cargo:rerun-if-env-changed=ML_TRACE_EVENTS");
    /* Diagnostic-only build: probes whether the hunter pose buffer is writable.
     * Never enabled for a shipping package. */
    let pose_probe=env::var("ML_RADIANCE_POSE_PROBE").as_deref()==Ok("1");
    /* Round41: read-only watch of which objects pass the joint-record rebuild. */
    let rebuild_watch=env::var("ML_RADIANCE_REBUILD_WATCH").as_deref()==Ok("1");
    assert!(!rebuild_watch||(combat&&wilds&&ascendance),"Rebuild watch requires the Ascendance build");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_REBUILD_WATCH");
    assert!(!pose_probe||(combat&&wilds&&ascendance),"Pose probe requires the Ascendance build");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_PROBE");
    /* Round45: write at accessor time to test whether the joint records are what
     * the render samples. ML_RADIANCE_POSE_WRITE_OFFSET=0 is the control build. */
    let pose_write=env::var("ML_RADIANCE_POSE_WRITE").as_deref()==Ok("1");
    let pose_write_offset=env::var("ML_RADIANCE_POSE_WRITE_OFFSET").unwrap_or_else(|_|"0".to_owned());
    /* A bare "0"/"150" would become the invalid literal 0f, so force a decimal point. */
    let pose_write_offset=if pose_write_offset.contains('.') {pose_write_offset} else {format!("{pose_write_offset}.0")};
    let pose_write_joint=env::var("ML_RADIANCE_POSE_WRITE_JOINT").unwrap_or_else(|_|"12".to_owned());
    let pose_write_map=env::var("ML_RADIANCE_POSE_WRITE_MAP").as_deref()==Ok("1");
    let pose_write_slots=env::var("ML_RADIANCE_POSE_WRITE_SLOTS").as_deref()==Ok("1");
    let pose_write_dump=env::var("ML_RADIANCE_POSE_WRITE_DUMP").as_deref()==Ok("1");
    let upper_capture=env::var("ML_RADIANCE_UPPER_CAPTURE").as_deref()==Ok("1");
    let upper_drive=env::var("ML_RADIANCE_UPPER_DRIVE").as_deref()==Ok("1");
    let upper_always=env::var("ML_RADIANCE_UPPER_ALWAYS").as_deref()==Ok("1");
    let parry_watch=env::var("ML_PARRY_WATCH").as_deref()==Ok("1");
    let impact_fx=env::var("ML_RADIANCE_IMPACT_FX").as_deref()==Ok("1");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_IMPACT_FX");
    println!("cargo:rerun-if-env-changed=ML_PARRY_WATCH");
    let upper_alternate=env::var("ML_RADIANCE_UPPER_ALTERNATE").as_deref()==Ok("1");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_ALTERNATE");
    let upper_verify=env::var("ML_RADIANCE_UPPER_VERIFY").as_deref()==Ok("1");
    let upper_offset=env::var("ML_RADIANCE_UPPER_OFFSET").unwrap_or_else(|_|"0".to_owned());
    let upper_joint_max=env::var("ML_RADIANCE_UPPER_JOINT_MAX").unwrap_or_else(|_|"12".to_owned());
    let upper_selftest=env::var("ML_RADIANCE_UPPER_SELFTEST").as_deref()==Ok("1");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_SELFTEST");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_JOINT_MAX");
    /* A bare "100" would become the invalid literal 100f, so force a decimal point. */
    let upper_offset=if upper_offset.contains('.') {upper_offset} else {format!("{upper_offset}.0")};

    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_OFFSET");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_VERIFY");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_ALWAYS");
    let upper_freeze_row=env::var("ML_RADIANCE_UPPER_FREEZE_ROW").unwrap_or_else(|_|"-1".to_owned());
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_DRIVE");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_FREEZE_ROW");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_UPPER_CAPTURE");
    let pose_write_slot_limit=env::var("ML_RADIANCE_POSE_WRITE_SLOT_LIMIT").unwrap_or_else(|_|"0".to_owned());
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_WRITE_SLOT_LIMIT");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_WRITE_DUMP");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_WRITE_SLOTS");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_WRITE_MAP");
    assert!(!pose_write||(combat&&wilds&&ascendance),"Pose write probe requires the Ascendance build");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_WRITE");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_WRITE_OFFSET");
    println!("cargo:rerun-if-env-changed=ML_RADIANCE_POSE_WRITE_JOINT");
    for name in ["moveset","world_core","gu_adapter"]{
        let obj=out.join(format!("{name}.o"));
        let status=Command::new(&gcc).arg(if preview {"-DML_ANIMATION_PREVIEW=1"} else {"-DML_ANIMATION_PREVIEW=0"})
            .arg(if attachments {"-DML_ATTACHMENT_PREVIEW=1"} else {"-DML_ATTACHMENT_PREVIEW=0"})
            .arg(if combat {"-DML_WORLD_COMBAT=1"} else {"-DML_WORLD_COMBAT=0"})
            .arg(if debug_force {"-DML_DEBUG_FORCE=1"} else {"-DML_DEBUG_FORCE=0"})
            .arg(if wilds {"-DML_WILDS_MOVES=1"} else {"-DML_WILDS_MOVES=0"})
            .arg(if shoulder_swap {"-DML_SWAP_R_ZR=1"} else {"-DML_SWAP_R_ZR=0"})
            .arg(if recomp {"-DML_RECOMP_RUNTIME=1"} else {"-DML_RECOMP_RUNTIME=0"})
            .arg(if android {"-DML_ANDROID_RECOMP=1"} else {"-DML_ANDROID_RECOMP=0"})
            .arg(if switch_viewport {"-DML_SWITCH_VIEWPORT=1"} else {"-DML_SWITCH_VIEWPORT=0"})
            .arg(if switch_no_overlay {"-DML_SWITCH_NO_OVERLAY=1"} else {"-DML_SWITCH_NO_OVERLAY=0"})
            .arg(if switch_native_focus_pose {"-DML_SWITCH_NATIVE_FOCUS_POSE=1"} else {"-DML_SWITCH_NATIVE_FOCUS_POSE=0"})
            .arg(if switch_guard_diagnostics {"-DML_SWITCH_GUARD_DIAGNOSTICS=1"} else {"-DML_SWITCH_GUARD_DIAGNOSTICS=0"})
            .arg(if ascendance {"-DML_ASCENDANCE_PROTOTYPE=1"} else {"-DML_ASCENDANCE_PROTOTYPE=0"})
            .arg(if any_style {"-DML_TEST_ANY_STYLE=1"} else {"-DML_TEST_ANY_STYLE=0"})
            .arg(if input_vm {"-DML_WORLD_INPUT_VM=1"} else {"-DML_WORLD_INPUT_VM=0"})
            .arg(if audio_probe {"-DML_WORLD_AUDIO_PROBE=1"} else {"-DML_WORLD_AUDIO_PROBE=0"})
            .arg(if fx_probe {"-DML_WORLD_FX_PROBE=1"} else {"-DML_WORLD_FX_PROBE=0"})
            .arg(if presentation {"-DML_WORLD_PRESENTATION=1"} else {"-DML_WORLD_PRESENTATION=0"})
            .arg(if offset_test {"-DML_OFFSET_ALWAYS_STAGGER=1"} else {"-DML_OFFSET_ALWAYS_STAGGER=0"})
            .arg(if art_fixture {"-DML_ART_FIXTURE=1"} else {"-DML_ART_FIXTURE=0"})
            .arg(if trace_events {"-DML_TRACE_EVENTS=1"} else {"-DML_TRACE_EVENTS=0"})
            .arg(if pose_probe {"-DML_RADIANCE_POSE_PROBE=1"} else {"-DML_RADIANCE_POSE_PROBE=0"})
            .arg(if rebuild_watch {"-DML_RADIANCE_REBUILD_WATCH=1"} else {"-DML_RADIANCE_REBUILD_WATCH=0"})
            .arg(if pose_write {"-DML_RADIANCE_POSE_WRITE=1"} else {"-DML_RADIANCE_POSE_WRITE=0"})
            .arg(format!("-DML_RADIANCE_POSE_WRITE_OFFSET={pose_write_offset}f"))
            .arg(format!("-DML_RADIANCE_POSE_WRITE_JOINT={pose_write_joint}u"))
            .arg(if pose_write_map {"-DML_RADIANCE_POSE_WRITE_MAP=1"} else {"-DML_RADIANCE_POSE_WRITE_MAP=0"})
            .arg(if pose_write_slots {"-DML_RADIANCE_POSE_WRITE_SLOTS=1"} else {"-DML_RADIANCE_POSE_WRITE_SLOTS=0"})
            .arg(if pose_write_dump {"-DML_RADIANCE_POSE_WRITE_DUMP=1"} else {"-DML_RADIANCE_POSE_WRITE_DUMP=0"})
            .arg(if upper_capture {"-DML_RADIANCE_UPPER_CAPTURE=1"} else {"-DML_RADIANCE_UPPER_CAPTURE=0"})
            .arg(if upper_drive {"-DML_RADIANCE_UPPER_DRIVE=1"} else {"-DML_RADIANCE_UPPER_DRIVE=0"})
            .arg(format!("-DUD_FREEZE_ROW={upper_freeze_row}"))
            .arg(if upper_always {"-DML_RADIANCE_UPPER_ALWAYS=1"} else {"-DML_RADIANCE_UPPER_ALWAYS=0"})
            .arg(if parry_watch {"-DML_PARRY_WATCH=1"} else {"-DML_PARRY_WATCH=0"})
            .arg(if impact_fx {"-DML_RADIANCE_IMPACT_FX=1"} else {"-DML_RADIANCE_IMPACT_FX=0"})
            .arg(if upper_alternate {"-DML_RADIANCE_UPPER_ALTERNATE=1"} else {"-DML_RADIANCE_UPPER_ALTERNATE=0"})
            .arg(if upper_verify {"-DML_RADIANCE_UPPER_VERIFY=1"} else {"-DML_RADIANCE_UPPER_VERIFY=0"})
            .arg(format!("-DML_RADIANCE_UPPER_OFFSET={upper_offset}f"))
            .arg(format!("-DML_RADIANCE_UPPER_JOINT_MAX={upper_joint_max}u"))
            .arg(if upper_selftest {"-DML_RADIANCE_UPPER_SELFTEST=1"} else {"-DML_RADIANCE_UPPER_SELFTEST=0"})
            .arg(format!("-DML_RADIANCE_POSE_WRITE_SLOT_LIMIT={pose_write_slot_limit}u"))
            .arg(format!("-I{dir}/motion-headers"))
            .args(["-mcpu=cortex-a8","-marm","-mfloat-abi=softfp","-mfpu=vfpv3-d16","-O2","-fPIC","-ffreestanding","-fno-builtin","-fno-common","-Wall","-Wextra","-I"])
            .arg(format!("{dir}/c")).arg("-c").arg(format!("{dir}/c/{name}.c")).arg("-o").arg(&obj).status().unwrap();
        assert!(status.success(),"C compilation failed: {name}");
        println!("cargo:rustc-link-arg={}",obj.display());
    }
    println!("cargo:rustc-link-arg=-T{dir}/link/switch32.ld");
    println!("cargo:rustc-link-arg=-Wl,--build-id=sha1");
    println!("cargo:rerun-if-changed=c");
    if attachments || combat {println!("cargo:rerun-if-changed={dir}/motion-headers/attachment_data.h");}
}












