#!/usr/bin/env python3
"""Bind the missing-callback regression to original data and native build inputs."""
import hashlib,json,re
from pathlib import Path
from build_naomi_check import ROOT
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    module=json.loads((ROOT/'cache/aot/naomi_tail_exports/module.json').read_text())
    original=ROOT/'cache/naomi/upper/game_0_8c021000.bin';data=original.read_bytes();base=0x8c021000
    assert sha(original)==module['original_sha256']=='75d81d6d3cbc4e904ff6d6c46b1b68a6abe70d709360f8020b41835cfc7bdb11'
    assert not module['instruction_sweep']and not module['runtime_decoder']
    provenance=json.loads((ROOT/'reference/naomi_tail_exports.json').read_text())
    known=set()
    for p in ['naomi/functions.json','naomi_exports/discovered.json']:
        known|={int(f['entry'],0)for f in json.loads((ROOT/'cache/aot'/p).read_text())['functions']}
    functions=json.loads((ROOT/'cache/aot/naomi_tail_exports/discovered.json').read_text())['functions']
    emitted={int(f['entry'],0)for f in functions}-known
    for row in provenance['entries']:
        target=int(row['entry'],0);assert target in emitted
        assert hashlib.sha256(data[target-base:target-base+128]).hexdigest()==row['prefix_sha256']
        for pointer in row['original_pointer_addresses']:
            offset=int(pointer,0)-base;assert int.from_bytes(data[offset:offset+4],'little')==target
    observed=next(r for r in provenance['entries']if r['entry']=='0x8c0bf9d2')
    assert observed['original_pointer_addresses']==['0x8c217f10']
    assert observed['prefix_sha256']=='15930ead09cc071172df1d7c90b987101f168c1cae0feabbb18a0ffdde4ca840'
    definitions=set()
    for row in module['generated']:
        p=ROOT/row['path'];assert sha(p)==row['sha256'];text=p.read_text()
        entries={int(s,16)for s in re.findall(r'^void fn_([0-9a-f]+)\(Ctx& c, Memory& m\) \{',text,re.M)}
        assert len(entries)<=128 and not entries&definitions;definitions|=entries
    assert definitions==emitted and not emitted&known
    checks=json.loads((ROOT/'evidence/menu12/NAOMI_Callback_Tail_Checks.json').read_text());assert checks['passed']and checks['executed_paths']==2
    replay_log=ROOT/'build/naomi-tail-replay.log'
    replay=json.loads(next(s for s in reversed(replay_log.read_text().splitlines())if s.startswith('{')))
    assert replay['passed']and replay['frames']==6000 and replay['renders']>=5000 and not replay['windows_gpu_execution']
    previous=json.loads((ROOT/'evidence/menu12/NAOMI_Callback_Previous_Replay.json').read_text())
    assert replay['audio_sha256']==previous['audio_sha256']and replay['ram_checkpoints']==previous['ram_checkpoints']
    build=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text());assert build['passed']and sha(ROOT/'build/naomi_windows/AlphaNaomi.exe')==build['sha256']
    assert not build['interpreter_fallback']and not build['cpu_texture_decoder']and not build['cpu_pixel_rasterizer']
    report=dict(passed=True,original_image_sha256=sha(original),original_callback=observed,
        new_native_functions=len(emitted),new_data_pointer_targets=len(provenance['entries']),
        bounded_native_units=len(module['generated']),exact_dispatcher_check=checks,rendering_replay=replay,
        replay_log_sha256=sha(replay_log),previous_audio_and_all_ram_checkpoints_identical=True,
        windows_build_sha256=build['sha256'],windows_gpu_execution=False,
        sources={p:sha(ROOT/p)for p in ['tools/generate_naomi_tail_exports.py','reference/naomi_tail_exports.json','cache/aot/naomi_tail_exports/module.json','tests/naomi_callback_tail.cpp']})
    (ROOT/'evidence/menu12/NAOMI_Callback_Tail_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
