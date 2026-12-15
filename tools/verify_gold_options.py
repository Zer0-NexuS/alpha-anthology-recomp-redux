#!/usr/bin/env python3
"""Gold option-copy and flag vectors from bounded original PS2 instructions."""
from verify_training_dispatch import TrainingKernel,ROOT,BASE
import hashlib
import itertools
import json
import struct
import unicodedata

def main():
    module=(ROOT/'cache/anthology/modules/X_0526.dec').read_bytes()
    sha=hashlib.sha256(module).hexdigest()
    assert sha=='38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5'
    copies=[]
    for options in itertools.product(range(8),range(4),range(5),range(5),range(3),range(2)):
        k=TrainingKernel(module)
        k.store(0x70001114,0x1000000,4);k.store(0x19E438,0x2000000,4)
        for n,value in enumerate(options):k.store(0x2001CAC+n,value,1)
        k.run(BASE+0x2C96B4,BASE+0x2C9768,stop_at_end=True)
        expected=bytes(k.load(0x1000000+n,1) for n in (0xA0,0xA1,0xA2,0xA3,0xA4,0xBB,0x98))
        assert expected==bytes(options[:4]) + bytes((options[4]+1,options[5],1))
        copies.append(bytes(options)+expected)
    readers=[]
    for reader in range(14):
        for value in range(256):
            k=TrainingKernel(module);k.r[31]=0x12345678
            k.store(0x70001114,0x1000000,4)
            k.store(0x1000000-0x28AB+(reader>=8),value,1)
            start=BASE+0x2C9BE0+reader*0x30
            assert k.run(start,start+0x28)==0x12345678
            result=k.load(0x70001150,4)
            assert result==value&(1<<(reader if reader<8 else reader-8))
            readers.append(struct.pack('<BBI',reader,value,result))
    versus=[]
    for one,two in itertools.product(range(2),repeat=2):
        k=TrainingKernel(module);k.store(0x19E438,0x2000000,4);k.store(0x70001114,0x1000000,4)
        k.store(0x2001CB2,one,1);k.store(0x2001CB3,two,1)
        k.run(BASE+0x2CE6C0,BASE+0x2CE6F0,stop_at_end=True)
        expected=bytes(k.load(0x1000000+d,1) for d in (-0x2920,-0x291F))
        assert expected==bytes([one,two]);versus.append(bytes([one,two])+expected)
    extra_cases=0;labels=[]
    def text(at):return unicodedata.normalize('NFKC',module[at:module.index(0,at)].decode('shift_jis'))
    for page,count in ((0,8),(1,6)):
        first=struct.unpack_from('<I',module,0x30BB30+4*page)[0]
        for bit in range(count):
            ptr=struct.unpack_from('<I',module,(0x30A940 if page==0 else 0x30AA80)+12*bit+8)[0]-BASE
            choices=[]
            for value in range(2):
                desc=struct.unpack_from('<I',module,0x30B830+4*(first+2*bit+value))[0]-BASE
                choices.append(text(struct.unpack_from('<I',module,desc+8)[0]-BASE))
            labels.append(dict(page=page,bit=bit,label=text(ptr),choices=choices))
            for initial in range(256):
                k=TrainingKernel(module);k.r[29]=0x3000000
                k.store(0x3000030,0x4000000,4);k.store(0x4000006,bit,1);k.store(0x4000007,page,1)
                k.store(0x19E438,0x2000000,4);k.store(0x2001CB6+page,initial,1)
                k.run(BASE+0x2C54B4,BASE+0x2C54F8,stop_at_end=True)
                assert k.load(0x2001CB6+page,1)==initial^(1<<bit)
                extra_cases+=1
    path=ROOT/'cache/tests/gold_option_vectors.bin'
    path.write_bytes(b'GLDOPT02'+struct.pack('<III',len(copies),len(readers),len(versus))+b''.join(copies)+b''.join(readers)+b''.join(versus))
    report=dict(module_sha256=sha,copy_vectors=len(copies),flag_vectors=len(readers),
                option_copy_file_range=['2C96B4','2C9768'],flag_reader_file_range=['2C9BE0','2C9E80'],
                vectors_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                versus_source_range=['2CE6C0','2CE6F0'],versus_vectors=len(versus),
                extra_menu_source_range=['2C54B4','2C54F8'],extra_menu_toggle_cases=extra_cases,extra_labels=labels,
                scope='Six scalar selectors and fourteen original flag readers; PS2 input layout and frontend lifecycle remain separate')
    (ROOT/'evidence/gold_option_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
