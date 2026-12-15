#!/usr/bin/env python3
"""Record strict production-session proof separately from private decoder traces."""
import hashlib,json,lzma,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    log=ROOT/'build/naomi_recovery/production_session_final.log';text=log.read_text()
    result=json.loads(next(x for x in reversed(text.splitlines())if x.startswith('{')))
    if not result['passed']or result['frames']!=6000 or result['renders']<5000 or any(x in text for x in ['Uncompiled NAOMI','TRACE_FALLBACK','NAOMI_PRIVATE_TRACE']):raise ValueError('Strict native production replay did not pass')
    end=re.search(r'NAOMI_NATIVE_END frames=(\d+) renders=(\d+) arm_compiled=(\d+) arm_interpreted=(\d+) faults=(\d+)',text)
    if not end or int(end[4])or int(end[5]):raise ValueError('Native sound execution or hardware faults differ')
    inputs=json.loads((ROOT/'evidence/naomi_production_run_inputs.json').read_text())
    for p,digest in inputs['sources'].items():
        if sha(ROOT/p)!=digest:raise ValueError('Source changed during native acceptance: '+p)
    exe=ROOT/'build/naomi_session_replay/session-replay'
    if sha(exe)!=inputs['test_binary_sha256']:raise ValueError('Native replay binary changed')
    symbols=subprocess.check_output(['nm','--defined-only','--demangle',str(exe)],text=True)
    if any(re.search(s,symbols)for s in [r'dream::devinterp::',r'dream::sh4::decode\(',r'Arm7::step\(',r'Arm7::fetch\(',r'Arm7::execute\(']):raise ValueError('CPU decoder present in strict replay')
    windows=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text());player=ROOT/'build/naomi_windows/AlphaNaomi.exe'
    if sha(player)!=windows['sha256']or windows['interpreter_fallback']or windows['bios_file_required']:raise ValueError('Windows native component differs')
    dependency_rows=[];digests={}
    for p in (ROOT/'build/naomi_windows/objects').glob('deps-*.json'):
        row=json.loads(p.read_text());deps=row['dependencies']
        for d in deps:
            if d not in digests:digests[d]=sha(Path(d))
        signature=hashlib.sha256(json.dumps([(d,digests[d])for d in deps]).encode()).hexdigest()
        if signature!=row['signature']or sha(p.parent/row['object'])!=row['object_sha256']:raise ValueError('Player object inputs changed: '+row['source'])
        dependency_rows.append(row['source'])
    if len(dependency_rows)!=windows['translation_units']:raise ValueError('Windows source count differs')
    samples=ROOT/'build/naomi_session_replay/final';trace=ROOT/'build/naomi_session_trace/fresh';compared=[]
    for frame in [1800,2100,2700,3300,3500]:
        a=samples/f'frame-{frame}.rgba';b=trace/f'frame-{frame}.rgba'
        if a.read_bytes()!=b.read_bytes():raise ValueError('Native/reference production scene differs: '+str(frame))
        compared.append(dict(frame=frame,sha256=sha(a),reference_identical=True))
    archive=ROOT/'cache/oracle/naomi/production_session_native.log.xz';archive.write_bytes(lzma.compress(log.read_bytes(),preset=3))
    result.update(interpreted_sh4_instructions=0,interpreted_arm_instructions=0,compiled_arm_instructions=int(end[3]),hardware_faults=0,bios_memory_access='prohibited',player_sources_match=True,windows_x64_sha256=windows['sha256'],windows_source_units_verified=len(dependency_rows),test_binary_sha256=sha(exe),inputs_sha256=sha(ROOT/'evidence/naomi_production_run_inputs.json'),log_sha256=sha(log),retained_log=str(archive.relative_to(ROOT)),retained_log_sha256=sha(archive),scene_comparisons=compared,save_file_bytes=(samples/'naomi-upper.save').stat().st_size,application_roles=4,scope='Strict native production session at requested cadence; developer HLSL reference device. Windows GPU execution and measured Windows FPS remain unverified.')
    (ROOT/'evidence/naomi_production_session.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items()if k!='scene_comparisons'},indent=2))
if __name__=='__main__':main()
