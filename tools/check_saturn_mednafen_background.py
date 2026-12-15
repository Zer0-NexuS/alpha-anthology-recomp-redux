#!/usr/bin/env python3
"""Run original Mednafen VDP2 rendering against captured shader input data.

Developer-only, no Windows GPU execution or full emulator boot claim. The
reference's original RGB555 expansion differs by up to seven 8-bit units;
compare native five-bit channels, and report all larger differences separately.
"""
import argparse,hashlib,json,os,subprocess
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
PIN=ROOT/'third_party/mednafen-1.32.1'
WORK=ROOT/'build/mednafen_reference'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('captures',nargs='+',type=Path);a=p.parse_args();WORK.mkdir(parents=True,exist_ok=True)
    if not (WORK/'include/config.h').is_file():
        systems='apple2 gb gba lynx md nes ngp pce pce-fast pcfx psx sasplay sms snes snes-faust ssfplay vb wswan'.split()
        args=['bash',str(PIN/'configure'),'--enable-libxxx-mode','--disable-debugger','--enable-ss','--disable-fancy-scalers','--disable-alsa','--disable-jack','--without-libflac',*['--disable-'+n for n in systems]]
        run=subprocess.run(args,cwd=WORK,capture_output=True,text=True);(WORK/'configure.out').write_text(run.stdout+run.stderr)
        if run.returncode:raise RuntimeError('Reference configuration failed; inspect configure.out')
    # Release tarballs carry this include alias as a symlink; ZIP checkpoints
    # need not. Keep the rebuild alias in private build space instead.
    alias=WORK/'include/mednafen'
    if not alias.exists():alias.symlink_to(PIN/'src',target_is_directory=True)
    inc=['-I'+str(d) for d in [WORK/'include',PIN/'include',PIN/'src/ss',WORK/'intl']]
    common=['-fsigned-char','-fwrapv','-O2','-ffunction-sections','-fdata-sections','-DHAVE_CONFIG_H',*inc]
    # Headers and generated configuration are included in cache identity.
    deps=[*sorted((PIN/'src').rglob('*.h')),*sorted((PIN/'src').rglob('*.inc')),WORK/'include/config.h']
    identity=hashlib.sha256((''.join(sha(d) for d in deps)+str(common)+subprocess.check_output(['g++','--version'],text=True)).encode()).hexdigest()
    for source,name in [(PIN/'src/ss/vdp2_render.cpp','vdp2_render'),(PIN/'src/video/surface.cpp','surface')]:
        obj=WORK/(name+'.o');stamp=WORK/(name+'.sha256');fingerprint=hashlib.sha256((identity+sha(source)).encode()).hexdigest()
        if not obj.exists() or not stamp.exists() or stamp.read_text()!=fingerprint:
            run=subprocess.run(['g++','-std=gnu++11',*common,'-c',str(source),'-o',str(obj)],capture_output=True,text=True);(WORK/(name+'-compile.out')).write_text(run.stdout+run.stderr)
            if run.returncode:raise RuntimeError('Original reference compilation failed: '+name)
            stamp.write_text(fingerprint)
    exe=WORK/'background-reference';run=subprocess.run(['g++','-std=gnu++20',*common,str(ROOT/'tests/saturn_mednafen_background.cpp'),str(WORK/'vdp2_render.o'),str(WORK/'surface.o'),'-Wl,--gc-sections','-pthread','-o',str(exe)],capture_output=True,text=True);(WORK/'background-link.out').write_text(run.stdout+run.stderr)
    if run.returncode:raise RuntimeError('Reference adapter link failed; inspect background-link.out')
    captures=[f.resolve() for f in a.captures]
    for f in captures:
        if not f.is_file() or f.stat().st_size!=531592:raise ValueError('Expected exact AV2SNAP1 resource capture')
    run=subprocess.run(['python3',str(ROOT/'tools/check_saturn_composition_shader.py'),*map(str,captures)],env={**os.environ,'ALPHA_BG_IMAGES':'1'},capture_output=True,text=True)
    (WORK/'literal-hlsl.out').write_text(run.stdout+run.stderr)
    saturnrecomp_passed=run.returncode==0
    cases=[]
    for f in captures:
        out=WORK/(f.parent.name+'-'+f.stem+'.mednafen.ppm')
        run=subprocess.run([str(exe),str(f),str(out)],capture_output=True,text=True,timeout=30)
        if run.returncode:raise RuntimeError('Mednafen reference failed: '+run.stdout+run.stderr)
        image=Image.open(out).convert('RGB');expected=Image.open(str(f)+'.hlsl.ppm').convert('RGB')
        if image.size!=expected.size:raise ValueError('Reference/source image dimensions differ')
        different=above7=native=maximum=0
        for actual,want in zip(image.getdata(),expected.getdata()):
            err=max(abs(x-y) for x,y in zip(actual,want));maximum=max(maximum,err);different+=err>0;above7+=err>7;native+=any((x>>3)!=(y>>3) for x,y in zip(actual,want))
        cases.append(dict(capture=str(f.relative_to(ROOT)),capture_sha256=sha(f),pixels=image.width*image.height,different_8bit_pixels=different,different_native_5bit_pixels=native,differences_above_7=above7,max_channel_error=maximum,reference_rgb_sha256=hashlib.sha256(image.tobytes()).hexdigest()))
    report=dict(passed=all(c['different_native_5bit_pixels']==0 for c in cases),saturnrecomp_compositor_match=saturnrecomp_passed,cases=cases,pixel_comparisons=sum(c['pixels'] for c in cases),original_mednafen_renderer_sha256=sha(PIN/'src/ss/vdp2_render.cpp'),reference_executable_sha256=sha(exe),original_render_logic_modified=False,adapters='Host thread/semaphore/time primitives and raw input/surface setup only',full_emulator_boot=False,windows_gpu_execution=False,scope='Original Mednafen background rasterizer versus literal HLSL on saved VRAM/CRAM/register inputs, no VDP1 sprite plane, rotation or scanline register history')
    (ROOT/'evidence/saturn_mednafen_background_reference.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(0 if report['passed'] else 1)
if __name__=='__main__':main()
