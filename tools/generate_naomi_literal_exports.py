#!/usr/bin/env python3
"""Close original code-literal callback references without scanning instructions.

Only PC-relative MOV.L instructions already emitted by offline discovery are
considered. Their opcode, literal address and pointed-to bytes are checked
against the original image. Existing native translation units remain unchanged.
"""
import argparse,hashlib,json,re,struct,subprocess
from pathlib import Path
from build_naomi_check import ROOT
from sh4_native_adapters import adapt
BASE=0x8c021000
IMAGE_SHA='75d81d6d3cbc4e904ff6d6c46b1b68a6abe70d709360f8020b41835cfc7bdb11'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def literal_references(text,data):
    result={}
    for pc,pool in re.findall(r'// 0x([0-9a-f]+): mov\.l 0x([0-9a-f]+),r\d+',text):
        pc,pool=int(pc,16),int(pool,16)
        if not(BASE<=pc<BASE+len(data)-2 and BASE<=pool<=BASE+len(data)-4):continue
        opcode=struct.unpack_from('<H',data,pc-BASE)[0]
        assert opcode>>12==13 and ((pc+4)&~3)+(opcode&255)*4==pool
        target=struct.unpack_from('<I',data,pool-BASE)[0]
        if not target%2 and BASE<=target<0x8c110000:result.setdefault(target,set()).add((pc,pool))
    return result
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--owner-log',type=Path,required=True);a=p.parse_args()
    image=ROOT/'cache/naomi/upper/game_0_8c021000.bin';data=image.read_bytes();assert sha(image)==IMAGE_SHA
    owner=a.owner_log.read_text();capture=re.search(r'NAOMI_TRACE_TARGET from=8c034042 target=8c0340b4 bytes=([0-9a-f]{256})',owner)
    assert capture and bytes.fromhex(capture[1])==data[0x8c0340b4-BASE:0x8c0340b4-BASE+128]
    assert 'build=Beta-02-Patch-14-NAOMI'in owner
    known=set()
    for name in ['naomi/functions.json','naomi_exports/discovered.json','naomi_tail_exports/discovered.json']:
        known|={int(f['entry'],0)for f in json.loads((ROOT/'cache/aot'/name).read_text())['functions']}
    prior=[ROOT/'cache/aot/naomi/upper.cpp',*sorted((ROOT/'cache/aot/naomi_exports').glob('*_native.cpp')),*sorted((ROOT/'cache/aot/naomi_tail_exports').glob('*_native.cpp'))]
    references={}
    def collect(files):
        for file in files:
            for target,loads in literal_references(file.read_text(),data).items():
                if target not in known:references.setdefault(target,set()).update(loads)
    collect(prior);assert references[0x8c0340b4]=={(0x8c0349fe,0x8c034a60)}
    cache=ROOT/'cache/aot/naomi_literal_exports';cache.mkdir(parents=True,exist_ok=True)
    translator=ROOT/'build/naomi_native_services/dream-translate';seeds=set(references);generated=[]
    for iteration in range(8):
        result=cache/'discovered.json'
        subprocess.run([str(translator),'discover','--image',str(image),'--base',hex(BASE),'--no-sweep','--no-pointers',*[x for entry in sorted(seeds)for x in ['--entry',hex(entry)]],'--out',str(result)],check=True)
        discovery=json.loads(result.read_text());functions=[f for f in discovery['functions']if int(f['entry'],0)not in known];generated=[]
        for i in range(0,len(functions),128):
            stem='literal_'+str(i//128).zfill(3);subset=cache/(stem+'.json');subset.write_text(json.dumps(dict(discovery,functions=functions[i:i+128]),indent=2)+'\n');source=cache/(stem+'.cpp')
            with (cache/(stem+'.log')).open('w')as log:subprocess.run([str(translator),'emit','--image',str(image),'--base',hex(BASE),'--functions',str(subset),'--no-fold','--out',str(source)],stdout=log,stderr=log,check=True)
            text=adapt(source.read_text());source.unlink()
            # Guard the exact callback observed on the owner's PC. This is an
            # identity check followed by original native code, never a stub.
            old='void fn_8c0340b4(Ctx& c, Memory& m) { fn_8c0340b4__resume(c, m, 0); }'
            if old in text:
                words=struct.unpack_from('<32I',data,0x8c0340b4-BASE)
                guard='void fn_8c0340b4(Ctx& c, Memory& m) { static constexpr unsigned expected[]={'+','.join(hex(w)+'u'for w in words)+'}; for(unsigned i=0;i<32;++i)if(m.read32(0x8c0340b4u+i*4)!=expected[i])throw std::runtime_error("Native game function identity mismatch: 8c0340b4"); fn_8c0340b4__resume(c, m, 0); }'
                text='#include <stdexcept>\n'+text.replace(old,guard)
            native=cache/(stem+'_native.cpp');native.write_text(text);generated.append(native)
        collect(generated)
        emitted={int(f['entry'],0)for f in functions}
        missing=set(references)-emitted-known
        if not missing:break
        seeds|=missing
    else:raise ValueError('Original literal-reference closure did not converge')
    for old in cache.glob('literal_*_native.cpp'):
        if old not in generated:old.unlink()
    assert {0x8c0340b4,0x8c0340ec,0x8c034108,0x8c03413a,0x8c03415a,0x8c03416e}<=emitted
    entries=[dict(entry=hex(t),original_loads=[dict(pc=hex(pc),literal=hex(pool))for pc,pool in sorted(loads)],prefix_sha256=hashlib.sha256(data[t-BASE:t-BASE+128]).hexdigest())for t,loads in sorted(references.items())]
    provenance=dict(original_sha256=IMAGE_SHA,instruction_sweep=False,runtime_decoder=False,entries=entries,observed_target='0x8c0340b4',observed_call_site='0x8c034042',observed_owner_log_sha256=sha(a.owner_log),observed_prefix_matches_source=True,closure_iterations=iteration+1)
    (ROOT/'reference/naomi_literal_exports.json').write_text(json.dumps(provenance,indent=2)+'\n')
    module=dict(original_sha256=IMAGE_SHA,source_backed_exports=len(entries),new_functions=len(functions),bounded_functions_per_unit=128,instruction_sweep=False,runtime_decoder=False,generated=[dict(path=str(n.relative_to(ROOT)),sha256=sha(n))for n in generated])
    (cache/'module.json').write_text(json.dumps(module,indent=2)+'\n');print(json.dumps({k:v for k,v in module.items()if k!='generated'},indent=2))
if __name__=='__main__':main()
