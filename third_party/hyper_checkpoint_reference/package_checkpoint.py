from pathlib import Path
import hashlib,json,zipfile

R=Path(__file__).resolve().parent
A=R/'native_upper_rebuild/aot'
OUT=R/'deliverables';OUT.mkdir(exist_ok=True)
B=R/'build/hyper_banks'
status=(R/'README_HYPER_PORT.md').read_bytes()
layout=json.loads((B/'layout.json').read_text())

def put(z,path,name):z.write(path,name,compress_type=zipfile.ZIP_DEFLATED,compresslevel=6)
rom=OUT/'hsfa68k_compiled_wip.zip'
with zipfile.ZipFile(rom,'w',allowZip64=True) as z:
    for name in ['root.bin','initial.bin','dispatch.bin','services.bin','bank_files.txt']:
        put(z,B/name,name)
    for bank in layout['banks']:
        put(z,B/bank['file'],bank['file'])
    for i in [313,544,545,546,547,548,549]:
        for suffix in ['raw','dec']:
            p=R.parent/'anthology/hyper_work'/f'X_{i:04}.{suffix}'
            if p.exists():put(z,p,p.name)
    z.writestr('BUILD_STATUS.txt',status)
    put(z,B/'layout.json','layout.json')
with zipfile.ZipFile(rom) as z:assert z.testzip() is None

src=OUT/'Hyper_68K_Source_Checkpoint_01.zip'
with zipfile.ZipFile(src,'w',allowZip64=True) as z:
    for name in ['extract_hyper_audio.py','test_hyper_audio.cpp','test_audio_assets.cpp','AUDIO_VERIFICATION.md',
                 'Start_Hyper_Alpha.bat','Start_Hyper_Alpha_Gamepads.bat',
                 'STARTUP_FIX.md','verify_fbneo_startup.py', 'RUNTIME_OPTIMIZATION.md',
                 'BOSS_SELECTION_FIX.md','profile_hyper_runtime.py','Start_Hyper_Alpha_68000.bat']:
        put(z,R/name,name)
    for name in ['hyper_audio_manifest.json','hyper_audio_trace.log','hyper_audio_gameplay.log',
                 'hyper_audio_m68k.log','audio_assets_test.log','audio_decoder_verification.json',
                 'audio_runtime_parity.json','audio_archive_verification.json','hyper_specials.log','hyper_sound_5a9b48.asm',
                 'test_hyper_audio_m68k.cpp','test_hyper_specials.cpp','windows_audio_imports.txt']:
        put(z,R/'build'/name,'analysis/audio/'+name)
    for name in ['startup_before_fix.log','startup_after_fix.log','startup_missing_archive.log','fbneo_startup_verification.json']:
        put(z,R/'build'/name,'analysis/startup/'+name)
    put(z,R/'build/hyper_runtime_comparison.json','analysis/runtime/hyper_runtime_comparison.json')
    put(z,R/'build/hyper_select_probe.cpp','analysis/selection/hyper_select_probe.cpp')
    put(z,R/'build/boss_selection_verification.json','analysis/selection/boss_selection_verification.json')
    put(z,R/'build/palette_fix_verification.json','analysis/selection/palette_fix_verification.json')
    put(z,R/'build/hyper_palette_probe.cpp','analysis/selection/hyper_palette_probe.cpp')
    put(z,R.parent/'build/palette_v5_p1.png','analysis/selection/palette_p1_fixed.png')
    put(z,R.parent/'build/palette_v5_p2.png','analysis/selection/palette_p2_fixed.png')
    for label in ['baseline','host_only','optimized','baseline_final','final_host','final_68000']:
        for name in ['summary.json','hyper_frames.csv','run.log']:
            put(z,R/'build/runtime_profile'/label/name,'analysis/runtime/'+label+'/'+name)
    for name in ['makefile.sdl2','makefile.burn_rules','src/burner/sdl/main.cpp',
                 'src/burner/sdl/drv.cpp','src/burner/sdl/bzip.cpp',
                 'src/cpu/m68000_intf.cpp']:
        put(z,R/'fbneo'/name,'fbneo/'+name)
    for p in sorted((R/'licenses').glob('*.txt')):
        put(z,p,'licenses/'+p.name)
    for p in [R/'README_HYPER_PORT.md',R/'README_WINDOWS.md',R/'test_hyper_probe.cpp',R/'test_hyper_boot.cpp',R/'build_hyper_objects.py',R/'build_hyper_shared.py',
              R/'link_hyper_banks.py',R/'build_hyper_host_archive.py',R/'build_hyper_host_linux.py',
              R/'make_hyper_rom.py',R/'stage_hyper_frontend.py',R/'package_windows.py',R/'package_checkpoint.py']:
        put(z,p,p.relative_to(R).as_posix())
    for name in ['compile_hyper.py','audit_hyper_dependencies.py',
                 'compile_hyper_dependencies.py','integer_emitter.py',
                 'lowered_emitter.py','shared_emitter.py','upper_machine.hpp',
                 'host_machine.hpp','hyper_host_table.cpp']:
        put(z,A/name,'aot/'+name)
    put(z,A/'host_support/fast_dispatch.hpp','aot/host_support/fast_dispatch.hpp')
    for name in ['translation.json','shared_translation.json']:
        put(z,A/'hyper_generated'/name,'aot/hyper_generated/'+name)
    for p in sorted((A/'hyper_generated').glob('upper_*.cpp')):
        put(z,p,'aot/hyper_generated/'+p.name)
    for p in [A/'hyper_dependency_audit.json',R/'build/objects_manifest.json',B/'layout.json']:
        put(z,p,p.name)
    put(z,R/'build/entry_candidates.json','analysis/entry_candidates.json')
    put(z,R/'build/boot_probe.log','analysis/boot_probe.log')
    if (R/'build/m68k_boot_probe.log').exists():put(z,R/'build/m68k_boot_probe.log','analysis/m68k_boot_probe.log')
    put(z,R/'build/test_hyper_m68k_boot.cpp','analysis/test_hyper_m68k_boot.cpp')
    put(z,R/'build/game_platform_68k.hpp','analysis/game_platform_68k.hpp')
    put(z,B/'bank_files.txt','analysis/bank_files.txt')
    put(z,R/'build/hyper_frame_5100.png','analysis/hyper_match_5100.png')
    for p in sorted((R/'windows_hyper_port').glob('*')):
        if p.is_file():put(z,p,'windows_port/'+p.name)
    put(z,R/'windows_hyper_port/platform/native_video.hpp','windows_port/platform/native_video.hpp')
    put(z,R.parent/'anthology/hyper_work/X_0544.dec','inputs/X_0544.dec')
    if (R/'build/hyper_host.a').exists():put(z,R/'build/hyper_host.a','windows/hyper_host.a')
with zipfile.ZipFile(src) as z:assert z.testzip() is None
for p in [rom,src]:
    print(p.name,p.stat().st_size,hashlib.file_digest(p.open('rb'),'sha256').hexdigest(),flush=True)
