"""Repair the pinned HYPER MAX added-fighter music lookup operand."""
from pathlib import Path
import hashlib,json,os
ROOT=Path(__file__).resolve().parents[1]

def prepare(sources,directory):
    pins=ROOT/'reference/hyper_max_music.json';proof=json.loads(pins.read_text())
    directory.mkdir(parents=True,exist_ok=True);result=[];inputs={};found=False
    for source in sources:
        if source.name!=proof['original_unit']:result.append(source);continue
        if found:raise ValueError('Duplicate HYPER MAX music unit')
        found=True
        if hashlib.sha256(source.read_bytes()).hexdigest()!=proof['original_unit_sha256']:
            raise ValueError('Unverified original HYPER MAX music selector')
        text=source.read_text();needle='    BLOCK(L_0938A8, 0x938A8u)\n'
        instruction='    // 0938A8: add.w d1,d0            D041\n'
        if text.count(needle)!=1 or text.count(instruction)!=1 or needle+instruction not in text:
            raise ValueError('HYPER MAX original music index instruction differs')
        text=text.replace(needle,needle+'    c.d[0]=(c.d[0]&0xffff0000u)|alpha::hyper_max_music::characterIndex(c);\n',1)
        declaration=Path(os.path.relpath(source.parent/'native_decl.h',directory)).as_posix()
        header=Path(os.path.relpath(ROOT/'src/hyper_max_music.h',directory)).as_posix()
        if text.count('#include "native_decl.h"')!=1:
            raise ValueError('HYPER MAX original music declaration differs')
        text=text.replace('#include "native_decl.h"',f'#include "{declaration}"\n#include "{header}"',1)
        target=directory/source.name
        if not target.exists()or target.read_text()!=text:target.write_text(text)
        result.append(target);inputs[target]=[source,Path(__file__).resolve(),pins,ROOT/'src/hyper_max_music.h']
    if not found:raise ValueError('HYPER MAX music selector absent')
    return result,inputs
