"""Alpha e206 source-bound Select bridge; preserve its attack mapping."""
import argparse,hashlib,json,struct
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
OLD='        const uint32_t value = R8(c, ea1);'
NEW='        const uint32_t value = ((~R16(c, 0x804020u)) >> 12) & 3u; // ALPHA1_PS2_L2_180: independent Select/Back input.'

def source():
    module=(ROOT/'cache/menu/native-options/alpha.module').read_bytes()
    assert hashlib.sha256(module).hexdigest()=='6049bda3a1196e0cc09d4a35ed1cd74259685c96bc7d38f75c1d4b29bd2be84d'
    program=(ROOT/'cache/anthology/recovered_ro1/program.bin').read_bytes()
    assert hashlib.sha256(program).hexdigest()=='e3eead1d3bd46b3a6667cc1778c4be373f012357fcf6d58dc16be940c5071f37'
    assert program[0x994:0x9cc].hex()=='48e7c000102d005a7200e208e251826d00503b4104ba4cdf00034e7548e7c000102d005a7200e408e251826d00543b4108ba4cdf00034e75'
    assert struct.unpack_from('<I',module,0x1f11d4-0x1f0000)[0]==0x0000802d
    return module

def repair(output,apply=False):
    source();files={path:path.read_text()for path in output.glob('native_*.cpp')}
    modified={};sites={}
    for start,end in [('000998','00099C'),('0009B4','0009B8')]:
        matches=[path for path,text in files.items()if '    // '+start+':'in text]
        assert len(matches)==1,'Alpha bridge site must occur in exactly one generated unit'
        path=matches[0];text=modified.get(path,files[path]);sites[start]=path.name
        a=text.index('    // '+start+':');b=text.index('    // '+end+':',a);block=text[a:b]
        if apply:
            assert block.count(OLD)==1 and NEW not in block
            text=text[:a]+block.replace(OLD,NEW)+text[b:]
        else:assert block.count(NEW)==1 and OLD not in block
        modified[path]=text
    if apply:
        for path,text in modified.items():path.write_text(text)
    return dict(module=206,original_select_gate=['1F11A8','1F11D4'],source_select_mask='0100',
                native_select_flag='8000',recovered_bridge_sites=['000998','0009B4'],
                PC_Select_binding='0800',attack_mapping_preserved=True,attack_sources=['FF8050','FF8054'],
                attack_results=['FF84BA','FF88BA'],guest_program_bytes_changed=False,runtime_decoder=False,
                generated_sites=sites,generated_files=sorted(path.name for path in modified))

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--source-only',action='store_true');args=parser.parse_args()
    from verify_training_dispatch import TrainingKernel
    module=source()
    for pad in range(65536):
        k=TrainingKernel(module);k.r[18]=pad;k.r[29]=0x3000000
        k.store(0x3000060,0x4000000,4);k.store(0x4000000,15,2)
        k.run(0x1f11a8,0x1f11d4,stop_at_end=True)
        assert k.load(0x4000000,2)==15|(0x8000 if pad&0x100 else 0)
    proof=dict(original_pad_vectors=65536,source_script_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
               original_source_verified=True,native_bridge_applied=False,production_title_entry=False)
    if not args.source_only:proof.update(repair(ROOT/'cache/aot/alpha'));proof['native_bridge_applied']=True
    output=Path(__file__).resolve().parents[1]/'evidence/Alpha_Select_Bridge_Source_180.json'
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))

if __name__=='__main__':main()
