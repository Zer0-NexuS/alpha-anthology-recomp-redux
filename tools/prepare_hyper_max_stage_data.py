"""Select the grafted Upper cloud libraries at seven pinned native LEA sites."""
from pathlib import Path
import hashlib,json,os,re
ROOT=Path(__file__).resolve().parents[1]
SITES={0x07FD6C:(0x14E8E0,'41F9 0014 E8E0'),0x07FEB8:(0x14E8E0,'41F9 0014 E8E0'),0x07FF6A:(0x14E8E0,'41F9 0014 E8E0'),0x07FF82:(0x14E8E0,'41F9 0014 E8E0'),0x07FE56:(0x14EBE0,'45F9 0014 EBE0'),0x07FEFE:(0x14EBE0,'45F9 0014 EBE0'),0x07FF96:(0x14EBE0,'45F9 0014 EBE0')}
def prepare(sources,directory):
    pins=ROOT/'reference/hyper_max_stage_data.json';pin=json.loads(pins.read_text());directory.mkdir(parents=True,exist_ok=True);result=[];inputs={};found=False
    for source in sources:
        if source.name!='native_087.cpp':result.append(source);continue
        if found:raise ValueError('Duplicate HYPER MAX sky unit')
        found=True;original=source.read_text()
        if hashlib.sha256(source.read_bytes()).hexdigest()!=pin['original_native_unit_sha256']:raise ValueError('Unverified original HYPER MAX cloud updater')
        text=original
        for pc,(address,opcode) in SITES.items():
            pattern=rf'(?m)^    // {pc:06X}: [^\n]*\b{opcode}\n    {{\n.*?^    }}\n';match=re.search(pattern,text,re.DOTALL);before=f'const uint32_t ea1 = 0x{address:X}u;'
            if not match or match[0].count(before)!=1:raise ValueError(f'HYPER MAX LEA differs at {pc:06X}')
            after=f'const uint32_t ea1 = alpha::hyper_max_stage_data::library(c,0x{address:X}u);';text=text[:match.start()]+match[0].replace(before,after,1)+text[match.end():]
        declaration=Path(os.path.relpath(source.parent/'native_decl.h',directory)).as_posix();header=Path(os.path.relpath(ROOT/'src/hyper_max_stage_data.h',directory)).as_posix()
        if text.count('#include "native_decl.h"')!=1:raise ValueError('HYPER MAX declaration include changed')
        text=text.replace('#include "native_decl.h"',f'#include "{declaration}"\n#include "{header}"',1);target=directory/source.name
        if not target.exists() or target.read_text()!=text:target.write_text(text)
        result.append(target);inputs[target]=[source,Path(__file__).resolve(),pins]
    if not found:raise ValueError('HYPER MAX cloud updater absent')
    from prepare_hyper_max_results import prepare as prepare_results
    result,result_inputs=prepare_results(result,directory)
    inputs.update(result_inputs)
    return result,inputs
