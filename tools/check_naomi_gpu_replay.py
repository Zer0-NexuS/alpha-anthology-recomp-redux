#!/usr/bin/env python3
"""Compare production HLSL against the independent original PVR renderer."""
import argparse,hashlib,json,os,subprocess
from pathlib import Path
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('capture_directory',type=Path);p.add_argument('--frames',default='1800,2100,2700,3300,3500');a=p.parse_args()
    work=ROOT/'build/naomi_recovery';out=ROOT/'evidence/naomi_native_gpu';out.mkdir(exist_ok=True)
    env=dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-naomi-graphics/sysroot/usr/lib/x86_64-linux-gnu',VK_DRIVER_FILES='/tmp/alpha-naomi-graphics/sysroot/usr/share/vulkan/icd.d/lvp_icd.json',LP_NUM_THREADS='1')
    rows=[]
    for frame in map(int,a.frames.split(',')):
        prefix=a.capture_directory/f'input-{frame}';reference=work/f'original-{frame}.rgba';native=work/f'compute-{frame}.rgba';packet=work/f'packet-{frame}'
        first=subprocess.run([str(work/'original_replay/naomi_render_capture'),str(prefix),str(reference)],env=env,text=True,capture_output=True);first.check_returncode()
        second=subprocess.run([str(work/'compute-replay'),str(prefix),str(work/'draw.spv'),str(native)],env=dict(env,ALPHA_NAOMI_PACKET_PREFIX=str(packet)),text=True,capture_output=True);second.check_returncode()
        x=np.fromfile(reference,dtype=np.uint8);y=np.fromfile(native,dtype=np.uint8)
        if x.size!=640*480*4 or y.size!=x.size:raise ValueError('Replay dimensions differ')
        delta=np.abs(x.astype(int)-y.astype(int));same=bool(np.array_equal(x,y))
        row=dict(frame=frame,pixel_exact=same,different_channels=int(np.count_nonzero(delta)),max_channel_difference=int(delta.max()),reference=first.stdout.strip(),kernel=json.loads(second.stdout),input_sha256={s:hashlib.sha256(prefix.with_suffix('.'+s).read_bytes()).hexdigest()for s in ['ta','vram','regs']},output_sha256=hashlib.sha256(native.read_bytes()).hexdigest())
        rows.append(row);Image.frombytes('RGBA',(640,480),native.read_bytes()).save(out/f'frame-{frame}.png')
        print(json.dumps(dict(frame=frame,pixel_exact=same,max_difference=row['max_channel_difference'])),flush=True)
    report=dict(passed=all(x['max_channel_difference']<=1 for x in rows),
        channel_tolerance=1,tolerance_reason='One 8-bit channel step for different floating-point interpolation and UNORM rounding paths; no geometry displacement or missing pixels accepted.',
        scope='Production HLSL compiled to SPIR-V and run on developer reference Vulkan; independent original PVR raster as oracle. Separate SM5 bytecode probes and Windows GPU acceptance are distinct.',windows_gpu_execution=False,shader_source_sha256=hashlib.sha256((ROOT/'src/naomi/shaders/draw.hlsl').read_bytes()).hexdigest(),cases=rows)
    (out/'reference_comparison.json').write_text(json.dumps(report,indent=2)+'\n')
    if not report['passed']:raise SystemExit(1)
if __name__=='__main__':main()
