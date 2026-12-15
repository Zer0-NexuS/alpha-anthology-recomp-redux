#!/usr/bin/env python3
"""Measure the complete FBNeo path with deterministic gameplay and SDL dummy devices."""
from pathlib import Path
import argparse
import csv
import hashlib
import json
import os
import subprocess
import time

ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("label")
parser.add_argument("--executable", type=Path, default=ROOT / "fbneo/fbneo-linux")
parser.add_argument("--cpu", choices=["host", "68000"], default="host")
args = parser.parse_args()
work = ROOT / "build/runtime_profile" / args.label
work.mkdir(parents=True, exist_ok=False)
(work / "roms").mkdir()
for name in ["hsfan.zip"] + [f"hsfana{i:02}.zip" for i in range(1, 6)]:
    (work / "roms" / name).symlink_to(ROOT / "deliverables" / name)
env = os.environ.copy()
env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_RENDER_DRIVER="software",
           HYPER_VERIFY="1", HYPER_FRAME_PROFILE="1", HYPER_CPU=args.cpu,
           UPPER_AUDIO_PACE_TRACE="1", XDG_DATA_HOME=str(work / "user-data"))
local_lib = ROOT.parent / "deps/sdl2-image/usr/lib/x86_64-linux-gnu"
if local_lib.exists():
    env["LD_LIBRARY_PATH"] = str(local_lib) + ":" + env.get("LD_LIBRARY_PATH", "")
start = time.perf_counter()
with (work / "run.log").open("w") as log:
    result = subprocess.run([str(args.executable.resolve()), "-windowscale", "2", "hsfan"],
                            cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=900)
elapsed = time.perf_counter() - start
text = (work / "run.log").read_text()
assert result.returncode == 0 and "HYPER_FBNEO_VERIFIED frames=5100" in text, text[-2000:]
assert "unmapped=0" in text and "fight=3" in text, text[-2000:]
rows = list(csv.DictReader((work / "hyper_frames.csv").open()))
assert len(rows) == 5100
stages = ["game_us", "audio_update_us", "mix_us", "draw_us"]
def stats(values):
    values = sorted(values)
    return {"mean_ms": sum(values)/len(values)/1000,
            "p95_ms": values[int((len(values)-1)*.95)]/1000,
            "p99_ms": values[int((len(values)-1)*.99)]/1000,
            "max_ms": values[-1]/1000,
            "over_frame_budget": sum(v > 1e6/59.63 for v in values)}
totals = [sum(float(row[key]) for key in stages) for row in rows]
summary = {"label": args.label, "cpu": args.cpu, "platform": "Linux x86_64 SDL dummy devices",
           "windows_hardware_timing_tested": False, "frames": len(rows), "elapsed_seconds": elapsed,
           "processing": stats(totals), "stages": {key: stats([float(r[key]) for r in rows]) for key in stages},
           "slowest_frames": sorted([dict(r, total_us=t) for r,t in zip(rows,totals)], key=lambda r:r["total_us"], reverse=True)[:12],
           "instructions": sum(int(r["instructions"]) for r in rows), "captures": {}}
for pattern in ["*.rgb565", "hyper_windows_audio.s16le", "hyper_final_*.bin"]:
    for p in sorted(work.glob(pattern)):
        with p.open("rb") as stream: digest = hashlib.file_digest(stream, "sha256").hexdigest()
        summary["captures"][p.name] = {"bytes": p.stat().st_size, "sha256": digest}
for name, reference in [("hyper_windows_audio.s16le", "hyper_m68k_gameplay_audio.s16le"),
                        ("hyper_windows_frame.rgb565", "hyper_audio_m68k_frame_5100.rgb565")]:
    with (ROOT / "build" / reference).open("rb") as stream:
        assert summary["captures"][name]["sha256"] == hashlib.file_digest(stream, "sha256").hexdigest(), name
(work / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
print(json.dumps({k:v for k,v in summary.items() if k not in ("captures", "slowest_frames")}, indent=2), flush=True)
