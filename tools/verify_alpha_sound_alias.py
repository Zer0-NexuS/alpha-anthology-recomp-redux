#!/usr/bin/env python3
"""Compare Alpha's original pointer accesses with the bus-address normalization.

The bounded original MIPS kernel is a source oracle for these five-instruction
accesses only. This does not emulate a PS2, game, sound driver or ready response.
"""
import hashlib
import json
import struct
from verify_training_dispatch import TrainingKernel,BASE,ROOT
from verified_module import load_module


class BusKernel(TrainingKernel):
    def alias(self,at,n):
        if 0x660001<=at<0x662000:
            if n!=1 or not at&1:raise ValueError('Invalid normalized sound-bus access')
            return 0x200C000+(at-0x660001)//2
        return at
    def load(self,at,n):return super().load(self.alias(at,n),n)
    def store(self,at,value,n):return super().store(self.alias(at,n),value,n)


def main():
    _,original=load_module(206)
    profile=json.loads((ROOT/'evidence/alpha_program_recovery.json').read_text())
    if profile['source_sha256']!=hashlib.sha256(original).hexdigest():
        raise ValueError('Alpha source/profile mismatch')
    checks=0
    for access,record in profile['sound_pointer_aliases'].items():
        at=int(access,16);load=at-12;add=at-4
        load_word,add_word,access_word=(struct.unpack_from('<I',original,p)[0] for p in (load,add,at))
        load_rt=load_word>>16&31;add_rd=add_word>>11&31
        rewritten=bytearray(original)
        physical=record['ps2_bus']
        for offset,word in [(load,(15<<26)|(load_rt<<16)|0x66),
                            (add,(15<<26)|(add_rd<<16)|(physical>>16)),
                            (at,(access_word&0xFFFF0000)|(physical&0xFFFF))]:
            struct.pack_into('<I',rewritten,offset,word)
        for value in range(256):
            a=TrainingKernel(original);b=BusKernel(rewritten)
            for k in (a,b):
                k.r=[(0x81A2B300+17*i+value)&0xFFFFFFFF for i in range(32)];k.r[0]=0
                k.store(0x1A2790,0x2000000,4)
                k.store(0x200C000+record['z80']-0xC000,(value*37+19)&255,1)
                k.run(BASE+at-16,BASE+at+4,stop_at_end=True)
            if a.memory!=b.memory:
                raise ValueError(f'Alpha sound write differs at {at:x}, value {value}')
            if access_word>>26==0x20:
                result=access_word>>16&31
                if a.r[result]!=b.r[result]:
                    raise ValueError(f'Alpha sound read differs at {at:x}, value {value}')
            checks+=1
    report=dict(source_sha256=profile['source_sha256'],access_sites=len(profile['sound_pointer_aliases']),
        tested_values=256,cases=checks,matched=checks,
        scope='Original five-instruction MIPS accesses vs normalized bus accesses; no synthesized handshake or whole-PS2 claim')
    (ROOT/'evidence/alpha_sound_alias_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
