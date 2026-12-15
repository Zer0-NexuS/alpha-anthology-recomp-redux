"""Pin Upper's complete original-controller Color Edit sample collection."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT

def main():
 sha=lambda b:hashlib.sha256(b).hexdigest();folder=ROOT/'evidence/upper182/Original_Services_Video01'
 data=(folder/'Upper_All_Original_Previews.bin').read_bytes();assert data[:8]==b'UPNCLR01'and sha(data)=='a8a1deebaa9bbae6b271099c20f590dc9a3029d0447d181b22e135551d4ccbfd'
 coverage=set();poses={};banks={};palettes={};tags={};records=0;ryu=None;at=8;counts={n:6 for n in range(36)}
 while at<len(data):
  c,s,f,n=struct.unpack_from('<BBHI',data,at);packet=data[at+168:at+168+n];at+=168+n
  assert c in counts and s<6 and f<32 and n>=36 and packet[-4:]==b'\0\x80\0\x80'
  assert(c,s,f)not in coverage;coverage.add((c,s,f));records+=1
  if c not in poses:poses[c]=packet
  assert poses[c]==packet
  for k in range(32,n-4,8):
   x,y,code,attr=struct.unpack_from('<4H',packet,k)
   for d,v in[(banks,y>>13&7),(palettes,attr&31),(tags,x>>13)]:d[v]=d.get(v,0)+1
  if(c,s,f)==(0,0,31):ryu=packet
 assert at==len(data)and records==6912 and len(coverage)==36*6*32
 frames=(ROOT/'cache/menu/native-options/upper-frames.bin').read_bytes();assert sha(frames)=='3c603c777aad16de2fc8a65c5c7382864c1650d21d8891c8126cb8d789e2ce74'
 expected=[((352+dx)&1023,(192+dy)&1023)for dx,dy in struct.iter_unpack('<hh',frames[:44])]
 positions=[(x&1023,y&1023)for k in range(32,len(ryu)-4,8)for x,y,_,_ in[struct.unpack_from('<4H',ryu,k)]]
 assert positions==expected and len(set(expected))==11
 receipt=json.loads((folder/'Candidate_Receipt.json').read_text());assert receipt['exit_code']==0
 proof={'module_sha256':'da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d','original_records_sha256':sha(data),'original_records_bytes':len(data),'records':records,'selectable_character_ids':list(counts),'sample_counts':counts,'sample_total':216,'fields_per_sample':32,'record_banks':banks,'record_palettes':palettes,'record_X_tags':tags,'all_32_fields_same_pose_per_character':True,'original_input_only':True,'original_frame_coordinates_sha256':sha(frames),'fixed_data_address':'B04000','Ryu_all11_positions_match_original_fixed_data':True,'source_collection_receipt':receipt,'scope':'All36 original Upper Color entries and six samples; Color coverage is not proof of playable EX access or Windows runtime','generator_sha256':sha(Path(__file__).read_bytes())}
 (ROOT/'cache/tests/upper_color_preview_vectors182.bin').write_bytes(data);(ROOT/'reference/original_upper_color_vectors182.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
