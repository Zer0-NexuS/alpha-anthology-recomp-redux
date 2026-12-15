#!/usr/bin/env python3
"""Incremental native NAOMI bring-up tools. Diagnostic executables are not release games."""
import argparse
import concurrent.futures
import functools
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
DREAM = ROOT / 'third_party/dream-recomp'
RUNTIME = DREAM / 'runtime'
TRANSLATOR = DREAM / 'translator'

def native_export_sources(include_literals=True):
    """One checked export list for the player and production-session tools."""
    sources=[]
    names=['naomi_exports','naomi_tail_exports']
    if include_literals:names.append('naomi_literal_exports')
    original=None
    for name in names:
        module=json.loads((ROOT/'cache/aot'/name/'module.json').read_text())
        if original is None:original=module['original_sha256']
        if module['original_sha256']!=original or module['instruction_sweep'] or module['runtime_decoder']:
            raise ValueError('Invalid original NAOMI export provenance: '+name)
        for row in module['generated']:
            path=ROOT/row['path']
            if hashlib.sha256(path.read_bytes()).hexdigest()!=row['sha256']:
                raise ValueError('Original NAOMI export source changed: '+str(path))
            sources.append(path)
    if len(sources)!=len(set(sources)):raise ValueError('Duplicate NAOMI export source')
    return sources

def runtime_sources():
    return [RUNTIME/'src'/m for m in [
        'sh4/abi_bare.cpp','sh4/fsca.cpp','fenv.cpp','mem/dc_memory.cpp','system.cpp',
        'sched/scheduler.cpp','sh4/intc.cpp','sh4/tmu.cpp','holly/intc.cpp','sh4/dmac.cpp',
        'holly/sysblock.cpp','holly/g2dma.cpp','pvr/core.cpp','pvr/spg.cpp','maple/maple.cpp']]


