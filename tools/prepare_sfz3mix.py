#!/usr/bin/env python3
"""Prepare the owner's supported MIX files and build native code from them."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import zipfile

ROOT = Path(__file__).resolve().parents[1]
TRANSLATORS = ROOT / 'third_party/cps2recomp/tools'
ROM_CONTRACT = ROOT / 'src/mix_media.inc'
VERSION_SOURCE = ROOT / 'src/mix_media.h'
ENTRIES = ROOT / 'reference/sfz3mix'
version = re.search(r'mixVersionLabel\[\] = "MIX v(\d+\.\d+)";', VERSION_SOURCE.read_text())
if version is None:
    raise ValueError('Missing MIX version label')
VERSION = version[1]
ART_SHA = 'a1737cf0f69833d0f8a221fbdea6360df90e9ea535145f29ef03fc57f9943d04'
SOUND_TABLES = ((0x062D,8),(0x0B30,16),(0x1290,32),(0x12D0,4),(0x194F,3),(0x1A96,6))
# The three service tables are adjacent. Their first handlers follow inline
# tile data, so using the first handler as an inferred end reads later tables
# as offsets and can decode that tile data across a real handler boundary.
MAIN_STATE_TABLES = ((0x00F7CA,8),(0x00F7DA,9),(0x00F7EC,11),(0x03B528,5))
# This program's reset/exception vectors end at 0000C0, where code starts.
# Reserved zero entries are data, while nonzero targets are native roots.
MAIN_VECTOR_TABLES = ((0x000004,47),)
# These are original, bounded tables consumed by the native object/effect
# dispatchers. Their long pointers are separate from the compiler's relative
# switch tables. Leaving them to recorded entry discovery misses special moves.
# Bounds come from the next original routine, not the first non-code slot:
# 038572..038602 includes six reserved 00000C slots followed by nine handlers.
MAIN_ABSOLUTE_TABLES = ((0x0125E2,8),(0x026864,9),(0x037F42,38),
                        (0x03834E,121),(0x038572,36),(0x03863C,34),
                        (0x0386FC,5),(0x03874A,16),(0x0387AA,2),
                        (0x0880C6,9),(0x0B7932,6)) + tuple((base,32) for base in (
                            0x0D23F6,0x0D2476,0x0D24F6,0x0D2576,0x0D25F6,
                            0x0D2676,0x0D26F6,0x0D2776,0x0D27F6,0x0D29F6,
                            0x0D2AF6,0x0D2B76,0x0D2BF6,0x0D5476))


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def inputs():
    rows = re.findall(r'MIX_ROM\("([^"]+)", (0x[0-9a-fA-F]+), "([0-9a-f]{64})"\)', ROM_CONTRACT.read_text())
    if len(rows) != 5:
        raise ValueError('MIX ROM contract is incomplete')
    return {name: (int(length, 16), digest) for name, length, digest in rows}


def match_files(source, contract):
    candidates = {(length, digest): name for name, (length, digest) in contract.items()}
    sizes = {length for length, _ in candidates}
    matches = {}

    def match(length, stream):
        payload = stream.read(length + 1)
        if len(payload) != length:
            return
        name = candidates.get((length, hashlib.sha256(payload).hexdigest()))
        if name is not None:
            matches[name] = payload

    if source.is_dir():
        for path in sorted(source.rglob('*')):
            if path.is_file() and not path.is_symlink() and path.stat().st_size in sizes:
                with path.open('rb') as stream:
                    match(path.stat().st_size, stream)
    elif zipfile.is_zipfile(source):
        with zipfile.ZipFile(source) as archive:
            for member in archive.infolist():
                if not member.is_dir() and member.file_size in sizes:
                    with archive.open(member) as stream:
                        match(member.file_size, stream)
    else:
        raise ValueError(f'Choose an extracted MIX v{VERSION} folder or ZIP. Extract a 7z archive before using this tool.')
    missing = contract.keys() - matches.keys()
    if missing:
        raise ValueError(f'MIX v{VERSION} input fingerprints missing: ' + ', '.join(sorted(missing)))
    return matches


def copy_roms(source, destination, contract):
    matches = match_files(source, contract)
    destination.mkdir(parents=True, exist_ok=True)
    # Validate all members before replacing any installed bytes.
    with TemporaryDirectory(dir=destination.parent, prefix='mix-import-') as temp:
        stage = Path(temp)
        for name, payload in matches.items():
            (stage / name).write_bytes(payload)
        for name in matches:
            (stage / name).replace(destination / name)
    return [destination / name for name in contract]


def save_logo(icon, folder):
    from PIL import Image

    if sha(icon) != ART_SHA:
        raise ValueError('MIX logo differs from the supplied artwork')
    with Image.open(icon) as source:
        image = source.convert('RGBA')
    if image.size != (361, 156) or not image.getbbox():
        raise ValueError('Invalid MIX logo size or alpha channel')
    folder.mkdir(parents=True, exist_ok=True)
    (folder / 'sfz3mix-logo.rgba').write_bytes(b'AAMENU1\0' + struct.pack('<II', *image.size) + image.tobytes())


def tracked_sources():
    return [Path(__file__).resolve(), ROOT/'tools/audit_sfz3mix_native_tables.py', ROM_CONTRACT, VERSION_SOURCE, ENTRIES/'main.txt', ENTRIES/'sound.txt', ENTRIES/'hooks.txt',
            ENTRIES/'native_callback_tables.json',
            *(TRANSLATORS/name for name in ('recomp.py','recompz80.py','m68k.py','z80.py','guess.py'))]


def verify_main_callbacks(folder):
    expected=json.loads((ENTRIES/'native_callback_tables.json').read_text())
    contract=inputs()['sz3mx.03'][1]
    if expected['program_sha256']!=contract:
        raise ValueError('MIX callback coverage belongs to a different original program')
    vector_tables=expected.get('vector_tables',[])
    if {(int(row['address'],16),row['count']) for row in vector_tables}!=set(MAIN_VECTOR_TABLES):
        raise ValueError('MIX reset/exception vector coverage is incomplete')
    vectors=set()
    for row in vector_tables:
        targets=[int(pc,16) for pc in row['targets']]
        if row.get('stride')!=4 or len(targets)!=row['count'] or any(pc and (pc<0xc0 or pc>=0x600000 or pc%2) for pc in targets):
            raise ValueError('MIX reset/exception vector descriptor differs')
        if hashlib.sha256(struct.pack('>'+str(row['count'])+'I',*targets)).hexdigest()!=row['table_sha256']:
            raise ValueError('MIX reset/exception vector fingerprint differs')
        vectors.update(pc for pc in targets if pc)
    if not vectors.issubset({int(pc,16) for pc in expected['targets']}):
        raise ValueError('MIX reset/exception handler is missing from pinned native coverage')
    relative_tables=expected.get('relative_tables',[])
    if {(int(row['address'],16),row['count']) for row in relative_tables}!=set(MAIN_STATE_TABLES):
        raise ValueError('MIX bounded service/state table coverage is incomplete')
    relative=set()
    for row in relative_tables:
        base=int(row['address'],16)
        targets=[int(pc,16) for pc in row['targets']]
        if row.get('stride')!=2 or len(targets)!=row['count']:
            raise ValueError('MIX bounded service/state table descriptor differs')
        try:
            payload=struct.pack('>'+str(row['count'])+'h',*(pc-base for pc in targets))
        except struct.error as error:
            raise ValueError('MIX service/state offset is outside its signed table') from error
        if hashlib.sha256(payload).hexdigest()!=row['table_sha256']:
            raise ValueError('MIX bounded service/state table fingerprint differs')
        relative.update(targets)
    if not relative.issubset({int(pc,16) for pc in expected['targets']}):
        raise ValueError('MIX bounded service/state handler is missing from pinned native coverage')
    descriptors=expected.get('absolute_tables',[])
    if {(int(row['address'],16),row['count']) for row in descriptors}!=set(MAIN_ABSOLUTE_TABLES):
        raise ValueError('MIX original object/effect dispatch table coverage is incomplete')
    absolute={int(pc,16) for row in descriptors for pc in row['targets'] if int(pc,16)>=0x100}
    if any(int(pc,16)<0x100 and int(pc,16)!=0x0c for row in descriptors for pc in row['targets']):
        raise ValueError('MIX reserved object/effect slots differ')
    if any(row.get('stride')!=4 or len(row['targets'])!=row['count'] or
           hashlib.sha256(struct.pack('>'+str(row['count'])+'I',*(int(pc,16) for pc in row['targets']))).hexdigest()!=row['table_sha256']
           for row in descriptors):
        raise ValueError('MIX object/effect table fingerprint differs')
    if not absolute.issubset({int(pc,16) for pc in expected['targets']}):
        raise ValueError('MIX object/effect handler is missing from pinned native coverage')
    table=(folder/'native_table.cpp').read_text()
    actual={int(pc,16) for pc in re.findall(r'\{0x([0-9A-Fa-f]+),\s*(?:sfz3mix_)?fn_',table)}
    missing={int(pc,16) for pc in expected['targets']}-actual
    if missing:
        raise ValueError('MIX native callbacks are missing: '+', '.join(f'{pc:06X}' for pc in sorted(missing)[:40]))
    return len(expected['targets'])


def generated_records(output):
    return {path.relative_to(output).as_posix(): sha(path)
            for cpu in ('main', 'sound') for path in sorted((output/cpu).iterdir())
            if path.suffix in ('.cpp', '.h')}


def make_native(media, output):
    contract = inputs()
    for name, (length, digest) in contract.items():
        path = media/name
        if path.stat().st_size != length or sha(path) != digest:
            raise ValueError('MIX AOT input differs: ' + name)
    before = {path.relative_to(ROOT).as_posix(): sha(path) for path in tracked_sources()}
    output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output, prefix='mix-aot-') as temp:
        work = Path(temp)
        for cpu, program, translator, flags, symbol in (
            ('main', 'sz3mx.03', 'recomp.py', ['--no-tables', '--hooks', str(ENTRIES/'hooks.txt')], 'NativeCode'),
            ('sound', 'sz3mx.01', 'recompz80.py', ['--strict-native'], 'Z80Code'),
        ):
            generated = work/cpu
            entries = ENTRIES/f'{cpu}.txt'
            if cpu == 'main':
                program_bytes = (media/program).read_bytes()
                targets = {base + relative for base, count in MAIN_STATE_TABLES
                           for relative in struct.unpack_from(f'>{count}h',program_bytes,base)}
                targets.update(pc for base,count in MAIN_VECTOR_TABLES
                               for pc in struct.unpack_from(f'>{count}I',program_bytes,base) if pc)
                targets.update(pc for base,count in MAIN_ABSOLUTE_TABLES
                               for pc in struct.unpack_from(f'>{count}I',program_bytes,base) if pc>=0x100)
                # The raw table finder also encounters embedded animation data.
                # Keep its recursively validated native paths explicit and
                # source-bound; the coverage guard rejects a dropped callback.
                coverage=json.loads((ENTRIES/'native_callback_tables.json').read_text())
                if coverage['program_sha256']!=hashlib.sha256(program_bytes).hexdigest():
                    raise ValueError('MIX callback table program fingerprint differs')
                for row in coverage.get('absolute_tables',[]):
                    base=int(row['address'],16)
                    if hashlib.sha256(program_bytes[base:base+row['count']*4]).hexdigest()!=row['table_sha256']:
                        raise ValueError('Original MIX object/effect table changed: '+row['address'])
                for row in coverage.get('relative_tables',[]):
                    base=int(row['address'],16)
                    if hashlib.sha256(program_bytes[base:base+row['count']*2]).hexdigest()!=row['table_sha256']:
                        raise ValueError('Original MIX bounded service/state table changed: '+row['address'])
                for row in coverage.get('vector_tables',[]):
                    base=int(row['address'],16)
                    if hashlib.sha256(program_bytes[base:base+row['count']*4]).hexdigest()!=row['table_sha256']:
                        raise ValueError('Original MIX reset/exception vectors changed: '+row['address'])
                from audit_sfz3mix_native_tables import audit
                required,_,_=audit(program_bytes,coverage)
                if required!={int(pc,16) for pc in coverage['targets']}:
                    raise ValueError('MIX computed-switch block boundaries are incomplete. Run the native-table audit.')
                targets.update(int(pc,16) for pc in coverage['targets'])
                targets.update(int(line,16) for line in entries.read_text().splitlines() if line)
                entries = work/'main-entries.txt'
                entries.write_text(''.join(f'{entry:06X}\n' for entry in sorted(targets)))
            if cpu == 'sound':
                program_bytes = (media/program).read_bytes()
                targets = {entry for offset, count in SOUND_TABLES
                           for entry in struct.unpack_from(f'<{count}H',program_bytes,offset)}
                targets.update(int(line,16) for line in entries.read_text().splitlines() if line)
                entries = work/'sound-entries.txt'
                entries.write_text(''.join(f'{entry:04x}\n' for entry in sorted(targets)))
            subprocess.run([sys.executable, str(TRANSLATORS/translator), '--program', str(media/program),
                            '--entries', str(entries), '--out', str(generated), *flags], check=True)
            if cpu=='main':
                verify_main_callbacks(generated)
            for unit in generated.iterdir():
                code = unit.read_text()
                if cpu == 'main' and 'c.Interpret(0x37B02u);' in code:
                    # One static animation branch lands in a data word. The
                    # validated v0.32 stream never executes that invalid arm.
                    code = '#include <stdexcept>\n' + code.replace(
                        'c.Interpret(0x37B02u);',
                        'throw std::runtime_error("Invalid MIX animation stream");')
                if 'c.Interpret(' in code:
                    raise ValueError('MIX generated unit calls the interpreter: ' + unit.name)
                code = re.sub(r'\b(z?fn_[0-9A-F]+)\b', r'sfz3mix_\1', code)
                code = code.replace(f'const {symbol} k{symbol}', f'extern const {symbol} k_sfz3mix_{symbol}')
                unit.write_text(code)
        if before != {path.relative_to(ROOT).as_posix(): sha(path) for path in tracked_sources()}:
            raise ValueError('MIX generator changed during translation')
        for name, (_, digest) in contract.items():
            if sha(media/name) != digest:
                raise ValueError('MIX input changed during translation: ' + name)
        for cpu in ('main', 'sound'):
            target = output/cpu
            target.mkdir(exist_ok=True)
            expected = {p.name for p in (work/cpu).iterdir()}
            stale = [p for p in target.iterdir() if p.name not in expected]
            if stale:
                raise ValueError('Use a fresh MIX AOT output directory. Stale inputs: ' + ', '.join(p.name for p in stale))
            for unit in (work/cpu).iterdir():
                (target/unit.name).write_bytes(unit.read_bytes())
    receipt = {'version': VERSION, 'roms': contract, 'generators': before, 'output': generated_records(output)}
    (output/'mix-aot.json').write_text(json.dumps(receipt,indent=2,sort_keys=True)+'\n')
    verify_aot(output/'main',output/'sound')


def verify_aot(main, sound):
    if main.name != 'main' or sound != main.parent/'sound':
        raise ValueError('MIX AOT directories must be from the same native build')
    receipt = json.loads((main.parent/'mix-aot.json').read_text())
    actual = {path.relative_to(ROOT).as_posix(): sha(path) for path in tracked_sources()}
    media = {name:list(row) for name,row in inputs().items()}
    if (receipt.get('version') != VERSION or receipt.get('roms') != media or receipt.get('generators') != actual
            or receipt.get('output') != generated_records(main.parent)
            or not (main/'native_table.cpp').is_file() or not (sound/'z80_table.cpp').is_file()):
        raise ValueError(f'MIX AOT output is stale or incomplete. Regenerate it from the verified v{VERSION} files.')
    verify_main_callbacks(main)
    return main.parent/'mix-aot.json'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--media', type=Path, required=True)
    parser.add_argument('--runtime-data', type=Path, required=True)
    parser.add_argument('--icon', type=Path)
    parser.add_argument('--native-out', type=Path)
    args = parser.parse_args()
    media = args.runtime_data/'sfz3mix'
    copy_roms(args.media, media, inputs())
    if args.icon:
        save_logo(args.icon,args.runtime_data/'menu')
    if args.native_out:
        make_native(media,args.native_out)
    print(f'Verified and installed the five MIX v{VERSION} files by SHA-256.')


if __name__ == '__main__':
    main()
