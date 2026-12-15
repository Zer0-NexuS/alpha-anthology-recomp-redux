"""Source-only original Upper menu audit; no runtime/player completion claim."""
import hashlib,json,struct,sys
from pathlib import Path
from verified_module import ROOT,load_module
import generate_original_options157 as compiler
sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
import mips
BASE=0x1f0000
LO,HI=0x5f22e0-BASE,0x5f8020-BASE
SCHEDULER={0x222ce0:'create_task',0x222eb0:'finish_task',0x223130:'yield_field'}
CALLBACK_TABLE=0x614460
SHA='da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d'
def main():
 path,data=load_module(350);assert hashlib.sha256(data).hexdigest()==SHA
 header=struct.unpack_from('<8I',data);assert header==(0x336f574d,6,BASE,0x41acc0,0x395480,0xa80,0x9a0180,0x9a0180)
 end=0x40+header[3];assert end+header[4]==len(data)
 ins=lambda at:mips.Ins(at,struct.unpack_from('<I',data,at)[0])
 pins={0x5f22e8:0x3c0200a0,0x5f22ec:0x34438000,0x5f2304:0xac430b20,0x5f238c:0x0c088c4c,0x5f25ec:0x8442c218,0x5f7384:0x3c030024,0x5f7388:0x2463d950,0x32f32c:0x3c020061,0x32f330:0x24424460}
 for at,w in pins.items():assert ins(at-BASE).w==w,hex(at)
 callbacks=sorted(set(struct.unpack_from('<32I',data,CALLBACK_TABLE-BASE))-{0});assert len(callbacks)==16 and all(BASE+0x80<=x<BASE+end for x in callbacks)
 calls={};unsupported={}
 def check(at):
  x=ins(at)
  try:compiler.emit_branch(x,ins(at+4))if compiler.control(x)else compiler.scalar(x)
  except ValueError as e:unsupported[BASE+at]={'word':f'{x.w:08X}','instruction':str(x),'error':str(e)}
  if x.op in(2,3)and not LO<=x.tgt-BASE<HI:calls.setdefault(x.tgt,set()).add(BASE+at)
  return x
 for at in range(LO,HI,4):check(at)
 todo=[x-BASE for x in set(calls)|set(callbacks)if BASE+0x80<=x<BASE+end and x not in SCHEDULER];seen=set()
 while todo:
  at=todo.pop()
  if at in seen or LO<=at<HI or not 0x80<=at<end:continue
  assert len(seen)<50000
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
 adapters={0x5f25a0:0x24100005,0x5f25a4:0x2a020006,0x5f2628:0x24020005,0x5f264c:0x2c410006,0x5f2658:0x3c03009a,0x5f265c:0x24630000}
 for at,w in adapters.items():assert ins(at-BASE).w==w,hex(at)
 extra=[]
 for n in range(17):
  at=0x5f8020+n*0x30;w=struct.unpack_from('<10I',data,at-BASE);assert w[:2]==(0x3c027000,0x8c421114)and w[2]==0x8042c3a7+n//6 and w[5]==0x30420000|1<<(n%6)
  extra.append({'source':f'{at:X}','native_source_displacement':f'{0xc3a7+n//6:X}','mask':1<<(n%6)})
 report={'source_module':350,'source_bytes':len(data),'source_sha256':SHA,'header_words':[f'{x:X}'for x in header],'text_end_includes_header':f'{BASE+end:X}','root':'5F22E0','main_instruction_words':(HI-LO)//4,'helper_words':len(seen),'state_pointer':'9A0B20','state':'9A0B30','corrected_prior_unverified_pointer_lead':'9A0B28 was incorrect; root5F2304 stores the pointer at9A0B20.','native_RAM_base':'A08000','input_displacement':'-3E00','root_routes':'9A0000','list_table':'626550','scheduler':{f'{x:X}':n for x,n in SCHEDULER.items()},'next_task':'23D950','sprite_table':f'{CALLBACK_TABLE:X}','sprite_callbacks':[f'{x:X}'for x in callbacks],'all_access_source_sites':{f'{a:X}':f'{v:08X}'for a,v in adapters.items()},'unsupported_shared_emitter':{f'{k:X}':v for k,v in unsupported.items()},'external_services':{f'{p:X}':[f'{x:X}'for x in sorted(v)]for p,v in sorted(calls.items())if p-BASE not in seen},'extra_readers':extra,'active_extra_pages':[6,6,5],'shared_emitter_sha256':hashlib.sha256(Path(compiler.__file__).read_bytes()).hexdigest(),'menu_compiled':False,'runtime_tested':False,'Upper_Arrow_default_changed':False,'Arrow_UI_bit_mapping_pending':True,'source_only':True}
 (ROOT/'evidence/upper182/Original_Menu_Source_Audit.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k not in ('external_services','extra_readers')},indent=2))
if __name__=='__main__':main()
