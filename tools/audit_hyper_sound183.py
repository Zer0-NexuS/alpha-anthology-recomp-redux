"""Pin Hyper's original Sound Option play/stop service calls, source only."""
import hashlib,json
from pathlib import Path
from verified_module import ROOT,load_module
def main():
 _,module=load_module(544);sha=lambda b:hashlib.sha256(b).hexdigest()
 assert sha(module)=='4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43'
 pins={0x2548a0:'0070033c1411638c90006484',0x2174e8:'001003240070023c2c1143ac0070023c',0x2174fc:'d4db150c000000000400001000000000',0x217538:'64dc150c000000002000001000000000',0x576f50:'f0ffbd270000bfff0070023c1411428c',0x577190:'f0ffbd270000bffffcdc150c00000000'}
 for at,data in pins.items():assert module[at-0x1f0000:at-0x1f0000+len(data)//2].hex()==data
 report={'module':544,'module_sha256':sha(module),'source_pins':{f'{at:X}':data for at,data in pins.items()},'play_service':'576F50','stop_service':'577190','original_sound_test_request_flag_at':'7000112C','original_sound_test_request_flag':4096,'play_callback_observes_original_request_before_own_helper':True,'runtime_PCM_verified':False,'original_DEFAULT_region_reader':{'source':'2548A0','native_RAM_offset':'90','source_region_table':'6666A0','PS2_menu_native_region_address':'B88090','native_game_region_address':'FF8090','actual_runtime_verified':False},'script_sha256':sha(Path(__file__).read_bytes())}
 (ROOT/'evidence/hyper183/Original_Sound_Service_Audit.json').write_text(json.dumps(report,indent=2)+'\n');print('Hyper original Sound Option play/stop source pins verified')
if __name__=='__main__':main()
