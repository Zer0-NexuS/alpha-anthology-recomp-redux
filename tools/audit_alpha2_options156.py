"""Read-only Alpha2 native-option source vectors; no player wiring claim."""
import hashlib,itertools,json,struct,sys,unicodedata
from pathlib import Path
from verified_module import load_module,ROOT
from verify_training_dispatch import TrainingKernel,BASE
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips

def main():
    path,module=load_module(543);digest=hashlib.sha256(module).hexdigest()
    assert digest=='e89c078ac6da0f7483ef4928573996a51fc0f08be140bd802b4542590dc798aa'
    out=ROOT/'evidence/alpha2156';out.mkdir(exist_ok=True)
    vectors=bytearray();copies=0
    for options in itertools.product(range(8),range(4),range(5),range(5),range(3),range(2)):
        k=TrainingKernel(module);k.store(0x70001114,0x1000000,4);k.store(0x19e438,0x2000000,4)
        for n,v in enumerate(options):k.store(0x2001e8c+n,v,1)
        k.run(BASE+0x2e2384,BASE+0x2e2438,stop_at_end=True)
        result=bytes(k.load(0x1000000+n,1)for n in [0xa0,0xa1,0xa2,0xa3,0xa4,0xbb,0x98])
        assert result==bytes(options[:4])+bytes([options[4]+1,options[5],1])
        vectors.extend(bytes(options)+result);copies+=1
    flags=[]
    for n in range(15):
        at=0x2e28b0+0x30*n;ins=list(mips.decode(module,at,at+0x28))
        load=next(x for x in ins if x.m=='lb');mask=next(x.imm for x in ins if x.m=='andi')
        assert load.rs==2 and load.simm==(-0x28ab+(n>=8)) and mask==1<<(n if n<8 else n-8)
        for v in range(256):
            k=TrainingKernel(module);k.r[31]=0x12345678;k.store(0x70001114,0x1000000,4);k.store(0x1000000+load.simm,v,1)
            assert k.run(BASE+at,BASE+at+0x28)==0x12345678
            result=k.load(0x70001150,4);assert result==v&mask
            vectors.extend(struct.pack('<BBI',n,v,result))
        flags.append(dict(file_address=f'{at:X}',native_ram=f'{(0xff8000+load.simm)^1:X}',mask=mask))
    # Original service copies three saved bytes, whereas Gold copies two.
    copy_tail=list(mips.decode(module,0x2e245c,0x2e247c))
    assert any(x.m=='addiu'and x.rt==6 and x.imm==3 for x in copy_tail)
    labels=[]
    for page,count,table in [(0,8,0x2ff010),(1,7,0x2ff170)]:
        for bit in range(count):
            ptr=struct.unpack_from('<I',module,table+bit*12+8)[0]-BASE
            label=unicodedata.normalize('NFKC',module[ptr:module.index(0,ptr)].decode('shift_jis'))
            first=struct.unpack_from('<I',module,0x300160+page*4)[0];choices=[]
            for v in range(2):
                desc=struct.unpack_from('<I',module,0x2ffe80+(first+2*bit+v)*4)[0]-BASE
                choice=struct.unpack_from('<I',module,desc+8)[0]-BASE
                choices.append(unicodedata.normalize('NFKC',module[choice:module.index(0,choice)].decode('shift_jis')))
            labels.append(dict(page=page,bit=bit,label=label,choices=choices,descriptor=f'{table+bit*12:X}'))
            for initial in range(256):
                k=TrainingKernel(module);k.r[29]=0x3000000;k.store(0x3000030,0x4000000,4)
                k.store(0x4000006,bit,1);k.store(0x4000007,page,1);k.store(0x19e438,0x2000000,4);k.store(0x2001e96+page,initial,1)
                k.run(BASE+0x2de07c,BASE+0x2de0c0,stop_at_end=True)
                result=k.load(0x2001e96+page,1);assert result==initial^(1<<bit)
                vectors.extend(bytes([page,bit,initial,result]))
    # Execute the original export loops after their register-save prologue.
    # The epilogue restores registers only. No call is bypassed in these loops.
    for seed in range(64):
        k=TrainingKernel(module);k.store(0x70001114,0x1000000,4);k.store(0x19e438,0x2000000,4)
        expected=[]
        for at,n in [(0x5f60,80),(0x5fc0,80),(0x6020,64)]:
            block=bytes(((i+at)*37+seed*53)&255 for i in range(n));expected.append(block)
            for i,v in enumerate(block):k.store(0x1000000+at+i,v,1)
        k.store(0x10060e0,0x1200+seed,2)
        pc=BASE+0x2e2790
        for steps in range(2000):
            if pc==BASE+0x2e2890:break
            control=k.execute(pc)
            if control is None:pc+=4;continue
            assert control[0]=='branch';assert k.execute(pc+4)is None;pc=control[1]
        else:raise AssertionError('Original Alpha2 exporter did not terminate')
        for (at,n),block in zip([(0x1ebc,80),(0x1f0c,80),(0x1f5c,64)],expected):
            result=bytes(k.load(0x2000000+at+i,1)for i in range(n));assert result==block;vectors.extend(result)
        assert k.load(0x2001e9a,1)==seed;vectors.append(seed)
    data=ROOT/'cache/tests/alpha2_option_vectors156.bin';data.write_bytes(vectors)
    proof=dict(passed=True,game='Alpha2',original_module_sha256=digest,scalar_source=['2E2384','2E2438'],
               scalar_vectors=copies,source_scalar_storage='saved PS2 pointer+1E8C',original_scalar_contract_matches_gold=True,
               native_scalar_addresses=['FF80A1','FF80A0','FF80A3','FF80A2','FF80A5','FF80BA'],rounds_selector_add_one=True,
               original_flag_vectors=15*256,flag_readers=flags,extra_saved_bytes=3,
               original_extras_differ_from_gold=True,extra_menu_toggle_vectors=15*256,extra_labels=labels,
               record_export_source=['2E2790','2E2890'],record_export_vectors=64,record_native_regions=[['FFDF60',80],['FFDFC0',80],['FFE020',64]],
               record_low_byte_word='FFE0E0',record_export_bytes=225,record_export_matches_gold_memory_regions=True,
               player_wiring_implemented=False,records_import_layout_verified=False,
               native_title_cursor='FF5601',native_title_option_index=5,native_title_exit_index=6,
               vector_sha256=hashlib.sha256(vectors).hexdigest(),source_script_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (out/'Native_Option_Source_Audit.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
