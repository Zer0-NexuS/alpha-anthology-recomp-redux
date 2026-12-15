"""Pin the complete original-input Gem Color collection, without visual claims."""
import hashlib,json,struct
from pathlib import Path
from verified_module import ROOT
def main():
    sha=lambda b:hashlib.sha256(b).hexdigest();folder=ROOT/'evidence/gemfighter184/Original_Color_Collection01'
    blob=(folder/'GemFighter_All_Original_Previews.bin').read_bytes()
    assert len(blob)==447496 and sha(blob)=='b9b2c61db97ae27bf17c3fadcff645e9e8671b8694889199de54e27a61a2dbdc'and blob[:8]==b'GEMCLR01'
    receipt=json.loads((folder/'Verification.json').read_text());assert receipt['passed']and receipt['builder_exit_observed']==0 and receipt['current_link_verified']
    at=8;coverage=set();poses={};banks={};palettes={};tags={}
    while at<len(blob):
        character,sample,field,size=struct.unpack_from('<BBHI',blob,at);objects=blob[at+168:at+168+size];at+=168+size
        assert character<12 and sample<4 and field<32 and len(objects)==size and size>36 and objects[-4:]==b'\0\x80\0\x80'
        assert(character,sample,field)not in coverage;coverage.add((character,sample,field))
        if character not in poses:poses[character]=objects
        assert poses[character]==objects,'Own original pose changed during its32fields/samples'
        for o in range(32,size-4,8):
            x,y,code,attr=struct.unpack_from('<4H',objects,o)
            for d,k in[(banks,y>>13&7),(palettes,attr&31),(tags,x>>13)]:d[k]=d.get(k,0)+1
    assert at==len(blob)and len(coverage)==1536 and set(banks)=={0,2}and set(tags)=={7}and set(palettes)=={2}
    proof={'module':536,'module_sha256':'4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984',
           'original_records_sha256':sha(blob),'original_records_bytes':len(blob),'records':1536,'characters':12,'samples':4,'fields_per_sample':32,
           'original_input_only':True,'all_32_fields_same_pose_per_character':True,'record_banks':banks,'record_palettes':palettes,'record_X_tags':tags,
           'source_collection_receipt':receipt,'source_banks':{'0':537,'2':539},'actual_SDL_pixels_verified':False,'playable_roster_unlock_verified':False,
           'generator_sha256':sha(Path(__file__).read_bytes())}
    (ROOT/'cache/tests/gemfighter_color_preview_vectors184.bin').write_bytes(blob);(ROOT/'reference/original_gemfighter_color_vectors184.json').write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
