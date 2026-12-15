#!/usr/bin/env python3
"""Build a pinned, private Flycast reference with a read-only game-entry hook.

Requires Linux x64, a C/C++ compiler, make, dpkg-deb, and host SDL2/GL/X11/curl
runtime libraries. No system installation, firmware download or shipping link.
Only the original SH4 interpreter executes the observation hook. Launch with
tools/naomi_oracle.py --emulator <work>/build/flycast --interpreter
--handoff-output <capture-dir>. All downloads are hash-pinned in the manifest.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = Path(__file__).with_name('naomi_debug_reference.json')


def download(work, row):
    path = work / ('download-' + row['sha256'])
    if not path.exists():
        with urllib.request.urlopen(row['url'], timeout=60) as src, path.open('wb') as dst:
            shutil.copyfileobj(src, dst)
    with path.open('rb') as src:
        actual = hashlib.file_digest(src, 'sha256').hexdigest()
    if actual != row['sha256']:
        path.unlink()
        raise ValueError('Download identity differs: ' + row['url'])
    return path


def archive(work, row, destination):
    stamp = destination / '.alpha-reference-commit'
    if stamp.exists() and stamp.read_text().strip() == row['commit']:
        return
    if destination.exists() and any(destination.iterdir()):
        raise ValueError('Refusing to replace an unverified populated source: ' + str(destination))
    packed = download(work, row)
    with tempfile.TemporaryDirectory(dir=work, prefix='extract-') as temporary:
        with tarfile.open(packed) as tar:
            tar.extractall(temporary, filter='data')
        children = list(Path(temporary).iterdir())
        if len(children) != 1 or not children[0].is_dir():
            raise ValueError('Unexpected source archive layout')
        if destination.exists():
            destination.rmdir()
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(children[0]), destination)
    stamp.write_text(row['commit'] + '\n')
    packed.unlink()


def patch(source):
    cmake = source / 'CMakeLists.txt'
    text = cmake.read_text()
    before = 'if (NOT NINTENDO_SWITCH)\n\t\t\t# DreamLink enabled'
    after = 'if (NOT NINTENDO_SWITCH AND NOT ALPHA_REFERENCE_NO_DREAMLINK)\n\t\t\t# DreamLink enabled'
    if after not in text:
        if text.count(before) != 1:
            raise ValueError('DreamLink configuration anchor differs')
        text = text.replace(before, after)
    marker = '\n# Private reference sysroot headers; no system installation.\n'
    if marker not in text:
        text += marker + ('if(ALPHA_REFERENCE_INCLUDE_DIRS)\n'
                         '  target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE ${ALPHA_REFERENCE_INCLUDE_DIRS})\n'
                         'endif()\n')
    marker = '\n# Original ARM interpreter for instruction-timed sound reference.\n'
    if marker not in text:
        text += marker + ('file(GLOB ALPHA_ARM_REFERENCE_SOURCES core/hw/arm7/*.cpp)\n'
                         'set_source_files_properties(${ALPHA_ARM_REFERENCE_SOURCES} core/emulator.cpp '
                         'core/hw/sh4/interpr/sh4_interpreter.cpp PROPERTIES COMPILE_DEFINITIONS "FEAT_AREC=DYNAREC_NONE")\n')
    if cmake.read_text() != text:
        cmake.write_text(text)
    cpu = source / 'core/hw/sh4/interpr/sh4_interpreter.cpp'
    text = cpu.read_text()
    before = 'u16 Sh4Interpreter::ReadNexOp()\n{'
    after = '#include "alpha_entry_observer.inc"\n' + before + '\n    alphaNaomiEntryObserver(ctx);'
    if 'alphaNaomiEntryObserver(ctx);' not in text:
        if text.count(before) != 1:
            raise ValueError('SH4 entry observation anchor differs')
        cpu.write_text(text.replace(before, after))
    target = cpu.with_name('alpha_entry_observer.inc')
    hook = (ROOT / 'tools/naomi_entry_observer.inc').read_bytes()
    if not target.exists() or target.read_bytes() != hook:
        target.write_bytes(hook)

    arm=source/'core/hw/arm7/arm7.cpp'
    text=arm.read_text()
    before='\t\treg[15].I = armNextPC + 8;'
    if 'alphaNaomiObserveArm(armNextPC' not in text:
        if text.count(before)!=1:raise ValueError('Original ARM observation anchor differs')
        text=text.replace('namespace aica::arm','\n#include "alpha_arm_observer.inc"\n\nnamespace aica::arm',1)
        text=text.replace(before,'\t\talphaNaomiObserveArm(armNextPC,CPUReadMemoryQuick(armNextPC),CPUReadMemoryQuick(0));\n'+before)
        arm.write_text(text)
    target=arm.with_name('alpha_arm_observer.inc')
    hook=(ROOT/'tools/naomi_arm_observer.inc').read_bytes()
    if not target.exists() or target.read_bytes()!=hook:target.write_bytes(hook)

    maple=source/'core/hw/maple/maple_jvs.cpp'
    text=maple.read_text()
    begin=text.index('u32 BaseMIE::RawDma(')
    end=text.index('\nu32 BaseMIE::dma(',begin)
    body=text[begin:end]
    if 'alphaNaomiObserveMaple(buffer_in' not in body:
        if body.count('return out_len + 4;')!=1 or body.count('return out_len;')!=1:
            raise ValueError('Original MIE observation anchors differ')
        body=body.replace('return out_len + 4;',
            'alphaNaomiObserveMaple(buffer_in,buffer_in_len,buffer_out,out_len+4);\n\t\treturn out_len + 4;')
        body=body.replace('return out_len;',
            'alphaNaomiObserveMaple(buffer_in,buffer_in_len,buffer_out,out_len);\n\treturn out_len;')
        maple.write_text(text[:begin]+'#include "alpha_maple_observer.inc"\n'+body+text[end:])
    target=maple.with_name('alpha_maple_observer.inc')
    hook=(ROOT/'tools/naomi_maple_observer.inc').read_bytes()
    if not target.exists() or target.read_bytes()!=hook:target.write_bytes(hook)
    audio = source / 'core/audio/audiostream.cpp'
    text = audio.read_text()
    before = 'void WriteSample(s16 r, s16 l)\n{'
    after = '#include "alpha_audio_observer.inc"\n' + before + '\n    alphaNaomiObserveSample(r,l);'
    if 'alphaNaomiObserveSample(r,l);' not in text:
        if text.count(before) != 1:
            raise ValueError('Stereo observation anchor differs')
        audio.write_text(text.replace(before, after))
    target = audio.with_name('alpha_audio_observer.inc')
    hook = (ROOT / 'tools/naomi_audio_observer.inc').read_bytes()
    if not target.exists() or target.read_bytes() != hook:
        target.write_bytes(hook)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work', type=Path, default=Path('/tmp/alpha-naomi-debug-reference'))
    parser.add_argument('--build-only', action='store_true', help='Reuse a previously verified private source and sysroot')
    parser.add_argument('--jobs', type=int, default=2)
    args = parser.parse_args()
    if args.jobs < 1 or args.jobs > 4:
        parser.error('Use between 1 and 4 compiler processes')
    manifest = json.loads(MANIFEST.read_text())
    work = args.work.resolve(); work.mkdir(parents=True, exist_ok=True)
    source = work / 'source'; sysroot = work / 'sysroot'
    cmake = work / 'cmake/cmake/data/bin/cmake'
    if not args.build_only:
        archive(work, manifest['source'], source)
        for row in manifest['modules']:
            archive(work, row, source / row['destination'])
        if not cmake.exists():
            packed = download(work, manifest['cmake'])
            with zipfile.ZipFile(packed) as wheel:
                wheel.extractall(work / 'cmake')
            for executable in cmake.parent.iterdir():
                executable.chmod(0o755)
            packed.unlink()
        for row in manifest['development_packages']:
            packed = download(work, row)
            subprocess.run(['dpkg-deb', '-x', str(packed), str(sysroot)], check=True)
            packed.unlink()
        # Debian dev symlinks point at runtime files packaged separately. Reuse
        # this machine's ABI-compatible installed runtimes, explicitly.
        host = Path('/usr/lib/x86_64-linux-gnu')
        lib = sysroot / 'usr/lib/x86_64-linux-gnu'
        for link in lib.glob('*.so'):
            if link.is_symlink():
                target = host / link.readlink().name
                if target.is_file():
                    link.unlink(); link.symlink_to(target)
        sdl = lib / 'libSDL2.so'
        if sdl.is_symlink() or sdl.exists():
            sdl.unlink()
        sdl.symlink_to(host / 'libSDL2-2.0.so.0')
        (work / 'prepared_manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    else:
        prepared = work / 'prepared_manifest.json'
        if not prepared.exists() or json.loads(prepared.read_text()) != manifest:
            raise ValueError('Build-only requires the matching verified preparation manifest')
    patch(source)
    options = {
        'CMAKE_BUILD_TYPE':'Release', 'CMAKE_C_FLAGS_RELEASE':'-O2 -DNDEBUG -g0',
        'CMAKE_CXX_FLAGS_RELEASE':'-O2 -DNDEBUG -g0',
        'CMAKE_PREFIX_PATH':str(sysroot / 'usr'),
        'CMAKE_INCLUDE_PATH':str(sysroot / 'usr/include'),
        'CMAKE_LIBRARY_PATH':str(sysroot / 'usr/lib/x86_64-linux-gnu'),
        'ALPHA_REFERENCE_INCLUDE_DIRS':str(sysroot / 'usr/include')+';'+str(sysroot / 'usr/include/x86_64-linux-gnu'),
        'OPENGL_gl_LIBRARY':'/usr/lib/x86_64-linux-gnu/libGL.so.1',
        'OpenGL_GL_PREFERENCE':'LEGACY',
        'X11_X11_LIB':'/usr/lib/x86_64-linux-gnu/libX11.so.6',
        'CURL_LIBRARY':'/usr/lib/x86_64-linux-gnu/libcurl.so',
        'CURL_INCLUDE_DIR':'/usr/include/x86_64-linux-gnu',
        'USE_HOST_SDL':'ON', 'USE_HOST_LIBZIP':'OFF', 'USE_LUA':'OFF',
        'USE_VULKAN':'OFF', 'USE_BREAKPAD':'OFF', 'USE_ALSA':'OFF',
        'USE_PULSEAUDIO':'OFF', 'USE_LIBAO':'OFF',
        'ALPHA_REFERENCE_NO_DREAMLINK':'ON', 'ENABLE_GDB_SERVER':'ON',
    }
    configure = dict(options=options, cmake_sha256=manifest['cmake']['sha256'],
                     source_cmake_sha256=hashlib.sha256((source/'CMakeLists.txt').read_bytes()).hexdigest())
    stamp=work/'configured.json'
    if not stamp.exists() or json.loads(stamp.read_text())!=configure or not (work/'build/CMakeCache.txt').exists():
        subprocess.run([str(cmake), '-S', str(source), '-B', str(work/'build'),
                        *[f'-D{k}={v}' for k,v in options.items()]], check=True)
        stamp.write_text(json.dumps(configure,indent=2)+'\n')
    subprocess.run([str(cmake), '--build', str(work/'build'), '--parallel', str(args.jobs)], check=True)
    executable = work / 'build/flycast'
    with executable.open('rb') as binary:
        identity = hashlib.file_digest(binary, 'sha256').hexdigest()
    receipt = dict(source_commit=manifest['source']['commit'], executable=str(executable),
                   executable_sha256=identity, purpose=manifest['purpose'],
                   hook_sha256=hashlib.sha256((ROOT/'tools/naomi_entry_observer.inc').read_bytes()).hexdigest())
    receipt['audio_hook_sha256'] = hashlib.sha256((ROOT/'tools/naomi_audio_observer.inc').read_bytes()).hexdigest()
    receipt['maple_hook_sha256'] = hashlib.sha256((ROOT/'tools/naomi_maple_observer.inc').read_bytes()).hexdigest()
    receipt['arm_hook_sha256'] = hashlib.sha256((ROOT/'tools/naomi_arm_observer.inc').read_bytes()).hexdigest()
    receipt['arm_reference_backend'] = 'Original Flycast ARM interpreter'
    (work/'build_identity.json').write_text(json.dumps(receipt,indent=2)+'\n')
    print(json.dumps(receipt))


if __name__ == '__main__':
    main()
