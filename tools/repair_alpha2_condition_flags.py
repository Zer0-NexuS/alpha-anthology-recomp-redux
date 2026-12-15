"""Preserve the original module's callee result at one bad recovered compare.

This is static native lowering, not a runtime rewrite or decoder. The retained
recovered program/data and every address stay unchanged. Its extra operand
read and instruction clocks remain, while flags come from the actual helper.
"""
import hashlib
from pathlib import Path
from verified_module import load_module

ROOT=Path(__file__).resolve().parents[1]

def alpha2_repair(output:Path,apply=False):
    module_id=543;source_pc=0x1f16a4;guest_pc=0x4c84e
    _,source=load_module(module_id)
    source_sha='e89c078ac6da0f7483ef4928573996a51fc0f08be140bd802b4542590dc798aa'
    assert hashlib.sha256(source).hexdigest()==source_sha,'Original Alpha2 module changed'
    # JAL helper; NOP; LUI context; LW returned RES; BEQ RES,zero; NOP.
    context=bytes.fromhex('00860f0c000000000070023c5011428c0500401000000000')
    assert source[source_pc-16:source_pc+8]==context,'Original callee-result branch changed'
    program=ROOT/'cache/anthology/recovered_ro8/program.bin'
    assert hashlib.sha256(program.read_bytes()).hexdigest()=='b9bc7e9b309d88beed77d3bba0e8e96e2fa8c2ecdfb6b0e28c706d1a5cc83311'
    assert program.read_bytes()[guest_pc:guest_pc+6]==bytes.fromhex('0c6c80000002')
    anchor='// 04C84E: cmpi.w #$8000,0x2(a4)  0C6C 8000 0002'
    wrong='        c.Sub(target, 0x8000u, 1, false, false, false);'
    correct='        (void)target; // ORIGINAL_RO8_RES_1F16A4: preserve callee condition flags.'
    found=[]
    for path in output.glob('native_*.cpp'):
        text=path.read_text()
        if anchor not in text:continue
        assert text.count(anchor)==1
        start=text.index(anchor);end=text.index('    // 04C854:',start)
        block=text[start:end]
        if apply:
            assert block.count(wrong)==1 and correct not in block
            text=text[:start]+block.replace(wrong,correct)+text[end:]
            path.write_text(text)
        else:assert correct in block and wrong not in block,'Stale Alpha2 callee-result repair'
        found.append(path.name)
    assert len(found)==1,'Missing or duplicate native callee-result repair site'
    return dict(module=module_id,module_sha256=source_sha,original_branch=hex(source_pc),
        original_call_context_hex=context.hex(),recovered_compare=hex(guest_pc),
        recovered_instruction_hex='0c6c80000002',generated_file=found[0],
        retained_original_program_and_addresses=True,operand_read_and_cycles_preserved=True,
        runtime_decoder=False,repair='Preserve original helper RES/Z; discard spurious recovered counter compare')
