"""Cold Gold nonbattle comparison; original state/audio and battle pixels.

This reads original raster captures. It does not measure Windows GPU/FPS.
"""
import hashlib,json,sys
from collections import Counter
from pathlib import Path
from PIL import Image
from build_cache_guard import verify_link
ROOT=Path(__file__).resolve().parents[1]
def sha(p):
    with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
    work=Path(sys.argv[1]);out=ROOT/'evidence/gold153';out.mkdir(exist_ok=True)
    cases=[];source_frames=battle_frames=0
    for name,count in [('attract',5400),('results',12000),('two',1800),('original',1800)]:
        before=work/(name+'-before');after=work/(name+'-final')
        a=[r.split()for r in(before/'trace.txt').read_text().splitlines()]
        b=[r.split()for r in(after/'trace.txt').read_text().splitlines()]
        assert len(a)==len(b)==count,(name,len(a),len(b))
        assert all(x[:5]+x[7:]==y[:5]+y[7:]for x,y in zip(a,b)),('state/RAM/VRAM/audio',name)
        originals=battles=0
        for f in range(0,count,60):
            assert(before/f'{f}-original.ppm').read_bytes()==(after/f'{f}-original.ppm').read_bytes(),(name,f)
            originals+=1
            if name!='original' and a[f][5]=='224':
                assert(before/f'{f}-wide.ppm').read_bytes()==(after/f'{f}-wide.ppm').read_bytes(),('battle',name,f)
                battles+=1
        source_frames+=originals;battle_frames+=battles
        assert all(int(r[5])+int(r[6])==224 for r in b) # native transitions can switch during a raster
        for suffix in ['before','final']:
            assert 'interpreted=0/0' in(ROOT/'build/gold153'/f'{name}-{suffix}.log').read_text()
        cases.append(dict(name=name,fields=count,source_frames_exact=originals,battle_wide_frames_exact=battles,
                          original_input_trace_sha256=sha(after/'trace.txt'),state_audio_exact=True))
    original=Image.open(work/'attract-before/2640-original.ppm')
    wide=Image.open(work/'attract-final/2640-wide.ppm')
    white_rows=[]
    for y in range(224):
        if all(original.getpixel((x,y))==(255,255,255)for x in range(384)):
            assert all(wide.getpixel((x,y))==(255,255,255)for x in range(512)),('flash',y)
            white_rows.append(y)
    assert len(white_rows)>50
    pre=Image.open(work/'attract-final/720-wide.ppm')
    original_pre=Image.open(work/'attract-before/720-original.ppm')
    # The native curtain at this exact phase is17/17/17, not RGB zero.
    # Measure its original per-row flat colour instead of inventing black.
    pre_backdrop=[Counter(original_pre.crop((0,y,384,y+1)).get_flattened_data()).most_common(1)[0][0]for y in range(224)]
    pre_reveal_foreground_pixels=sum(pre.getpixel((x,y))!=pre_backdrop[y]for y in range(224)for x in list(range(64))+list(range(448,512)))
    assert pre_reveal_foreground_pixels<128, 'Cached fire exposed before the native reveal'
    cont=Image.open(work/'results-final/6360-wide.ppm')
    original_cont=Image.open(work/'results-before/6360-original.ppm')
    assert all(cont.getpixel((x,100))==original_cont.getpixel((0,100))for x in range(64))
    assert all(cont.getpixel((x,100))==original_cont.getpixel((383,100))for x in range(448,512))
    over=Image.open(work/'results-final/7440-wide.ppm')
    assert all(over.getpixel((x,y))==(0,0,0)for y in range(224)for x in list(range(64))+list(range(448,512)))
    fire=Image.open(work/'attract-final/1200-wide.ppm')
    assert all(fire.getpixel((x,223))!=(0,0,0)for x in range(512))
    fire_phases=[]
    for field in range(900,1320,60):
        actual=Image.open(work/'attract-final'/f'{field}-wide.ppm')
        source=Image.open(work/'attract-before'/f'{field}-original.ppm')
        entries=[]
        for line in(work/'attract-before'/f'{field}-objects.txt').read_text().splitlines():
            t,a,x,y=line.split();entries.append((int(t,16),int(a,16),int(x),int(y)))
        # Follow the actual authored footer as the fire panel moves upward
        # at the exit. The exposed backdrop below it has its own512-dot phase.
        bottom=next(y+16 for t,a,x,y in entries if t==0x2043b and x==0)
        particles=[(x,y)for t,a,x,y in entries if (a&31)==0 and 0x248af<=t<0x248e8]
        count=excluded=0
        for y in range(bottom-2,bottom):
            for x in list(range(64))+list(range(448,512)):
                sx=(x-64+384)%384
                # Original sparks are separate moving quads, not repeated
                # flame artwork. Keep their native positions and exclude
                # both source/destination particle rectangles from this oracle.
                if any((px<=sx<px+16 or px+64<=x<px+80)and py<=y<py+16 for px,py in particles):
                    excluded+=1;continue
                assert actual.getpixel((x,y))==source.getpixel((sx,y)),('fire foreground edge',field,x,y)
                count+=1
        assert count>=224
        fire_phases.append(dict(field=field,native_panel_bottom=bottom,foreground_edge_pixels_exact=count,native_particle_rectangle_pixels_excluded=excluded))
    # A coloured backdrop alone previously passed this condition while the
    # foreground stopped at384. Check the actual native foreground footer.
    source_fire=Image.open(work/'attract-before/1200-original.ppm')
    assert all(fire.getpixel((x,223))==source_fire.getpixel((0,223))
               for x in list(range(64))+list(range(448,512)))
    periods=[]
    for field in range(900,1320,60):
        entries=[]
        for line in(work/'attract-before'/f'{field}-objects.txt').read_text().splitlines():
            t,a,x,y=line.split();t,a=int(t,16),int(a,16);x,y=int(x),int(y)
            if (a&31)==0 and (t in (0x2043b,0x2066f) or 0x246e0<=t<0x248af):entries.append((t,a,x,y))
        cells=set(entries);first=[r for r in entries if 0<=r[2]<144]
        assert first and all((t,a,x+240,y) in cells for t,a,x,y in first),('native fire period',field)
        periods.append(dict(field=field,period=240,matched_original_object_cells=len(first)))
    for field in [1380,1440,1500,1560]:
        cells=set()
        for line in(work/'attract-before'/f'{field}-objects.txt').read_text().splitlines():
            t,a,x,y=line.split();t,a=int(t,16),int(a,16);x,y=int(x),int(y)
            if (a&31)==30 and 0x6ac54<=t<=0x6ac6f:cells.add((t,a,x,y))
        first=[r for r in cells if 0<=r[2]<288]
        assert first and all((t,a,x+96,y) in cells for t,a,x,y in first),('native band period',field)
        periods.append(dict(field=field,period=96,matched_original_object_cells=len(first)))
    end=Image.open(work/'attract-final/1560-wide.ppm')
    assert all(end.getpixel((x,100))!=(0,0,0)for x in range(448,512)), 'Portrait panorama right end exposed'
    assert not all(end.getpixel((0,y))==(0,0,0)for y in range(48,160))
    title=Image.open(work/'results-final/420-wide.ppm')
    old_title=Image.open(work/'results-before/420-wide.ppm')
    assert title.crop((64,0,448,224)).tobytes()==old_title.crop((64,0,448,224)).tobytes()
    assert all(title.getpixel((x,220))!=(0,0,0)for x in list(range(64))+list(range(448,512)))
    source=(ROOT/'src/scene_composition.cpp').read_text()
    body=source[source.index('static void DrawSceneLine'):source.index('// HYPER')]
    assert hashlib.sha256(body.encode()).hexdigest()==(out/'Battle_Body_Before.sha256').read_text().strip()
    protected=json.loads((out/'Protected_Production_Before.json').read_text())
    changed={n:dict(before=h,after=sha(ROOT/n))for n,h in protected.items()if sha(ROOT/n)!=h}
    assert set(changed)=={'src/scene_composition.cpp','src/online_build_id.h'},changed
    exe=ROOT/'build/collection_windows/AlphaAnthology.exe';verify_link(exe)
    native=ROOT/'build/collection_review_native/gold_nonbattle_capture';verify_link(native)
    proof=dict(passed=True,current_cold_fields=21000,matched_before_after_fields=21000,
               original_source_frames_exact=source_frames,original_source_pixels_exact=source_frames*384*224,
               accepted_battle_frames_exact=battle_frames,accepted_battle_pixels_exact=battle_frames*512*224,
               cold_original_mode_fields=1800,cold_original_mode_frames_exact=30,
               game_ram_assistance=False,cpu_state_resume=False,main_and_sound_interpreted='0/0',
               flash_full_width_white_rows=white_rows,original_title_center_unchanged=True,continue_both_edges_match_native_backdrop=True,
               pre_reveal_foreground_pixels=pre_reveal_foreground_pixels,game_over_both_margins_black=True,
               complete_original_fire_texture_wrap=True,complete_fire_foreground_footer=True,
               original_object_periods=periods,fire_animation_phases=fire_phases,panorama_end_art_present=True,battle_renderer_body_unchanged=True,
               protected_source_changes=changed,cases=cases,input_scripts={str(p.relative_to(ROOT)):sha(p)for p in [ROOT/'tests/gold_nonbattle_attract_inputs.txt',ROOT/'tests/gold_nonbattle_one_player_inputs.txt',ROOT/'tests/gold_reference_inputs/0.txt']},
               windows_amd64_executable_bytes=exe.stat().st_size,windows_sha256=sha(exe),
               native_capture_sha256=sha(native),before_capture_sha256=sha(ROOT/'build/gold153/before-capture'),
               windows_link_receipt_verified=True,windows_runtime_execution=False,windows_fps_claim=False,
               retained_backend='Original CPU tile raster and SDL presentation; not GPU-only',
               original_art_preserved=True,other_titles_implementation_changes=False)
    (out/'Nonbattle_Verification.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps({k:v for k,v in proof.items()if k not in ['flash_full_width_white_rows','protected_source_changes','cases']},indent=2))
if __name__=='__main__':main()
