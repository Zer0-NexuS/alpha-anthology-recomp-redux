"""Offline SELECT tile adapter; never linked into a game player.

The codec is the original native function at8c0101b4: eight low-first flag
bits select literals or a four-bit distance/length pair; distance0 repeats
one byte length+1 times. A tile is128 bytes in16x16 twiddled four-bit form.
"""
import struct


def unpack_tile(data):
    out=bytearray();at=flags=bits=0
    while len(out)<128:
        if not bits:flags=data[at];at+=1;bits=8
        value=data[at];at+=1
        if flags&1:
            distance,count=value>>4,value&15
            if distance:
                assert not count or distance<=len(out)
                for _ in range(count):out.append(out[-distance])
            else:
                out.extend(bytes([data[at]])*(count+1));at+=1
        else:out.append(value)
        flags>>=1;bits-=1
    assert len(out)==128 and at<=len(data)
    return bytes(out)


def pack_tile(raw):
    assert len(raw)==128
    output=bytearray();at=0
    while at<len(raw):
        flag_at=len(output);output.append(0);flags=0
        for bit in range(8):
            if at==len(raw):break
            repeat=1
            while repeat<min(16,len(raw)-at)and raw[at+repeat]==raw[at]:repeat+=1
            count=distance=0
            for candidate in range(1,min(15,at)+1):
                n=0
                while n<min(15,len(raw)-at)and raw[at+n]==raw[at+n-candidate]:n+=1
                if n>count:count,distance=n,candidate
            if repeat>=3 and repeat>=count:
                flags|=1<<bit;output.extend((repeat-1,raw[at]));at+=repeat
            elif count>=2:
                flags|=1<<bit;output.append(distance*16+count);at+=count
            else:output.append(raw[at]);at+=1
        output[flag_at]=flags
    assert unpack_tile(output)==raw
    return bytes(output)


def tile_stream(data):
    header=struct.unpack_from('<I',data)[0];assert header%4==0
    count=header//4;offsets=list(struct.unpack_from(f'<{count}I',data))
    assert offsets==sorted(offsets)and offsets[0]==header
    return [data[a:b]for a,b in zip(offsets,offsets[1:]+[len(data)])]


def pack_stream(tiles):
    header=bytearray(len(tiles)*4);payload=bytearray()
    for i,data in enumerate(tiles):
        struct.pack_into('<I',header,i*4,len(header)+len(payload));payload.extend(data)
    return bytes(header+payload)


def twiddle(x,y):
    return sum(((y>>bit)&1)<<(bit*2)|((x>>bit)&1)<<(bit*2+1)for bit in range(4))


def clear_map_japanese(rows,pixels):
    """Clear the Japanese title band; preserve the original English country.

    All31 Japanese title variants share a14x2-tile banner. Glyphs end atrow17;
    English country lettering begins atrow19. The original blank tiles supply
    the exact background atrows0..17. Every pixel atrow18 onward stays exact.
    Frame IDs and edge tiles stay intact, including the repeated map layouts.
    """
    encoded=tile_stream(pixels);decoded=[unpack_tile(t)for t in encoded]
    existing={raw:i for i,raw in reversed(list(enumerate(decoded)))}
    blank_top=bytes.fromhex('001d2e')+bytes.fromhex('001e0e')*12+bytes.fromhex('001d6e')
    changed=[];output=[];original_count=len(encoded)
    for frame,(metadata,data)in enumerate(rows):
        banner=metadata[:2]==b'\x0e\x02'and len(data)==84
        if not banner:output.append((metadata,data));continue
        after=bytearray(data)
        after[:42]=blank_top
        for cell in range(14,28):
            tile=int.from_bytes(data[cell*3:cell*3+2],'big');attribute=data[cell*3+2]
            raw=bytearray(decoded[tile])
            bottom=decoded[0x24 if cell==14 else 0x30 if cell==27 else 0x25]
            # Preserve the original source orientation, palette and all other
            # pixels, including English letters and their shaded outline.
            for y in range(2):
                for x in range(16):
                    source=twiddle(x,y);value=(bottom[source//2]>>(4*(source&1)))&15
                    xx=15-x if attribute&64 else x;yy=15-y if attribute&128 else y
                    n=twiddle(xx,yy);raw[n//2]=(raw[n//2]&~(15<<(4*(n&1))))|(value<<(4*(n&1)))
            raw=bytes(raw)
            if raw not in existing:
                existing[raw]=len(encoded);decoded.append(raw);encoded.append(pack_tile(raw))
            after[cell*3:cell*3+2]=existing[raw].to_bytes(2,'big')
        output.append((metadata,bytes(after)));changed.append(frame)
    assert len(changed)>100 and len(encoded)<0x8000
    return output,pack_stream(encoded),dict(
        removed='Japanese map title artwork only',english_country_pixels_preserved=True,
        title_rows=[0,17],unchanged_rows_from=18,original_tiles=original_count,
        appended_tiles=len(encoded)-original_count,banner_frames=changed,
        original_tile_payloads_unchanged=encoded[:original_count]==tile_stream(pixels),
        codec_original_function='8c0101b4',runtime_decoder_added=False)
