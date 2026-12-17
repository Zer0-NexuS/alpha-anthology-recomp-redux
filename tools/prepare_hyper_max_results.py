"""Extend the pinned native VS result list without changing the owner cache."""
from pathlib import Path
import hashlib,json,os,re
ROOT=Path(__file__).resolve().parents[1]

def prepare(sources,directory):
    pins=ROOT/'reference/hyper_max_results.json'
    proof=json.loads(pins.read_text());directory.mkdir(parents=True,exist_ok=True)
    result=[];inputs={};seen=set()
    for source in sources:
        if source.name not in proof['units']:result.append(source);continue
        if source.name in seen:raise ValueError('Duplicate HYPER MAX results unit')
        seen.add(source.name)
        if hashlib.sha256(source.read_bytes()).hexdigest()!=proof['units'][source.name]:
            raise ValueError('Unverified original HYPER MAX results unit: '+source.name)
        text=source.read_text()
        for row in proof['instructions']:
            if row['unit']!=source.name:continue
            pc=int(row['pc'],16)
            pattern=rf'(?m)^    // {pc:06X}: [^\n]*\b{re.escape(row["opcode"])}\n    {{\n.*?^    }}\n'
            match=re.search(pattern,text,re.DOTALL)
            if not match or match[0].count(row['before'])!=1:
                raise ValueError(f'HYPER MAX result instruction differs at {pc:06X}')
            text=text[:match.start()]+match[0].replace(row['before'],row['after'],1)+text[match.end():]
        if source.name=='native_008.cpp':
            before='    BLOCK(L_0105F0, 0x105F0u)\n'
            if text.count(before)!=1:raise ValueError('HYPER MAX native text entry differs')
            text=text.replace(before,before+'    c.a[0] = alpha::hyper_max_results::text(c.a[0]);\n',1)
        decl=Path(os.path.relpath(source.parent/'native_decl.h',directory)).as_posix()
        header=Path(os.path.relpath(ROOT/'src/hyper_max_results.h',directory)).as_posix()
        if text.count('#include "native_decl.h"')!=1:raise ValueError('HYPER MAX declaration include changed')
        text=text.replace('#include "native_decl.h"',f'#include "{decl}"\n#include "{header}"',1)
        target=directory/source.name
        if not target.exists() or target.read_text()!=text:target.write_text(text)
        result.append(target);inputs[target]=[source,Path(__file__).resolve(),pins]
    if seen!=set(proof['units']):raise ValueError('HYPER MAX result units absent')
    return result,inputs
