"""Bind CP Changer native generation to program, table, adapter and emitted bytes."""
import hashlib,json,re,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SOUND_SHA256='3c2c84e065fab166777de5e19abd0614de485d3b8a3a1be9777767b5979c42ce'


def sound_dispatch():
    """Close the two indirect jumps in the original CP Changer driver."""
    program=(ROOT/'cache/publicity/sound.bin').read_bytes()
    assert len(program)==0x10000 and hashlib.sha256(program).hexdigest()==SOUND_SHA256
    seeds={int(s,16) for s in (ROOT/'reference/publicity_sound_entries.txt').read_text().split()}
    entries=seeds.copy()
    tables=[]
    for reader,count,reader_bytes in [
        (0x041f,16,'557ce60f8701300426006f097e23666fe9'),
        (0x0a67,32,'78fe20d08701780a26006f097e23666fe9'),
    ]:
        code=bytes.fromhex(reader_bytes)
        table=reader+len(code)
        assert program[reader:table]==code
        destinations=struct.unpack_from(f'<{count}H',program,table)
        assert min(destinations)==table+count*2 and max(destinations)<0x8000
        entries.update(destinations)
        tables.append({'reader':reader,'jump':table-1,'table':table,'destinations':list(destinations)})
    assert tables[0]['destinations'][9]==0x0579
    return entries, {'tables':tables,'added_entries':sorted(entries-seeds)}


def records(paths):return {p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()for p in sorted(paths)}
def current():
 inputs=[ROOT/'tools'/n for n in ['generate_publicity.py','publicity_code_tables.py','publicity_viewport_operands.py','publicity_native_generation.py']]
 inputs+=list((ROOT/'third_party/publicity-cps2recomp/tools').glob('*.py'))
 inputs+=[ROOT/'cache/publicity'/n for n in ['usa.bin','japan.bin','sound.bin']]
 inputs+=[ROOT/'reference'/n for n in ['publicity_entries.txt','publicity_code_closure.txt','publicity_sound_entries.txt']]
 outputs=[p for name in ['publicity','publicity_sound']for p in(ROOT/'cache/aot'/name).glob('*')if p.suffix in {'.cpp','.h'}]
 outputs+=[ROOT/'cache/publicity/entries.with_callbacks.txt',ROOT/'reference/publicity_indirect_tables.json',ROOT/'reference/publicity_viewport_operands.json']
 text='\n'.join(p.read_text()for p in outputs if p.suffix=='.cpp');assert 'c.Interpret('not in text and 'z.Interpret('not in text
 assert 'alpha::publicity::viewport::BeginCamera(c)'in text,'Missing native CP Changer camera adaptation'
 entries,dispatch=sound_dispatch()
 table=(ROOT/'cache/aot/publicity_sound/z80_table.cpp').read_text()
 compiled={int(address,16) for address in re.findall(r'\{0x([0-9A-F]+), zfn_', table)}
 assert entries<=compiled,'Missing original CP Changer sound dispatch targets'
 return dict(inputs=records(inputs),outputs=records(outputs),sound_dispatch=dispatch,runtime_decoder_fallbacks=False)
def write():
 (ROOT/'reference/publicity_native_generation.json').write_text(json.dumps(current(),indent=2)+'\n')
def check():
 assert json.loads((ROOT/'reference/publicity_native_generation.json').read_text())==current(),'Stale CP Changer native code: regenerate with tools/generate_publicity.py'
if __name__=='__main__':check();print('CP Changer generated native program, callbacks and viewport operands verified by content')
