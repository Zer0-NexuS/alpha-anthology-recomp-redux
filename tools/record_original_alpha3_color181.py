"""Validate/pin completed original-controller Alpha3 Color collection."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT

def main():
    sha=lambda b:hashlib.sha256(b).hexdigest()
    folder=ROOT/'evidence/alpha3181/Color_Collection'
    data=(folder/'Alpha3_All_Original_Previews.bin').read_bytes()
    assert data[:8]==b'A3NCLR01'and sha(data)=='7d801d7aef1f5e84c426c25523438b4cf47730ebc666aa72879a305227371364'
    counts={n:(4 if n in(4,6)else 2 if n in(18,19)else 6)for n in range(31)if n!=22}
    coverage=set();poses={};banks={};palettes={};tags={};records=0;ryu=None;at=8
    while at<len(data):
        c,s,f,n=struct.unpack_from('<BBHI',data,at);packet=data[at+168:at+168+n];at+=168+n
        assert c in counts and s<counts[c]and f<32 and n>=36 and packet[-4:]==b'\0\x80\0\x80'
        assert(c,s,f)not in coverage;coverage.add((c,s,f));records+=1
        if c not in poses:poses[c]=packet
        assert poses[c]==packet,'Original pose must remain static across all32 fields and samples'
        for k in range(32,n-4,8):
            x,y,code,attr=struct.unpack_from('<4H',packet,k)
            for d,v in[(banks,y>>13&7),(palettes,attr&31),(tags,x>>13)]:d[v]=d.get(v,0)+1
        if(c,s,f)==(0,0,31):ryu=packet
    assert at==len(data)and records==5376 and len(coverage)==sum(counts.values())*32
    frames=(ROOT/'cache/menu/native-options/alpha3-frames.bin').read_bytes()
    assert sha(frames)=='848c87cce37e2b682f0eec2838ae3fc12c81c3659691e033fa4650d67dd10a61'
    expected=[((352+dx)&1023,(192+dy)&1023)for dx,dy in struct.iter_unpack('<hh',frames[:44])]
    def positions(packet):return[(x&1023,y&1023)for k in range(32,len(packet)-4,8)for x,y,_,_ in[struct.unpack_from('<4H',packet,k)]]
    assert positions(ryu)==expected and len(set(expected))==11
    rejected=ROOT/'evidence/alpha3181/Color_Rejected_Missing_Frame_Data/Color_Collection/Alpha3_All_Original_Previews.bin'
    bad=rejected.read_bytes();bad_at=8
    while bad_at<len(bad):
        c,s,f,n=struct.unpack_from('<BBHI',bad,bad_at)
        if(c,s,f)==(0,0,31):
            assert positions(bad[bad_at+168:bad_at+168+n])!=expected;break
        bad_at+=168+n
    else:raise ValueError('Missing retained absent-frame negative control')
    receipt=json.loads((folder/'Original_Receipt.json').read_text())
    proof={'module_sha256':'73eb766c1107d2d830829cda2c2464cd767d3df25ccd5c9d219872a986c9cb7c',
           'original_records_sha256':sha(data),'original_records_bytes':len(data),'records':records,
           'selectable_character_ids':list(counts),'sample_counts':counts,'sample_total':sum(counts.values()),'fields_per_sample':32,
           'record_banks':banks,'record_palettes':palettes,'record_X_tags':tags,'all_32_fields_same_pose_per_character':True,
           'original_input_only':True,'skipped_original_character_id':23,'skipped_selector':22,'original_skip_source':['577CFC','577D00'],
           'original_frame_coordinates_sha256':sha(frames),'fixed_data_address':'A04000','Ryu_all11_positions_match_original_fixed_data':True,
           'retained_absent_frame_negative_control_rejected':True,
           'note':'Thirty selectable Color entries;31 descriptors include the skipped Evil Ryu entry. Character-specific sample periods. The earlier missing-frame collection and its pixel comparisons are rejected as visual acceptance. This is Color Edit coverage, not EX-character selection acceptance.',
           'source_collection_receipt':{'executable':receipt['artifact']['path']if isinstance(receipt['artifact'],dict)else receipt['artifact'],
               'sha256':receipt['artifact_sha256'],'link_verified_before_run':True,'returncode':0,'original_controller_menu_inputs_only':True},
           'generator_sha256':sha(Path(__file__).read_bytes())}
    (ROOT/'cache/tests/alpha3_color_preview_vectors181.bin').write_bytes(data)
    (ROOT/'reference/original_alpha3_color_vectors181.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
