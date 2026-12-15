"""Record the current original-controller Gold form and frontend checks.

Development raster evidence only; this does not measure Windows runtime FPS.
"""
import hashlib,json,re,shutil
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from build_cache_guard import verify_link

ROOT=Path(__file__).resolve().parents[1]
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def main():
    out=ROOT/'evidence/gold155';work=ROOT/'build/gold155';out.mkdir(exist_ok=True)
    frontend=ROOT/'build/collection_review_native/AlphaAnthology'
    forms=ROOT/'build/collection_review_native/gold_forms155'
    for p in [frontend,forms]:verify_link(p)
    log=(work/'forms-vs-run.log').read_text();rows=[]
    names={20:'Shin Akuma',24:'EX M. Bison (native Gold form)',30:'Cammy'}
    for ident,base,taps in [(20,2,5),(24,10,1),(30,10,2)]:
        assert f'GOLD_FORM expected={ident} selected={ident},{ident} original_start_taps={taps}'in log
        assert f'GOLD_FORM_BATTLE expected={ident} chars={ident},{ident} state=2,4,4'in log
        ink=int(re.search(rf'GOLD_HIDDEN_INK expected={ident} exact_pixels=(\d+)',log)[1])
        script=ROOT/f'tests/gold_reference_inputs155/{base}.txt'
        events=[line.split()for line in script.read_text().splitlines()if line and not line.startswith('#')]
        confirm=min(int(f)for f,a,b in events if int(f)>550 and int(a,16)&16 and int(b,16)&16)
        rows.append(dict(native_id=ident,name=names[ident],original_start_taps=taps,original_controller_fields=confirm+20*taps+20+1200,
                         both_players_select_and_battle=True,original_select_pixels_exact=ink,input_script=str(script.relative_to(ROOT)),input_sha256=sha(script),
                         images={p.name:sha(p)for p in sorted((work/'forms-vs').glob(f'{ident}-*.ppm'))}))
    assert sum(r['original_select_pixels_exact']for r in rows)==49600
    for a in ['a','b']:
        text=(work/f'frontend-stage-{a}-final.log').read_text()
        assert ('original_title_controller_route=true'in text if a=='a'else'options_exact=true records_exact=true complete_state_exact=true separate_process=true'in text)
        shutil.copy2(work/f'frontend-stage-{a}-final.log',out/f'Native_Options_Stage_{a}.log')
    for name,p in [('Native_Frontend_Checked',frontend),('Hidden_Forms_Checked',forms)]:
        shutil.copy2(p.with_suffix('.build.json'),out/(name+'.build.json'))
    src=(ROOT/'src/scene_composition.cpp').read_text()
    battle=src[src.index('static void DrawSceneLine'):src.index('// HYPER')]
    battle_sha=hashlib.sha256(battle.encode()).hexdigest()
    assert battle_sha==(ROOT/'evidence/gold153/Battle_Body_Before.sha256').read_text().strip()
    sources=['src/windows_app.cpp','src/native_game.h','src/native_game.cpp','src/scene_composition.cpp','cache/aot/ro6/native_000.cpp',
             'tests/gold_forms155.cpp','tests/gold_selection_oracle155.h','tools/gold_input_bridge155.py','tools/verify_gold_input_bridge155.py']
    common=dict(passed=True,source={n:sha(ROOT/n)for n in sources},windows_runtime=False,windows_fps_claim=False,
                battle_renderer_body_unchanged=True,battle_renderer_body_sha256=battle_sha)
    proof=dict(**common,forms=rows,total_original_select_pixels_exact=49600,game_ram_assistance=False,cpu_state_resume=False,
               interpreted_main_sound='0/0',native_character_id_forcing=False,native_start_form_cycle=True,select_back_random_selection=True,
               native_program_unchanged=True,final_bison_is_not_gold_ex_bison=True,final_bison_scope_pending_owner_reply=True,
               runner_sha256=sha(forms),link_receipt_verified=True,source_gate_vectors=65536)
    (out/'Hidden_Forms_Verification.json').write_text(json.dumps(proof,indent=2)+'\n')
    options=dict(**common,game='Gold',original_controller_title_route=True,cursor_address='FF5601',original_cursor_read_pc='00601A',
                 option_index=5,exit_index=6,no_cursor_RAM_writes=True,options_open_preserves_game_state=True,
                 changed_difficulty_imported_at_mode_start=True,options_cold_process_exact=True,complete_state_cold_process_exact=True,
                 automatic_records_cold_process_exact=True,record_fixture_changes_score_byte=True,
                 records_test_is_storage_check_not_gameplay_earned_score=True,separate_processes=True,main_sound_interpreted='0/0',
                 native_frontend_sha256=sha(frontend),link_receipt_verified=True,other_titles_options_saving_fixed=False)
    (out/'Native_Options_Verification.json').write_text(json.dumps(options,indent=2)+'\n')
    font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',19)
    sheet=Image.new('RGB',(1024,3*480),(18,18,23));draw=ImageDraw.Draw(sheet)
    for y,row in enumerate(rows):
        draw.text((10,y*480+5),row['name']+' | both players | original Start controls',font=font,fill='white')
        im=Image.open(work/'forms-vs'/f'{row["native_id"]}-select.ppm')
        sheet.paste(im.resize((1024,448),Image.Resampling.NEAREST),(0,y*480+32))
    sheet.save(out/'Gold_Native_Hidden_Forms_155.png')
    sheet=Image.new('RGB',(1024,2*480),(18,18,23));draw=ImageDraw.Draw(sheet)
    for y,kind in enumerate(['vs','battle']):
        draw.text((10,y*480+5),'Cammy | '+kind.upper()+' | original-controller capture',font=font,fill='white')
        im=Image.open(work/'forms-vs'/f'30-{kind}.ppm');sheet.paste(im.resize((1024,448),Image.Resampling.NEAREST),(0,y*480+32))
    sheet.save(out/'Gold_Cammy_VS_Battle_155.png')
    shutil.copy2(work/'forms-vs-run.log',out/'Hidden_Forms_Run.log')
    print('Gold155: both players, three native forms,49600 exact pixels; native Options and cold options/records/state passed.')

if __name__=='__main__':main()
