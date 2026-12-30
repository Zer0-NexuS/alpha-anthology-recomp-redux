#!/usr/bin/env python3
"""Incremental strict-native Alpha 3 board bring-up builder."""
import argparse
import concurrent.futures
import hashlib
import json
import re
import shutil
from pathlib import Path
import subprocess
from build_cache_guard import compiler_identity,reusable_object,record_object,record_link,file_records,dependencies

ROOT = Path(__file__).resolve().parents[1]

def verify_restored_generated_cache(receipt):
    configuration = json.loads((ROOT / 'BUILD_INPUTS_RC1_2.json').read_text())
    if hashlib.sha256(receipt.read_bytes()).hexdigest() != configuration['restored_collection_receipt_sha256']:
        raise ValueError('The restored collection receipt differs from the RC 1.2 build inputs')
    inputs = json.loads(receipt.read_text())['inputs']
    prefix = '/Alpha_Anthology/cache/aot/'
    checks = {row['path'].split(prefix, 1)[1]: row['sha256'] for row in inputs if prefix in row['path']}
    if len(checks) != configuration['restored_generated_files']:
        raise ValueError('The restored collection receipt has an incomplete generated inventory')
    cache = (ROOT / 'cache/aot').resolve()
    for name, digest in checks.items():
        path = (cache / name).resolve()
        if not path.is_relative_to(cache) or not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError('Restored generated collection input differs: ' + name)
    print(f'Verified {len(checks)} restored Windows AOT input files', flush=True)
    return {cache / name for name in checks}


def verify_restored_frames(game, revision):
    record = json.loads((ROOT / f'reference/original_{game}_frame_data{revision}.json').read_text())
    frame_data = ROOT / f'cache/menu/native-options/{game}-frames.bin'
    payload = frame_data.read_bytes()
    if len(payload) != record['bytes'] or hashlib.sha256(payload).hexdigest() != record['sha256']:
        raise ValueError('Restored frame data differs: ' + frame_data.name)
    print('Verified restored original frame data: ' + frame_data.name, flush=True)


