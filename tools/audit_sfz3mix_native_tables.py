#!/usr/bin/env python3
"""Check original MIX object/effect tables and recursively close native switches.

Accept pointer-table targets only when their direct instruction paths are valid.
Never guess after-function entries or enable an interpreter.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/cps2recomp/tools'))
import m68k
import recomp
from prepare_sfz3mix import ENTRIES,MAIN_ABSOLUTE_TABLES,MAIN_STATE_TABLES,MAIN_VECTOR_TABLES,inputs,verify_main_callbacks


def signed_switch_targets(program,instructions):
    """Compiler switches with signed offsets to shared states.

    Shared states may precede the table. Rejecting those signed offsets can
    discard an otherwise valid switch, including its forward entry point.
    """
    found=set()
    for address,i in instructions.items():
        jump=re.fullmatch(r'(?:jmp|jsr) \$([0-9A-F]+)\(pc,d([0-7])\.w\)',i.text)
        previous=instructions.get(address-4)
        if not jump or previous is None:continue
        base=int(jump[1],16)
        if not re.fullmatch(r'move\.w \$'+jump[1]+r'\(pc,d[0-7]\.w\),d'+jump[2],previous.text):continue
        if base in dict(MAIN_STATE_TABLES):
            count=dict(MAIN_STATE_TABLES)[base]
            found.update(base+offset for offset in struct.unpack_from('>'+str(count)+'h',program,base))
            continue
        cursor=base;end=min(len(program),base+1024);targets=[]
        while cursor+2<=end:
            offset=struct.unpack_from('>h',program,cursor)[0];target=base+offset
            if target<0x100 or target>=len(program) or target%2:break
            targets.append(target)
            if target>base:
                end=min(end,target)
            cursor+=2
        # Like the existing forward-table finder, allow code or inline data
        # before the earliest forward handler. All candidate paths are checked
        # separately. A table whose states all precede it is valid as well.
        found.update(targets)
    return found


def switch_targets(program,instructions):
    # Never hand a reviewed bounded table back to the unbounded finder. The
    # adjacent service tables otherwise contribute offsets from one another.
    bounded={base for base,_ in MAIN_STATE_TABLES}
    unbounded={}
    for address,i in instructions.items():
        jump=re.fullmatch(r'(?:jmp|jsr) \$([0-9A-F]+)\(pc,d[0-7]\.w\)',i.text)
        if jump is None or int(jump[1],16) not in bounded:unbounded[address]=i
    return set(recomp.find_tables(program,unbounded,len(program)))|signed_switch_targets(program,instructions)


def audit(program,coverage):
    if hashlib.sha256(program).hexdigest()!=inputs()['sz3mx.03'][1]:
        raise ValueError('Original MIX program fingerprint differs')
    roots={int(pc,16) for pc in coverage['targets']}
    for base,count in MAIN_ABSOLUTE_TABLES:
        roots.update(pc for pc in struct.unpack_from('>'+str(count)+'I',program,base) if pc>=0x100)
    for base,count in MAIN_STATE_TABLES:
        roots.update(base+offset for offset in struct.unpack_from('>'+str(count)+'h',program,base))
    for base,count in MAIN_VECTOR_TABLES:
        roots.update(pc for pc in struct.unpack_from('>'+str(count)+'I',program,base) if pc)
    entries={int(pc,16) for pc in (ENTRIES/'main.txt').read_text().split()}
    known,_,_=recomp.discover(program,sorted(entries|roots),len(program),tables=False)
    inside={v for a,i in known.items() for v in range(a+2,a+i.length,2)}
    rejected={}
    def verify_immediate_dispatches():
        tables={base for base,_ in MAIN_ABSOLUTE_TABLES}
        for address,i in known.items():
            match=re.fullmatch(r'movea\.l #\$([0-9A-F]+),a([0-7])',i.text)
            if not match:continue
            base=int(match[1],16);reg=match[2]
            if base in tables or base<0x100 or base+16>len(program):continue
            values=struct.unpack_from('>4I',program,base)
            if not all(0x100<=pc<len(program) and not pc%2 for pc in values):continue
            pending=[(address+i.length,False,0)];seen=set()
            while pending:
                cursor,loaded,steps=pending.pop()
                if steps>=24 or (cursor,loaded) in seen:continue
                seen.add((cursor,loaded));next_i=known.get(cursor)
                if next_i is None:continue
                if re.fullmatch(r'movea\.l 0x0\(a'+reg+r',d[0-7]\.w\),a'+reg,next_i.text):loaded=True
                elif re.match(r'(?:movea\.[wl]|lea|adda\.[wl]|suba\.[wl]).*,a'+reg+'$',next_i.text):continue
                if loaded and next_i.text in ('jsr (a'+reg+')','jmp (a'+reg+')'):
                    raise ValueError(f'Unreviewed original MIX absolute dispatch table {base:06X} at {address:06X}')
                if next_i.flow in ('return','jump','calli','call','stop'):continue
                if next_i.flow in ('branch','cond','dbcc'):pending.append((next_i.target,loaded,steps+1))
                if next_i.flow!='branch':pending.append((cursor+next_i.length,loaded,steps+1))

    def trial(start):
        pending=[start];accepted={}
        while pending:
            pc=pending.pop()
            while pc not in known and pc not in accepted:
                if pc%2 or pc<0x100 or pc>=len(program):return None,'out-of-program'
                if pc in inside:return None,'middle-of-instruction'
                i=m68k.decode(program,pc)
                if i.text=='?' or (i.interp and recomp.directly(i,program,pc+i.length) is None):
                    return None,'unsupported:'+f'{pc:06X}'
                accepted[pc]=i
                if len(accepted)>20000:return None,'trial-size-limit'
                if i.flow in ('next','cond','dbcc','call','calli','end'):
                    if i.flow in ('cond','dbcc','call'):pending.append(i.target)
                    pc+=i.length;continue
                if i.flow=='branch':pending.append(i.target)
                break
        middle={v for a,i in accepted.items() for v in range(a+2,a+i.length,2)}
        if middle.intersection(accepted) or middle.intersection(known):return None,'overlapping-instructions'
        return accepted,None

    for _ in range(32):
        verify_immediate_dispatches()
        added=[]
        candidates=switch_targets(program,known)
        for pc in sorted(candidates-roots-set(rejected)):
            # A valid instruction already decoded through another route still
            # needs a block boundary when a computed switch can enter it.
            code,reason=trial(pc)
            if reason:rejected[pc]=reason;continue
            known.update(code)
            for a,i in code.items():inside.update(range(a+2,a+i.length,2))
            roots.add(pc);added.append(pc)
        if not added:break
    else:raise ValueError('MIX native switch closure did not converge')
    return roots,rejected,len(known)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--program',type=Path,required=True)
    parser.add_argument('--native',type=Path,help='Check all pinned callbacks in a generated main directory')
    parser.add_argument('--write',action='store_true',help='Update the pinned switch target list after review')
    args=parser.parse_args()
    path=ENTRIES/'native_callback_tables.json';coverage=json.loads(path.read_text())
    roots,rejected,count=audit(args.program.read_bytes(),coverage)
    expected={int(pc,16) for pc in coverage['targets']}
    if roots!=expected and not args.write:
        raise ValueError('MIX native table coverage is incomplete: '+', '.join(f'{pc:06X}' for pc in sorted(roots-expected)))
    if args.write:
        coverage['targets']=[f'{pc:06X}' for pc in sorted(roots)]
        coverage['known_instruction_count']=count
        coverage['rejected_unverified_table_like_data']=[dict(target=f'{pc:06X}',reason=reason) for pc,reason in sorted(rejected.items())]
        path.write_text(json.dumps(coverage,indent=2)+'\n')
    if args.native:verify_main_callbacks(args.native)
    print(f'MIX_NATIVE_TABLE_AUDIT_PASS absolute_tables={len(MAIN_ABSOLUTE_TABLES)} targets={len(roots)} instructions={count} unverified_data_rejected={len(rejected)}')


if __name__=='__main__':main()
