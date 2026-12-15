"""Bounded Capcom PAC and 16x16 PAL4 sprite codecs observed in both uploads.

No resampling. PSP is row-major PAL4; the retail SH-4 decoder produces
PowerVR Morton-order PAL4. Offsets refer to independently decoded tiles.
"""
import struct
from pathlib import Path

def read_pac(path):
    data=Path(path).read_bytes()
    if len(data)<2048: raise ValueError('short PAC')
    count,payload=struct.unpack_from('<II',data)
    if count>255 or payload!=len(data)-2048: raise ValueError('PAC directory/length')
    entries=[];offset=2048;seen=set()
    for i in range(count):
        tag,size=struct.unpack_from('<II',data,8+i*8)
        if tag in seen or offset+size>len(data): raise ValueError('PAC entry')
        seen.add(tag);entries.append((tag,data[offset:offset+size]))
        offset+=(size+2047)&~2047
    if offset!=len(data): raise ValueError('PAC trailing bytes')
    return entries

def write_pac(path, entries):
    header=bytearray(2048);payload=bytearray()
    for i,(tag,data) in enumerate(entries):
        struct.pack_into('<II',header,8+i*8,tag,len(data))
        payload.extend(data);payload.extend(bytes((-len(data))%2048))
    struct.pack_into('<II',header,0,len(entries),len(payload))
    Path(path).write_bytes(header+payload)

def decode_tile(data,offset,limit=128):
    out=bytearray();start=offset
    while len(out)<limit:
        if offset>=len(data):raise ValueError('short flags')
        flags=data[offset];offset+=1
        for bit in range(8):
            if offset>=len(data):raise ValueError('short token')
            value=data[offset];offset+=1
            if flags>>bit&1:
                distance,count=value>>4,value&15
                if distance:
                    if not count or distance>len(out):raise ValueError('invalid backreference')
                    for _ in range(count):out.append(out[-distance])
                else:
                    if offset>=len(data):raise ValueError('short repeat')
                    out.extend([data[offset]]*(count+1));offset+=1
            else:out.append(value)
            # The retail routine stops on bit 7 of the byte count. Some original
            # encodings write one padding byte beyond the 128-byte tile.
            if len(out)>=limit:break
    if len(out)>limit+1:raise ValueError('unexpected tile overrun')
    return bytes(out[:limit]),offset-start

def decode_bank(data):
    if len(data)<4:raise ValueError('empty bank')
    first=struct.unpack_from('<I',data)[0]
    if first%4 or not 4<=first<=len(data):raise ValueError('tile directory')
    tiles=[]
    for (offset,) in struct.iter_unpack('<I',data[:first]):
        if not first<=offset<len(data):raise ValueError('tile offset')
        tiles.append(decode_tile(data,offset)[0])
    return tiles

def encode_tile(tile):
    """Greedy valid retail LZ/RLE. Never writes beyond the tile boundary."""
    out=bytearray();pos=0
    while pos<len(tile):
        flag_pos=len(out);out.append(0)
        for bit in range(8):
            best_len=0;best_dist=0
            for distance in range(1,min(pos,15)+1):
                length=0
                while length<15 and pos+length<len(tile) and tile[pos+length]==tile[pos+length-distance]:length+=1
                if length>best_len:best_len,best_dist=length,distance
            repeat=1
            while repeat<16 and pos+repeat<len(tile) and tile[pos+repeat]==tile[pos]:repeat+=1
            if repeat>=3 and repeat>best_len+1:
                out[flag_pos]|=1<<bit;out.extend((repeat-1,tile[pos]));pos+=repeat
            elif best_len>=2:
                out[flag_pos]|=1<<bit;out.append(best_dist*16+best_len);pos+=best_len
            else:out.append(tile[pos]);pos+=1
            if pos==len(tile):break
    assert decode_tile(out,0)[0]==tile
    return bytes(out)

def encode_bank(tiles):
    table=bytearray(len(tiles)*4);streams=bytearray();offsets={}
    for i,tile in enumerate(tiles):
        if tile not in offsets:
            offsets[tile]=len(table)+len(streams);streams.extend(encode_tile(tile))
        struct.pack_into('<I',table,i*4,offsets[tile])
    data=bytes(table+streams)
    if decode_bank(data)!=tiles:raise ValueError('bank round trip')
    return data

def spread(n):return sum(((n>>i)&1)<<(i*2) for i in range(4))
MORTON=[spread(y)|(spread(x)<<1) for y in range(16) for x in range(16)]
def twiddle(tile):
    out=bytearray(128)
    for src,dst in enumerate(MORTON):
        out[dst//2]|=((tile[src//2]>>(4*(src&1)))&15)<<(4*(dst&1))
    return bytes(out)

def swap_red_blue_1555(data):
    out=bytearray()
    for (color,) in struct.iter_unpack('<H',data):
        out.extend(struct.pack('<H',(color&0x83e0)|((color&31)<<10)|((color>>10)&31)))
    return bytes(out)
