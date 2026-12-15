"""Independent bounded Gem Fighter original three-button controller vectors."""
import hashlib
import json
from pathlib import Path
import random
import struct

from verified_module import ROOT,load_module
from verify_hyper_controls183 import InputKernel

BASE=0x1f0000
SHA='4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984'

def original(module,assignments,rapid,player,physical,phase):
    k=InputKernel(module)
    k.r[29]=0x1d10000;k.r[19]=0x1d00000;k.r[20]=rapid
    k.store(0x1d10050,player,4);k.store(0x1d10060,0x1d20000,4)
    k.store(0x64bf00+player,phase,1)
    for index,value in enumerate(assignments):k.store(0x1d00000+index,value,1)
    table=struct.unpack_from('<8H',module,0x429f00-BASE)
    raw_masks=[0x2000,0x8000,0x4000,0x1000,*table[:6],0x800,0x100,*table[6:]]
    raw=sum(mask for bit,mask in enumerate(raw_masks)if physical&(1<<bit));k.r[18]=raw
    pc=0x1f1100
    for _ in range(2048):
        if pc==0x1f135c:break
        if not 0x1f1100<=pc<0x1f135c:raise ValueError('Gem Fighter controller escaped its original bound')
        control=k.execute(pc)
        if control is None:pc+=4
        else:
            if k.execute(pc+4)is not None:raise ValueError('Controller branch in delay slot')
            kind,pc=control
            if kind!='branch':raise ValueError('Unexpected controller call or return')
    else:raise ValueError('Gem Fighter controller instruction limit')
    result=k.load(0x1d20000,2)
    return (physical&0xc00)|(result&15)|((result&0x700)>>4),k.load(0x64bf00+player,1),raw

def main():
    _,module=load_module(536);sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)==SHA
    assert struct.unpack_from('<8H',module,0x429f00-BASE)==(0x80,0x10,8,0x40,0x20,2,4,1)
    masks=struct.unpack_from('<8H',module,0x429f10-BASE)
    assert masks==(0,0x100,0x200,0x400,0x300,0x500,0x600,0x700)
    rows=[];cases=0
    def case(assignments,rapid,sequence):
        nonlocal cases
        phase=[0,0];first=True;cases+=1
        for physical in sequence:
            for player in range(2):
                expected,phase[player],raw=original(module,assignments,rapid,player,physical,phase[player])
                rows.append(struct.pack('<BBBH8BHH',first,player,rapid,physical,*assignments,expected,raw));first=False
    bits=[4,5,6,7,8,9,12,13]
    for assignment in range(8):
        for slot in range(8):
            values=[0]*8;values[slot]=assignment
            for rapid in [0,1<<slot]:case(values,rapid,[1<<bits[slot]]*3+[0,1<<bits[slot],0])
    rng=random.Random(184)
    for _ in range(32):case([rng.randrange(8)for _ in range(8)],rng.randrange(256),[rng.randrange(0x4000)for _ in range(32)])
    assert len(rows)==3584 and cases==160
    data=b'GEMCTL01'+struct.pack('<I',len(rows))+b''.join(rows)
    vector=ROOT/'cache/tests/gemfighter_controller_vectors184.bin';vector.write_bytes(data)
    proof={'module':536,'module_sha256':SHA,'source_range':['1F1100','1F135C'],'physical_table':'429F00',
           'action_table':'429F10','original_action_masks':[f'{v:X}'for v in masks],
           'rapid_phase':'64BF00','assignments_saved':'70..7F','rapid_saved':'BE/BF','profile':6,
           'assignments':8,'slots':8,'cases':cases,'rows':len(rows),'both_players':True,
           'ordinary_three_actions':'PUNCH,KICK,SPECIAL','raw_pad_words':True,'rapid_hold_release_select':True,
           'vector_sha256':sha(data),'generator_sha256':sha(Path(__file__).read_bytes()),
           'bounded_test_kernel_sha256':sha((ROOT/'tools/verify_training_dispatch.py').read_bytes()),
           'NOR_extension_sha256':sha((ROOT/'tools/verify_hyper_controls183.py').read_bytes()),
           'source_execution_only':True,'production_controls_verified':False,'title_entry':False,'physical_rumble':False}
    out=ROOT/'evidence/gemfighter184/Original_Controller_Vectors.json';out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
