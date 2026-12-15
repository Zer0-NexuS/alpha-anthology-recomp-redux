#!/usr/bin/env python3
"""Apply PSP type-A PRX relocations for offline native recompilation.

Keeps original game instructions/data, rebased to the PSP user-module address.
Outputs a fixed-address analysis ELF and an initialized memory image; no BSS
is stored in the latter. Rejects unsupported relocation formats.
"""
import argparse, collections, hashlib, json, struct
from pathlib import Path

BASE = 0x08804000


def prepare(path, out):
    raw = path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != '3b613b5a580bb67bf380d130b57c61b6355d7c792886c3a89292f6aaef294acb':
        raise ValueError('This build profile requires ULUS10062 v1.00 BOOT.BIN from the inspected ISO')
    data = bytearray(raw)
    assert data[:6] == b'\x7fELF\x01\x01'
    assert struct.unpack_from('<HH', data, 16) == (0xffa0, 8)
    phoff, shoff = (struct.unpack_from('<I', data, x)[0] for x in (28, 32))
    phsize, phnum, shsize, shnum, stridx = struct.unpack_from('<5H', data, 42)
    assert phsize == 32 and shsize == 40
    ph = [struct.unpack_from('<8I', data, phoff+i*32) for i in range(phnum)]
    sh = [struct.unpack_from('<10I', data, shoff+i*40) for i in range(shnum)]
    names = raw[sh[stridx][4]:sh[stridx][4]+sh[stridx][5]]
    sections = {names[s[0]:].split(b'\0',1)[0].decode():s for s in sh}

    def location(seg, offset):
        if seg >= len(ph) or ph[seg][0] != 1 or offset + 4 > ph[seg][4]:
            raise ValueError(f'relocation outside initialized segment {seg}:{offset:x}')
        return ph[seg][1] + offset

    counts = collections.Counter()
    relocated = []
    seeds = set()
    text_lo = BASE + sections['.text'][3]
    text_hi = text_lo + sections['.text'][5]
    for si, sec in enumerate(sh):
        if sec[1] != 0x700000a0:
            continue
        if sec[5] % 8: raise ValueError('invalid relocation table')
        rels = [struct.unpack_from('<II', raw, sec[4]+i) for i in range(0,sec[5],8)]
        ops = [struct.unpack_from('<I',raw,location((info>>8)&255,off))[0] for off,info in rels]
        next_low = [None]*len(rels)
        nearest = None
        for i in range(len(rels)-1,-1,-1):
            next_low[i] = nearest
            if rels[i][1]&255 == 6: nearest = i
        for i,(offset,info) in enumerate(rels):
            typ, rw, relative = info&255,(info>>8)&255,(info>>16)&255
            if relative >= len(ph): raise ValueError('invalid target segment')
            delta = BASE + ph[relative][2]
            op = ops[i]
            if typ == 0: value=op
            elif typ == 2: value=(op+delta)&0xffffffff
            elif typ == 4: value=(op&0xfc000000)|(((op&0x03ffffff)+(delta>>2))&0x03ffffff)
            elif typ == 5:
                loidx=next_low[i]
                if loidx is None or (rels[loidx][1]>>8)!=(info>>8):
                    raise ValueError('unpaired/mismatched HI16 relocation')
                low=ops[loidx]&65535
                low=low-65536 if low&32768 else low
                value=(op&0xffff0000)|(((((op&65535)<<16)+low+delta+32768)>>16)&65535)
            elif typ == 6: value=(op&0xffff0000)|((op+delta)&65535)
            else: raise ValueError(f'unsupported relocation type {typ}')
            where=location(rw,offset)
            struct.pack_into('<I',data,where,value)
            if typ == 2 and text_lo <= value < text_hi and value % 4 == 0:
                seeds.add(value)
            elif typ == 5:
                target = (((op & 65535) << 16) + low + delta) & 0xffffffff
                if text_lo <= target < text_hi and target % 4 == 0:
                    seeds.add(target)
            counts[typ]+=1
            relocated.append((ph[rw][2]+offset,op,value,typ))
        # Fixed-address analysis ELF: no second relocation pass is permitted.
        struct.pack_into('<I',data,shoff+si*40+4,0)
        struct.pack_into('<I',data,shoff+si*40+20,0)
    struct.pack_into('<H',data,16,2)
    struct.pack_into('<I',data,24,BASE+struct.unpack_from('<I',raw,24)[0])
    for i,p in enumerate(ph):
        if p[0] == 1: struct.pack_into('<I',data,phoff+i*32+8,BASE+p[2])
    for i,s in enumerate(sh):
        if s[2]&2: struct.pack_into('<I',data,shoff+i*40+12,BASE+s[3])
    image_size=max(p[2]+p[4] for p in ph if p[0]==1)
    image=bytearray(image_size)
    for p in ph:
        if p[0]==1:image[p[2]:p[2]+p[4]]=data[p[1]:p[1]+p[4]]
    mi=sections['.rodata.sceModuleInfo']
    mod=data[mi[4]:mi[4]+mi[5]]
    executable_end=max(s[3]+s[5] for s in sh if s[2]&4)
    out.mkdir(parents=True,exist_ok=True)
    (out/'max_fixed.elf').write_bytes(data)
    (out/'max_image.bin').write_bytes(image)
    (out/'max_seeds.txt').write_text(''.join(f'{seed:08x}\n' for seed in sorted(seeds)))
    report=dict(source_sha256=hashlib.sha256(raw).hexdigest(),base=BASE,
                entry=BASE+struct.unpack_from('<I',raw,24)[0],
                gp=struct.unpack_from('<I',mod,32)[0],
                executable_end=BASE+executable_end,
                initialized_bytes=image_size,
                memory_bytes=max(p[2]+p[5] for p in ph if p[0]==1),
                relocation_count=sum(counts.values()),relocations_by_type=dict(counts),
                relocation_code_pointers=len(seeds),
                image_sha256=hashlib.sha256(image).hexdigest(),
                fixed_elf_sha256=hashlib.sha256(data).hexdigest())
    (out/'module.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path);p.add_argument('output',type=Path)
    a=p.parse_args();prepare(a.source,a.output)
