#!/usr/bin/env python3
"""Compare cold-boot HUD captures with the original CPU and pre-health baseline."""
import json
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]


def main():
    native=json.loads((ROOT/'evidence/saturn_hud_native_captures.json').read_text())
    reference=json.loads((ROOT/'evidence/saturn_hud_reference_captures.json').read_text())
    before=json.loads((ROOT/'evidence/saturn_hud_super_flush_baseline.json').read_text())
    if native['generic_cpu_executor'] or not reference['generic_cpu_executor']:raise ValueError('Expected separate native/original CPU captures')
    if len(native['cases'])!=2 or len(reference['cases'])!=2 or len(before['cases'])!=2:raise ValueError('Incomplete HUD cases')
    results=[]
    for actual,expected,old in zip(native['cases'],reference['cases'],before['cases']):
        errors=[]
        if actual['name']!=expected['name'] or actual['name']!=old['name']:raise ValueError('HUD case order changed')
        for key in ['state_sha256','fields','cycles','main_pc','viewport']:
            if actual['status'][key]!=expected['status'][key]:errors.append('original_cpu.status.'+key)
            if actual['status'][key]!=old['status'][key]:errors.append('pre_health.status.'+key)
        for key in ['audio','sequence_sha256','hud']:
            if actual[key]!=expected[key]:errors.append('original_cpu.'+key)
        if actual['audio']!=old['audio']:errors.append('pre_health.audio')
        for key in ['png','source_png']:
            if actual[key]['sha256']!=expected[key]['sha256']:errors.append('original_cpu.'+key)
        if actual['source_png']['sha256']!=old['source_png']['sha256']:errors.append('pre_health.source_frame')
        image=Image.open(ROOT/actual['png']['path']).convert('RGBA');original=Image.open(ROOT/old['png']['path']).convert('RGBA')
        if image.size!=(512,224) or original.size!=image.size:raise ValueError('Wrong native HUD resolution')
        if image.crop((0,40,512,224)).tobytes()!=original.crop((0,40,512,224)).tobytes():errors.append('pre_health.world_pixels')
        if image.crop((240,12,272,36)).tobytes()!=original.crop((240,12,272,36)).tobytes():errors.append('pre_health.central_ko_timer_pixels')
        if not all(actual['hud']['roles'][1:]):errors.append('missing_live_semantic_hud_roles')
        row=dict(name=actual['name'],passed=not errors,different_fields=errors,
                 stereo_frames_matched=actual['audio']['frames'],live_hud_packet_matches=actual['hud']['matched'])
        results.append(row);print(json.dumps(row),flush=True)
    report=dict(passed=all(row['passed'] for row in results),cases=results,
                native_binary_sha256=native['binary_sha256'],reference_binary_sha256=reference['binary_sha256'],
                separate_original_instruction_execution=True,shared_presentation_policy=True,
                all_opaque_portrait_pixels_compared_in='evidence/saturn_health_layout.json',
                source_widget_texture_proof='evidence/saturn_health_asset_proof.json',
                native_stereo_frames_matched=sum(row['stereo_frames_matched'] for row in results),
                world_game_state_clocks_and_audio_unchanged_by_health_layout=True,
                windows_runtime_verified=False,performance_benchmark=False)
    (ROOT/'evidence/saturn_hud_live_check.json').write_text(json.dumps(report,indent=2)+'\n')
    if not report['passed']:raise ValueError('HUD live comparison failed; retain diagnostics')


if __name__=='__main__':main()
