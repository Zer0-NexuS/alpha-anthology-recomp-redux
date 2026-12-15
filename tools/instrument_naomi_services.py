#!/usr/bin/env python3
"""Observe original compiled service calls without changing their semantics."""
from pathlib import Path
import re

def generate(original,output):
    root=Path(__file__).resolve().parents[1]
    text=original.read_text();count=0
    def replace(match):
        nonlocal count
        count+=1
        return match[0]+'alpha::naomi::ServiceTrace trace(0x'+match[1]+'u,c,m); '
    text=re.sub(r'void fn_([0-9a-f]{8})\(Ctx& c, Memory& m\) \{ ',replace,text)
    if count!=21:raise ValueError('Original service entry set changed; review observer coverage')
    text=re.sub(r'm\.read(8|16|32)\(',lambda m:'alpha::naomi::service_read'+m[1]+'(m,',text)
    text='#include "'+str(root/'tests/naomi_service_trace.h')+'"\n'+text
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(text);return output
