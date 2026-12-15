#!/usr/bin/env python3
"""Run a bounded real-firmware comparison with separate native/reference SH-2s."""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time
import wave

ROOT=Path(__file__).resolve().parents[1]
OUT=Path('/tmp/alpha-saturn-native')
REGIONS=('master','slave','wram_l','wram_h','dram4','vdp1_vram','vdp1_fb','vdp2_vram','cram','sound_ram')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cycles',type=int,default=10000000)
    p.add_argument('--capture',action='store_true',help='Compare and retain the actual rendered frame')
    inputs=p.add_mutually_exclusive_group()
    inputs.add_argument('--input-sequence',default='',help='Identical cycle-indexed Saturn controller actions')
    inputs.add_argument('--input-file',type=Path,help='Saved cycle-indexed controller sequence')
    p.add_argument('--trace-reference',action='store_true',help='Retain the read-only original fetch trace for missing native entries')
    p.add_argument('--sound',action='store_true',help='Compare static 68000/SCSP state, original operand fetches and stereo audio')
    a=p.parse_args()
    if a.input_file:a.input_sequence=','.join(line.strip() for line in a.input_file.read_text().splitlines() if line.strip())
    if not 1<=a.cycles<=4000000000:raise ValueError('Use an explicit bounded cycle budget')
    work=OUT/f'boundary-{a.cycles}'
    work.mkdir(exist_ok=True)
    regions=REGIONS+('sound_cpu','scsp_regs','scsp_slots','scsp_dsp','scu_dsp') if a.sound else REGIONS
    # A crashed rerun must never inherit the previous run's snapshots.
    for mode in ['native','reference']:
        for suffix in (*regions,'png'):
            (work/(mode+'.'+suffix)).unlink(missing_ok=True)
    def run(mode):
        exe=OUT/(mode+'-boundary');prefix=work/mode
        env=os.environ.copy()
        env.pop('SATURN_PADSEQ',None)
        env.pop('SATURN_PADSEQ_FILE',None)
        env.pop('ALPHA_SATURN_CODE_TRACE',None)
        env.pop('ALPHA_SATURN_CODE_WINDOWS',None)
        for name in ['ALPHA_SATURN_SOUND_TRACE','ALPHA_SATURN_SOUND_IMAGES','ALPHA_SATURN_SOUND_FETCH_TRACE',
                     'ALPHA_SATURN_SOUND_BOUNDARY','SATURN_WAV']:
            env.pop(name,None)
        if a.sound:
            env['ALPHA_SATURN_SOUND_BOUNDARY']='1'
            if mode=='native':env['SATURN_WAV']=str(ROOT/'cache/oracle/saturn/zero3_sound_native.wav')
            else:env['ALPHA_SATURN_SOUND_FETCH_TRACE']=str(OUT/'reference-sound-fetch.trace')
        if mode=='reference' and a.trace_reference:
            env['ALPHA_SATURN_CODE_TRACE']=str(OUT/'reference-input.trace')
            env['ALPHA_SATURN_CODE_WINDOWS']=str(OUT/'reference-input-windows.bin')
        if a.input_sequence:env['SATURN_PADSEQ']=a.input_sequence
        if a.capture:env['ALPHA_SATURN_BOUNDARY_CAPTURE']='1'
        else:env.pop('ALPHA_SATURN_BOUNDARY_CAPTURE',None)
        started=time.monotonic()
        result=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),
            str(ROOT/'cache/saturn/bios.bin'),str(a.cycles),str(prefix)],capture_output=True,text=True,env=env)
        result.elapsed_seconds=time.monotonic()-started
        (ROOT/f'evidence/saturn_{mode}_boundary.log').write_text(result.stdout+result.stderr)
        return result
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        futures={mode:pool.submit(run,mode) for mode in ['native','reference']}
        results={mode:future.result() for mode,future in futures.items()}
    rows=[];missing_files=[]
    for region in regions:
        native=work/('native.'+region);reference=work/('reference.'+region)
        absent=[str(p) for p in (native,reference) if not p.exists()]
        if absent:missing_files.extend(absent);continue
        left=native.read_bytes();right=reference.read_bytes()
        count=sum(x!=y for x,y in zip(left,right))+abs(len(left)-len(right))
        rows.append(dict(region=native.suffix[1:],bytes=len(left),different_bytes=count,
                         native_sha256=hashlib.sha256(left).hexdigest(),reference_sha256=hashlib.sha256(right).hexdigest()))
    captures=[]
    if a.capture:
        for mode in ['native','reference']:
            source=work/(mode+'.png')
            if source.exists():
                target=ROOT/f'evidence/Saturn_{mode.title()}_Boundary.png'
                shutil.copyfile(source,target)
                captures.append(dict(mode=mode,path=str(target.relative_to(ROOT)),sha256=hashlib.sha256(source.read_bytes()).hexdigest()))
    capture_passed=not a.capture or (len(captures)==2 and captures[0]['sha256']==captures[1]['sha256'])
    sound_report={};sound_passed=True
    if a.sound:
        trace=OUT/'reference-sound-fetch.trace'
        expected={(r['pc'],r['bytes']) for line in (ROOT/'cache/saturn/zero3/sound_ir.jsonl').read_text().splitlines() if (r:=json.loads(line))}
        observed=set()
        if trace.exists():
            for line in trace.read_text().splitlines():
                pc,raw,cycle=line.split();observed.add((int(pc,16),raw))
        unknown=sorted(observed-expected)
        shutil.copyfile(trace,ROOT/'cache/oracle/saturn/sound/actual_fetch.trace')
        audio=ROOT/'cache/oracle/saturn/zero3_sound_native.wav'
        expected_audio=json.loads((ROOT/'evidence/saturn_sound_reference_audio.json').read_text())
        with wave.open(str(audio)) as wav:
            actual_audio=dict(channels=wav.getnchannels(),sample_rate=wav.getframerate(),frames=wav.getnframes(),
                              sample_width=wav.getsampwidth(),pcm_sha256=hashlib.sha256(wav.readframes(wav.getnframes())).hexdigest())
        audio_equal=all(expected_audio[k]==v for k,v in actual_audio.items())
        sound_passed=bool(observed) and not unknown and audio_equal
        sound_report=dict(actual_fetch_instruction_versions=len(observed),uncompiled_actual_fetches=unknown,
            compiled_but_unobserved_versions=len(expected-observed),stereo_audio=actual_audio,
            reference_audio_equal=audio_equal,reference_fetch_sha256=hashlib.sha256(trace.read_bytes()).hexdigest())
    passed=all(r.returncode==0 for r in results.values()) and not missing_files and len(rows)==len(regions) and not any(r['different_bytes'] for r in rows) and capture_passed and sound_passed
    report=dict(passed=passed,requested_machine_cycles=a.cycles,regions=rows,
                native_log='evidence/saturn_native_boundary.log',reference_log='evidence/saturn_reference_boundary.log',
                native_returncode=results['native'].returncode,reference_returncode=results['reference'].returncode,
                sh2_runtime_decode=False,sound_cpu='Fixed compiled instructions' if a.sound else 'Separate reference interpreter; not statically compiled yet',
                sound_verification=sound_report,
                input_sequence=a.input_sequence,captures=captures,
                missing_snapshot_files=missing_files,
                input_file_sha256=hashlib.sha256(a.input_file.read_bytes()).hexdigest() if a.input_file else None,
                elapsed_seconds={mode:result.elapsed_seconds for mode,result in results.items()},
                reference_trace=str(OUT/'reference-input.trace') if a.trace_reference else None,
                binaries={mode:hashlib.sha256((OUT/(mode+'-boundary')).read_bytes()).hexdigest() for mode in results},
                retail_gameplay_verified=False,windows_verified=False)
    (ROOT/'evidence/saturn_firmware_boundary.json').write_text(json.dumps(report,indent=2)+'\n')
    (ROOT/f'evidence/saturn_firmware_boundary_{a.cycles}.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    if passed:
        if a.sound:audio.unlink()
        for f in work.iterdir():f.unlink()
        work.rmdir()
    else:
        raise SystemExit('Boundary has stopped or differs; diagnostic files retained')


if __name__=='__main__':main()
