"""Audit Hyper's own immutable OPTION source; no runtime completion claim."""
import hashlib,json,struct,sys,unicodedata
from pathlib import Path
from verified_module import ROOT,load_module
import generate_original_options157 as compiler
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips
BASE=0x1f0000
LO,HI=0x214ab0-BASE,0x219140-BASE
SCHEDULER={0x22f660:'create_task',0x22f830:'finish_task',0x22fab0:'yield_field'}
CALLBACK_TABLE=0x5caa60
SHA='4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43'

def main():
 path,data=load_module(544)
 assert len(data)==9925120 and hashlib.sha256(data).hexdigest()==SHA
 header=struct.unpack_from('<8I',data)
 assert header==(0x336f574d,10,BASE,3928384,5996672,2560,11956736,11956736)
 end=0x40+header[3];assert end+header[4]==len(data)
 ins=lambda at:mips.Ins(at,struct.unpack_from('<I',data,at)[0])
 pins={0x214ab8:0x3c0200b8,0x214abc:0x34438000,0x214ac8:0x3c0300b6,
       0x214acc:0x24637230,0x214ad4:0xac437228,0x214b5c:0x0c08beac,
       0x214dd8:0x24020005,0x214dfc:0x2c410006,
       0x214e08:0x3c0300b6,0x214e0c:0x24637100}
 assert struct.unpack_from('<4I',data,0x5b11c0-BASE)==(0x217810,0x217850,0x2180b0,0)
 assert struct.unpack_from('<2I',data,0x218654-BASE)==(0x3c030025,0x246326e0)
 for at,w in pins.items():assert ins(at-BASE).w==w,hex(at)
 callbacks=sorted(set(struct.unpack_from('<32I',data,CALLBACK_TABLE-BASE))-{0})
 assert len(callbacks)==16 and all(BASE+0x80<=p<BASE+end for p in callbacks)
 calls={};unsupported={}
 def check(at):
  x=ins(at)
  try:compiler.emit_branch(x,ins(at+4))if compiler.control(x)else compiler.scalar(x)
  except ValueError as e:unsupported[BASE+at]={'word':f'{x.w:08X}','instruction':str(x),'error':str(e)}
  if x.op in(2,3)and not LO<=x.tgt-BASE<HI:calls.setdefault(x.tgt,set()).add(BASE+at)
  return x
 for at in range(LO,HI,4):check(at)
 todo=[p-BASE for p in set(calls)|set(callbacks)if BASE+0x80<=p<BASE+end and p not in SCHEDULER];seen=set()
 while todo:
  at=todo.pop()
  if at in seen or LO<=at<HI or not 0x80<=at<end:continue
  assert len(seen)<50000,'Hyper helper graph escaped its source bound'
  x=check(at);seen.add(at)
  if x.op in(2,3):
   seen.add(at+4)
   if x.tgt not in SCHEDULER:todo.append(x.tgt-BASE)
   if x.op==3:todo.append(at+8)
  elif x.op==0 and x.fn in(8,9):
   seen.add(at+4)
   if x.fn==9:todo.append(at+8)
  elif x.op in(1,4,5,6,7):seen.add(at+4);todo.extend((at+4+x.simm*4,at+8))
  else:todo.append(at+4)
 for at in sorted(seen):check(at)
 def group(at):
  rows=[]
  for n in range(100):
   idx,flags,x,y,p=struct.unpack_from('<HHhhI',data,at-BASE+n*12)
   assert BASE<=p<BASE+len(data)
   last=data.index(0,p-BASE);raw=data[p-BASE:last];assert len(raw)<=300
   rows.append({'index':idx,'flags':flags,'x':x,'y':y,'label':unicodedata.normalize('NFKC',raw.decode('shift_jis'))})
   if idx&128:return rows
  raise ValueError('Unbounded original Hyper menu descriptor')
 lists=[group(struct.unpack_from('<I',data,0x5b0e60-BASE+4*n)[0])for n in range(165)]
 assert [r['label']for r in lists[1]]==['GAME OPTION','CONTROLLER SETTINGS','SOUND OPTION','DISPLAY ADJUST','SAVE/LOAD','EXIT']
 assert [lists[n][0]['label']for n in [33,35,36,37,38,123]]==['SECRET OPTION','EXTRA OPTION (1)','EXTRA OPTION (2)','EXTRA OPTION (3)','EXTRA OPTION (4)','COLOR EDIT']
 profiles=[]
 for at in range(LO,HI,4):
  x=ins(at)
  if x.op==3 and x.tgt==0x1cd540:
   word=ins(at-8).w;assert word>>16==0x2404;profiles.append(word&65535)
 assert profiles==[8,8],profiles
 extra=[]
 for n in range(17):
  at=0x219140+n*0x30;w=struct.unpack_from('<8I',data,at-BASE)
  assert w[:2]==(0x3c027000,0x8c421114)and w[2]==0x8042c3ba+n//6 and w[5]==0x30420000|1<<(n%6)
  extra.append({'source':f'{at:X}','displacement':f'{0xc3ba+n//6:X}','mask':1<<(n%6)})
 report={'checkpoint':183,'source_module':544,'source_bytes':len(data),'source_sha256':SHA,
  'header_words':[f'{w:X}'for w in header],'text_end_with_header':f'{BASE+end:X}',
  'root':'214AB0','code_end':'219140','main_instruction_words':(HI-LO)//4,
  'helper_words':len(seen),'state_pointer':'B67228','state':'B67230','native_RAM_base':'B88000',
  'root_routes':'B67100','list_table':'5B0E60','source_lists':lists,
  'hidden_root_lists':{'Secret':33,'Extra':35},'unconnected_Color_descriptor':123,'active_Color_Edit_route':False,'native_Display_task_table':['217810','217850','2180B0'],'original_Extra_page_descriptors':4,'native_Extra_page_modulus':3,'fourth_Extra_descriptor_navigation_unverified':True,
  'Color_entries':36,'Color_names':[lists[n][0]['label']for n in range(125,161)],
  'controller_profile':8,'scheduler':{f'{p:X}':v for p,v in SCHEDULER.items()},'next_task':'2526E0','rejected_next_task_lead':'254A80 is a called game-option helper, not Exit successor',
  'sprite_table':f'{CALLBACK_TABLE:X}','sprite_callbacks':[f'{p:X}'for p in callbacks],
  'unsupported_shared_emitter':{f'{p:X}':v for p,v in unsupported.items()},
  'external_services':{f'{p:X}':[f'{at:X}'for at in sorted(v)]for p,v in sorted(calls.items())if p-BASE not in seen},
  'extra_flag_readers':extra,'shared_emitter_sha256':hashlib.sha256(Path(compiler.__file__).read_bytes()).hexdigest(),
  'audit_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'source_only':True,
  'player_wiring':False,'runtime_tested':False,'protected_Alpha3_Upper_isolation_unchanged':True}
 output=ROOT/'evidence/hyper183/Original_Menu_Source_Audit.json';output.parent.mkdir(parents=True,exist_ok=True)
 output.write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
 print(json.dumps({k:v for k,v in report.items()if k not in('source_lists','external_services','extra_flag_readers','Color_names')},indent=2))

if __name__=='__main__':main()