def run(command, log):
    result = subprocess.run([str(s) for s in command], cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log.parent.mkdir(parents=True, exist_ok=True)
    log.write_bytes(result.stdout)
    if result.returncode:
        raise RuntimeError(f'Command failed ({result.returncode}); see {log}')


def objects(compiler, sources, include, output, flags, jobs=2):
    # Compiler-generated dependency files invalidate actual consumers only.
    # Adding a device header must not recompile unrelated 160k-line game AOT.
    output.mkdir(parents=True, exist_ok=True)
    resolved=Path(shutil.which(compiler) or compiler).resolve()
    @functools.lru_cache(maxsize=None)
    def digest(name):
        with Path(name).open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
    compiler_hash=digest(str(resolved))
    def compile_one(source):
        command = [compiler, '-std=c++20', '-O1', '-frounding-math', '-ffp-contract=off', *flags,
                   *('-I' + str(i) for i in include)]
        identity=hashlib.sha256((str(source.resolve())+repr(command)+compiler_hash).encode()).hexdigest()
        index=output/('deps-'+identity[:24]+'.json')
        def signature(dependencies):
            return hashlib.sha256(json.dumps([(s,digest(s)) for s in dependencies]).encode()).hexdigest()
        if index.is_file():
            row=json.loads(index.read_text());obj=output/row['object']
            if all(Path(s).is_file() for s in row['dependencies']) and signature(row['dependencies'])==row['signature']:
                if obj.is_file() and digest(str(obj))==row['object_sha256']:return obj
        pending=output/('pending-'+identity[:24]+'.o');dep=pending.with_suffix('.d')
        run([*command,'-MD','-MF',dep,'-MT','dependency_target','-c',source,'-o',pending],
            output/(source.stem+'-'+identity[:16]+'.log'))
        body=dep.read_text().replace('\\\n',' ').split(':',1)[1]
        dependencies=sorted({str(Path(s).resolve()) for s in shlex.split(body)})
        dependency_signature=signature(dependencies)
        key=hashlib.sha256((identity+dependency_signature).encode()).hexdigest()
        obj=output/(source.stem+'-'+key[:16]+'.o');pending.replace(obj)
        row=dict(object=obj.name,object_sha256=digest(str(obj)),signature=dependency_signature,dependencies=dependencies,
                 compiler_sha256=compiler_hash,command=command,source=str(source))
        temporary=index.with_suffix('.pending.json');temporary.write_text(json.dumps(row,indent=2)+'\n')
        temporary.replace(index);dep.unlink()
        return obj
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1,min(jobs,4))) as executor:
        return list(executor.map(compile_one, sources))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work', type=Path, default=ROOT / 'build/naomi')
    p.add_argument('--mode', choices=['memory', 'port', 'dma-masks', 'g2', 'pvr-dma', 'pvr-context', 'g1', 'cart', 'aica', 'rtc', 'jvs', 'boot', 'reference'], default='boot')
    p.add_argument('--compiler', default='g++')
    p.add_argument('--no-run', action='store_true')
    p.add_argument('--service-trace',action='store_true',help='Observe original compiled BIOS-service contracts in the private diagnostic')
    p.add_argument('--native-services',action='store_true',help='Cold boot through the native service ABI with every BIOS access prohibited')
    p.add_argument('--snapshot-prefix', type=Path)
    p.add_argument('--sound-entry', type=Path, help='Exact original AICA entry fixture for game diagnostics')
    p.add_argument('--graphics',action='store_true',help='Attach the native headless Vulkan renderer')
    p.add_argument('--graphics-root',type=Path,default=Path('/tmp/alpha-naomi-graphics/sysroot'))
    args = p.parse_args()
    if args.graphics and args.mode not in ('boot','reference'):p.error('--graphics requires a game diagnostic')
    if args.service_trace and args.mode!='boot':p.error('--service-trace requires the original-service native diagnostic')
    if args.native_services and (args.mode!='boot'or args.service_trace):p.error('--native-services requires uninstrumented native boot mode')
    if args.mode in ('boot','reference'):
        if args.sound_entry is None:p.error('game diagnostics require --sound-entry from the retained original capture')
        handoff=json.loads((ROOT/'evidence/naomi_aica_handoff.json').read_text())
        expected=handoff['captures']['entry.aica']['sha256']
        if hashlib.sha256(args.sound_entry.read_bytes()).hexdigest()!=expected:
            raise ValueError('AICA fixture differs from the verified original BIOS handoff')
    work = args.work.resolve(); work.mkdir(parents=True, exist_ok=True)
    includes = [RUNTIME / 'include', ROOT/'src/naomi']
    if args.mode == 'memory':
        sources = [RUNTIME / 'tests/test_main.cpp', RUNTIME / 'tests/test_memory.cpp',
                   ROOT / 'tests/naomi_memory.cpp', RUNTIME / 'src/mem/dc_memory.cpp']
        includes.append(DREAM / 'third_party/doctest')
    elif args.mode=='port':
        sources=[RUNTIME/'tests/test_main.cpp',ROOT/'tests/naomi_scif_port.cpp']
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='rtc':
        sources=[RUNTIME/'tests/test_main.cpp',ROOT/'tests/naomi_rtc.cpp',RUNTIME/'src/sched/scheduler.cpp']
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='jvs':
        sources=[RUNTIME/'tests/test_main.cpp',RUNTIME/'tests/test_maple.cpp',ROOT/'tests/naomi_jvs.cpp',*runtime_sources()]
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='dma-masks':
        sources=[RUNTIME/'tests/test_main.cpp',ROOT/'tests/naomi_dma_masks.cpp']
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='g2':
        sources=[RUNTIME/'tests/test_main.cpp',RUNTIME/'tests/test_g2dma.cpp',
                 ROOT/'tests/naomi_g2.cpp',*runtime_sources()]
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='pvr-dma':
        sources=[RUNTIME/'tests/test_main.cpp',ROOT/'tests/naomi_pvr_dma.cpp',*runtime_sources()]
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='pvr-context':
        sources=[RUNTIME/'tests/test_main.cpp',RUNTIME/'tests/test_pvr.cpp',
                 ROOT/'tests/naomi_pvr_context.cpp',ROOT/'tests/naomi_framebuffer.cpp',*runtime_sources(),
                 DREAM/'render/tests/test_background.cpp',DREAM/'render/src/background.cpp',
                 DREAM/'render/tests/test_framebuffer.cpp',DREAM/'render/src/framebuffer.cpp',
                 DREAM/'render/src/display_list.cpp']
        includes.append(DREAM/'third_party/doctest')
        includes.append(DREAM/'render/include')
    elif args.mode=='g1':
        sources=[RUNTIME/'tests/test_main.cpp',ROOT/'tests/naomi_g1.cpp',*runtime_sources()]
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='cart':
        sources=[RUNTIME/'tests/test_main.cpp',ROOT/'tests/naomi_cart_ports.cpp',*runtime_sources()]
        includes.append(DREAM/'third_party/doctest')
    elif args.mode=='aica':
        sources=[RUNTIME/'tests/test_main.cpp',RUNTIME/'tests/test_arm7.cpp',
                 RUNTIME/'tests/test_mixer.cpp',ROOT/'tests/naomi_aica.cpp',*runtime_sources(),
                 *[RUNTIME/'src/aica'/s for s in ['aica.cpp','arm7.cpp','mixer.cpp']]]
        includes.append(DREAM/'third_party/doctest')
    else:
        tool_sources = ['main.cpp', 'version.cpp', 'sh4/decoder.cpp', 'emit/emit.cpp',
                        'analysis/discover.cpp', 'analysis/switch.cpp', 'analysis/constprop.cpp',
                        'config/game_config.cpp', 'config/symbols.cpp']
        tool_objects = objects('g++', [TRANSLATOR / 'src' / s for s in tool_sources],
                               [TRANSLATOR / 'include', DREAM / 'third_party/tomlplusplus'],
                               work / 'translator_objects', ['-DTOML_EXCEPTIONS=0'])
        translator = work / 'dream-translate'
        run(['g++', *tool_objects, '-o', translator], work / 'translator_link.log')
        run([sys.executable, ROOT / 'tools/prepare_naomi_upper.py'], work / 'input_validation.log')
        run([sys.executable, ROOT / 'tools/prepare_naomi_firmware.py'], work / 'firmware_validation.log')
        run([sys.executable, ROOT / 'tools/prepare_naomi_boot_environment.py'], work / 'boot_environment_validation.log')
        image = ROOT / 'cache/naomi/upper/game_0_8c021000.bin'
        cache = ROOT / 'cache/aot/naomi'; cache.mkdir(parents=True, exist_ok=True)
        seed_file = ROOT / 'cache/naomi/upper/extra_entries.txt'
        seeds = [0x8c021000]
        if seed_file.exists():
            seeds += [int(s.split('#')[0].strip(), 0) for s in seed_file.read_text().splitlines() if s.split('#')[0].strip()]
        if any(s&1 or not 0x8c021000<=s<0x8c421000 for s in seeds):
            raise ValueError('Game entries must be aligned original-code targets inside the loaded image')
        signature = hashlib.sha256(image.read_bytes() + repr(seeds).encode() + translator.read_bytes()).hexdigest()
        state = cache / 'codegen.json'
        if not state.exists() or json.loads(state.read_text())['signature'] != signature:
            run([translator, 'discover', '--image', image, '--base', '0x8c021000', '--no-sweep', '--no-pointers',
                 *[a for seed in seeds for a in ['--entry', hex(seed)]], '--out', cache / 'functions.json'], cache / 'discovery.log')
            run([translator, 'emit', '--image', image, '--base', '0x8c021000', '--functions', cache / 'functions.json',
                 '--no-fold', '--out', cache / 'upper.cpp', '--header', cache / 'upper.h'], cache / 'emission.log')
            state.write_text(json.dumps({'signature': signature, 'seeds': seeds, 'literal_folding': False,
                                         'interpreter_fallback': False}, indent=2) + '\n')
        sources = [ROOT / 'tests/naomi_upper_boot.cpp', cache / 'upper.cpp',*runtime_sources()]
        if args.mode=='boot':
            firmware_image=ROOT/'cache/naomi/firmware/services.bin'
            firmware=ROOT/'cache/aot/naomi_firmware';firmware.mkdir(parents=True,exist_ok=True)
            # The pinned firmware's explicit 14-entry service table is its ABI,
            # not a guessed pointer sweep. Compile its exports together so the
            # game can use them through the original single table lookup.
            table=struct.unpack_from('<16I',firmware_image.read_bytes())
            if any(not x for x in table[:14]) or any(table[14:]):raise ValueError('Original firmware export table differs')
            entries=list(table[:14])
            entry_file=ROOT/'cache/naomi/firmware/extra_entries.txt'
            if entry_file.exists():
                entries += [int(s.split('#')[0].strip(),0) for s in entry_file.read_text().splitlines() if s.split('#')[0].strip()]
            entries=sorted(set(entries))
            if any(x&1 or not 0x0c018000<=x<0x0c01f000 for x in entries):
                raise ValueError('Firmware entries must be observed aligned targets inside the original copy')
            signature=hashlib.sha256(firmware_image.read_bytes()+repr(entries).encode()+translator.read_bytes()).hexdigest()
            state=firmware/'codegen.json'
            if not state.exists() or json.loads(state.read_text())['signature']!=signature:
                run([translator,'discover','--image',firmware_image,'--base','0x0c018000','--no-sweep','--no-pointers',
                     *[x for entry in entries for x in ['--entry',hex(entry)]],'--out',firmware/'functions.json'],firmware/'discovery.log')
                run([translator,'emit','--image',firmware_image,'--base','0x0c018000','--functions',firmware/'functions.json',
                     '--no-fold','--out',firmware/'firmware.cpp','--header',firmware/'firmware.h'],firmware/'emission.log')
                state.write_text(json.dumps(dict(signature=signature,seeds=entries,literal_folding=False,interpreter_fallback=False),indent=2)+'\n')
            if args.service_trace:
                from instrument_naomi_services import generate as instrument_services
                sources.append(instrument_services(firmware/'firmware.cpp',work/'service_trace/firmware_trace.cpp'))
            else:sources.append(firmware/'firmware.cpp')
            vector_image=ROOT/'cache/naomi/upper/vectors_8c00f400.bin'
            vector_record=json.loads((ROOT/'evidence/naomi_copied_vectors.json').read_text())
            vector_bytes=vector_image.read_bytes()
            if hashlib.sha256(vector_bytes).hexdigest()!=vector_record['sha256']:
                raise ValueError('Observed copied IRQ vector image differs')
            vectors=ROOT/'cache/aot/naomi_vectors';vectors.mkdir(parents=True,exist_ok=True)
            signature=hashlib.sha256(vector_bytes+translator.read_bytes()+b'0x8c00fa00 0x8c00f400 no-fold').hexdigest()
            state=vectors/'codegen.json'
            if not state.exists() or json.loads(state.read_text())['signature']!=signature:
                run([translator,'discover','--image',vector_image,'--base','0x8c00f400','--no-sweep','--no-pointers',
                     '--entry','0x8c00fa00','--entry','0x8c00f400','--out',vectors/'functions.json'],vectors/'discovery.log')
                run([translator,'emit','--image',vector_image,'--base','0x8c00f400','--functions',vectors/'functions.json',
                     '--no-fold','--out',vectors/'vectors.cpp','--header',vectors/'vectors.h'],vectors/'emission.log')
                state.write_text(json.dumps(dict(signature=signature,literal_folding=False,interpreter_fallback=False),indent=2)+'\n')
            sources.append(vectors/'vectors.cpp')
            aux_image=ROOT/'cache/naomi/upper/game_1_8dd80000.bin'
            aux_record=json.loads((ROOT/'evidence/naomi_aux_entry.json').read_text())
            aux_bytes=aux_image.read_bytes()
            if hashlib.sha256(aux_bytes).hexdigest()!=aux_record['sha256']:
                raise ValueError('Original auxiliary code image differs')
            aux=ROOT/'cache/aot/naomi_aux';aux.mkdir(parents=True,exist_ok=True)
            aux_entries={0x8dd80354}
            aux_entry_file=ROOT/'cache/naomi/upper/extra_entries_aux.txt'
            if aux_entry_file.exists():
                aux_entries.update(int(s.split('#')[0].strip(),0) for s in aux_entry_file.read_text().splitlines() if s.split('#')[0].strip())
            aux_entries=sorted(aux_entries)
            if any(x&1 or not 0x8dd80000<=x<0x8dd82000 for x in aux_entries):raise ValueError('Invalid auxiliary entry')
            signature=hashlib.sha256(aux_bytes+translator.read_bytes()+repr(aux_entries).encode()+b'no-fold').hexdigest()
            state=aux/'codegen.json'
            if not state.exists() or json.loads(state.read_text())['signature']!=signature:
                run([translator,'discover','--image',aux_image,'--base','0x8dd80000','--no-sweep','--no-pointers',
                     *[x for entry in aux_entries for x in ['--entry',hex(entry)]],'--out',aux/'functions.json'],aux/'discovery.log')
                run([translator,'emit','--image',aux_image,'--base','0x8dd80000','--functions',aux/'functions.json',
                     '--no-fold','--out',aux/'aux.cpp','--header',aux/'aux.h'],aux/'emission.log')
                state.write_text(json.dumps(dict(signature=signature,literal_folding=False,interpreter_fallback=False),indent=2)+'\n')
            sources.append(aux/'aux.cpp')
        sources += [RUNTIME/'src/aica'/s for s in ['aica.cpp','mixer.cpp']]
        if args.mode=='boot':
            from emit_naomi_sound_adapter import generate
            sound_aot=generate()
            sources.append(sound_aot/'sound_drivers.cpp')
    flags = []
    if args.native_services:
        from generate_naomi_native_services import generate as generate_native_services
        native_main,native_services=generate_native_services(ROOT/'cache/aot/naomi_native_services')
        sources.remove(cache/'upper.cpp');sources.remove(firmware/'firmware.cpp')
        sources.extend([native_main,native_services])
        flags.append('-DALPHA_NAOMI_NATIVE_SERVICES=1')
    if args.mode == 'reference':
        sources.remove(cache / 'upper.cpp')
        sources += [RUNTIME / 'src/devinterp/interpreter.cpp', TRANSLATOR / 'src/sh4/decoder.cpp']
        includes.append(TRANSLATOR / 'include')
        flags.append('-DALPHA_NAOMI_REFERENCE=1')
    graphics_objects=[]
    if args.graphics:
        from render_naomi_capture import graphics_inputs
        render_sources,render_includes=graphics_inputs(args.graphics_root,work/'graphics')
        harness=ROOT/'tests/naomi_upper_boot.cpp';sources.remove(harness)
        graphics_objects+=objects(args.compiler,[harness],[*includes,*render_includes],work/'objects',
                                  [*flags,'-DALPHA_NAOMI_GRAPHICS=1'])
        graphics_objects+=objects(args.compiler,[ROOT/'src/naomi/frame_renderer.cpp',*render_sources],
                                  [*render_includes,ROOT/'src/naomi'],work/'graphics/objects',[])
    objs = objects(args.compiler, sources, includes, work / 'objects', flags)+graphics_objects
    if args.mode in ('boot','reference'):
        # Only the sound CPU needs this flag. Preserve existing SH4 object cache.
        arm_flags=flags+(['-DDREAM_ARM7_NATIVE_ONLY=1'] if args.mode=='boot' else [])
        objs += objects(args.compiler,[RUNTIME/'src/aica/arm7.cpp'],includes,work/'objects',arm_flags)
    executable = work / ('naomi_' + args.mode + ('_graphics' if args.graphics else '') + '_check')
    run([args.compiler, *objs, *(['-l:libvulkan.so.1'] if args.graphics else []), '-o', executable], work / (args.mode + '_link.log'))
    print('Built diagnostic:', executable, flush=True)
    if not args.no_run:
        device_checks=['memory','port','dma-masks','g2','pvr-dma','pvr-context','g1','cart','aica','rtc','jvs']
        arguments = [str(ROOT / 'cache/naomi/upper')] if args.mode not in device_checks else []
        if args.snapshot_prefix:
            if args.mode in device_checks: p.error('device checks do not produce game snapshots')
            arguments.append(str(args.snapshot_prefix.resolve()))
        environment=dict(os.environ)
        if args.graphics:
            from render_naomi_capture import graphics_environment
            environment=graphics_environment(args.graphics_root)
        if args.mode not in device_checks:
            environment['ALPHA_NAOMI_GAME_IMAGE']=str(ROOT.parent/'upload/sfz3ugd.bin')
            environment['ALPHA_NAOMI_SOUND_ENTRY']=str(args.sound_entry.resolve())
        log = ROOT / 'evidence' / ('naomi_' + args.mode + '_latest.log')
        with log.open('wb') as output:
            result = subprocess.run([str(executable), *arguments],env=environment,
                                    cwd=ROOT, stdout=output, stderr=subprocess.STDOUT)
        print(log.read_text(errors='replace')[-3500:])
        print('Diagnostic exit:', result.returncode, 'log:', log)
        if args.mode in device_checks and result.returncode: raise SystemExit(result.returncode)


if __name__ == '__main__':
    main()
