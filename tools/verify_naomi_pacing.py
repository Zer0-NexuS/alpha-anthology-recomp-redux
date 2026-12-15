#!/usr/bin/env python3
"""Record exact pacing checks and measured CPU-only headroom without GPU claims."""
import hashlib,json,zipfile
from pathlib import Path
from build_naomi_check import ROOT
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    checks=json.loads((ROOT/'evidence/menu12/NAOMI_Frame_Pacing_Checks.json').read_text());assert checks['passed']and checks['exact_software_clock_seconds']==600
    profile=json.loads((ROOT/'evidence/menu12/NAOMI_CPU_Profile.json').read_text());assert profile['graphics_disabled']and not profile['playback_acceptance']and profile['fields']==6000
    prior=json.loads((ROOT/'evidence/menu12/NAOMI_Callback_Previous_Replay.json').read_text());assert profile['audio_sha256']==prior['audio_sha256']
    build=json.loads((ROOT/'evidence/naomi_windows_build.json').read_text());assert build['passed']and build['target_hz']==60 and build['application_roles']==4
    assert sha(ROOT/'build/naomi_windows/AlphaNaomi.exe')==build['sha256']
    assert not any(build[k]for k in ['interpreter_fallback','cpu_pixel_rasterizer','cpu_texture_decoder','windows_execution_verified'])
    with zipfile.ZipFile(ROOT.parent/'Alpha_Anthology_Source_Cache_118_Working.zip')as z:
        original={r['path']:r['sha256']for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
    retained=['src/naomi/session.cpp','src/naomi/timing.h','src/naomi/shaders/draw.hlsl','src/naomi/shaders/encode.hlsl','src/naomi/shaders/precompiled.h']
    for p in retained:assert sha(ROOT/p)==original[p]
    changed=['src/naomi/frame_pacing.h','src/naomi_desktop.cpp','src/naomi/d3d11_video.cpp','src/naomi/d3d11_video.h','tests/naomi_frame_pacing.cpp']
    report=dict(passed=True,scope='Implementation, exact clock regression, CPU-only throughput profile, Windows compile/link. Windows GPU runtime remains unverified.',
        target_hz=60,clock_checks=checks,cpu_only_profile=profile,
        display_pacing='Supported 60/120/180/240 Hz VSync interval; otherwise rational 60 Hz monotonic clock',
        overdue_fields='Preserve each game field, advance past missed host slots without catch-up bursts',
        gpu_feedback='Original encoded game-memory feedback is read before display-only GPU commands',
        driver_queue='Request maximum frame latency1 and report actual result; nonfatal if unsupported',
        fps_counter='Measured completed-field rate; never hard-coded or clamped',
        telemetry='Pacing source, actual display rate, missed host slots, GPU submit+feedback and Present mean/max, audio queue',
        original_game_sound_timing_and_shaders_unchanged={p:sha(ROOT/p)for p in retained},
        sources={p:sha(ROOT/p)for p in changed},windows_build_sha256=build['sha256'],windows_gpu_execution=False,
        runtime_stable_60fps_verified=False,
        references=['https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgidevice1-setmaximumframelatency',
            'third_party/RecompHostKit/vendor/windows/include/SDL3/SDL_render.h',
            'third_party/RecompHostKit/vendor/windows/include/SDL3/SDL_timer.h'])
    (ROOT/'evidence/menu12/NAOMI_Pacing_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
