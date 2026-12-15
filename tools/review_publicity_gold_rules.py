"""Check actual CP Changer stage captures, native camera packets and the retained alley regression."""
import argparse,concurrent.futures,hashlib,json,os,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from verify_publicity20_backgrounds import graphics
from build_cache_guard import verify_link
ROOT=Path(__file__).resolve().parents[1]
ENDS=[7,0,7,0,7,30,0,7,36,36,0,30,30]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def environment():return dict(os.environ,LD_LIBRARY_PATH='/tmp/alpha-publicity-validation:/tmp/alpha-naomi-graphics/sysroot/usr/lib/x86_64-linux-gnu',VK_DRIVER_FILES='/tmp/alpha-naomi-graphics/sysroot/usr/share/vulkan/icd.d/lvp_icd.json',LP_NUM_THREADS='4')
def run(stage,work):
 folder=work/f'stage{stage}';folder.mkdir(parents=True,exist_ok=True)
 command=[str(ROOT/'build/publicity_native/AlphaPublicity'),'--game',str(ROOT/'recovery/publicity/sfzch.zip'),'--headless','--script','--review-two-player','--review-stage',str(stage),'--review-corners','--frames','5100','--aspect','16:9','--filter','nearest','--preferences',str(folder/'prefs'),'--capture-dir',str(folder/'captures'),'--capture-native','--review-trace',str(folder/'trace.txt'),'--review-records',str(folder/'records')]
 start=time.monotonic()
 with(folder/'console.log').open('w')as log:subprocess.run(command,env=environment(),stdout=log,stderr=subprocess.STDOUT,check=True)
 print(json.dumps(dict(stage=stage,completed_fields=5100,seconds=round(time.monotonic()-start,2))),flush=True)
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--run',action='store_true')
 p.add_argument('--jobs',type=int,default=2)
 p.add_argument('--work',type=Path,default=ROOT/'build/publicity_gold')
 p.add_argument('--output',type=Path,default=ROOT/'evidence/publicity_gold')
 a=p.parse_args();work=a.work;work.mkdir(parents=True,exist_ok=True);out=a.output;out.mkdir(parents=True,exist_ok=True)
 # This was missed twice despite correct camera numbers. Fail the actual
 # 400-pixel alley content check BEFORE accepting images or camera tests.
 if a.run:
  verify_link(ROOT/'build/publicity_native/AlphaPublicity')
  run(0,work)
  alley=np.array(Image.open(work/'stage0/captures/native/USA_5000.png'))[100:140,18:28,:3]
  assert np.unique(alley.reshape(-1,3),axis=0).shape[0]>8,'Known missing Ryu city: rejected independent far-plane fit'
  with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs)as pool:list(pool.map(lambda n:run(n,work),range(1,13)))
 rows=[];cases=0;sheet=Image.new('RGB',(1040,13*250),(16,16,16));draw=ImageDraw.Draw(sheet)
 for stage in range(13):
  folder=work/f'stage{stage}';trace=[line.split()for line in(folder/'trace.txt').read_text().splitlines()];assert len(trace)==5100
  assert all(row[-2:]==['0','0']for row in trace),'Interpreter used'
  battle=[row for row in trace if 3300<=int(row[0])<=5100];lo,hi=map(int,battle[-1][3:5]);positions=[int(row[2])for row in battle]
  assert(min(positions),max(positions))==(lo+64+ENDS[stage],hi-64-ENDS[stage]),(stage,min(positions),max(positions))
  count=0
  for path in sorted((folder/'records').glob('*.graphics')):
   frame=int(path.stem)
   if frame<3300:continue
   state,_=graphics(path);_,left,right,original_stage,side,shifts=state;assert original_stage==stage and side==64
   data=path.read_bytes();tiles=struct.unpack_from('<Q',data,12331)[0];at=43+12288+8+tiles*28+2+0x30000;layers=struct.unpack_from('<19H',data,at);progress=layers[6]
   assert progress+left==int(trace[frame-3][2]),(stage,frame,'native scanout phase')
   shown=progress+left;start=left+64+ENDS[stage];end=right-64-ENDS[stage];shift=max(-64,min(64,shown-max(start,min(end,shown))))
   assert shifts[1]==shift,(stage,frame,'Gold native view')
   view=progress-shift-64
   # One effective camera, separately projected at the native1/2 rate.
   # Independent fitting must never replace this relation again.
   expected_far=progress//2-64-view//2
   if stage in (2,4):
    # Original exposed Great Wall bitmap is672 pixels wide relative to its
    # phase origin. The intended67..188 travel must become67..160 across
    # the whole native phase range; its original left endpoint stays fixed.
    phase=max(0,min(121,64+view//2-67));first=67+93*phase//121
    expected_far=progress//2-first
    assert 0<=first<=160 and first+512<=672
   assert shifts[2]==expected_far,(stage,frame,'coupled/finite distant art')
   flags=struct.unpack('<I',path.with_suffix(path.suffix+'.options').read_bytes())[0];assert flags&1,(stage,frame,'complete outboard meters disabled')
   count+=1;cases+=1
  for side,frame in enumerate([4000,5000]):
   image=Image.open(folder/f'captures/native/USA_{frame}.png').convert('RGB');assert image.size==(512,224);sheet.paste(image,(side*528,stage*250+22));draw.text((side*528+4,stage*250+5),f'CP native stage{stage} / '+('left'if side==0 else'right'),fill='white')
  rows.append(dict(stage=stage,fields=5100,camera=[min(positions),max(positions)],maximum_step_including_native_shake=max(abs(a-b)for a,b in zip(positions,positions[1:])),original_stage_selection_assist=True,player_position_assist=False,main_and_sound_interpreted=0,ordered_native_camera_and_meter_packets=count,trace_sha256=sha(folder/'trace.txt')))
 alley=np.array(Image.open(work/'stage0/captures/native/USA_5000.png'))[100:140,18:28,:3];colors=np.unique(alley.reshape(-1,3),axis=0).shape[0];assert colors>8
 for stage in (2,4):
  sky=np.array(Image.open(work/f'stage{stage}/captures/native/USA_5000.png'))[:60,-28:,:3]
  assert not np.any(np.all(np.all(sky==0,axis=2),axis=0)),('Exposed native sky edge',stage)
 # The authored Ken block crosses the left edge in this exact cold run.
 # Its first software X is-9. Folding it to503 paints a duplicate fragment
 # at the opposite edge of a512-column viewport. Inspect the native packet.
 packet=(work/'stage0/records/4000.graphics').read_bytes();tile_count=struct.unpack_from('<Q',packet,12331)[0]
 ken=[struct.unpack_from('<hhIHBBBBHIHhBBB',packet,12339+i*28)for i in range(tile_count)]
 ken=[tile for tile in ken if tile[9]==0x507 and tile[8]==6]
 assert [tile[0]for tile in ken]==[-9,7,23,39],'Opposite-edge Ken fragment: signed object X was folded'
 sheet.save(out/'CP_All_Stages_Both_Corners.png')
 inputs=[ROOT/p for p in ['src/publicity/widescreen.h','src/publicity/viewport_operands.h','src/publicity/game_data.h','src/widescreen_projection.h','src/publicity/shaders/layers.frag','src/publicity/shaders/layers_precompiled.h','reference/publicity_native_generation.json']]
 report=dict(native_camera_checks_passed=True,visual_review='Separate full-image manual review required',scope='Cold original native game and actual ordered Vulkan GPU captures; original stage choice assistance before loading, normal controller motion, no player-position assistance; not Windows FPS evidence',stages=rows,fields=13*5100,ordered_packets=cases,ryu_alley400_pixel_regression_passed=True,ryu_alley_distinct_colors=int(colors),great_wall_exposed_sky_gap_checks_passed=True,signed_object_x_packet_regression_passed=True,native_artwork_only=True,private_test_executable_sha256=sha(ROOT/'build/publicity_native/AlphaPublicity'),inputs={p.relative_to(ROOT).as_posix():sha(p)for p in inputs},windows_execution=False)
 (out/'Native_Stage_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(native_camera_checks_passed=True,stages=13,fields=13*5100,ordered_packets=cases,ryu_alley_distinct_colors=int(colors))))
if __name__=='__main__':main()
