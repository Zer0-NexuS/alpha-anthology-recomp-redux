"""Compile every handler in Gem Fighter's five original QSound dispatch tables."""
import argparse,hashlib,json,re,struct,subprocess,sys
from pathlib import Path
from verified_module import ROOT
TABLES=[(0x4af,8,0x4a5,0x11,0x4ae),(0x992,16,0x988,0x11,0x991),(0x1186,32,0x117a,1,0x1185),(0x180d,3,0x1803,0x11,0x180c),(0x1954,6,0x194a,0x11,0x1953)]
FIXED_SHA='e7d72c04fc5c970aedbf5bc6b8eaf845c686f2fa2eb7c5eceebcd246046bd9b0'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return {p.relative_to(ROOT).as_posix():sha(p)for p in sorted(paths)}
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
    manifest=ROOT/'evidence/anthology_afs_manifest.json';row=next(r for r in json.loads(manifest.read_text())if r['index']==540)
    with(ROOT/'cache/anthology/X_DATA.BIN').open('rb')as f:f.seek(row['offset']);raw=f.read(row['size'])
    assert len(raw)==0x48000 and hashlib.sha256(raw).hexdigest()==row['sha256'],'Gem original QSound asset differs'
    b=raw[:0x8000];assert hashlib.sha256(b).hexdigest()==FIXED_SHA
    program=ROOT/'cache/anthology/recovered_ro7/qsound_fixed184.bin';seed=ROOT/'cache/anthology/recovered_ro7/sound_entries.txt';out=ROOT/'cache/aot/gemfighter_sound';receipt=ROOT/'reference/gemfighter_sound_aot184.json'
    if not a.check:program.write_bytes(b)
    assert program.read_bytes()==b,'Regenerate Gem QSound fixed source cache'
    entries={int(v,16)for v in seed.read_text().split()};tables=[]
    sys.path.insert(0,str(ROOT/'third_party/cps2recomp/tools'));import z80
    for table,count,reader,opcode,jump in TABLES:
        assert b[reader:reader+3]==bytes([opcode])+struct.pack('<H',table)and b[jump]==0xe9,'Gem dispatch reader differs'
        targets=list(struct.unpack_from('<'+'H'*count,b,table));assert min(targets)==table+2*count,'Gem table/code boundary differs'
        for target in targets:assert table+2*count<=target<0x8000 and not z80.decode(b,target).interp
        entries.update(targets);tables.append({'table':table,'count':count,'reader':reader,'reader_opcode':opcode,'jump':jump,'bytes':b[table:table+count*2].hex(),'targets':targets})
    inputs=[program,seed,manifest,Path(__file__).resolve(),*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))];before=records(inputs)
    combined=ROOT/'cache/aot/gemfighter_sound_entries184.with_tables.txt'
    expected=''.join(f'{v:06x}\n'for v in sorted(entries))
    if not a.check:
        combined.write_text(expected)
        subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recompz80.py'),'--program',str(program),'--entries',str(combined),'--out',str(out),'--strict-native'],check=True)
        assert records(inputs)==before,'Gem sound generator inputs changed'
    assert combined.read_text()==expected,'Gem combined dispatch seed differs'
    outputs=records([*out.glob('*.cpp'),*out.glob('*.h'),combined]);assert outputs
    text='\n'.join(p.read_text()for p in out.glob('*.cpp'));assert 'c.Interpret('not in text,'Gem QSound interpreter fallback'
    present={int(v,16)for v in re.findall(r'\{0x([0-9a-fA-F]+),\s*zfn_', (out/'z80_table.cpp').read_text())}
    assert entries<=present,('Missing Gem original QSound callbacks',sorted(entries-present))
    current={'inputs':before,'outputs':outputs,'source_entry':540,'source_entry_sha256':row['sha256'],'fixed_program_sha256':FIXED_SHA,'original_dispatch_tables':tables,'required_native_entries':sorted(entries),'runtime_decoder_fallbacks':0,'source_program_modified':False}
    if a.check:assert json.loads(receipt.read_text())==current,'Stale Gem QSound native code: regenerate with this tool'
    else:receipt.write_text(json.dumps(current,indent=2)+'\n')
    print('Gem Fighter QSound:65slots from five original tables compiled and content checked; required entries',len(entries))
if __name__=='__main__':main()
