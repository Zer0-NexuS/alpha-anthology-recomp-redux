"""Own original Hyper version/EX tables; data audit, never playable acceptance."""
import hashlib,json
from pathlib import Path
from verified_module import ROOT,load_module
def main():
 _,module=load_module(544);program=(ROOT/'cache/anthology/recovered_ro9/program.bin').read_bytes();sha=lambda b:hashlib.sha256(b).hexdigest()
 assert sha(module)=='4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43'and sha(program)=='e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9'
 tables={};identities=[]
 for name,source,native,digest in [('normal',0x5c5380,0xab240,'e30f08b6a77bf9c04eaebc4dab0820affc02d4a1ec2ab8e2f05d2441e2d355fc'),('Start',0x5c5420,0xab2e0,'5795f0235ed50749b860c1b9a81ce734904f916866dde24e7e0cee14ff09ac1a')]:
  data=module[source-0x1f0000:source-0x1f0000+160];assert sha(data)==digest
  swapped=bytes(v for n in range(0,160,2)for v in data[n:n+2][::-1]);assert program[native:native+160]==swapped
  tables[name]=[list(data[n*4:n*4+4])for n in range(40)];identities.append({'table':name,'source':f'{source:X}','native':f'{native:X}','bytes':160,'source_sha256':digest,'native_word_swap_exact':True})
 bases=sorted(int(p.stem)for p in(ROOT/'tests/hyper_reference_inputs').glob('*.txt')if p.stem.isdigit());assert len(bases)==33
 variants=[]
 for base in bases:
  for column,(normal,extra)in enumerate(zip(tables['normal'][base],tables['Start'][base])):
   if normal!=255 and extra!=255 and extra!=normal:
    variants.append({'base_character':base,'version_column':column,'normal_id':normal,'Start_id':extra,'known_source_data_issue':extra in [0x58,0x59],'fresh_controller_replay_verified':False})
 proof={'module':544,'module_sha256':sha(module),'program_sha256':sha(program),'tables':identities,'raw_rows':tables,'retained_default_grid_movies':bases,'fixed_grid_entries':33,'version_columns_are_compressed_per_character_not_global_family_indices':True,'distinct_Start_table_variants':variants,'source_reference':'third_party/hsfa/docs/rapports/recherche/A-PERSOS-CACHES.md sections9.1-9.3','source_reference_not_fresh_native_runtime_proof':True,'known_source_data_issue_ids':['58','59'],'source_issue_note':'Retained source report describes incomplete original PS2 Alpha2 EX Bison/Sagat data; confirm actual scope before treating these as supported playable characters. Do not substitute another title artwork or invent missing versions.','data_only':True,'playable_roster_verified':False,'default_unlock_runtime_verified':False,'game_program_modified':False,'script_sha256':sha(Path(__file__).read_bytes())}
 out=ROOT/'evidence/hyper183/Default_Roster_Source_Audit.json';out.write_text(json.dumps(proof,indent=2)+'\n');print(json.dumps({'fixed_entries':33,'Start_variants':len(variants),'variants':variants,'data_only':True},indent=2))
if __name__=='__main__':main()
