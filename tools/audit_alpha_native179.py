"""Read-only Alpha e206 original-menu audit; no runtime wiring claim."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import unicodedata

from verified_module import ROOT, load_module
import generate_original_options157 as compiler

sys.path.insert(0, str(ROOT / 'third_party/hsfa/src/hsfa'))
import mips

BASE = 0x1f0000
LO, HI = 0x3d3c30 - BASE, 0x3d9390 - BASE
SCHEDULER = {0x1f3390: 'create_task', 0x1f36e0: 'finish_task', 0x1f3f30: 'yield_field'}
SHA256 = '6049bda3a1196e0cc09d4a35ed1cd74259685c96bc7d38f75c1d4b29bd2be84d'
CALLBACKS = [0x2277d0, 0x227e10, 0x228540, 0x228bc0, 0x229530, 0x229f30]


def main():
    source, data = load_module(206)
    assert hashlib.sha256(data).hexdigest() == SHA256 and len(data) == 0x31da00
    assert struct.unpack_from('<7I', data) == (0x336f574d, 2, BASE, 0x1f1bc0, 0x12be00, 0xa80, 0x50da00)
    end = struct.unpack_from('<I', data, 12)[0]
    ins = lambda at: mips.Ins(at, struct.unpack_from('<I', data, at)[0])
    calls, unsupported = {}, []

    def check(at):
        x = ins(at)
        try:
            compiler.emit_branch(x, ins(at + 4)) if compiler.control(x) else compiler.scalar(x)
        except ValueError as error:
            unsupported.append({'address': f'{at + BASE:X}', 'word': f'{x.w:08X}', 'instruction': str(x), 'error': str(error)})
        if x.op in (2, 3) and not LO <= x.tgt - BASE < HI:
            calls.setdefault(x.tgt, []).append(at + BASE)
        return x

    for at in range(LO, HI, 4):
        check(at)
    assert struct.unpack_from('<2I', data, 0x2277a4 - BASE) == (0x3c02003e, 0x24424a60)
    assert list(struct.unpack_from('<8I', data, 0x3e4a60 - BASE)) == CALLBACKS + [0, 0]
    todo = [x - BASE for x in calls if BASE + 0x80 <= x < BASE + end and x not in SCHEDULER]
    todo.extend(x - BASE for x in CALLBACKS)
    seen = set()
    while todo:
        at = todo.pop()
        if at in seen or LO <= at < HI or not 0x80 <= at < end:
            continue
        assert len(seen) < 100000, 'Unbounded Alpha original helper graph'
        x = check(at)
        seen.add(at)
        if x.op in (2, 3):
            seen.add(at + 4)
            if x.tgt not in SCHEDULER:
                todo.append(x.tgt - BASE)
            if x.op == 3:
                todo.append(at + 8)
        elif x.op == 0 and x.fn in (8, 9):
            seen.add(at + 4)
            if x.fn == 9:
                todo.append(at + 8)
        elif x.op in (1, 4, 5, 6, 7):
            seen.add(at + 4)
            todo.extend((at + 4 + x.simm * 4, at + 8))
        else:
            todo.append(at + 4)
    lists, root_list = 0x3ef450, 0x3edc70
    assert struct.unpack_from('<I', data, lists - BASE + 4)[0] == root_list

    def row(at):
        item, flags, x, y, pointer = struct.unpack_from('<HHhhI', data, at - BASE)
        start = pointer - BASE
        return {'descriptor': f'{at:X}', 'index': item, 'flags': flags, 'x': x, 'y': y,
                'label': unicodedata.normalize('NFKC', data[start:data.index(0, start)].decode('shift_jis'))}

    rows = [row(root_list + n * 12) for n in range(6)]
    assert [x['label'] for x in rows] == ['GAME OPTION', 'CONTROLLER SETTINGS', 'SOUND OPTION', 'DISPLAY ADJUST', 'SAVE/LOAD', 'EXIT']
    hidden = []
    for index, descriptor in [(36, 0x3ee2a0), (38, 0x3ee3a8), (128, 0x3ef1e8)]:
        assert struct.unpack_from('<I', data, lists - BASE + 4 * index)[0] == descriptor
        hidden.append(dict(row(descriptor), list_index=index))
    adapters = {0x3d3ee0: 0x24100005, 0x3d3ee4: 0x2a020006,
                0x3d3f68: 0x24020005, 0x3d3f8c: 0x2c410006,
                0x3d3f98: 0x3c030051, 0x3d3f9c: 0x2463d840}
    for at, word in adapters.items():
        assert struct.unpack_from('<I', data, at - BASE)[0] == word
    external = {x: sorted(set(v)) for x, v in calls.items() if x - BASE not in seen}
    for call in external[0x1cd540]:
        assert struct.unpack_from('<I', data, call - BASE - 8)[0] == 0x0000202d
    flags = []
    for n in range(21):
        at = 0x3d9390 + n * 0x30
        words = struct.unpack_from('<10I', data, at - BASE)
        assert words[2] == 0x8042c952 + n // 7 and words[5] == 0x30420000 | 1 << (n % 7)
        flags.append({'source': f'{at:X}', 'signed_displacement': -0x36ae + n // 7, 'mask': 1 << (n % 7)})
    _, resident = load_module(203)
    loader = struct.unpack_from('<45I', resident, 0x13690)
    assert loader[3] == 206 and loader[5 + 3] == 207 << 16 | 2
    palette = data[0x4948d0 - BASE:0x4948d0 - BASE + 13 * 1024]
    swapped = bytearray(len(palette));swapped[::2] = palette[1::2];swapped[1::2] = palette[::2]
    program = (ROOT / 'cache/anthology/recovered_ro1/program.bin').read_bytes()
    assert program[0xfcd10:0xfcd10 + len(swapped)] == swapped
    record = {
        'source_module': 206, 'source_sha256': SHA256, 'source_bytes': len(data),
        'script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        'native_root': '3D3C30', 'native_code_span': ['3D3C30', '3D9390'],
        'main_instruction_count': (HI - LO) // 4, 'helper_instruction_count': len(seen),
        'unsupported_shared_emitter_instructions': unsupported,
        'shared_emitter_unchanged': hashlib.sha256(Path(compiler.__file__).read_bytes()).hexdigest(),
        'sprite_table': '3E4A60', 'sprite_callbacks': [f'{x:X}' for x in CALLBACKS],
        'scheduler': {f'{x:X}': v for x, v in SCHEDULER.items()}, 'next_task': '21A600',
        'state_pointer': '50E3E8', 'state_at': '50E3F0', 'native_RAM_base': '608000',
        'original_root_rows': rows, 'list_table': f'{lists:X}', 'hidden_pages': hidden,
        'root_routes_at': '50D840', 'root_routes': [f'{x:X}' for x in struct.unpack_from('<6I', data, 0x50d840 - BASE)],
        'all_access_adapter_sites': {f'{x:X}': f'{v:08X}' for x, v in adapters.items()},
        'controller_profile': 0, 'assignments': '10..1F', 'rapid': 'B2/B3', 'vibration': 'A0/A1',
        'physical_table': '3E1C00', 'action_table': '3E1C10', 'controller_vectors_pending': True,
        'original_extra_readers': flags, 'active_extra_bits_per_byte': [7, 7, 7],
        'own_saved_scalar_region_under_audit': '15C..164', 'own_saved_secret': '16C+8', 'own_saved_extra': '166+3',
        'record_source': {'saved': ['18C+80', '1DC+80'], 'native_displacement': '2EA0+160',
                          'export': ['3D92E0', '3D936C'], 'bytes': 160, 'count_tail_not_observed': True},
        'palette_source': {'import': ['3D9200', '3D929C'], 'counter_register': 20,
                           'saved': '2000+13*32', 'native': '4948D0', 'character_stride': 1024,
                           'bytes': 13312, 'native_program': 'FCD10', 'sha256': hashlib.sha256(swapped).hexdigest(),
                           'preview_sampling_pending': True},
        'original_flat_graphics': {'resident_loader': '13690', 'AFS_entry': 207, 'kind': 2,
                                   'not_Alpha2_fixed_banks': True},
        'sound_command': '1FF4D0', 'sound_stop': '1FF6B0',
        'external_services': {f'{x:X}': [f'{at:X}' for at in v] for x, v in sorted(external.items())},
        'runtime_wiring': False, 'menu_compiled_and_executed': False, 'hardware_FPS_verified': False,
        'next': 'Provide a fingerprinted static DIV emission for Alpha without editing the shared Gold emitter. Trace own frame/input/graphics/preview layout, then compile and exercise original routes. Do not reuse the 225-byte record or Gold/Alpha2 RAM layout.'}
    out = ROOT / 'evidence/alpha179';out.mkdir(exist_ok=True)
    (out / 'Original_Native_Menu_Source_Audit.json').write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps({k: v for k, v in record.items() if k not in ['external_services', 'original_root_rows', 'hidden_pages', 'original_extra_readers']}, indent=2))


if __name__ == '__main__':
    main()
