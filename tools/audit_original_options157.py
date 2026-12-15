"""Locate original per-game OPTION tasks from each actual mode table.

Read-only source audit, not proof that native menus have been restored.
"""
import hashlib,json,struct,sys
from pathlib import Path
from verified_module import load_module,ROOT
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips
BASE=0x1f0000

def main():
    games=[('gold',526,0xd600),('alpha2',543,0xd600),('zero2alpha',348,0xd600),
           ('alpha',206,0xc800),('alpha3',253,0xc000),('upper',350,0xc200),('hyper',544,0xc200),('gemfighter',536,None)]
    results=[]
    for game,index,cursor in games:
        path,b=load_module(index);code_end=struct.unpack_from('<I',b,12)[0];candidates=[]
        if cursor is not None:
            for x in mips.decode(b,0x80,code_end):
                if x.m!='lb'or x.imm!=cursor:continue
                if not any(i.m=='lw'and i.imm==0x1114 for i in mips.decode(b,max(0x80,x.va-16),x.va)):continue
                nearby=list(mips.decode(b,x.va,x.va+160))
                for i,ins in enumerate(nearby[:-1]):
                    nxt=nearby[i+1]
                    if not(ins.m=='lui'and nxt.m=='addiu'and ins.rt==nxt.rs==nxt.rt):continue
                    table=((ins.imm<<16)+nxt.simm)&0xffffffff;off=table-BASE
                    if not(code_end<=off<len(b)-32):continue
                    ptrs=struct.unpack_from('<8I',b,off)
                    if not all(p==0 or BASE+0x80<=p<BASE+code_end for p in ptrs):continue
                    if not all(ptrs[n]for n in range(7)):continue
                    mode5=ptrs[5]-BASE;task=[]
                    native=list(mips.decode(b,mode5,mode5+192))
                    for j,a in enumerate(native[:-4]):
                        c=native[j+1]
                        if not(a.m=='lui'and c.m=='addiu'and a.rt==c.rs==c.rt):continue
                        target=((a.imm<<16)+c.simm)&0xffffffff
                        if not(BASE+0x80<=target<BASE+code_end):continue
                        if any(k.m=='sw'and k.rt==c.rt and k.imm==0x1100 for k in native[j+2:j+6]):task.append(target)
                    if len(task)==1:candidates.append(dict(reader_file=f'{x.va:X}',mode_table_runtime=f'{table:X}',mode5_runtime=f'{ptrs[5]:X}',option_task_runtime=f'{task[0]:X}',option_task_file=f'{task[0]-BASE:X}'))
        unique={r['option_task_runtime']:r for r in candidates}
        result=dict(game=game,module=index,module_sha256=hashlib.sha256(b).hexdigest(),original_mode_cursor_host=f'{cursor:04X}'if cursor is not None else None,candidates=list(unique.values()),native_menu_restored=False)
        if game=='gold':assert set(unique)=={'4B4330'},result
        known={'alpha3':'573E20','upper':'5F22E0','hyper':'214AB0'}
        if game in known:assert set(unique)=={known[game]},result
        results.append(result);print(game,[r['option_task_runtime']for r in unique.values()],flush=True)
    folder=ROOT/'evidence/native_options157';folder.mkdir(exist_ok=True)
    (folder/'Original_Option_Tasks.json').write_text(json.dumps(dict(source_only=True,native_menu_completion=False,games=results),indent=2)+'\n')

if __name__=='__main__':main()
