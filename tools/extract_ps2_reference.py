#!/usr/bin/env python3
"""Copy and CRC-check an original PCSX2 state; extract reference memory only."""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import shutil
import struct
import zipfile
import zlib
from verified_module import load_module

ROOT=Path(__file__).resolve().parents[1]

def member(path,name):
    data=path.read_bytes()
    with zipfile.ZipFile(path) as archive:
        info=archive.getinfo(name)
        if info.compress_type not in (20,93):return archive.read(name)
        count,extra=struct.unpack_from('<HH',data,info.header_offset+26)
        start=info.header_offset+30+count+extra
        compressed=data[start:start+info.compress_size]
        lib=ctypes.CDLL('libzstd.so.1')
        lib.ZSTD_decompress.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,ctypes.c_size_t]
        lib.ZSTD_decompress.restype=ctypes.c_size_t
        output=ctypes.create_string_buffer(info.file_size)
        size=lib.ZSTD_decompress(output,info.file_size,compressed,len(compressed))
        if size!=info.file_size or zlib.crc32(output.raw)!=info.CRC:
            raise ValueError('PCSX2 member failed size/CRC validation: '+name)
        return output.raw

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--state',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--module',type=int,choices=(206,543,348,536,544),default=206)
    ap.add_argument('--routing',type=Path,help='Audited resident-menu routing record for an absent original card')
    a=ap.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    frozen=a.output/'original_state.p2s';shutil.copy2(a.state,frozen)
    ee=member(frozen,'eeMemory.bin');scratch=member(frozen,'Scratchpad.bin')
    game,ram_base,ranges={206:('alpha',0x600000,((0x80,0x41A00),(0x61550,0x1F1BC0))),
        543:('alpha2',0x800000,((0x235A0,0x2EB8C0),)),
        348:('zero2alpha',0x800000,((0x235A0,0x3084C0),)),
        536:('gemfighter',0x660000,((0x80,0x21E0),(0x2C980,0x239EC0))),
        544:('hyper',0xB80000,((0x80,None),))}[a.module]
    _,source=load_module(a.module)
    checks={}
    for lo,hi in ranges:
        # MWo3 header word 3 is the original executable-code end. HYPER
        # modifies portrait animation data later in the module during VS;
        # never reject those writes as if they were changed instructions.
        if hi is None:hi=struct.unpack_from('<I',source,12)[0]
        original=source[lo:hi];live=ee[0x1F0000+lo:0x1F0000+hi]
        checks[f'{lo:06x}-{hi:06x}']=dict(bytes=len(original),
            mismatches=sum(x!=y for x,y in zip(original,live)),
            source_sha256=hashlib.sha256(original).hexdigest(),loaded_sha256=hashlib.sha256(live).hexdigest())
    if any(v['mismatches'] for v in checks.values()):
        raise ValueError('Loaded PS2 '+game+' code differs from the supplied module')
    ram=ee[ram_base:ram_base+0x10000]
    (a.output/'ram.bin').write_bytes(ram);(a.output/'scratchpad.bin').write_bytes(scratch)
    if a.module==206:(a.output/'frame_table.bin').write_bytes(ee[0x4B5900:0x4B5A00])
    report=dict(reference='Actual original USA Anthology in PCSX2 2.8.2, software graphics, supplied BIOS',
        game=game,module=a.module,ram_base=ram_base,
        source_sha256=hashlib.sha256(source).hexdigest(),loaded_code_checks=checks,
        state_sha256=hashlib.sha256(frozen.read_bytes()).hexdigest(),
        ee_memory_sha256=hashlib.sha256(ee).hexdigest(),ram_sha256=hashlib.sha256(ram).hexdigest(),
        game_mode=struct.unpack_from('<H',ram,0x8000)[0],
        method='Cold disc boot, ordinary keyboard input, native emulator state save; no guest memory injection',
        scope='One original reference state; not exhaustive or Windows native-build acceptance')
    if a.module==544:
        code_end=struct.unpack_from('<I',source,12)[0]
        if struct.unpack_from('<I',scratch,0x1114)[0]!=ram_base+0x8000:
            raise ValueError('Original HYPER A5 home does not match the recovered RAM base')
        changes=[dict(offset=i,original=source[i],live=ee[0x1F0000+i])
                 for i in range(code_end,len(source)) if source[i]!=ee[0x1F0000+i]]
        report.update(code_end_from_original_header=code_end,
            noncode_payload_changes=changes,
            noncode_changes_scope='Observed original runtime data writes beyond the executable-code boundary; no guest writes by the tracer. Individual data-field meanings remain to classify.')
    if a.routing:
        route=json.loads(a.routing.read_text())
        target={348:3,544:8}.get(a.module)
        if target is None or any(route.get(k)!=v for k,v in
            dict(source_module=203,source_table_file=0xC900,address=0x1D4901,original=7,diagnostic=target,target_module=a.module).items()):
            raise ValueError('Unexpected original-menu routing record')
        if ee[0x1D4900:0x1D4904]!=bytes([0,target,5,2]):raise ValueError('Reference state lacks the audited resident-menu route')
        _,menu=load_module(203);original=menu[0x80:0xC8C0];live=ee[0x1C8080:0x1D48C0]
        if original!=live:raise ValueError('Original resident-menu code differs')
        (a.output/'menu_route.json').write_text(json.dumps(route,indent=2)+'\n')
        report.update(menu_route=route,resident_menu_code_bytes_verified=len(original),
            method=f'Original disc boot; one verified resident-menu data byte routes Alpha 2 card to original module {a.module} loader; real keys thereafter; no original game-code or game-RAM injection')
    if a.module==206:report['frame_table_sha256']=hashlib.sha256(ee[0x4B5900:0x4B5A00]).hexdigest()
    (ROOT/f'evidence/{game}_ps2_reference.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
