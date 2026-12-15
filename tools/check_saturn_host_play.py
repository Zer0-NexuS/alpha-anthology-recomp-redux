#!/usr/bin/env python3
"""Trace/compare the same two-player workflow through the actual native C host."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
MAIN=Path('/tmp/alpha-saturn-native')
SOUND=Path('/tmp/alpha-saturn-sound')
OUT=Path('/tmp/alpha-saturn-host-play')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mode',choices=['native','reference','compare','compare-existing'],default='compare')
    p.add_argument('--cycles',type=int,default=4400000000)
    p.add_argument('--profile',action='store_true',help='Collect a separate native CPU-time histogram')
    p.add_argument('--mirror-source',action='store_true',help='Verify ordered host framebuffer mirroring on every field')
    p.add_argument('--viewport',type=int,choices=[384,512],help='Verify the source pixels inside a native canvas capture')
    p.add_argument('--native-culling',action='store_true',help='Exercise validated native horizontal culling changes')
    p.add_argument('--native-features',type=int,choices=[0,1,3,7],help='Explicit native viewport policy for a full startup/selection/battle run')
    p.add_argument('--fast-resources',action='store_true',help='Validate the direct ISO resource loader; firmware, streaming music and CD audio retain original pacing')
    p.add_argument('--hide-loading',action='store_true',help='Run original loading transitions unpaced without presenting their artwork')
    a=p.parse_args();OUT.mkdir(exist_ok=True)
    if a.hide_loading and not a.fast_resources:p.error('Hidden loading transitions require the verified resource loader')
    if not 1<=a.cycles<=10000000000:p.error('Use an explicit bounded cycle budget')
    if a.profile and a.mode!='native':p.error('Profiling is a separate native-only diagnostic run')
    if a.mirror_source and (a.profile or a.mode not in ['native','compare-existing']):p.error('Use native or cached comparison for mirror verification')
    if a.viewport and (a.profile or a.mirror_source or a.mode not in ['native','compare-existing']):p.error('Use a separate native viewport run or cached comparison')
    if a.native_culling and (not a.viewport or a.mode!='native'):p.error('Culling changes require a separate native viewport run')
    if a.native_features is not None and (not a.viewport or a.mode!='native' or a.native_culling):p.error('Explicit viewport features require a separate native viewport run')
    subprocess.run(['python3',str(ROOT/'tools/build_saturn_compositor.py')],check=True,capture_output=True)
    flags=['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-DALPHA_SATURN_DIAGNOSTICS',
        *['-I'+str(p) for p in [REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',
            ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'cache/validation-sdk/include']]]
    if a.profile:flags+=['-pg']
    modes=[] if a.mode=='compare-existing' else ['reference','native'] if a.mode=='compare' else [a.mode]
    reports={}
    for mode in modes:
        reference=mode=='reference'
        objects=list(REF.glob('*.o')) if reference else [*sorted((MAIN/'objects').glob('*.o')),*sorted((SOUND/'objects').glob('*.o')),
            *[p for p in REF.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
        label=mode+('_mirror' if a.mirror_source else '')+('_'+str(a.viewport) if a.viewport else '')+('_culling' if a.native_culling else '')+('_features'+str(a.native_features) if a.native_features is not None else '')+('_profile' if a.profile else '')+('_fast_resources' if a.fast_resources else '')+('_hide_loading' if a.hide_loading else '')
        exe=OUT/label
        command=flags+(['-DALPHA_SATURN_REFERENCE_CPU'] if reference else [])+[
            str(ROOT/'tests/saturn_host_play.c'),*[str(ROOT/'src/saturn'/p) for p in ['runtime.c','canvas.c','canvas_raster.c']],
            '/tmp/alpha-saturn-canvas/canvas_composite.o',*map(str,objects),
            '-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),
            '-l:libsodium.so.23','-lm','-o',str(exe)]
        built=subprocess.run(command,capture_output=True,text=True)
        if built.returncode:raise SystemExit(built.stdout+built.stderr)
        if not reference:
            symbols=subprocess.check_output(['nm',str(exe)],text=True).split()
            if any(name in symbols for name in ['sh2_decode','sh2_step_impl','step','alpha_sound_semantics']):
                raise SystemExit('A generic CPU executor or decoder was linked into the native host test')
        env=os.environ.copy()
        for name in ['SATURN_PADSEQ','SATURN_PADSEQ_FILE','SATURN_PADFILE','SATURN_WAV','ALPHA_SATURN_CODE_TRACE',
            'ALPHA_SATURN_CODE_WINDOWS','ALPHA_SATURN_SOUND_TRACE','ALPHA_SATURN_SOUND_FETCH_TRACE','ALPHA_SATURN_CANVAS_MIRROR','ALPHA_SATURN_VIEWPORT','ALPHA_SATURN_NATIVE_CULLING','ALPHA_SATURN_VIEWPORT_FEATURES','ALPHA_SATURN_FAST_DATA','ALPHA_SATURN_HIDE_LOADING']:
            env.pop(name,None)
        if a.mirror_source:env['ALPHA_SATURN_CANVAS_MIRROR']='1'
        if a.viewport:env['ALPHA_SATURN_VIEWPORT']=str(a.viewport)
        if a.native_culling:env['ALPHA_SATURN_NATIVE_CULLING']='1'
        if a.native_features is not None:env['ALPHA_SATURN_VIEWPORT_FEATURES']=str(a.native_features)
        if a.fast_resources:env['ALPHA_SATURN_FAST_DATA']='1'
        if a.hide_loading:env['ALPHA_SATURN_HIDE_LOADING']='1'
        if reference:
            env['ALPHA_SATURN_CODE_TRACE']=str(OUT/(label+'.code.trace'))
            env['ALPHA_SATURN_CODE_WINDOWS']=str(OUT/(label+'.windows.bin'))
            env['ALPHA_SATURN_SOUND_FETCH_TRACE']=str(OUT/(label+'.sound.trace'))
        if a.profile:
            for old in OUT.glob('native-profile.gmon.*'):old.unlink()
            env['GMON_OUT_PREFIX']=str(OUT/'native-profile.gmon')
        started=time.monotonic()
        result=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),
            str(ROOT/'cache/saturn/bios.bin'),str(ROOT/'tests/saturn_zero3_two_player_inputs.txt'),str(a.cycles),str(OUT/label)],
            capture_output=True,text=True,env=env)
        log=ROOT/f'evidence/saturn_host_play_{label}.log';log.write_text(result.stdout+result.stderr)
        lines=result.stdout.strip().splitlines()
        try:report=json.loads(lines[-1])
        except (IndexError,json.JSONDecodeError):raise SystemExit('Host play did not produce a result; see '+str(log))
        report.update(returncode=result.returncode,elapsed_seconds=time.monotonic()-started,
            binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),log=str(log.relative_to(ROOT)),
            input_sha256=hashlib.sha256((ROOT/'tests/saturn_zero3_two_player_inputs.txt').read_bytes()).hexdigest(),
            requested_cycles=a.cycles,profiled=a.profile,canvas_identity_checked_every_field=a.mirror_source,
            viewport_capture_width=a.viewport,central_source_pixels_checked=bool(a.viewport and report['captures']),
            native_culling=a.native_culling,native_viewport_features=a.native_features,renderer_targets_verified=False,windows_verified=False)
        policy_lines=[line for line in lines if line.startswith('VIEWPORT_POLICY ')]
        if policy_lines:report['viewport_policy']=json.loads(policy_lines[-1].split(' ',1)[1])
        loading_lines=[line for line in lines if line.startswith('LOADING_POLICY ')]
        if loading_lines:report['loading_policy']=json.loads(loading_lines[-1].split(' ',1)[1])
        idle_lines=[line for line in lines if line.startswith('IDLE_POLICY ')]
        if idle_lines:report['idle_policy']=json.loads(idle_lines[-1].split(' ',1)[1])
        if a.profile:
            histograms=sorted(OUT.glob('native-profile.gmon.*'))
            if not histograms:raise SystemExit('No native CPU-time histogram was produced')
            if len(histograms)!=1:raise SystemExit('Ambiguous native CPU-time histogram')
            from summarize_saturn_profile import summarize
            profile=summarize(exe,histograms[0])
            (ROOT/'evidence/saturn_native_cpu_profile.json').write_text(json.dumps(profile,indent=2)+'\n')
            report['profile']='evidence/saturn_native_cpu_profile.json'
        (ROOT/f'evidence/saturn_host_play_{label}.json').write_text(json.dumps(report,indent=2)+'\n')
        reports[mode]=report;print(json.dumps(report,indent=2),flush=True)
        if result.returncode or not report.get('ok'):
            raise SystemExit('Host play stopped; see '+str(log))
    if a.mode=='compare-existing':
        for mode in ['reference','native']:
            label=mode+('_mirror' if a.mirror_source else '_'+str(a.viewport) if a.viewport else '') if mode=='native' else mode
            if a.fast_resources:label+='_fast_resources'
            if a.hide_loading:label+='_hide_loading'
            report=json.loads((ROOT/f'evidence/saturn_host_play_{label}.json').read_text())
            if (report['binary_sha256']!=hashlib.sha256((OUT/label).read_bytes()).hexdigest() or
                report['input_sha256']!=hashlib.sha256((ROOT/'tests/saturn_zero3_two_player_inputs.txt').read_bytes()).hexdigest() or
                report['requested_cycles']!=a.cycles):
                raise SystemExit('Cached host play identity does not match; rerun the corresponding mode')
            reports[mode]=report
    if a.mode in ['compare','compare-existing']:
        keys=['fields','cycles','main_pc','sound_pc','state_sha256','audio_frames','audio_sha256','captures']
        differences=[k for k in keys if reports['native'][k]!=reports['reference'][k]]
        images=[]
        reference_label='reference'+('_fast_resources' if a.fast_resources else '')
        if a.hide_loading:reference_label+='_hide_loading'
        for image in sorted(OUT.glob(reference_label+'-*.png')):
            label='native_mirror' if a.mirror_source else 'native_'+str(a.viewport) if a.viewport else 'native'
            if a.fast_resources:label+='_fast_resources'
            if a.hide_loading:label+='_hide_loading'
            other=OUT/image.name.replace(reference_label+'-',label+'-',1)
            if a.viewport:other=other.with_suffix('.source.png')
            match=other.exists() and other.read_bytes()==image.read_bytes()
            images.append(dict(reference=str(image),native=str(other),equal=match))
        passed=(all(r['ok'] and r['returncode']==0 for r in reports.values()) and not differences and
            len(images)==reports['reference']['captures'] and bool(images) and all(i['equal'] for i in images))
        result=dict(passed=bool(passed),reports=reports,different_fields=differences,images=images,
            retail_two_player_visual_confirmation_pending=True,renderer_targets_verified=False,windows_verified=False)
        name=('saturn_host_play_mirror_comparison.json' if a.mirror_source else
            'saturn_host_play_viewport_'+str(a.viewport)+'_comparison.json' if a.viewport else 'saturn_host_play_comparison.json')
        if a.fast_resources:name=name.replace('_comparison.json','_fast_resources_comparison.json')
        if a.hide_loading:name=name.replace('_comparison.json','_hide_loading_comparison.json')
        (ROOT/'evidence'/name).write_text(json.dumps(result,indent=2)+'\n')
        if not passed:raise SystemExit('Host play differs or stopped; retain and inspect diagnostics')

if __name__=='__main__':main()
