from pathlib import Path
import hashlib,json,struct,subprocess

R=Path(__file__).resolve().parent
A=R/'native_upper_rebuild/aot'
OUT=R/'build/hyper_banks';OUT.mkdir(parents=True,exist_ok=True)
objects=sorted((R/'build').glob('upper_*.o'))
assert len(objects)==68,len(objects)
script=A/'native_banks/bank.ld'
banks=[];blocks=[]
for index,obj in enumerate(objects):
    elf=OUT/(obj.stem+'.elf');binary=OUT/(obj.stem+'.bin')
    subprocess.run(['m68k-linux-gnu-ld','--no-undefined','-T',str(script),'-o',str(elf),str(obj)],check=True)
    subprocess.run(['m68k-linux-gnu-objcopy','-O','binary',str(elf),str(binary)],check=True)
    blob=binary.read_bytes()
    if len(blob)>0x100000:raise RuntimeError(f'bank {obj.name} over 1 MiB: {len(blob)}')
    output=subprocess.check_output(['m68k-linux-gnu-nm','--defined-only',str(elf)],text=True)
    for line in output.splitlines():
        fields=line.split()
        if len(fields)==3 and fields[2].startswith('upper_block_'):
            blocks.append((int(fields[2][12:],16),index,int(fields[0],16)))
    banks.append({'index':index,'source':obj.name,'file':binary.name,'bytes':len(blob),'sha256':hashlib.sha256(blob).hexdigest()})
    print(binary.name,len(blob),flush=True)
blocks.sort()
game=json.loads((A/'hyper_generated/translation.json').read_text())
shared=json.loads((A/'hyper_generated/shared_translation.json').read_text())
expected=len(game['entries'])+len(shared['entries'])
assert len(blocks)==expected,(len(blocks),expected)
(OUT/'dispatch.bin').write_bytes(struct.pack('<I',len(blocks))+b''.join(struct.pack('<III',*b) for b in blocks))
(OUT/'services.bin').write_bytes(b''.join(struct.pack('<I',p) for p in shared['services']))
(OUT/'initial.bin').write_bytes((A/'hyper_initial.bin').read_bytes())
(OUT/'root.bin').write_bytes((A/'native_banks/root.bin').read_bytes())
(OUT/'bank_files.txt').write_text(''.join(bank['file']+'\n' for bank in banks))
report={'status':'LINKED_HYPER_M68K_BANKS_NOT_RUNTIME_VALIDATED',
        'module_sha256':game['origin_sha256'],'game_blocks':len(game['entries']),
        'shared_blocks':len(shared['entries']),'total_blocks':len(blocks),
        'banks':banks,'source_initial':'Upper static image with X544 module substituted; not a validated Hyper startup state',
        'runtime':'Reuses Upper board root ABI; Hyper services, assets, menu, sound and video still need adaptation'}
(OUT/'layout.json').write_text(json.dumps(report,indent=2)+'\n')
print('LINKED',len(banks),len(blocks),flush=True)
