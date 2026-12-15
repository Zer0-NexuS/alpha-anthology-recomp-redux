"""Preserve the original module's callee result at one bad recovered compare.

This is static native lowering, not a runtime rewrite or decoder. The retained
recovered program/data and every address stay unchanged. Its extra operand
read and instruction clocks remain, while flags come from the actual helper.
"""
import hashlib
from pathlib import Path
from verified_module import load_module

ROOT=Path(__file__).resolve().parents[1]

def zero2alpha_repair(output:Path,apply=False):
    module_id=348;source_pc=0x1aff34;guest_pc=0x3fa40
    _,source=load_module(module_id)
    source_sha='7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54'
    assert hashlib.sha256(source).hexdigest()==source_sha,'Original Zero2Alpha module changed'
    # JAL helper; NOP; LUI context; LW returned RES; BEQ RES,zero; NOP.
    context=bytes.fromhex('24800e0c000000000070023c5011428c0500401000000000')
    assert source[source_pc-16:source_pc+8]==context,'Original callee-result branch changed'
    program=ROOT/'cache/anthology/recovered_ro4/program.bin'
    assert hashlib.sha256(program.read_bytes()).hexdigest()=='a6aa012d623a9f21403c7d292d4edc5710ae9a40fb55bd484e1719e7c405574a'
    assert program.read_bytes()[guest_pc:guest_pc+6]==bytes.fromhex('0c6c80000002')
    anchor='// 03FA40: cmpi.w #$8000,0x2(a4)  0C6C 8000 0002'
    wrong='        c.Sub(target, 0x8000u, 1, false, false, false);'
    correct='        (void)target; // ORIGINAL_RO4_RES_1AFF34: preserve callee condition flags.'
    found=[]
    for path in output.glob('native_*.cpp'):
        text=path.read_text()
        if anchor not in text:continue
        assert text.count(anchor)==1
        start=text.index(anchor);end=text.index('    // 03FA46:',start)
        block=text[start:end]
        if apply:
            assert block.count(wrong)==1 and correct not in block
            text=text[:start]+block.replace(wrong,correct)+text[end:]
            path.write_text(text)
        else:assert correct in block and wrong not in block,'Stale Zero2Alpha callee-result repair'
        found.append(path.name)
    assert len(found)==1,'Missing or duplicate native callee-result repair site'
    return dict(module=module_id,module_sha256=source_sha,original_branch=hex(source_pc),
        original_call_context_hex=context.hex(),recovered_compare=hex(guest_pc),
        recovered_instruction_hex='0c6c80000002',generated_file=found[0],
        retained_original_program_and_addresses=True,operand_read_and_cycles_preserved=True,
        runtime_decoder=False,repair='Preserve original helper RES/Z; discard spurious recovered counter compare')
