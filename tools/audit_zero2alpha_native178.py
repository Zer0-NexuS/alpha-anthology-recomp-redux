"""Read-only audit of Zero2Alpha's own original OPTION task and service graph."""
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
LO, HI = 0x4eaeb0 - BASE, 0x4f0820 - BASE
SHA256 = '7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54'
SCHEDULER = {0x226f00: 'create_task', 0x2270d0: 'finish_task', 0x227350: 'yield_field'}
CALLBACKS = [0x2ea390, 0x2ea950, 0x2eb000, 0x2eb6b0, 0x2ec150,
             0x2ecc00, 0x2ecc10, 0x2ed000, 0x2ed400, 0x2ed7b0,
             0x2edfe0, 0x2ee810, 0x2eebc0, 0x2ef060, 0x2ef550]
ADAPTER_WORDS = {0x4eb170: 0x24100005, 0x4eb174: 0x2a020006,
                 0x4eb1f8: 0x24020005, 0x4eb21c: 0x2c410006,
                 0x4eb228: 0x3c030078, 0x4eb22c: 0x2463cd60}


def main():
    source, data = load_module(348)
    assert hashlib.sha256(data).hexdigest() == SHA256
    assert len(data) == 0x58ce80
    assert struct.unpack_from('<7I', data) == (0x336f574d, 5, BASE, 0x3084c0, 0x284980, 0xa80, 0x77ce80)
    code_end = struct.unpack_from('<I', data, 12)[0]
    ins = lambda at: mips.Ins(at, struct.unpack_from('<I', data, at)[0])
    calls, unsupported = {}, []

    def check(at):
        x = ins(at)
        try:
            compiler.emit_branch(x, ins(at + 4)) if compiler.control(x) else compiler.scalar(x)
        except ValueError as error:
            unsupported.append({'address': f'{BASE + at:X}', 'instruction': str(x), 'error': str(error)})
        if x.op in (2, 3) and not LO <= x.tgt - BASE < HI:
            calls.setdefault(x.tgt, []).append(BASE + at)
        return x

    for at in range(LO, HI, 4):
        check(at)
    assert struct.unpack_from('<2I', data, 0x2ea35c - BASE) == (0x3c020050, 0x2442f790)
    assert list(struct.unpack_from('<15I', data, 0x4ff790 - BASE)) == CALLBACKS
    todo = [target - BASE for target in calls
            if BASE + 0x80 <= target < BASE + code_end and target not in SCHEDULER]
    todo.extend(target - BASE for target in CALLBACKS)
    helpers = set()
    while todo:
        at = todo.pop()
        if at in helpers or LO <= at < HI or not 0x80 <= at < code_end:
            continue
        assert len(helpers) < 100000, 'Unbounded original helper graph'
        x = check(at)
        helpers.add(at)
        if x.op in (2, 3):
            helpers.add(at + 4)
            if x.tgt not in SCHEDULER:
                todo.append(x.tgt - BASE)
            if x.op == 3:
                todo.append(at + 8)
        elif x.op == 0 and x.fn in (8, 9):
            helpers.add(at + 4)
            if x.fn == 9:
                todo.append(at + 8)
        elif x.op in (1, 4, 5, 6, 7):
            helpers.add(at + 4)
            todo.extend((at + 4 + x.simm * 4, at + 8))
        else:
            todo.append(at + 4)
    root_list, lists = 0x50c170, 0x50d8e0
    assert struct.unpack_from('<I', data, lists - BASE + 4)[0] == root_list

    def row(descriptor):
        item, flags, x, y, pointer = struct.unpack_from('<HHhhI', data, descriptor - BASE)
        start = pointer - BASE
        label = unicodedata.normalize('NFKC', data[start:data.index(0, start)].decode('shift_jis'))
        return {'descriptor': f'{descriptor:X}', 'index': item, 'flags': flags, 'x': x, 'y': y, 'label': label}

    rows = [row(root_list + index * 12) for index in range(6)]
    assert [r['label'] for r in rows] == ['GAME OPTION', 'CONTROLLER SETTINGS', 'SOUND OPTION', 'DISPLAY ADJUST', 'SAVE/LOAD', 'EXIT']
    extra = []
    for index, descriptor in [(36, 0x50c7a0), (38, 0x50c848), (126, 0x50d4c8)]:
        assert struct.unpack_from('<I', data, lists - BASE + index * 4)[0] == descriptor
        extra.append(dict(row(descriptor), list_index=index))
    for address, word in ADAPTER_WORDS.items():
        assert struct.unpack_from('<I', data, address - BASE)[0] == word
    routes = list(struct.unpack_from('<6I', data, 0x77cd60 - BASE))
    assert routes == [0x4eb244, 0x4eb268, 0x4eb28c, 0x4eb2b0, 0x4eb2d4, 0x4eb2f8]
    external = {target: sorted(set(sites)) for target, sites in calls.items() if target - BASE not in helpers}
    for call in external[0x1cd540]:
        assert struct.unpack_from('<I', data, call - BASE - 8)[0] == 0x24040003
    ids = list(data[0x50c060 - BASE:0x50c060 - BASE + 29])
    assert ids == list(range(19)) + list(range(20, 30))
    assert struct.unpack_from('<I', data, 0x4f06b0 - BASE)[0] == 0x2aa3001d
    assert struct.unpack_from('<18H', data, 0x4f8540 - BASE) == (0, 0x100, 0x200, 0x400, 0x1000, 0x2000, 0x4000, 0x300, 0x500, 0x600, 0x3000, 0x5000, 0x6000, 0x700, 0x7000, 0x1100, 0x2200, 0x4400)
    record = {
        'source_module': 348, 'source_sha256': SHA256, 'source_bytes': len(data),
        'audit_script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        'root_task': '4EAEB0', 'native_code_span': ['4EAEB0', '4F0820'],
        'main_instruction_count': (HI - LO) // 4, 'direct_helper_instruction_count': len(helpers),
        'unsupported_static_instructions': unsupported,
        'original_sprite_callbacks': {'table': '4FF790', 'dispatcher': '2EA35C..2EA36C', 'targets': [f'{x:X}' for x in CALLBACKS]},
        'scheduler': {f'{address:X}': name for address, name in SCHEDULER.items()},
        'state_pointer': '77D8A0', 'state_bytes': '77D8B0', 'shared_native_RAM_base': '808000',
        'original_root_rows': rows, 'list_table': f'{lists:X}', 'additional_native_pages': extra,
        'original_root_routes': [f'{x:X}' for x in routes],
        'controller_profile': 3, 'controller_assignments': '40..4F',
        'controller_vibration': 'A6/A7', 'controller_rapid': 'B8/B9',
        'physical_mask_table': '4F8530', 'action_table': '4F8540',
        'controller_default_call_sites': [f'{x:X}' for x in external[0x1cd540]],
        'all_access_adapter_sites': {f'{address:X}': f'{word:08X}' for address, word in ADAPTER_WORDS.items()},
        'all_access_runtime_implemented': False,
        'external_services': {f'{target:X}': [f'{at:X}' for at in sites] for target, sites in sorted(external.items())},
        'graphics_barrier_returns': ['2DF828', '2DF928'],
        'sound_command': '2C9180', 'sound_stop': '2C9390', 'next_task': '235E30',
        'own_saved_scalars': 'E4C..E51', 'own_saved_extra_flags': 'E56 (3bytes)',
        'own_saved_secret_flags': 'E5C (8bytes)',
        'own_saved_records': {'groups': ['E7C+80', 'ECC+80', 'F1C+64'], 'tail': 'E5A', 'bytes': 225},
        'own_color_import': {'loop': ['4F0594', '4F06BC'], 'saved_color_base': '2480',
                             'source_palette_base': '675750', 'native_palette_bytes': 30 * 960,
                             'source_character_lookup': '50C060', 'source_character_ids': ids,
                             'special_character17_duplicate_into19': 'saved26A0 -> source679E90'},
        'player_native_menu_wiring': False, 'runtime_instruction_decoder': False,
        'unverified': ['original title input/entry/exit hooks', 'controller helper vectors',
                       'source palette to recovered program mapping', 'own color resources',
                       'compiled task/services', 'production persistence/cold launch', 'Windows hardware/FPS'],
        'next': 'Compile the audited original root/helper graph and exercise all nine native routes in a private component fixture.'}
    assert not unsupported
    out = ROOT / 'evidence/zero2alpha178'
    out.mkdir(exist_ok=True)
    (out / 'Original_Native_Menu_Source_Audit.json').write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps({k: v for k, v in record.items() if k not in ['external_services', 'original_root_rows', 'additional_native_pages']}, indent=2))


if __name__ == '__main__':
    main()
