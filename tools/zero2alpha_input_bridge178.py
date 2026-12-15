"""Zero2Alpha source-bound PS2 Select bridge; retain this title's attack mapping."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT,load_module
from verify_training_dispatch import TrainingKernel

OLD='        const uint32_t value = R8(c, ea1);'
NEW='        const uint32_t value = ((~R16(c, 0x804020u)) >> 12) & 3u; // ZERO2ALPHA_PS2_L2_178: independent Select/Back input.'
def repair(output,apply=False):
    _,module=load_module(348)
    assert hashlib.sha256(module).hexdigest()=='7eeac4c77041f3498b0ab7aecef841978d3687cf1880456e5a95a3ce93121e54'
    program=(ROOT/'cache/anthology/recovered_ro4/program.bin').read_bytes()
    assert program[0x994:0x9cc].hex()=='48e7c000102d00627200e208e251826d00583b41049a4cdf00034e7548e7c000102d00627200e408e251826d005c3b41089a4cdf00034e75'
    # This title continues its attack mapping after setting the original L2
    # flag. Gold's attack-bypass transformation does not apply to Zero2Alpha.
    assert struct.unpack_from('<I',module,0x2146f4-0x1f0000)[0]==0x0000802d
    path=output/'native_000.cpp';text=path.read_text()
    for start,end in [('000998','00099C'),('0009B4','0009B8')]:
        a=text.index('    // '+start+':');b=text.index('    // '+end+':',a);block=text[a:b]
        if apply:
            assert block.count(OLD)==1 and NEW not in block
            text=text[:a]+block.replace(OLD,NEW)+text[b:]
        else:assert block.count(NEW)==1 and OLD not in block
    if apply:path.write_text(text)
    return {'module':348,'original_select_gate':['2146C8','2146F4'],'source_select_mask':'0100','native_select_flag':'8000',
            'recovered_bridge_sites':['000998','0009B4'],'PC_Select_binding':'0800','attack_mapping_preserved':True,
            'guest_program_bytes_changed':False,'runtime_decoder':False,'generated_file':'native_000.cpp'}

def main():
    _,module=load_module(348)
    for pad in range(65536):
        k=TrainingKernel(module);k.r[18]=pad;k.r[29]=0x3000000
        k.store(0x3000060,0x4000000,4);k.store(0x4000000,15,2)
        k.run(0x2146c8,0x2146f4,stop_at_end=True)
        assert k.load(0x4000000,2)==15|(0x8000 if pad&0x100 else 0)
    proof=repair(ROOT/'cache/aot/zero2alpha');proof['original_pad_vectors']=65536
    proof['source_script_sha256']=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
    (ROOT/'evidence/zero2alpha178/Original_Select_Bridge_Audit.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
