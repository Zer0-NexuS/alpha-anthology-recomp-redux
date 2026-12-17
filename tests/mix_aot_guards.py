#!/usr/bin/env python3
"""Reject missing MIX handlers, truncated tables and older generated caches."""
import argparse
import json
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import prepare_sfz3mix as mix


def rejected(label,operation):
    try:operation()
    except ValueError as error:
        print(f'MIX_GUARD_REJECTED {label}: {error}')
        return
    raise AssertionError('MIX guard accepted '+label)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native',type=Path,required=True,help='Current MIX output root containing main and sound')
    parser.add_argument('--old-native',type=Path,help='An older original MIX output root to reject')
    args=parser.parse_args();native=args.native.resolve()
    mix.verify_aot(native/'main',native/'sound')
    original=mix.ENTRIES;coverage=json.loads((original/'native_callback_tables.json').read_text())
    with TemporaryDirectory(prefix='mix-guard-') as directory:
        temp=Path(directory);table=temp/'generated';table.mkdir()
        text=(native/'main/native_table.cpp').read_text()
        for pc in ('7E3A8','59318','104CC','10790','1440'):
            missing,count=re.subn(r'^\s*\{0x'+pc+r',\s*sfz3mix_fn_[^\n]+\n','',text,flags=re.M)
            assert count==1
            (table/'native_table.cpp').write_text(missing)
            rejected('gameplay handler '+pc+' absent from generated table',lambda:mix.verify_main_callbacks(table))
        table.joinpath('native_table.cpp').write_text(text)
        try:
            mix.ENTRIES=temp
            for label,change in [
                ('reported handler omitted from pinned coverage',lambda j:j['targets'].remove('07E3A8')),
                ('reserved-slot effect table truncated',lambda j:next(r for r in j['absolute_tables'] if r['address']=='038572').update(count=21)),
                ('character move table omitted',lambda j:j['absolute_tables'].remove(next(r for r in j['absolute_tables'] if r['address']=='0D23F6'))),
                ('bounded service table omitted',lambda j:j['relative_tables'].remove(next(r for r in j['relative_tables'] if r['address']=='00F7CA'))),
                ('adjacent service table overread',lambda j:next(r for r in j['relative_tables'] if r['address']=='00F7DA').update(count=20)),
                ('exception vectors omitted',lambda j:j.pop('vector_tables')),
            ]:
                current=json.loads(json.dumps(coverage));change(current)
                (temp/'native_callback_tables.json').write_text(json.dumps(current))
                rejected(label,lambda:mix.verify_main_callbacks(table))
        finally:mix.ENTRIES=original
    if args.old_native:
        old=args.old_native.resolve()
        rejected('older native output',lambda:mix.verify_aot(old/'main',old/'sound'))
    print('MIX_AOT_GUARDS_PASS current_accepted=true missing_handlers_rejected=true')


if __name__=='__main__':main()