def prepare_original_color(tool, vectors, receipt):
    if (ROOT / 'cache/tests' / vectors).is_file():
        subprocess.run(['python3', str(ROOT / 'tools' / tool)], check=True)
        return
    # Archived builds can carry the previously generated runtime masks.
    proof = json.loads((ROOT / 'reference' / receipt).read_text())
    if hashlib.sha256((ROOT / 'tools' / tool).read_bytes()).hexdigest() != proof['generator_sha256']:
        raise ValueError('Cached color artwork was made with a different generator: ' + tool)
    outputs = proof['outputs']
    if not outputs:
        raise ValueError('Cached color artwork has no verified output: ' + receipt)
    for row in outputs:
        path = ROOT / 'cache/menu/native-options' / row['name']
        data = path.read_bytes()
        if len(data) != row['bytes'] or hashlib.sha256(data).hexdigest() != row['sha256']:
            raise ValueError('Cached color artwork does not match its receipt: ' + row['name'])
    print('Pinned color artwork verified by content: ' + receipt, flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--generated', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--cpu-objects', type=Path)
    p.add_argument('--sound-generated', type=Path, required=True)
    p.add_argument('--additional-generated',type=Path)
    p.add_argument('--additional-sound',type=Path)
    p.add_argument('--linked-game',nargs=3,action='append',default=[],metavar=('NAME','MAIN','SOUND'))
    p.add_argument('--compiler', default='g++')
    p.add_argument('--frontend-compiler',type=Path,help='Optional lower-memory Clang for the private capture frontend')
    p.add_argument('--zero2alpha-store-trace',action='store_true',help='Private direct-store trace; never used by Windows release builds')
    p.add_argument('--jobs', type=int, default=2)
    p.add_argument('--app', action='store_true')
    p.add_argument('--frontend-only', action='store_true',
                   help='Prepare collection inputs and compile the four main frontend units without linking')
    p.add_argument('--scene-proof', action='store_true')
    p.add_argument('--test-source', type=Path)
    p.add_argument('--vendor', type=Path)
    p.add_argument('--sdl-library', type=Path)
    p.add_argument('--sodium-library', type=Path)
    p.add_argument('--restored-receipt', type=Path,
                   help='Verify the owner cache against its archived Windows link receipt, including native development replays')
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    if a.frontend_only and (not a.app or a.test_source or a.scene_proof):
        p.error('--frontend-only requires --app without a test or scene proof')
    if a.restored_receipt and not a.app:
        p.error('--restored-receipt requires the collection app SDK options')
    restored_sources = verify_restored_generated_cache(a.restored_receipt) if a.restored_receipt else None
    if not restored_sources and a.additional_generated:subprocess.run(['python3',str(ROOT/'tools/generate_upper_native182.py'),'--check'],check=True)
    if not restored_sources and any(name=='hyper'for name,_,_ in a.linked_game):subprocess.run(['python3',str(ROOT/'tools/generate_hyper_native183.py'),'--check'],check=True)
    for name, main, _ in a.linked_game:
        if name == 'hyper_max':
            from hyper_max_stage_entries import verify_native_stage_entries
            verify_native_stage_entries(Path(main))
    mix_receipt=None
    for name, main, sound in a.linked_game:
        if name == 'sfz3mix':
            from prepare_sfz3mix import verify_aot
            mix_receipt=verify_aot(Path(main).resolve(),Path(sound).resolve())
    if not restored_sources and any(name=='gemfighter'for name,_,_ in a.linked_game):
        subprocess.run(['python3',str(ROOT/'tools/generate_gemfighter_native184.py'),'--check'],check=True)
        subprocess.run(['python3',str(ROOT/'tools/generate_gemfighter_sound184.py'),'--check'],check=True)
    base = ROOT/'third_party/cps2recomp'
    names = ['machine/m68k.cpp','machine/machine.cpp','machine/eeprom.cpp',
             'machine/cps1_sound.cpp','machine/sound_board.cpp','machine/soundtrack.cpp',
             'sound/z80.cpp','sound/qsound.cpp','sound/driver.cpp','sound/okim6295.cpp',
             'third_party/ymfm_opm.cpp','video/video.cpp','video/native.cpp','video/native_render.cpp',
             'runtime/recomp.cpp','runtime/recomp_z80.cpp']
    sources = [base/n for n in names] + [ROOT/'src/ro3_resources.cpp', ROOT/'src/hyper_audio.cpp', ROOT/'src/native_opus_stream.cpp', ROOT/'src/native_x_audio.cpp', ROOT/'tests/ro3_board.cpp']
    original_options=[]
    sources += sorted(a.sound_generated.glob('z80_*.cpp'))
    secondary=[]
    if a.additional_generated:
        secondary+=sorted(a.additional_generated.glob('native_*.cpp'))
    if a.additional_sound:
        secondary+=sorted(a.additional_sound.glob('z80_*.cpp'))
    sources+=secondary
    linked_sources={}
    derived_inputs={}
    for name,main,sound in a.linked_game:
        if not re.fullmatch('[a-z][a-z0-9_]*',name) or name=='upper':raise ValueError('Invalid or reserved linked-game name')
        if name in linked_sources:raise ValueError('Duplicate linked-game name')
        units=sorted(Path(main).glob('native_*.cpp'))
        if sound != '-':units+=sorted(Path(sound).glob('z80_*.cpp'))
        if not units:raise ValueError('Missing linked game AOT')
        if a.app and name=='gemfighter':
            if restored_sources and any(unit.resolve() not in restored_sources for unit in units):
                raise ValueError('Unverified Gem Fighter input in the restored cache')
            from prepare_gemfighter_widescreen import prepare
            units=prepare(units,a.work/'gemfighter-widescreen')
        if name=='hyper_max':
            if restored_sources and any(unit.resolve() not in restored_sources for unit in units):
                raise ValueError('Unverified HYPER MAX input in the restored cache')
            from prepare_hyper_max_stage_data import prepare
            units,checked_inputs=prepare(units,a.work/'hyper-max-stage-data')
            derived_inputs.update(checked_inputs)
            from prepare_hyper_max_music import prepare as prepare_music
            units,checked_music_inputs=prepare_music(units,a.work/'hyper-max-music')
            derived_inputs.update(checked_music_inputs)
        linked_sources[name]=units;sources+=units
    if a.app:
        if not all([a.vendor,a.sdl_library,a.sodium_library]): raise ValueError('Provide the SDL3/libsodium SDK and libraries')
        subprocess.run(['python3',str(ROOT/'third_party/RecompHostKit/tools/fingerprint.py')],check=True)
        online=['python3',str(ROOT/'tools/fingerprint_online.py')]
        if mix_receipt:online+=['--mix-aot-receipt',str(mix_receipt)]
        subprocess.run(online,check=True)
        sources.remove(ROOT/'tests/ro3_board.cpp')
        sources += [ROOT/'src/native_game.cpp',ROOT/'src/game_options.cpp',ROOT/'src/game_records.cpp',ROOT/'src/scene_composition.cpp',
                    ROOT/'src/audio_output.cpp',ROOT/'src/presentation_options.cpp',ROOT/'src/sound_preview.cpp',ROOT/'src/menu_music.cpp',ROOT/'src/controller_feedback.cpp',ROOT/'src/startup_movie.cpp',ROOT/'src/windows_app.cpp']
        recipe=json.loads((ROOT/'reference/original_options_gold157.json').read_text())
        for name,digest in recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:
                raise ValueError('Original menu generated source differs: '+name)
        if hashlib.sha256((ROOT/'tools/generate_original_options157.py').read_bytes()).hexdigest()!=recipe['source_generator_sha256']:
            raise ValueError('Regenerate original menu sources after changing the compiler')
        subprocess.run(['python3',str(ROOT/'tools/prepare_original_menu158.py')],check=True)
        prepare_original_color('prepare_original_color164.py', 'gold_color_preview_vectors164.bin', 'original_color164.json')
        alpha2_recipe=json.loads((ROOT/'reference/original_options_alpha2173.json').read_text())
        for name,digest in alpha2_recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError('Original Alpha2 menu generated source differs: '+name)
        if hashlib.sha256((ROOT/'tools/generate_original_alpha2173.py').read_bytes()).hexdigest()!=alpha2_recipe['generator_sha256']:
            raise ValueError('Regenerate original Alpha2 menu sources after changing its compiler')
        prepare_original_color('prepare_original_alpha2_color176.py', 'alpha2_color_preview_vectors176.bin', 'original_alpha2_color176.json')
        zero2_recipe=json.loads((ROOT/'reference/original_options_zero2alpha178.json').read_text())
        for name,digest in zero2_recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError('Original Zero2Alpha menu generated source differs: '+name)
        for name,key in [('generate_original_zero2alpha178.py','generator_sha256'),('audit_zero2alpha_native178.py','audit_source_sha256'),('generate_original_options157.py','compiler_source_sha256')]:
            if hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest()!=zero2_recipe[key]:raise ValueError('Regenerate original Zero2Alpha menu sources after compiler/audit changes')
        prepare_original_color('prepare_original_zero2alpha_color178.py', 'zero2alpha_color_preview_vectors178.bin', 'original_zero2alpha_color178.json')
        alpha_recipe=json.loads((ROOT/'reference/original_options_alpha179.json').read_text())
        for name,digest in alpha_recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError('Original Alpha menu generated source differs: '+name)
        for name,key in [('generate_original_alpha179.py','generator_sha256'),('audit_alpha_native179.py','audit_source_sha256'),('generate_original_options157.py','compiler_source_sha256')]:
            if hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest()!=alpha_recipe[key]:raise ValueError('Regenerate original Alpha menu sources after compiler/audit changes')
        prepare_original_color('prepare_original_alpha_color179.py', 'alpha_color_preview_vectors179.bin', 'original_alpha_color179.json')
        alpha3_recipe=json.loads((ROOT/'reference/original_options_alpha3181.json').read_text())
        for name,digest in alpha3_recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError('Original Alpha3 menu generated source differs: '+name)
        for name,key in [('generate_original_alpha3181.py','generator_sha256'),('audit_alpha3_native181.py','audit_source_sha256'),('generate_original_options157.py','compiler_source_sha256')]:
            if hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest()!=alpha3_recipe[key]:raise ValueError('Regenerate original Alpha3 menu sources after compiler/audit changes')
        if restored_sources:
            verify_restored_frames('alpha3', 181)
        else:
            subprocess.run(['python3',str(ROOT/'tools/prepare_original_alpha3_frames181.py')],check=True)
        prepare_original_color('prepare_original_alpha3_color181.py', 'alpha3_color_preview_vectors181.bin', 'original_alpha3_color181.json')
        upper_recipe=json.loads((ROOT/'reference/original_options_upper182.json').read_text())
        for name,digest in upper_recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError('Original Upper menu generated source differs: '+name)
        for name,key in [('generate_original_upper182.py','generator_sha256'),('audit_upper_native182.py','audit_source_sha256'),('generate_original_options157.py','compiler_source_sha256')]:
            if hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest()!=upper_recipe[key]:raise ValueError('Regenerate original Upper menu after compiler/audit changes')
        if restored_sources:
            verify_restored_frames('upper', 182)
        else:
            subprocess.run(['python3',str(ROOT/'tools/prepare_original_upper_frames182.py')],check=True)
        prepare_original_color('prepare_original_upper_color182.py', 'upper_color_preview_vectors182.bin', 'original_upper_color182.json')
        hyper_recipe=json.loads((ROOT/'reference/original_options_hyper183.json').read_text())
        for name,digest in hyper_recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError('Original Hyper menu generated source differs: '+name)
        for name,key in [('generate_original_hyper183.py','generator_sha256'),('audit_hyper_native183.py','audit_source_sha256'),('generate_original_options157.py','compiler_source_sha256')]:
            if hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest()!=hyper_recipe[key]:raise ValueError('Regenerate original Hyper menu after compiler/audit changes')
        if restored_sources:
            verify_restored_frames('hyper', 183)
        else:
            subprocess.run(['python3',str(ROOT/'tools/prepare_original_hyper_frames183.py')],check=True)
        gem_recipe=json.loads((ROOT/'reference/original_options_gemfighter184.json').read_text())
        for name,digest in gem_recipe['outputs'].items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:raise ValueError('Original Gem Fighter menu generated source differs: '+name)
        for name,key in [('generate_original_gemfighter184.py','generator_sha256'),('audit_gemfighter_native184.py','audit_sha256'),('generate_original_options157.py','shared_emitter_sha256')]:
            if hashlib.sha256((ROOT/'tools'/name).read_bytes()).hexdigest()!=gem_recipe[key]:raise ValueError('Regenerate original Gem Fighter menu after compiler/audit changes')
        prepare_original_color('prepare_original_gemfighter_color184.py', 'gemfighter_color_preview_vectors184.bin', 'original_gemfighter_color184.json')
        original_options=sorted((ROOT/'cache/aot/native_options_gold').glob('*.cpp'))
        original_options+=sorted((ROOT/'cache/aot/native_options_alpha2').glob('*.cpp'))
        original_options+=sorted((ROOT/'cache/aot/native_options_zero2alpha').glob('*.cpp'))
        original_options+=sorted((ROOT/'cache/aot/native_options_alpha').glob('*.cpp'))
        original_options+=sorted((ROOT/'cache/aot/native_options_alpha3').glob('*.cpp'))
        original_options+=sorted((ROOT/'cache/aot/native_options_upper').glob('*.cpp'))
        original_options+=sorted((ROOT/'cache/aot/native_options_hyper').glob('*.cpp'))
        original_options+=sorted((ROOT/'cache/aot/native_options_gemfighter').glob('*.cpp'))
        original_options += [ROOT/'src/native_options'/name for name in
                             ['original_gold_menu.cpp','original_menu_state.cpp','original_alpha2.cpp','original_zero2alpha.cpp','original_alpha.cpp','original_alpha3.cpp','original_upper.cpp','original_hyper.cpp','original_gemfighter.cpp','original_app_state.cpp','original_menu_video.cpp','original_menu_audio.cpp','original_save.cpp','original_controls.cpp','original_display.cpp','original_display_video.cpp','original_color_video.cpp']]
        sources += original_options
        sources += [ROOT/'third_party/RecompHostKit/src'/n for n in ['menu.cpp','overlay_sdl.cpp','input.cpp','game.cpp','crypto.cpp','messages.cpp','rollback.cpp','udp.cpp','json.cpp','service.cpp','session.cpp']]
        if a.scene_proof or a.test_source:
            sources = [s for s in sources if s.name not in {'windows_app.cpp','menu.cpp','overlay_sdl.cpp','input.cpp'}]
            sources += [a.test_source.resolve() if a.test_source else ROOT/'tests/scene_composition.cpp']
    elif a.scene_proof: raise ValueError('Frontend tests require --app SDK options')
    elif a.test_source:
        sources.remove(ROOT/'tests/ro3_board.cpp')
        sources.append(a.test_source.resolve())
    # Reuse the pinned graphics-map function without the unrelated archive loader
    # and its zlib dependency. This also keeps the Windows core build minimal.
    romset = (base/'machine/romset.cpp').read_text(encoding='utf-8')
    body = romset.split('bool MakeGfxTable(',1)[1].split('bool ParseGfxMap(',1)[0]
    text = ('// SPDX-License-Identifier: GPL-3.0-only\n// Copyright (C) 2026 Tommy McLeroy.\n'
            '// Extracted unchanged from the pinned machine/romset.cpp by the build tool.\n'
            '#include "romset.h"\nnamespace cps2recomp {\nbool MakeGfxTable('+body+'\n}\n')
    gfx_source = a.work/'board_gfx_table.cpp'
    if not gfx_source.exists() or gfx_source.read_text(encoding='utf-8') != text:
        gfx_source.write_text(text,encoding='utf-8')
    sources.append(gfx_source)
    generated = sorted(a.generated.glob('native_*.cpp'))
    if not generated: raise ValueError('No native generated code')
    if restored_sources:
        for source in sources + generated:
            location = source.resolve()
            if location.is_relative_to((ROOT/'cache/aot').resolve()) and location not in restored_sources:
                raise ValueError('Unverified compilation input in the restored cache: ' + str(source))
    flags = ['-std=c++20','-O1','-g0','-ffunction-sections','-fdata-sections','-DCPS2RECOMP_STRICT_NATIVE',
             '-I'+str(base/'runtime'),'-I'+str(base/'machine'),'-I'+str(base/'recomp-common'),'-I'+str(a.generated),'-I'+str(a.sound_generated)]
    windows = 'mingw' in a.compiler
    if windows and a.zero2alpha_store_trace:raise ValueError('Private store tracing cannot be linked into a Windows player')
    if windows: flags += ['-static','-D_WIN32_WINNT=0x0A00']
    if a.app: flags += ['-DSODIUM_STATIC','-I'+str(a.vendor/'include'),'-I'+str(ROOT/'third_party/RecompHostKit/include'),
                        '-I'+str(ROOT/'src'),'-I'+str(ROOT/'licenses/A3MX/Native_Layout_Source')]
    if a.additional_generated:flags+=['-DALPHA_COLLECTION_UPPER']
    for name in linked_sources:
        if name not in {'alpha2','zero2alpha','gemfighter','sfz3mix'}:flags+=['-DALPHA_COLLECTION_'+name.upper()]
    # Dependencies come from the compiler, so changing a transitive header invalidates its object.
    compiler = compiler_identity(a.compiler)
    if a.frontend_compiler and windows:raise ValueError('The private frontend compiler is not a Windows player option')
    def compile_one(source):
        # A newly linked board's selection guard belongs only to NativeGame.
        # Keep the already validated shared CPU/video objects reusable.
        source_flags=flags+(['-DALPHA_COLLECTION_'+name.upper() for name in linked_sources if name in {'alpha2','zero2alpha','gemfighter'}] if source.name=='native_game.cpp' else [])
        if mix_receipt and source.name in {'native_game.cpp','windows_app.cpp'}:source_flags+=['-DALPHA_COLLECTION_SFZ3MIX']
        if source in original_options or (a.test_source and source==a.test_source.resolve()):
            source_flags+=['-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/aot/native_options_gold')]
        if source.parent==ROOT/'cache/aot/native_options_alpha2' or source.name=='original_alpha2.cpp':
            source_flags+=['-I'+str(ROOT/'cache/aot/native_options_alpha2')]
        if source.parent==ROOT/'cache/aot/native_options_zero2alpha' or source.name=='original_zero2alpha.cpp':
            source_flags+=['-I'+str(ROOT/'cache/aot/native_options_zero2alpha')]
        if source.parent==ROOT/'cache/aot/native_options_alpha' or source.name=='original_alpha.cpp':
            source_flags+=['-I'+str(ROOT/'cache/aot/native_options_alpha')]
        if source.parent==ROOT/'cache/aot/native_options_alpha3' or source.name=='original_alpha3.cpp':
            source_flags+=['-I'+str(ROOT/'cache/aot/native_options_alpha3')]
        if source.parent==ROOT/'cache/aot/native_options_gemfighter' or source.name=='original_gemfighter.cpp':
            source_flags+=['-I'+str(ROOT/'cache/aot/native_options_gemfighter')]
        # The capture-only frontend is a large translation unit. Keep its
        # diagnostics within the executor's compiler memory limit; Windows
        # player compilation retains the maintained optimization flags.
        if source.parent==ROOT/'cache/aot/native_options_upper' or source.name=='original_upper.cpp':
            source_flags+=['-I'+str(ROOT/'cache/aot/native_options_upper')]
        if source.parent==ROOT/'cache/aot/native_options_hyper' or source.name=='original_hyper.cpp':
            source_flags+=['-I'+str(ROOT/'cache/aot/native_options_hyper')]
        if not windows and source.name=='windows_app.cpp':source_flags+=['-O0']
        source_compiler=a.compiler
        source_identity=compiler
        alternate_compiler=bool(a.frontend_compiler and (source.name in {'windows_app.cpp','machine.cpp','native_game.cpp'} or (a.test_source and source==a.test_source.resolve())))
        if alternate_compiler:
            source_compiler=str(a.frontend_compiler)
            source_flags+=['--target=x86_64-linux-gnu','-stdlib=libstdc++','--gcc-toolchain=/usr']
            source_identity=compiler_identity(source_compiler)
        stem = 'test_'+source.stem if a.test_source and source==a.test_source.resolve() else ('scene_proof_main' if source == ROOT/'tests/scene_composition.cpp' else source.stem)
        if source in secondary:stem='upper_'+stem
        for name,units in linked_sources.items():
            if source in units:stem=name+'_'+stem
        if a.zero2alpha_store_trace and source in linked_sources.get('zero2alpha',[]):
            source_flags += ['-include',str(ROOT/'tests/zero2alpha_store_trace.h')]
            stem='trace_'+stem
        obj = a.work/(stem+'.o'); dep = obj.with_suffix('.d'); stamp = obj.with_suffix('.sha256')
        def signature():
            inputs = {source,*derived_inputs.get(source,[])}
            if dep.exists():
                inputs.update(Path(s) for s in dep.read_text().replace('\\\n',' ').split(':',1)[-1].split())
            h = hashlib.sha256(source_identity+repr(source_flags).encode())
            for path in sorted(inputs): h.update(str(path).encode()); h.update(path.read_bytes())
            return h.hexdigest()
        sig = signature()
        compiler_path=Path(shutil.which(source_compiler) or source_compiler).resolve(strict=True)
        compiler_recorded=(not alternate_compiler or
            (obj.with_suffix('.build.json').exists() and any(r['path']==str(compiler_path)
             for r in json.loads(obj.with_suffix('.build.json').read_text())['inputs'])))
        if not obj.exists() or not stamp.exists() or stamp.read_text() != sig or not reusable_object(obj,sig) or not compiler_recorded:
            before=file_records([*dependencies(source,dep if dep.exists()else None),compiler_path,*derived_inputs.get(source,[])])
            subprocess.run([source_compiler,*source_flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True)
            sig=signature();record_object(obj,sig,source,dep,before,extra_inputs=[compiler_path,*derived_inputs.get(source,[])]);stamp.write_text(sig)
        return obj
    if a.cpu_objects and a.cpu_objects.resolve()!=a.work.resolve():
        raise ValueError('Use one incremental work directory so compiler dependencies validate every CPU object')
    # Generated units use the same compiler/flag/transitive dependency checks
    # as every other source. Never bypass those checks after a CPU ABI change.
    sources = generated + sources; objects = []
    if a.frontend_only:
        print(f'Prepared {len(sources)} collection units. Checking the frontend only.',flush=True)
        sources = [ROOT/'src'/name for name in ('windows_app.cpp','native_game.cpp','scene_composition.cpp','startup_movie.cpp')]
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for index,obj in enumerate(pool.map(compile_one,sources),1):
            objects.append(obj)
            if index%32==0 or index==len(sources):
                print(f'Collection objects {index}/{len(sources)}',flush=True)
    if a.frontend_only:
        print('Frontend compiled. No executable linked.',flush=True)
        return
    name = 'AlphaAnthology' if a.app else 'ro3_board_check'
    if a.scene_proof: name = 'scene_proof'
    if a.test_source: name = a.test_source.stem
    target = a.work/(name+('.exe' if windows else ''))
    link_flags = ['-Wl,--gc-sections'] + (['-static','-Wl,--no-insert-timestamp'] if windows else [])
    if a.app: link_flags += [str(a.sdl_library),str(a.sodium_library)]
    if a.app and not windows: link_flags += ['-Wl,-rpath,'+str(a.sdl_library.parent),'-Wl,-rpath-link,'+str(a.sdl_library.parent)]
    if windows and a.app: link_flags += ['-mwindows','-lws2_32','-liphlpapi','-lwinhttp','-lbcrypt','-ladvapi32','-lmfuuid','-lole32','-loleaut32','-lgdi32']
    link_command=[a.compiler,*map(str,objects),*link_flags,'-o',str(target)]
    # record_link performs the single link under complete before/after checks.
    library_inputs=[a.sdl_library,a.sodium_library]if a.app else []
    if mix_receipt:
        from prepare_sfz3mix import verify_aot
        verify_aot(mix_receipt.parent/'main',mix_receipt.parent/'sound')
        library_inputs.append(mix_receipt)
    record_link(target,a.compiler,link_command,objects,library_inputs)
    print(target)

if __name__ == '__main__': main()
