#!/usr/bin/env python3
"""Check real cold-flow records and the retained scene correction images."""
import hashlib
import json
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
def read(p):return json.loads((ROOT/p).read_text())
def log(p):
    s=(ROOT/p).read_text();return json.loads(s[s.rfind('\n{')+1:])
def pixels(p):return np.asarray(Image.open(ROOT/p).convert('RGB'))
def sha(p):return hashlib.sha256((ROOT/p).read_bytes()).hexdigest()

def main():
    keys=('fields','cycles','audio_frames','audio_sha256','state_sha256')
    cold=[]
    for a,b in [('build/saturn_intro_title/current-wide/check.log','build/saturn_intro_title/check.log'),
                ('build/saturn_intro_title/current-normal/check.log','build/saturn_intro_title/baseline-normal/check.log'),
                ('build/saturn_hud_backing/after.log','build/saturn_hud_backing/before.log'),
                ('build/saturn_hud_backing/damage-after.log','build/saturn_hud_backing/damage-before.log')]:
        x,y=log(a),log(b);assert x['passed'] and y['passed']
        assert all(x[k]==y[k] for k in keys),(a,b)
        cold.append(dict(current=a,baseline=b,fields=x['fields'],state_clocks_stereo_identical=True))
    title=[]
    for width in (512,384):
        boxes=[]
        for f in (1960,2000,2040,2060,2066,2080,2220):
            a=pixels(f'build/saturn_intro_title/current-wide/field-{f}.update15-{width}.ppm')
            # The prompt appears below the logo; exclude it from its bounds.
            ys,xs=np.where((a[:180]!=a[112,0]).any(2))
            box=list(map(int,(xs.min(),ys.min(),xs.max(),ys.max())))
            expected=[84,20,431,175] if width==512 else [20,20,367,175]
            assert box==expected,(width,f,box)
            boxes.append(dict(field=f,logo_bounds=box,background_rgb=list(map(int,a[112,0]))))
        title.append(dict(width=width,frames=boxes,logo_bounds_fixed=True))
    for n in ('current-wide','current-normal'):
        layout=read(f'build/saturn_intro_title/{n}/layout.json')
        assert layout['scene_transitions']==[dict(field=1,raster_intro=True),dict(field=1902,raster_intro=False)]
    hud=[]
    for before,after in [('before','after'),('damage-before','damage-after')]:
        for p in sorted((ROOT/'build/saturn_hud_backing'/after).glob('*.reference.ppm')):
            a=pixels(str(p.relative_to(ROOT)));b=pixels(f'build/saturn_hud_backing/{before}/{p.name}')
            ys,xs=np.where((a!=b).any(2));assert len(xs)>0
            assert xs.min()>=35 and xs.max()<=477 and ys.min()>=7 and ys.max()<=27
            hud.append(dict(case=after,field=int(p.name.split('.')[0][6:]),changed_pixels=int(len(xs)),
                            difference_bounds=list(map(int,(xs.min(),ys.min(),xs.max(),ys.max()))),
                            gameplay_pixels_unchanged=True))
    meters=[]
    for name in ('meters','v-caps'):
        current=log(f'build/saturn_update15_cold/{name}/check.log');assert current['passed']
        count=0
        for p in sorted((ROOT/f'build/saturn_update15_cold/{name}').glob('field-*.ops.json')):
            q=ROOT/f'build/saturn_update14_regression/{name}'/p.name
            if not q.exists():continue
            a=json.loads(p.read_text());b=json.loads(q.read_text())
            subset=lambda r:[o for o in r['native']if o['role'] in (10,11)]
            assert subset(a)==subset(b) and len(subset(a))>=18
            count+=1
        assert count>=4
        meters.append(dict(case=name,cold_fields=current['fields'],exact_super_meter_command_captures=count,
                           formats=[512,384,512],whole_state_equivalence_claimed=False,
                           reason='The new camera boundary policy intentionally changes wide-camera guest state.'))
    rounds=[]
    for base,expected in [('build/saturn_ready/field-2280',24),('build/saturn_ready/field-2360',16),
                          ('build/saturn_ready/japanese/field-2360',16),('build/saturn_match_flow/field-7000',4)]:
        ops=read(base+'.update15-512.ops.json')
        extra=[o for o in ops if o['words'][18]>>20&15==12]
        assert len(extra)==expected
        cells=extra if expected==24 else [o for o in ops if 0x9080<=o['chr']<=0x9180 or 0x9700<=o['chr']<=0x9980]
        assert min(o['xy'][0]for o in cells)<=0 and max(o['xy'][2]for o in cells)>=511
        assert all(o['size']==[16,16]and(o['xy'][2]<64 or o['xy'][0]>=448)for o in extra)
        rounds.append(dict(capture=base,extension_cells=expected,both_canvas_edges_covered=True))
    outcomes=[]
    for base in ['build/saturn_match_flow/field-7500','build/saturn_match_flow/field-8000',
                 'build/saturn_outcome/japanese/field-7500','build/saturn_outcome/japanese/field-7800']:
        a=pixels(base+'.update15-512.ppm');b=pixels(base+'.before-512.ppm')
        assert np.array_equal(a[:,128:384],b[:,128:384]),base
        assert np.array_equal(pixels(base+'.update15-384.ppm'),pixels(base+'.before-384.ppm')),base
        ops=read(base+'.update15-512.ops.json')
        assert all(sum(o['chr']==c for o in ops)==1 for c in (0x7ea00,0x7eb00))
        outcomes.append(dict(capture=base,central_portrait_and_text_pixels_unchanged=True,
                             normal_format_identical=True,rounded_frame_caps_used_once=True))
    for f in (8200,8300,8400,8500,8600,8800):
        base=f'build/saturn_continue/field-{f}'
        assert np.array_equal(pixels(base+'.update15-384.ppm'),pixels(base+'.before-384.ppm')),base
    flash=[]
    for width in (512,384):
        values=[]
        for f in range(1940,1957,2):
            a=pixels(f'build/saturn_intro_title/flash/field-{f}.update15-{width}.ppm')
            colour=a[112,0]
            assert np.array_equal(colour,a[112,-1]),(f,width)
            values.append(int(colour[0]))
        assert values[0]>=247 and values[-1]==214
        assert all(0<=a-b<=9 for a,b in zip(values,values[1:]))
        flash.append(dict(width=width,fields=list(range(1940,1957,2)),
                          wing_brightness=values,original_flash_and_gradual_fade_visible_across_canvas=True))
    retained=['saturn_versus_layout.json','saturn_transition_layout.json','saturn_round_ribbons.json',
              'saturn_select_layout.json','saturn_story_containers.json','saturn_meter_cycle.json','saturn_v_ism_caps.json']
    dependencies=['src/saturn/gpu_canvas.cpp','src/saturn/viewport.c','src/saturn/mednafen_cpu.cpp',
                  'src/saturn/scene_layout.h','src/saturn/outcome_layout.h','src/saturn/round_layout.h',
                  'src/saturn_desktop.cpp','src/saturn/d3d11_video.cpp','src/saturn/d3d11_video.h',
                  'src/saturn/d3d11_selftest.cpp','src/saturn/runtime.c','tests/saturn_gpu_stream.cpp',
                  'tools/check_saturn_update15_flow.py']
    result=dict(passed=True,cold_state_clock_stereo_comparisons=cold,title_transition=title,flash_and_fade=flash,
                raster_intro_aspect_policy='4:3 through the authored opening; selected aspect from the final title-map shot.',
                hud_backing=hud,super_meter_geometry=meters,round_fight_ko=rounds,
                outcome_quotes=outcomes,continue_normal_format_frames=6,
                windows_gpu_execution=False,windows_visual_acceptance_pending=True,
                gen_music_delay_resolved=False,special_akuma_arcade_entry_reproduced=False,
                retained_proof_sha256={n:sha('evidence/'+n)for n in retained},
                sources={p:sha(p)for p in dependencies})
    (ROOT/'evidence/saturn_update15_flow.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()
