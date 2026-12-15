#!/usr/bin/env python3
"""Boot the real FBNeo frontend/ZIP loader/Sek core with dummy SDL devices.

This is a Linux integration check, not a Windows hardware playback test.
The fixed input fixture is enabled only by HYPER_VERIFY.
"""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
work = Path(tempfile.mkdtemp(prefix="fbneo-startup-", dir=ROOT / "build"))
(work / "roms").mkdir()
archives = ["hsfan.zip"] + [f"hsfana{i:02}.zip" for i in range(1, 6)]
for name in archives:
    source = ROOT / "deliverables" / name
    assert source.is_file(), source
    (work / "roms" / name).symlink_to(source)

env = os.environ.copy()
env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
           SDL_RENDER_DRIVER="software", HYPER_VERIFY="1",
           XDG_DATA_HOME=str(work / "user-data"))
local_lib = ROOT.parent / "deps/sdl2-image/usr/lib/x86_64-linux-gnu"
if local_lib.exists():
    env["LD_LIBRARY_PATH"] = str(local_lib) + ":" + env.get("LD_LIBRARY_PATH", "")

log_path = ROOT / "build/startup_after_fix.log"
with log_path.open("w") as log:
    result = subprocess.run([str(ROOT / "fbneo/fbneo-linux"), "-windowscale", "2", "hsfan"],
                            cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=900)
text = log_path.read_text()
assert result.returncode == 0, (result.returncode, text[-2000:])
summary = next((line for line in text.splitlines() if line.startswith("HYPER_FBNEO_VERIFIED")), None)
assert summary and "frames=5100" in summary and "unmapped=0" in summary and "fight=3" in summary, text[-2000:]
assert "Game initialized. Video ready; audio ready (48000 Hz)." in text, text[-2000:]
assert "native initialization:" not in text and "NATIVE_FAULT" not in text, text[-2000:]

def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

captures = []
for name, reference in [("hyper_windows_audio.s16le", "hyper_m68k_gameplay_audio.s16le"),
                        ("hyper_windows_frame.rgb565", "hyper_audio_m68k_frame_5100.rgb565")]:
    actual, expected = work / name, ROOT / "build" / reference
    actual_hash, expected_hash = digest(actual), digest(expected)
    assert actual_hash == expected_hash, (name, actual_hash, expected_hash)
    captures.append({"capture": str(actual.relative_to(ROOT)), "reference": reference,
                     "bytes": actual.stat().st_size, "sha256": actual_hash, "identical": True})

evidence = {"platform": "Linux x86_64, SDL dummy video/audio",
            "tested_path": "FBNeo SDL frontend, six ZIP archives, custom driver, Sek 68000, native Anthology audio",
            "windows_hardware_tested": False, "exit_code": result.returncode,
            "summary": summary, "captures": captures}
out = ROOT / "build/fbneo_startup_verification.json"
out.write_text(json.dumps(evidence, indent=2) + "\n")
print(json.dumps(evidence, indent=2), flush=True)
