#!/usr/bin/env python3
"""Import original USA selection/map art while retaining Matching's frame IDs.

The donor adds five formation IDs. Align the original descriptor sequences,
retain every Matching ID, and losslessly share identical formation payloads.
Original compressed tiles, palettes and PVRs remain donor bytes. The requested
map text removal adds offline tiles and changes only the title band; existing
English lettering stays exact. The PAC fits the original Japanese allocation.
"""
import difflib,hashlib,json,struct
from pathlib import Path
from build_naomi_check import ROOT
from inventory_dreamcast_english import chunks
from dreamcast_selection_tiles import clear_map_japanese
def sha(b):return hashlib.sha256(b).hexdigest()
def formations(b):
    header=struct.unpack_from('<I',b)[0];assert header%12==0
    count=header//12;offsets=[struct.unpack_from('<I',b,i*12)[0]for i in range(count)]
    assert min(offsets)==header and max(offsets)<len(b)
    points=sorted(set(offsets));ends=dict(zip(points,points[1:]+[len(b)]))
    return [(b[i*12+4:i*12+12],b[offset:ends[offset]])for i,offset in enumerate(offsets)]
def build_formations(rows):
    table=bytearray(len(rows)*12);payload=bytearray();seen={}
    for i,(metadata,data)in enumerate(rows):
        if data not in seen:seen[data]=len(table)+len(payload);payload.extend(data)
        struct.pack_into('<I',table,i*12,seen[data]);table[i*12+4:i*12+12]=metadata
    result=bytes(table+payload);assert formations(result)==rows;return result
def main():
    jp=(ROOT/'cache/dreamcast/zero3ms/SELECT.PAC').read_bytes();donor_path=ROOT/'cache/dreamcast/alpha3usa/SELECT.PAC';usa=donor_path.read_bytes()
    assert len(jp)==1146880 and len(usa)==1153024 and sha(usa)=='8462d74b4f134b94f38f7cbc3408606ab9998e14e004356296626bac0c0577e8'
    j,u=chunks(jp),chunks(usa);assert list(j)==list(u)
    before=formations(j[0x01000008]['data']);donor=formations(u[0x01000008]['data']);assert len(before)==1247 and len(donor)==1252
    matcher=difflib.SequenceMatcher(None,[m for m,_ in before],[m for m,_ in donor],autojunk=False);mapping={};deleted=[];inserted=[];replaced=[]
    for tag,a,b,c,d in matcher.get_opcodes():
        if tag in ('equal','replace'):
            assert b-a==d-c
            mapping.update(zip(range(a,b),range(c,d)))
            if tag=='replace':replaced.extend(range(a,b))
        elif tag=='delete':deleted.extend(range(a,b))
        else:inserted.extend(range(c,d))
    assert deleted==[238,579]
    #238 is an exact duplicate of Matching47, already present as USA47.
    assert before[238]==before[47]and donor[47]==before[47];mapping[238]=47
    # Matching retains two native aliases for this ISM descriptor, while USA
    # has one localized descriptor at585. Keep both original addressable IDs.
    assert before[579][0]==before[580][0]==donor[585][0]
    mapping[579]=585
    assert set(mapping)==set(range(1247))
    localized=[donor[mapping[i]]for i in range(1247)]
    localized,adapted_pixels,map_removal=clear_map_japanese(localized,u[0x02000008]['data'])
    adapted_metadata=build_formations(localized)
    replacements={key:row['data']for key,row in u.items()};replacements[0x01000008]=adapted_metadata;replacements[0x02000008]=adapted_pixels
    assert len(formations(replacements[0x0100000b]))==len(formations(j[0x0100000b]['data']))==190
    for key in range(0x10000800,0x10000806):assert j[key]['data']==u[key]['data']
    after=bytearray(jp[:2048]);at=2048;resources=[]
    for i,key in enumerate(j):
        b=replacements[key];struct.pack_into('<II',after,8+i*8,key,len(b));after.extend(b);after.extend(bytes((-len(b))%2048))
        resources.append(dict(key=f'{key:08x}',offset=at,bytes=len(b),sha256=sha(b),donor_byte_identical=key not in (0x01000008,0x02000008)));at=len(after)
    assert len(after)<=len(jp);packed=len(after);after.extend(bytes(len(jp)-len(after)));after=bytes(after)
    parsed=chunks(after)
    for key,b in replacements.items():assert parsed[key]['data']==b
    cache=ROOT/'cache/dreamcast/english_selection';cache.mkdir(exist_ok=True)
    (cache/'SELECT_english.pac').write_bytes(after)
    record=dict(original_source='cache/dreamcast/zero3ms/SELECT.PAC',donor_source=str(donor_path.relative_to(ROOT)),english_source='cache/dreamcast/english_selection/SELECT_english.pac',lba=545671,bytes=len(jp),original_sha256=sha(jp),donor_sha256=sha(usa),english_sha256=sha(after),packed_bytes=packed,original_sector_allocation_preserved=True,matching_frames=1247,donor_frames=1252,frame_ids_preserved=True,frame_mapping=[mapping[i]for i in range(1247)],localized_descriptor_ids=replaced,unreferenced_donor_insertions=inserted,matching_aliases={'238':47,'579':585},unchanged_formation_payloads_match_selected_donor=True,donor_original_tile_payloads_and_palettes_unchanged=True,map_japanese_removal=map_removal,map_frames=190,resources=resources,visual_verification_pending=True)
    verification=ROOT/'evidence/dreamcast15/English_Selection_Verification.json'
    if verification.exists():
        checked=json.loads(verification.read_text())
        record['visual_verification_pending']=not(checked.get('passed')and checked.get('english_sha256')==record['english_sha256'])
    (ROOT/'reference/dreamcast_selection_english.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps({k:v for k,v in record.items()if k not in ['frame_mapping','resources']},indent=2))
if __name__=='__main__':main()
