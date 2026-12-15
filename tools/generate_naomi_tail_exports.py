#!/usr/bin/env python3
"""Compile original callbacks in the previously omitted initialized-data tail.

Only aligned original data pointers seed offline discovery. Existing compiled
functions remain unchanged; new functions are emitted in bounded native units.
"""
import hashlib,json,struct,subprocess
from pathlib import Path
from build_naomi_check import ROOT
from sh4_native_adapters import adapt

def main():
    image=ROOT/'cache/naomi/upper/game_0_8c021000.bin';data=image.read_bytes();base=0x8c021000
    digest=hashlib.sha256(data).hexdigest()
    assert digest=='75d81d6d3cbc4e904ff6d6c46b1b68a6abe70d709360f8020b41835cfc7bdb11'
    known=set()
    for name in ['naomi/functions.json','naomi_exports/discovered.json']:
        known|={int(f['entry'],0)for f in json.loads((ROOT/'cache/aot'/name).read_text())['functions']}
    low,high=0x8c211000,base+len(data);exports={}
    for address in range(low,high,4):
        target=struct.unpack_from('<I',data,address-base)[0]
        if target%2==0 and base<=target<0x8c110000 and target not in known:
            exports.setdefault(target,[]).append(address)
    assert exports[0x8c0bf9d2]==[0x8c217f10]
    cache=ROOT/'cache/aot/naomi_tail_exports';cache.mkdir(parents=True,exist_ok=True)
    record=dict(original_sha256=digest,pointer_range=[hex(low),hex(high)],
        target_range=[hex(base),hex(0x8c110000)],instruction_sweep=False,
        entries=[dict(entry=hex(t),original_pointer_addresses=list(map(hex,addresses)),
            prefix_sha256=hashlib.sha256(data[t-base:t-base+128]).hexdigest())for t,addresses in sorted(exports.items())])
    (ROOT/'reference/naomi_tail_exports.json').write_text(json.dumps(record,indent=2)+'\n')
    translator=ROOT/'build/naomi_native_services/dream-translate';result=cache/'discovered.json'
    subprocess.run([str(translator),'discover','--image',str(image),'--base',hex(base),
        '--no-sweep','--no-pointers',*[x for entry in sorted(exports)for x in ['--entry',hex(entry)]],
        '--out',str(result)],check=True)
    rows=json.loads(result.read_text());functions=[f for f in rows['functions']if int(f['entry'],0)not in known];generated=[]
    for i in range(0,len(functions),128):
        stem='tail_'+str(i//128).zfill(3);subset=cache/(stem+'.json')
        subset.write_text(json.dumps(dict(rows,functions=functions[i:i+128]),indent=2)+'\n')
        source=cache/(stem+'.cpp')
        with (cache/(stem+'.log')).open('w')as log:
            subprocess.run([str(translator),'emit','--image',str(image),'--base',hex(base),
                '--functions',str(subset),'--no-fold','--out',str(source)],stdout=log,stderr=log,check=True)
        native=cache/(stem+'_native.cpp');native.write_text(adapt(source.read_text()));source.unlink()
        generated.append(dict(path=str(native.relative_to(ROOT)),sha256=hashlib.sha256(native.read_bytes()).hexdigest()))
    report=dict(original_sha256=digest,source_backed_exports=len(exports),new_functions=len(functions),
        bounded_functions_per_unit=128,instruction_sweep=False,runtime_decoder=False,generated=generated)
    (cache/'module.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items()if k!='generated'},indent=2))
if __name__=='__main__':main()
