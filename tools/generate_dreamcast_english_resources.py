#!/usr/bin/env python3
"""Generate guarded data-only story localization from preserved original resources."""
import hashlib,json,re,struct
from pathlib import Path
from build_naomi_check import ROOT

def sha(data):return hashlib.sha256(data).hexdigest()
def generate():
 record=json.loads((ROOT/'reference/dreamcast_english_resources.json').read_text());out=ROOT/'cache/aot/dreamcast_english';out.mkdir(parents=True,exist_ok=True);arrays=[];entries=[];provenance=[]
 for f in record['resource_records']:
  if not re.fullmatch('/OP[0-9A-F]{2}.PAC',f['name']):continue
  r=next(c for c in f['chunks']if c['key']=='04000015');stem=r['resource_stem'];cache=ROOT/'cache/dreamcast/english_donor';before=(cache/(stem+'_japanese.bin')).read_bytes();donor=(cache/(stem+'_usa.bin')).read_bytes();assert sha(before)==r['japanese_sha256']and sha(donor)==r['usa_sha256'];assert len(donor)<=len(before)and len(before)==2652
  assert len(before)-0x934==4*74 and len(donor)-0x934==4*69
  # Retain Matching's native 74-byte paragraph addressing. Each USA ASCII
  # paragraph is 69 bytes; padding belongs between paragraphs, not at EOF.
  after=donor[:0x934]+b''.join(donor[0x934+i*69:0x934+(i+1)*69].ljust(74,b'\0')for i in range(4));assert len(after)==len(before);index=len(entries)
  for label,data in [('before',before),('after',after)]:arrays.append('inline constexpr std::uint8_t '+label+str(index)+'[]={'+','.join(map(str,data))+'};')
  entries.append('{'+str(f['japanese_lba']*2048+r['japanese_offset'])+'ull,'+str(len(before))+',before'+str(index)+',after'+str(index)+',0x934,'+str(len(after)-0x934)+'}')
  provenance.append(dict(name=f['name'],lba=f['japanese_lba'],file_offset=r['japanese_offset'],source_bytes=len(before),donor_bytes=len(donor),original_sha256=sha(before),donor_sha256=sha(donor),padded_english_sha256=sha(after),original_pac_header_and_other_chunks_unchanged=True,original_paragraph_stride=74,donor_paragraph_stride=69,paragraphs_repacked=4))
 assert len(entries)==36
 # Keep the original Japanese PAC allocations and append USA quote data only.
 victory_patches=[]
 for f in record['resource_records']:
  if not re.fullmatch('/WIN[0-9A-F]{2}.PAC',f['name']):continue
  r=next(c for c in f['chunks']if c['key']=='00000000');stem=r['resource_stem'];cache=ROOT/'cache/dreamcast/english_donor';before=(cache/(stem+'_japanese.bin')).read_bytes();donor=(cache/(stem+'_usa.bin')).read_bytes();assert sha(before)==r['japanese_sha256']and sha(donor)==r['usa_sha256'];assert len(donor)<=len(before)<=4096
  after=donor.ljust(len(before),b'\0');index=len(entries)
  for label,data in [('before',before),('after',after)]:arrays.append('inline constexpr std::uint8_t '+label+str(index)+'[]={'+','.join(map(str,data))+'};')
  entries.append('{'+str(f['japanese_lba']*2048+r['japanese_offset'])+'ull,'+str(len(before))+',before'+str(index)+',after'+str(index)+',0,'+str(len(after))+'}')
  row=dict(name=f['name'],lba=f['japanese_lba'],file_offset=r['japanese_offset'],source_bytes=len(before),donor_bytes=len(donor),original_sha256=sha(before),donor_sha256=sha(donor),padded_english_sha256=sha(after),original_pac_header_and_other_chunks_unchanged=True);provenance.append(row);victory_patches.append(row)
 assert len(victory_patches)==37 and len(entries)==73
 # Localized menu graphics/layouts share their original master resource IDs.
 # Preserve the Matching menu's identical control metadata (MSEL9, WORLD6,
 # MEMORY0400001C), replacing the paired English graphics/layout group only.
 menu_rows=[]
 for f in record['resource_records']:
  if f['name']not in ['/MSEL.PAC','/OPT.PAC','/WORLD.PAC','/MEMORY.PAC','/WR_LOAD.PAC']:continue
  for r in f['chunks']:
   if r['identical']:continue
   assert r.get('japanese_bytes')and r.get('usa_bytes')
   if r['usa_bytes']>r['japanese_bytes']:
    menu_rows.append(dict(name=f['name'],key=r['key'],status='needs_preserved_padded_slot_and_size_header_adapter'));continue
   stem=r['resource_stem'];cache=ROOT/'cache/dreamcast/english_donor';before=(cache/(stem+'_japanese.bin')).read_bytes();donor=(cache/(stem+'_usa.bin')).read_bytes();assert sha(before)==r['japanese_sha256']and sha(donor)==r['usa_sha256'];after=donor.ljust(len(before),b'\0');index=len(entries)
   for label,data in [('before',before),('after',after)]:arrays.append('inline constexpr std::uint8_t '+label+str(index)+'[]={'+','.join(map(str,data))+'};')
   entries.append('{'+str(f['japanese_lba']*2048+r['japanese_offset'])+'ull,'+str(len(before))+',before'+str(index)+',after'+str(index)+',0,0}')
   row=dict(name=f['name'],key=r['key'],lba=f['japanese_lba'],file_offset=r['japanese_offset'],source_bytes=len(before),donor_bytes=len(donor),original_sha256=sha(before),donor_sha256=sha(donor),padded_english_sha256=sha(after),original_pac_header_and_other_chunks_unchanged=True,word_text_parser=False);provenance.append(row);menu_rows.append(dict(name=f['name'],key=r['key'],status='adapted_with_original_allocation'))
 # WR_LOAD's English graphic stream is longer but fits the same sector slot.
 # Update only its original size word; every following chunk retains its LBA.
 menu_slot_file=ROOT/'reference/dreamcast_menu_slot_adapters.json'
 if menu_slot_file.exists():
  for r in json.loads(menu_slot_file.read_text())['resources']:
   cache=ROOT/'cache/dreamcast/english_donor';before=(cache/r['slot_source']).read_bytes();donor=(cache/r['donor_source']).read_bytes();assert sha(before)==r['slot_sha256']and sha(donor)==r['donor_sha256'];assert len(donor)<=len(before)==r['slot_bytes'];after=donor.ljust(len(before),b'\0')
   for offset,old,new in [(r['slot_offset'],before,after),(r['header_size_offset'],bytes(r['header_before']),struct.pack('<I',len(donor)))]:
    index=len(entries)
    for label,data in [('before',old),('after',new)]:arrays.append('inline constexpr std::uint8_t '+label+str(index)+'[]={'+','.join(map(str,data))+'};')
    entries.append('{'+str(r['lba']*2048+offset)+'ull,'+str(len(old))+',before'+str(index)+',after'+str(index)+',0,0}')
   menu_rows=[m for m in menu_rows if (m['name'],m['key'])!=(r['name'],r['key'])];menu_rows.append(dict(name=r['name'],key=r['key'],status='adapted_with_preserved_sector_slot_and_size_word',slot_bytes=r['slot_bytes'],english_bytes=len(donor)))
   provenance.append(dict(r,original_sector_allocations_unchanged=True,word_text_parser=False))
 # Native startup warnings are a separate prebuilt PVR atlas in INIT.PAC.
 # The English atlas is baked offline from the supplied font coverage; the
 # running game still uploads and renders the original ARGB4444 texture format.
 startup=json.loads((ROOT/'reference/dreamcast_autoload_english.json').read_text());before=(ROOT/startup['original_source']).read_bytes();after=(ROOT/startup['english_source']).read_bytes();assert len(before)==len(after)==startup['bytes']and sha(before)==startup['original_sha256']and sha(after)==startup['english_sha256'];index=len(entries)
 for label,data in [('before',before),('after',after)]:arrays.append('inline constexpr std::uint8_t '+label+str(index)+'[]={'+','.join(map(str,data))+'};')
 entries.append('{'+str(startup['lba']*2048+startup['file_offset'])+'ull,'+str(len(before))+',before'+str(index)+',after'+str(index)+',0,0}')
 provenance.append(dict(startup,word_text_parser=False));menu_rows.append(dict(name=startup['name'],key=startup['key'],status='adapted_native_english_startup_atlas',message_states=9,original_pvr_allocation=True))
 # Selection mode/ISM tiles and map names come from the original USA SELECT
 # resource. Its formation IDs are adapted offline to Matching's original IDs;
 # every subresource is repacked within the original whole-file allocation.
 selection=json.loads((ROOT/'reference/dreamcast_selection_english.json').read_text())
 before=(ROOT/selection['original_source']).read_bytes();after=(ROOT/selection['english_source']).read_bytes()
 assert len(before)==len(after)==selection['bytes']and sha(before)==selection['original_sha256']and sha(after)==selection['english_sha256']
 index=len(entries)
 for label,data in [('before',before),('after',after)]:arrays.append('inline constexpr std::uint8_t '+label+str(index)+'[]={'+','.join(map(str,data))+'};')
 entries.append('{'+str(selection['lba']*2048)+'ull,'+str(len(before))+',before'+str(index)+',after'+str(index)+',0,0}')
 provenance.append(dict(selection,word_text_parser=False));menu_rows.append(dict(name='/SELECT.PAC',status='adapted_original_usa_mode_ism_map_art',matching_frame_ids_preserved=True,original_sector_allocation=True,visual_verification_pending=selection['visual_verification_pending']))
 jp=(ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN').read_bytes();usa=(ROOT/'cache/dreamcast/alpha3usa/1ST_READ.BIN').read_bytes();base=0x8c010000
 original=json.loads((ROOT/'reference/dreamcast_usa_input.json').read_text());assert sha(usa)==original['selected']['/1ST_READ.BIN']['sha256'];assert sha(jp)=='497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9'
 read=lambda b,a:struct.unpack_from('<I',b,a-base)[0]
 jroot=read(jp,0x8c02e048);uroot=read(usa,0x8c0297a8);assert jroot==0x8c10b9e0;tables={};table_provenance=[]
 for character in range(38):
  jtable=read(jp,jroot+4*character);utable=read(usa,uroot+4*character);offsets=struct.unpack_from('<8H',usa,utable-base)
  assert jtable not in tables or tables[jtable]==offsets;tables[jtable]=offsets
  script_path=ROOT/'cache/dreamcast/english_donor'/f'WIN{character:02X}_PAC_00000000_usa.bin'
  if script_path.exists():
   script=script_path.read_bytes()
   if character!=0x25:
    for offset in offsets:assert (offset&~1)+3<len(script)
   # Standalone WIN25 does not bind this source table in either release;
   # preserve the original table alias and record the unverified asset binding.
  else:assert character==0x13  # source table retained; no standalone WIN13 asset
  table_provenance.append(dict(character=character,japanese_table=hex(jtable),usa_table=hex(utable),usa_offsets=list(offsets),standalone_file_binding_verified=character not in (0x13,0x25)))
 assert len(tables)==33
 table_text='struct VictoryTable {std::uint32_t original_table;std::uint16_t offsets[8];};\ninline constexpr VictoryTable victory_tables[]={'+','.join('{'+hex(k)+'u,{'+','.join(map(str,v))+'}}'for k,v in sorted(tables.items()))+'};\n'
 text='#pragma once\n#include <cstdint>\nnamespace alpha::dreamcast::english_resources {\nstruct Patch {std::uint64_t disk;unsigned bytes;const std::uint8_t *before,*after;unsigned text_offset,text_bytes;};\n'+'\n'.join(arrays)+'\ninline constexpr Patch patches[]={\n'+',\n'.join(entries)+'\n};\n'+table_text+'}\n'
 p=out/'english_resources_data.h'
 if not p.exists()or p.read_text()!=text:p.write_text(text)
 (out/'resources.json').write_text(json.dumps(dict(story_slots=36,victory_slots=37,menu_resources=menu_rows,usa_victory_quotes=8,victory_offset_tables=table_provenance,english_resource_groups_integrated=True,original_matching_media_unchanged=True,source_checks=True,parser_scoped_by_verified_text_content=True,resources=provenance,generated_header_sha256=sha(text.encode())),indent=2)+'\n');return out
if __name__=='__main__':print(generate())
