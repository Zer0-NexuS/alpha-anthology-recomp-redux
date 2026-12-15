"""Verify Gold's retained native cache and repair one recovered result flag.

The original PS2 module branches on its callee's returned RES. Its recovered
68000 compare overwrites that result. Preserve the operand read and clocks,
but retain the callee's flags. No original game bytes or addresses change.
"""
import argparse
import hashlib
import json
from pathlib import Path
from verified_module import load_module
from gold_input_bridge155 import transform as restore_gold_input

ROOT = Path(__file__).resolve().parents[1]
BASELINE = ROOT / 'reference/gold_condition_aot_baseline.json'
RECEIPT = ROOT / 'reference/gold_condition_aot.json'
SITE = 'cache/aot/ro6/native_055.cpp'
ANCHOR = '// 03FBF4: cmpi.w #$8000,0x2(a4)  0C6C 8000 0002'
WRONG = '        c.Sub(target, 0x8000u, 1, false, false, false);'
CORRECT = '        (void)target; // ORIGINAL_RO6_RES_17B994: preserve callee condition flags.'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    args = parser.parse_args()
    baseline = json.loads(BASELINE.read_text())
    assert baseline['source_checkpoint'] == 141
    assert baseline['source_archive_sha256'] == '01a51ba1fbb40ea402ef4c63a6a4f99a22a2fefd9d0b6dd79c990736e33f12f5'
    _, module = load_module(526)
    module_sha = '38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
    assert digest(module) == module_sha
    context = bytes.fromhex('bcae0d0c000000000070023c5011428c0500401000000000')
    assert module[0x17b984:0x17b99c] == context
    program_path = ROOT / 'cache/anthology/recovered_ro6/program.bin'
    program = program_path.read_bytes()
    assert digest(program) == 'ab464be11a49623ca6862ed1b0dc8023d133f0c4803a42c6b13930f4adc59983'
    assert program[0x3fbf4:0x3fbfa] == bytes.fromhex('0c6c80000002')
    actual = {p.relative_to(ROOT).as_posix() for pattern in ('*.cpp', '*.h')
              for p in (ROOT / 'cache/aot/ro6').glob(pattern)}
    assert actual == set(baseline['files']), 'Gold native file inventory changed'
    outputs = {}
    for name, expected in baseline['files'].items():
        path = ROOT / name
        data = path.read_bytes()
        if name == SITE:
            source = data.decode()
            assert source.count(ANCHOR) == 1
            start = source.index(ANCHOR)
            end = source.index('    // 03FBFA:', start)
            block = source[start:end]
            if CORRECT in block:
                assert block.count(CORRECT) == 1 and WRONG not in block
                original = source[:start] + block.replace(CORRECT, WRONG) + source[end:]
                assert digest(original.encode()) == expected, 'Unreviewed Gold native change'
            else:
                assert digest(data) == expected and block.count(WRONG) == 1
                assert args.apply, 'Stale Gold callee-result repair; run with --apply'
                source = source[:start] + block.replace(WRONG, CORRECT) + source[end:]
                path.write_text(source)
            outputs[name] = digest(path.read_bytes())
        else:
            checked=restore_gold_input(data.decode(),False).encode() if name=='cache/aot/ro6/native_000.cpp' else data
            if name == 'cache/aot/ro6/native_088.cpp':
                # These two source-bound notifications connect the recovered
                # original OPTION task to its original compiled MIPS menu.
                source = checked.decode()
                for address, instruction in [('79384', '4bf900ff8000'), ('79390', '70014eb900003b10')]:
                    assert program[int(address, 16):int(address, 16)+len(instruction)//2] == bytes.fromhex(instruction)
                    block = '    BLOCK(L_0' + address + ', 0x' + address + 'u)\n'
                    hook = '    HOOK(0x' + address + 'u)\n'
                    assert source.count(block + hook) == 1, 'Missing original menu hook'
                    source = source.replace(block + hook, block)
                checked = source.encode()
            if name == 'cache/aot/ro6/native_table.cpp':
                source = checked.decode()
                first = source.index('static const uint32_t kHooks[] = ')
                assert source[first:].count(', 0x79384, 0x79390,') == 1
                assert source[first:].count('kHooks, 50}') == 1
                source = source[:first] + source[first:].replace(', 0x79384, 0x79390,', ',').replace('kHooks, 50}', 'kHooks, 48}')
                checked = source.encode()
            assert digest(checked) == expected, 'Unreviewed Gold native change: ' + name
            outputs[name] = digest(data)
    inputs = [Path(__file__).resolve(), BASELINE, program_path,
              ROOT / 'tools/verified_module.py', ROOT / 'tools/gold_input_bridge155.py', ROOT / 'evidence/anthology_afs_manifest.json']
    current = dict(inputs={p.relative_to(ROOT).as_posix(): digest(p.read_bytes()) for p in inputs},
                   outputs=outputs, module=526, module_sha256=module_sha,
                   original_call_context_hex=context.hex(), original_branch='0x17b994',
                   recovered_compare='0x3fbf4', recovered_instruction_hex='0c6c80000002',
                   original_program_and_addresses_unchanged=True,
                   operand_read_and_cycles_preserved=True, runtime_decoder=False)
    if args.apply:
        RECEIPT.write_text(json.dumps(current, indent=2) + '\n')
    else:
        assert json.loads(RECEIPT.read_text()) == current, 'Stale Gold native repair receipt'
    print('Gold native condition result: original module, complete cache and receipt verified')


if __name__ == '__main__':
    main()
