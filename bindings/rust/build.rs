use std::env;
use std::path::{Path, PathBuf};
use std::process::Command;

fn main() {
    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let repo_root = manifest_dir
        .parent()
        .and_then(|p| p.parent())
        .expect("Failed to locate TBS repository root")
        .to_path_buf();

    println!(
        "cargo:rerun-if-changed={}",
        repo_root.join("CMakeLists.txt").display()
    );
    println!(
        "cargo:rerun-if-changed={}",
        repo_root.join("include").join("thunder_byte_scanner.h").display()
    );
    emit_rerun_for_dir(&repo_root.join("src"));

    let out_dir = PathBuf::from(env::var("OUT_DIR").unwrap());
    let build_dir = out_dir.join("tbs-cmake-build");

    let profile = match env::var("PROFILE").as_deref() {
        Ok("debug") => "Debug",
        _ => "Release",
    };

    let mut cfg_cmd = Command::new("cmake");
    cfg_cmd
        .arg("-S")
        .arg(&repo_root)
        .arg("-B")
        .arg(&build_dir)
        .arg("-DTBS_BUILD_TESTS=OFF")
        .arg("-DTBS_BUILD_EXAMPLES=OFF")
        .arg("-DTBS_BUILD_BENCHMARKS=OFF")
        .arg(format!("-DCMAKE_BUILD_TYPE={profile}"));

    let target = env::var("TARGET").unwrap_or_default();
    if target.contains("msvc") {
        let target_features = env::var("CARGO_CFG_TARGET_FEATURE").unwrap_or_default();
        let crt = if target_features.split(',').any(|f| f == "crt-static") {
            "MultiThreaded"
        } else {
            "MultiThreadedDLL"
        };
        cfg_cmd.arg(format!("-DCMAKE_MSVC_RUNTIME_LIBRARY={crt}"));
    }

    let status = cfg_cmd
        .status()
        .expect("Failed to invoke cmake configure for TBS");
    assert!(status.success(), "cmake configure failed with {status}");

    let status = Command::new("cmake")
        .arg("--build")
        .arg(&build_dir)
        .arg("--target")
        .arg("tbs")
        .arg("--config")
        .arg(profile)
        .status()
        .expect("Failed to invoke cmake build for TBS");
    assert!(status.success(), "cmake build failed with {status}");

    let search_dir = find_library_dir(&build_dir, profile);
    println!("cargo:rustc-link-search=native={}", search_dir.display());
    println!("cargo:rustc-link-lib=static=tbs");
}

fn find_library_dir(build_dir: &Path, profile: &str) -> PathBuf {
    let candidates = [
        build_dir.join(profile),
        build_dir.join("Release"),
        build_dir.join("Debug"),
        build_dir.to_path_buf(),
    ];
    for dir in &candidates {
        if dir.join("tbs.lib").exists() || dir.join("libtbs.a").exists() {
            return dir.clone();
        }
    }
    build_dir.to_path_buf()
}

fn emit_rerun_for_dir(dir: &Path) {
    if let Ok(entries) = std::fs::read_dir(dir) {
        for entry in entries.flatten() {
            let path = entry.path();
            if path.is_dir() {
                emit_rerun_for_dir(&path);
            } else {
                println!("cargo:rerun-if-changed={}", path.display());
            }
        }
    }
}
