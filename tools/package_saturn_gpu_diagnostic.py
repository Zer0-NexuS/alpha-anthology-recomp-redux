#!/usr/bin/env python3
"""Package the separate, unaccepted hardware diagnostic without games/music."""
from pathlib import Path
import hashlib,json,zipfile
ROOT=Path(__file__).resolve().parents[1]
output=ROOT.parent/'Saturn_Direct3D_Diagnostic_05.zip'
readme='''SATURN DIRECT3D HARDWARE DIAGNOSTIC 05

This is a separate renderer diagnostic, not the completed anthology build.
Diagnostic 05 expands the statically compiled intro/attract coverage. The fresh
3,600-field developer replay matches the independent original ISA executor in
control flow, final state, graphics commands and stereo. Bitmap palette-bank,
line-scroll wrapping and vertical-cell-scroll corrections also match the
independent reference in 9,907,200 pixel calculations. New GPU selftests cover
bitmap palette banks and line-scroll wrapping. This is not Windows
visual or performance acceptance: real-scene corruption remains under study.
Extract the ZIP and run AlphaSaturn_GPU_Test.exe. Keep SDL3.dll beside it.
Select your Saturn Zero 3 game file if asked. Detection checks its disc header;
the filename is not its identity. No game, BIOS, or HYPER music is included.

The executable requires hardware Direct3D 11 (feature level 11.0). It rejects
software graphics adapters. Before the game, it checks GPU pixels, both native
canvas widths, texture ordering, HUD strips and framebuffer readback.

Results: logs/saturn-gpu-selftest.json and logs/AlphaSaturnGPU.log beside the EXE.
If startup stalls for 10-20 seconds, it also records thread positions and writes
logs/AlphaSaturnGPU-hang.dmp. The log identifies the exact startup stage.
The log also reports native submission cadence every 300 active game frames;
this is not a GPU-kernel-time measurement. A shader or pixel failure stops with
an error message and is logged.

This diagnostic uses separate settings and saves under gpu-diagnostic-1 in
the AlphaAnthology application preferences. It does not replace the existing
collection executable. Audio/control differences against the software oracle
remain under investigation. Full gameplay, hardware rendering and performance
are not yet accepted. Do not describe this as a completed release.
'''
def sha(data):return hashlib.sha256(data).hexdigest()
report=json.loads((ROOT/'evidence/saturn_windows_build.json').read_text());exe=ROOT/'build/saturn_windows/AlphaSaturn.exe';dll=ROOT/'build/saturn_windows/SDL3.dll'
if sha(exe.read_bytes())!=report['sha256'] or not report['cpu_rasterizer_absent'] or not report['direct3d11_hardware_required']:raise SystemExit('Verified GPU-only Windows binary is required')
files={'AlphaSaturn_GPU_Test.exe':exe.read_bytes(),'SDL3.dll':dll.read_bytes(),'READ_ME.txt':readme.encode()}
manifest=dict(diagnostic_number=5,completed_collection_build=False,windows_hardware_execution_verified=False,software_rasterizer=False,software_adapter_fallback=False,firmware_included=False,game_files_included=False,hyper_music_included=False,files=[dict(path=n,bytes=len(data),sha256=sha(data)) for n,data in files.items()])
files['DIAGNOSTIC_MANIFEST.json']=(json.dumps(manifest,indent=2)+'\n').encode()
pending=output.with_suffix('.partial.zip')
with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for name,data in files.items():z.writestr(name,data)
with zipfile.ZipFile(pending) as z:
 if z.testzip() or set(z.namelist())!=set(files):raise SystemExit('Diagnostic ZIP CRC/member failure')
 for name,data in files.items():
  if z.read(name)!=data:raise SystemExit('Diagnostic payload differs: '+name)
pending.replace(output);result=dict(path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),crc_and_payloads_verified=True,completed_build=False)
(ROOT/'evidence/saturn_gpu_diagnostic_package.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
