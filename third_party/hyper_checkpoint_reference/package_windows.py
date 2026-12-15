#!/usr/bin/env python3
"""Bundle the cross-built Hyper FBNeo executable and runtime DLLs."""
from pathlib import Path
import hashlib
import zipfile

R = Path(__file__).resolve().parent
OUT = R / "deliverables/Hyper_Street_Fighter_Alpha_Windows_Prototype.zip"
OUT.parent.mkdir(exist_ok=True)
items = {
    "fbneo-hyper-alpha.exe": R / "fbneo/fbneo.exe",
    "SDL2.dll": R.parent / "deps/win/SDL2.dll",
    "SDL2_image.dll": R.parent / "deps/win/SDL2_image.dll",
    "libwinpthread-1.dll": Path("/usr/x86_64-w64-mingw32/lib/libwinpthread-1.dll"),
    "Start_Hyper_Alpha.bat": R / "Start_Hyper_Alpha.bat",
    "Start_Hyper_Alpha_Gamepads.bat": R / "Start_Hyper_Alpha_Gamepads.bat",
    "Start_Hyper_Alpha_68000.bat": R / "Start_Hyper_Alpha_68000.bat",
    "README.md": R / "README_WINDOWS.md",
    "roms/hsfan.zip": R / "deliverables/hsfan.zip",
    "AUDIO_VERIFICATION.md": R / "AUDIO_VERIFICATION.md",
    "STARTUP_FIX.md": R / "STARTUP_FIX.md",
    "RUNTIME_OPTIMIZATION.md": R / "RUNTIME_OPTIMIZATION.md",
    "BOSS_SELECTION_FIX.md": R / "BOSS_SELECTION_FIX.md",
    "verification/hyper_runtime_comparison.json": R / "build/hyper_runtime_comparison.json",
    "verification/runtime_host.log": R / "build/runtime_profile/final_host/run.log",
    "verification/runtime_68000.log": R / "build/runtime_profile/final_68000/run.log",
    "verification/startup_before_fix.log": R / "build/startup_before_fix.log",
    "verification/startup_after_fix.log": R / "build/startup_after_fix.log",
    "verification/startup_missing_archive.log": R / "build/startup_missing_archive.log",
    "verification/fbneo_startup_verification.json": R / "build/fbneo_startup_verification.json",
    "verification/Hyper_Alpha_Audio_Gameplay.mp4": R / "deliverables/Hyper_Alpha_Audio_Gameplay.mp4",
    "verification/audio_runtime_parity.json": R / "build/audio_runtime_parity.json",
    "verification/audio_decoder_verification.json": R / "build/audio_decoder_verification.json",
    "verification/audio_assets_test.log": R / "build/audio_assets_test.log",
    "verification/audio_archive_verification.json": R / "build/audio_archive_verification.json",
    "verification/hyper_match_5100.png": R / "build/hyper_frame_5100.png",
}
for p in sorted((R / "licenses").glob("*.txt")):
    items["licenses/" + p.name] = p
if not items["libwinpthread-1.dll"].is_file():
    items["libwinpthread-1.dll"] = R.parent / "deps/win/libwinpthread-1.dll"
    if not items["libwinpthread-1.dll"].exists():
        import subprocess
        with items["libwinpthread-1.dll"].open("wb") as dst:
            subprocess.run(["unzip", "-p", str(R.parent / "project_inputs/SFA3_Upper_QSound_Playable_08b_Timing_NVRAM.zip"),
                            "libwinpthread-1.dll"], stdout=dst, check=True)
assert all(p.is_file() and p.stat().st_size for p in items.values())
with zipfile.ZipFile(OUT, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
    for name, path in items.items():
        archive.write(path, name)
    archive.writestr("roms/", b"")
with zipfile.ZipFile(OUT) as archive:
    assert archive.testzip() is None
print(OUT, OUT.stat().st_size, hashlib.file_digest(OUT.open("rb"), "sha256").hexdigest())

# Existing installations only need these replacements; the six ROM ZIPs
# are byte-for-byte unchanged by the runtime update.
patch = OUT.with_name("Hyper_Alpha_Boss_Selection_Fix_03.zip")
with zipfile.ZipFile(patch, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
    for name, path in items.items():
        if not name.startswith("roms/"):
            archive.write(path, name)
with zipfile.ZipFile(patch) as archive:
    assert archive.testzip() is None
print(patch, patch.stat().st_size, hashlib.file_digest(patch.open("rb"), "sha256").hexdigest())
