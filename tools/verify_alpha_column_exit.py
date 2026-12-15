#!/usr/bin/env python3
"""Exhaustively check Alpha's original signed column-loop exit decision."""
import hashlib
import json
from verify_alpha_frame_address import FrameKernel
from verify_training_dispatch import BASE,ROOT,sx
from verified_module import load_module

def main():
    _,source=load_module(206);exits=0
    for count in range(65536):
        kernel=FrameKernel(source);kernel.store(0x7000113C,count,2)
        target=kernel.run(BASE+0xDB3C4,BASE+0xDB3F0,
                          stop_at=(BASE+0xDB430,BASE+0xDB3F0))
        value=(count-1)&65535;expected=BASE+(0xDB430 if sx(value,16)<0 else 0xDB3F0)
        if target!=expected or kernel.load(0x7000113C,2)!=value:
            raise ValueError('Original Alpha loop count/exit differs')
        exits+=target==BASE+0xDB430
    report=dict(source_sha256=hashlib.sha256(source).hexdigest(),cases=65536,
        exits=exits,continues=65536-exits,source_range=['0DB3C4','0DB3EC'],
        behavior='Decrement the signed 16-bit count and exit when the new count is negative',
        caveat='This is the original counter decision, not whole-loop pixel or CCR parity')
    (ROOT/'evidence/alpha_column_exit_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
