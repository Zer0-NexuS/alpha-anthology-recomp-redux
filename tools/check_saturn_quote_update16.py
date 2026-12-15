#!/usr/bin/env python3
"""Verify relocated quote atlases and complete scrolling groups from real wins."""
import collections
import hashlib
import json
from pathlib import Path
import subprocess
import tarfile
import numpy as np
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
def read(p):return json.loads((ROOT/p).read_text())
def sha(p):return hashlib.sha256((ROOT/p).read_bytes()).hexdigest()
def image(p):return np.asarray(Image.open(ROOT/p).convert('RGB'))
def signed(v):return v if v<0x80000000 else v-0x100000000
def main():
    # Cross-build dependency records delimit this update: only the opaque
    # canvas implementation and its quote header changed, plus build labels.
    previous_record=read('reference/saturn_update15_build_inputs.json')
    previous=previous_record['original_build_inputs']
    current=read('build/saturn_windows_mednafen/BUILD_INPUTS.json');changed=set()
    assert previous['compiler_version']==current['compiler_version']
    assert set(previous['objects'])==set(current['objects'])
    for key,old in previous['objects'].items():
        new=current['objects'][key]
        assert old['compiler']==new['compiler']
        assert [f.replace('diagnostic-21','diagnostic-20').replace('Update 16','Update 15')for f in new['flags']]==old['flags']
        before={r['path']:r['sha256']for r in old['inputs']}
        assert set(before)=={r['path']for r in new['inputs']}
        for row in new['inputs']:
            assert hashlib.sha256(Path(row['path']).read_bytes()).hexdigest()==row['sha256']
            if before[row['path']]!=row['sha256']:changed.add(str(Path(row['path']).relative_to(ROOT)))
    assert changed=={'src/saturn/gpu_canvas.cpp','src/saturn/outcome_layout.h'}
    specimens=[('build/saturn_stage_matrix/gen/field-4900','.edge-review'),
               ('build/saturn_stage_matrix/blanka/field-4900','.edge-review'),
               ('build/saturn_all_character_layout/ryu/field-1400','.corrected'),
               ('build/saturn_all_character_layout/gen/field-1800','.corrected'),
               ('build/saturn_intro_title/current-wide/field-1960','.update15'),
               ('build/saturn_intro_title/current-wide/field-2066','.update15'),
               ('build/saturn_transition/field-1800','.update15'),
               ('build/saturn_ism_transitions/field-2080','.update15'),
               ('build/saturn_ism_transitions/V-selected/field-2080','.update15'),
               ('build/saturn_ready/field-2280','.update15'),
               ('build/saturn_ready/field-2360','.update15'),
               ('build/saturn_reported_scenes/map-arcade/field-1450','.update15'),
               ('build/saturn_continue/field-8400','.update15')]
    for archive in ('stage_edges.tar.xz','all_character_layout.tar.xz'):
        with tarfile.open(ROOT/'cache/oracle/saturn'/archive)as t:
            members={m.name:m for m in t.getmembers()}
            for base,_ in specimens:
                for ext in ('.render','.v2'):
                    p=ROOT/(base+ext)
                    if not p.exists()and base+ext in members:
                        p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(t.extractfile(members[base+ext]).read())
    quotes=[('build/saturn_audio_audit/gen-arcade-combat/field-12000','.audit'),
            ('build/saturn_audio_audit/gen-arcade-combat/field-14000','.audit'),
            ('build/saturn_match_flow/field-7500','.update15'),
            ('build/saturn_match_flow/field-8000','.update15'),
            ('build/saturn_outcome/japanese/field-7500','.update15'),
            ('build/saturn_outcome/japanese/field-7800','.update15')]
    work=ROOT/'build/saturn_quote16';work.mkdir(exist_ok=True)
    with (work/'replay.log').open('w')as log:
        subprocess.run(['python3',str(ROOT/'tools/replay_saturn_scene.py'),'--suffix','.quote16',
                        *[str(ROOT/p)for p,_ in quotes+specimens]],check=True,stdout=log,stderr=log)
    unaffected=[]
    for base,old in specimens:
        for width in (384,512):
            for ext in ('ppm','ops.json'):
                assert (ROOT/(base+old+f'-{width}.{ext}')).read_bytes()==(ROOT/(base+f'.quote16-{width}.{ext}')).read_bytes(),base
        unaffected.append(dict(capture=base,both_format_images_and_commands_identical=True))
    cases=[]
    for base,old in quotes:
        assert np.array_equal(image(base+old+'-384.ppm'),image(base+'.quote16-384.ppm'))
        assert np.array_equal(image(base+old+'-512.ppm')[:,128:384],image(base+'.quote16-512.ppm')[:,128:384])
        if 'gen-arcade'not in base:
            assert np.array_equal(image(base+old+'-512.ppm'),image(base+'.quote16-512.ppm'))
        source=read(base+'.quote16-512.source.ops.json');native=read(base+'.quote16-512.ops.json')
        left=[o for o in source if o[0]==1 and o[17]and o[11:13]==[16,16]and o[13]==0x71b0 and o[2]+80 in (82,98)]
        moved=[o for o in native if o['colr']==0x71b0 and o['xy'][0]in(0,16)]
        assert collections.Counter((o[10],signed(o[3]))for o in left)==collections.Counter((o['chr'],o['xy'][1])for o in moved)
        right=[o for o in source if o[0]==1 and o[17]and o[11:13]==[16,16]and o[13]in(0x71c0,0x71d0)and o[2]+80 in (400,416)]
        hi=max(o[4]+80 for o in right);lo=min(o[2]+80 for o in right);width=hi-lo+1
        moved=[o for o in native if o['colr']in(0x71c0,0x71d0)]
        assert collections.Counter((o[10],o[2]+80+511-hi,signed(o[3]))for o in right)==collections.Counter((o['chr'],o['xy'][0],o['xy'][1])for o in moved)
        assert max(o['xy'][2]for o in moved)==511
        # One rounded corner at each new edge. The right corner ends before
        # the complete ticker, including its second column in Gen's quote.
        cap=0x7f080 if 'gen-arcade'in base else 0x7ea00
        caps=[o for o in native if o['chr']in(cap,cap+256)]
        assert len(caps)==2 and sorted(o['xy'][0]for o in caps)==[32,496-width]
        cases.append(dict(capture=base,right_ticker_width=width,complete_banner_cells=len(left),
                          original_format_identical=True,central_portrait_text_pixels_unchanged=True,
                          right_ticker_flush_and_frame_clear=True))
    report=dict(passed=True,quote_cases=cases,unrelated_cases=unaffected,compiled_inputs_changed=sorted(changed),
                inherited_update15_checks_not_restamped=True,windows_gpu_execution=False,
                sources={p:sha(p)for p in ['src/saturn/gpu_canvas.cpp','src/saturn/outcome_layout.h',
                                          'tools/build_saturn_windows.py','tools/check_saturn_quote_update16.py',
                                          'reference/saturn_update15_build_inputs.json']},
                build_input_record_sha256=sha('build/saturn_windows_mednafen/BUILD_INPUTS.json'),
                update15_build_cache_sha256=previous_record['source_cache_sha256'])
    (ROOT/'evidence/saturn_quote_update16.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
