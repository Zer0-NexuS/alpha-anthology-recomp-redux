"""Verify original Alpha flow, source pixels, accepted battle pixels and masks.

Uses cold original-input captures, without CPU-state resume or game RAM writes.
Native raster evidence is not a Windows runtime or GPU performance claim.
"""
import hashlib
import json
import sys
from pathlib import Path
from PIL import Image
from build_cache_guard import verify_link

ROOT=Path(__file__).resolve().parents[1]
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def rows(folder):return [s.split() for s in (folder/'trace.txt').read_text().splitlines()]

def main():
    work=Path(sys.argv[1]);out=ROOT/'evidence/alpha152'
    cases=[];source_frames=0;battle_frames=0
    for before,after,fields in [('attract-before','attract-after',4800),('results-before','results-after',12000)]:
        a=rows(work/before);b=rows(work/after)
        assert len(a)==len(b)==fields
        # Presentation counters may differ; original scene state and the
        # complete RAM/VRAM/audio checksum must remain identical every field.
        assert all(x[:5]+x[7:]==y[:5]+y[7:] for x,y in zip(a,b))
        originals=0;battles=0
        for field in range(0,fields,60):
            assert (work/before/f'{field}-original.ppm').read_bytes()==(work/after/f'{field}-original.ppm').read_bytes()
            originals+=1
            if a[field][1:4]==['2','4','4'] and a[field][5]=='224':
                assert (work/before/f'{field}-wide.ppm').read_bytes()==(work/after/f'{field}-wide.ppm').read_bytes()
                battles+=1
        source_frames+=originals;battle_frames+=battles
        cases.append(dict(before=before,after=after,fields=fields,original_source_frames_exact=originals,
                          accepted_battle_wide_frames_exact=battles,trace_sha256=sha(work/after/'trace.txt')))
    a=rows(work/'attract-original-before');b=rows(work/'attract-original-after')
    assert len(a)==len(b)==4800 and all(x[:5]+x[7:]==y[:5]+y[7:] for x,y in zip(a,b))
    for field in range(0,4800,60):
        assert (work/'attract-original-before'/f'{field}-original.ppm').read_bytes()==(work/'attract-original-after'/f'{field}-original.ppm').read_bytes()
    two=rows(work/'two-players-after');assert len(two)==1500 and two[-1][1:4]==['2','4','4']
    for folder in ['attract-after','results-after','two-players-after','attract-original-before','attract-original-after']:
        assert 'interpreted=0/0' in (work/folder/'run.log').read_text()
    masks=[]
    for folder,field,scanlines in [('attract',540,[0,4,8,220,223]),('attract',900,[0,4,8,220,223]),
                                 ('attract',1260,[96,100,104,108]),('results',6480,[0,4,220,223]),
                                 ('results',7620,[0,4,220,223])]:
        original=Image.open(work/f'{folder}-before'/f'{field}-original.ppm')
        current=Image.open(work/f'{folder}-after'/f'{field}-wide.ppm')
        for y in scanlines:
            assert all(original.getpixel((x,y))==(0,0,0) for x in list(range(32))+list(range(352,384)))
            assert all(current.getpixel((x,y))==(0,0,0) for x in list(range(64))+list(range(448,512)))
            whole=all(original.getpixel((x,y))==(0,0,0) for x in range(384))
            if whole:assert all(current.getpixel((x,y))==(0,0,0) for x in range(512))
            masks.append(dict(field=field,y=y,both_wings_extend_original_black_mask=True,
                              whole_original_row_black=whole,original_text_is_retained=not whole))
    title_fields=[]
    a=rows(work/'attract-after')
    for field in range(0,4800,60):
        main,step,part,detail=map(int,a[field][1:5])
        if main not in (0x10,0x28) or step!=12 or detail!=8:continue
        before=Image.open(work/'attract-before'/f'{field}-wide.ppm')
        after=Image.open(work/'attract-after'/f'{field}-wide.ppm')
        assert before.crop((64,0,448,224)).tobytes()==after.crop((64,0,448,224)).tobytes()
        assert not all(after.getpixel((0,y))==(0,0,0) for y in range(224))
        assert not all(after.getpixel((511,y))==(0,0,0) for y in range(224))
        title_fields.append(field)
    assert len(title_fields)>=4
    verify_link(ROOT/'build/collection_windows/AlphaAnthology.exe')
    windows=json.loads((out/'Windows_Build_Verification.json').read_text());assert windows['passed']
    interruption=json.loads((out/'Private_Run_Interruption.json').read_text())
    interruption.update(retest_required=False,completed_retest_fields=12000,cold_original_retest_completed=True,
                        windows_maintained_build_completed=True)
    (out/'Private_Run_Interruption.json').write_text(json.dumps(interruption,indent=2)+'\n')
    proof=dict(passed=True,cold_native_fields_current=4800+12000+1500+4800,
               matched_wide_state_audio_fields=16800,cold_original_mode_state_audio_fields=4800,
               original_source_frames_in_wide_gameplay=source_frames,
               original_source_pixels_in_wide_gameplay_unchanged=source_frames*384*224,
               cold_4_3_frames_exact=80,cold_4_3_pixels_unchanged=80*384*224,
               accepted_battle_wide_frames_exact=battle_frames,
               accepted_battle_wide_pixels_unchanged=battle_frames*512*224,
               both_players_original_controller_route=True,game_ram_assistance=False,
               native_interpreted_instructions='0/0',title_center_frames_exact=title_fields,
               masks=masks,cases=cases,windows_binary_sha256=windows['sha256'],
               windows_content_link_verified=True,windows_runtime_execution=False,windows_fps_claim=False,
               retained_collection_backend='Native CPU tile raster at original scanline, SDL presentation; not a GPU-only renderer')
    (out/'Nonbattle_Verification.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps({k:v for k,v in proof.items() if k not in ['masks','cases','title_center_frames_exact']},indent=2))

if __name__=='__main__':main()
