#!/usr/bin/env python3
"""Exercise the GPU command path without pretending to execute a GPU."""
import argparse,json,subprocess,os,sys
from pathlib import Path
from build_saturn_desktop import ROOT,REF,MAIN,SOUND
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--software-oracle',action='store_true')
parser.add_argument('--probe-source',type=Path,help='Developer-only observation source; never a player')
parser.add_argument('--disc',type=Path,default=ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd',
                    help='Original Saturn Zero 3 disc for the cold verification run')
parser.add_argument('--raster-source',type=Path,help='Developer-only retained raster source for a before/after software-reference comparison')
parser.add_argument('--audio-events',action='store_true')
parser.add_argument('--neutral-fields',type=int,help='Cold startup with no controller input, including attract mode')
parser.add_argument('--reference-cpu',action='store_true',help='Separate original ISA executor for developer tracing; never linked into the player')
parser.add_argument('--mednafen-cpu',action='store_true',help='Use the replacement Mednafen SH7095 core, with no main-CPU AOT objects')
parser.add_argument('--cpu-object',type=Path,help='Developer-only instrumented Mednafen object for original memory-access tracing')
parser.add_argument('--reference-sound',action='store_true',help='Developer-only original 68000 execution for independent sound tracing')
parser.add_argument('--sound-trace',type=Path,help='Actual instruction/operand fetches; requires --reference-sound')
parser.add_argument('--fields',type=int,help='Extend the saved controller sequence to this many fields')
parser.add_argument('--input-sequence',type=Path,help='Cold-boot controller sequence; default is the retained arcade route')
parser.add_argument('--report-tag',default='',help='Separate retained results for a diagnostic run')
parser.add_argument('--profile',action='store_true',help='Developer-only statistical CPU profile; no Windows FPS claim')
parser.add_argument('--scene-capture',action='store_true',help='Menu capture only; do not apply the unrelated scripted combat acceptance gate')
parser.add_argument('--developer-graphics-reference',action='store_true',help='Separate test-only ordered native/source raster histories; never a player or GPU performance measurement')
parser.add_argument('--scene-trace',action='store_true',help='Developer-only first opening-module execution per field')
parser.add_argument('--hud-trace',action='store_true',help='Developer-only packet producer/match trace for fields 2399..2401')
parser.add_argument('--descriptor-trace',action='store_true',help='Developer-only original descriptor provenance at character selection fields 900/980')
parser.add_argument('--width',type=int,choices=[384,512],default=512)
parser.add_argument('--trace-prefix',type=Path,help='Actual instruction/operand fetches; requires --reference-cpu')
args=parser.parse_args()
if args.mednafen_cpu and args.reference_cpu:parser.error('Choose one CPU backend')
if args.cpu_object and not args.mednafen_cpu:parser.error('An instrumented CPU object requires Mednafen')
if args.neutral_fields is not None and not 1<=args.neutral_fields<=18000:parser.error('Neutral fields must be 1..18000')
if args.trace_prefix and not args.reference_cpu:parser.error('Actual original fetch tracing requires the separate reference CPU')
if args.sound_trace and not args.reference_sound:parser.error('Sound tracing requires the independent sound executor')
if args.fields is not None and not 1<=args.fields<=18000:parser.error('Fields must be 1..18000')
if any(c not in 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-' for c in args.report_tag):parser.error('Invalid report tag')
software=args.software_oracle
if args.raster_source and not software:parser.error('A retained raster belongs only to a developer software reference')
audio_events=args.audio_events
tag=('_neutral' if args.neutral_fields is not None else '')+('_audio_events' if audio_events else '')+('_normal' if args.width==384 else '')
if args.report_tag:tag+='_'+args.report_tag
label=('mednafen_' if args.mednafen_cpu else 'reference_' if args.reference_cpu else '')+('software' if software else 'gpu')
work=ROOT/('build/saturn_gpu_stream_'+label);work.mkdir(exist_ok=True)
subprocess.run(['python3',str(ROOT/'tools/generate_saturn_gpu_platform.py')],check=True)
inc=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'tools',ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common',ROOT/'cache/validation-sdk/include',ROOT/'third_party/SaturnRecomp/runner/src']
flags=['-O2','-ffunction-sections','-fdata-sections',*(['-DALPHA_SATURN_D3D11'] if not software else []),*(['-DALPHA_SATURN_REFERENCE_CPU'] if args.reference_cpu else []),*(['-DALPHA_SATURN_MEDNAFEN'] if args.mednafen_cpu else []),'-DALPHA_SATURN_DIAGNOSTICS',*['-I'+str(i) for i in inc]]
if args.developer_graphics_reference:
 if software:parser.error('Choose one developer graphics reference')
 flags+=['-DALPHA_DEVELOPER_GRAPHICS_REFERENCE']
if args.reference_sound:flags+=['-DALPHA_SATURN_REFERENCE_SOUND']
objects=[]
for source in [ROOT/'src/saturn/runtime.c',ROOT/'src/saturn/viewport.c',ROOT/'src/saturn/native_word_format.c',*([ROOT/'src/saturn'/n for n in ['canvas.c','canvas_raster.c']] if software else [ROOT/'build/saturn_gpu_platform'/n for n in ['bus_gpu.c','vdp1_gpu.c','vdp2_geometry.c']]),*([ROOT/'build/saturn_mednafen/bus_mednafen.c'] if software and args.mednafen_cpu else [])]:
 if source.name=='canvas_raster.c' and args.raster_source:source=args.raster_source.resolve()
 if (args.hud_trace or args.descriptor_trace) and source.name=='viewport.c':
  data=source.read_text()
  def insert(anchor,extra):
   global data
   if data.count(anchor)!=1:raise SystemExit('HUD trace anchor changed: '+anchor)
   data=data.replace(anchor,anchor+extra)
  if args.hud_trace:
   insert('tag->frame=s->frames;tag->role=hud->role;++c->hud_produced;', '\n    if(s->frames>=2399&&s->frames<=2401)fprintf(stderr,"HUD_TAG field=%llu descriptor=%08x n=%u role=%u hash=%016llx\\n",(unsigned long long)s->frames,hud->descriptor,n,hud->role,(unsigned long long)tag->hash);')
   insert('uint32_t descriptor=cpu->r[14]&0x07ffffffu;', '\n if(s->frames>=2399&&s->frames<=2401&&descriptor>=ALPHA_METER_BASE&&descriptor<ALPHA_METER_BASE+44u*24u)fprintf(stderr,"HUD_BEGIN field=%llu descriptor=%08x enabled=%u count=%u\\n",(unsigned long long)s->frames,descriptor,cpu->r[0]&255u,(unsigned)(uint16_t)high16(s,0x060694fcu));')
   insert('uint64_t hash=hud_hash(packet);', '\n if(s->frames>=2399&&s->frames<=2401)fprintf(stderr,"HUD_LOOKUP field=%llu hash=%016llx\\n",(unsigned long long)s->frames,(unsigned long long)hash);')
  if args.descriptor_trace:
   insert('hud_scope *hud=&c->hud[!!cpu->is_slave];',r'''
 static struct {unsigned descriptor,start,stack;} producer[2];
 if(s->frames==900||s->frames==980){
  unsigned core=!!cpu->is_slave;
  if(physical==ALPHA_METER_END_PC&&word==ALPHA_METER_END_WORD&&producer[core].descriptor&&((cpu->r[14]-24u)&0x07ffffffu)==producer[core].descriptor&&cpu->r[15]==producer[core].stack){
   unsigned end=(uint16_t)high16(s,0x060694fcu);
   if(end>=producer[core].start&&end-producer[core].start<=32)for(unsigned n=producer[core].start;n<end;++n){const unsigned char*p=s->wram_h+0x69500u+n*32u;fprintf(stderr,"DESCRIPTOR field=%llu descriptor=%08x n=%u packet=",(unsigned long long)s->frames,producer[core].descriptor,n);for(unsigned b=0;b<32;++b)fprintf(stderr,"%02x",p[b]);fputc('\n',stderr);}
   producer[core].descriptor=0;
  }
  if(physical==ALPHA_METER_BEGIN_PC&&word==ALPHA_METER_BEGIN_WORD&&(cpu->r[0]&255u)){producer[core].descriptor=cpu->r[14]&0x07ffffffu;producer[core].stack=cpu->r[15];producer[core].start=(uint16_t)high16(s,0x060694fcu);}
 }
''')
  source=work/'viewport_trace.c';source.write_text('#include <stdio.h>\n'+data)
 obj=work/(source.stem+'.o');subprocess.run(['cc','-std=gnu11',*flags,'-c',str(source),'-o',str(obj)],check=True);objects.append(obj)
excluded={'bus.o','vdp1.o','vdp2.o','debugview.o','png.o'}-({'bus.o','vdp1.o','vdp2.o','png.o'} if software else set())
excluded.add('viewport.o')
if software and args.mednafen_cpu:excluded.add('bus.o')
if args.scene_trace:
 source=(ROOT/'src/saturn/loading.c').read_text()
 anchor=' c->intro_seen=hash==ALPHA_INTRO_HASH;'
 if source.count(anchor)!=1:raise SystemExit('Opening identity observer changed')
 source='#include <stdio.h>\n'+source.replace(anchor,anchor+'\n if(c->intro_seen)fprintf(stderr,"SCENE_PC field=%llu pc=%08x pr=%08x r4=%08x r5=%08x r6=%08x state=%u\\n",(unsigned long long)cpu->sys->frames,pc,cpu->pr,cpu->r[4],cpu->r[5],cpu->r[6],((unsigned)cpu->sys->wram_h[0x5da7c]<<8)|cpu->sys->wram_h[0x5da7d]);')
 path=work/'scene_loading.c';path.write_text(source);obj=work/'scene_loading.o'
 subprocess.run(['cc','-std=gnu11',*flags,'-c',str(path),'-o',str(obj)],check=True);objects.append(obj);excluded.add('loading.o')
if not args.reference_cpu:
 excluded|={'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o'}
 objects += [*([args.cpu_object or ROOT/'build/saturn_mednafen/mednafen_cpu.o'] if args.mednafen_cpu else sorted((MAIN/'objects').glob('*.o'))),*([REF/'m68k.o'] if args.reference_sound else sorted((SOUND/'objects').glob('*.o')))]
objects += [p for p in REF.glob('*.o') if p.name not in excluded]
if audio_events:
 source=(ROOT/'third_party/SaturnRecomp/runner/src/scsp.c').read_text()
 before='void scsp_write(saturn *s, uint32_t off, uint16_t v)\n{'
 observer=r'''static void alpha_trace_scsp(const saturn *s,uint32_t off,uint16_t v){
 if(s->clk<300000000ull||s->clk>1500000000ull||off>=0x400u)return;
 static FILE *log;static int opened=0;if(!opened){opened=1;const char *path=getenv("ALPHA_SCSP_EVENTS");if(path)log=fopen(path,"w");}
 if(!log)return;off&=0xffeu;
 if(s->scsp_reg[off>>1]==v&&!(v&0x1000u))return;
 fprintf(log,"%llu %llu %llu %u %04x %04x\n",(unsigned long long)s->clk,(unsigned long long)s->sound_cpu.cycles,(unsigned long long)s->master.cycles,(unsigned)s->frames,(unsigned)off,(unsigned)v);
}
'''
 if source.count(before)!=1:raise SystemExit('SCSP trace anchor changed')
 source=source.replace(before,observer+before+'\n    alpha_trace_scsp(s,off,v);')
 path=work/'scsp_events.c';path.write_text(source);obj=work/'scsp_events.o';subprocess.run(['cc','-std=gnu11',*flags,'-c',str(path),'-o',str(obj)],check=True);objects=[p for p in objects if p.name!='scsp.o'];objects.append(obj)
if software:objects.append(Path('/tmp/alpha-saturn-canvas/canvas_composite.o'))
if args.developer_graphics_reference:
 obj=work/'developer_raster.o';subprocess.run(['cc','-std=gnu11',*flags,'-c',str(ROOT/'src/saturn/canvas_raster.c'),'-o',str(obj)],check=True);objects.append(obj)
exe=work/('stream-check'+('_'+args.report_tag if args.report_tag else ''));subprocess.run(['c++','-std=c++20',*flags,*(['-pg','-no-pie'] if args.profile else []),str(args.probe_source or ROOT/'tests/saturn_gpu_stream.cpp'),*([str(ROOT/'src/saturn/gpu_canvas.cpp')] if not software else []),*map(str,objects),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
fields=1;events=[];previous=[0,0]
for line in (args.input_sequence or ROOT/'tests/saturn_native_startup_to_arcade.seq').read_text().splitlines():
 n,p1,p2=line.split();pads=[int(p1,16),int(p2,16)]
 if pads!=previous:events.append(f'{fields*478660-70980} {pads[0]:04x} {pads[1]:04x}')
 previous=pads;fields+=int(n)
if args.neutral_fields is not None:fields=args.neutral_fields;events=[]
if args.fields is not None:fields=args.fields
sequence=work/('neutral-inputs.txt' if args.neutral_fields is not None else 'inputs.txt');sequence.write_text('\n'.join(events)+'\n')
affinity=sorted(os.sched_getaffinity(0))[:4]
def constrain():os.sched_setaffinity(0,affinity)
env={**os.environ,'ALPHA_FLOW_TRACE':str(ROOT/('evidence/saturn_'+label+tag+'_flow.trace')),'ALPHA_AUDIO_TRACE':str(work/('audio'+tag+'.s16le')),'ALPHA_SCSP_EVENTS':str(work/'scsp-events.tsv'),'ALPHA_FAULT_WRAM_HIGH':str(work/'fault-wram.high')}
port_status=work/('port-status'+tag+'.json');port_status.unlink(missing_ok=True)
env.update(ALPHA_CANVAS_WIDTH=str(args.width),ALPHA_PORT_TRACE=str(port_status))
env['ALPHA_LAYOUT_REPORT']=str(work/('layout'+tag+'.json'))
if args.scene_trace:env['ALPHA_SCENE_STATES']='1'
for name in ['ALPHA_SATURN_CODE_TRACE','ALPHA_SATURN_CODE_WINDOWS','ALPHA_SATURN_SOUND_FETCH_TRACE']:env.pop(name,None)
if args.reference_cpu:env['ALPHA_SATURN_REFERENCE_VIEWPORT']='1'
if args.trace_prefix:
 prefix=str(args.trace_prefix.resolve());args.trace_prefix.parent.mkdir(parents=True,exist_ok=True)
 env.update(ALPHA_SATURN_CODE_TRACE=prefix+'.code.trace',ALPHA_SATURN_CODE_WINDOWS=prefix+'.windows.bin',ALPHA_SATURN_SOUND_FETCH_TRACE=prefix+'.sound.trace')
if args.sound_trace:
 args.sound_trace.parent.mkdir(parents=True,exist_ok=True);env['ALPHA_SATURN_SOUND_FETCH_TRACE']=str(args.sound_trace.resolve())
if args.profile:env['GMON_OUT_PREFIX']=str(work/('profile'+tag))
run=subprocess.run([str(exe),str(args.disc.resolve()),str(sequence),str(fields*478660-70980)],capture_output=True,text=True,preexec_fn=constrain,env=env)
(ROOT/('evidence/saturn_'+label+tag+'_stream.log')).write_text(run.stdout+run.stderr)
rows=[json.loads(l) for l in run.stdout.splitlines() if l.startswith('{')]
if len(rows)!=1:raise SystemExit('GPU stream probe did not produce a report')
r=rows[0]
if args.neutral_fields is None:
 baseline=json.loads((ROOT/'evidence/saturn_performance_pattern_palette_cache.json').read_text());r['oracle_differences']={k:dict(software=baseline[k],gpu_command_path=r[k]) for k in ['fields','cycles','audio_frames','audio_sha256','state_sha256'] if r[k]!=baseline[k]}
else:r.update(input_policy='No controller input from fresh native startup',requested_fields=args.neutral_fields,original_execution_equivalence_claimed=False)
r['cpu_affinity']=affinity
r['original_isa_executor']=args.reference_cpu
r['mednafen_sh7095_executor']=args.mednafen_cpu
r['reference_sound_executor']=args.reference_sound
if args.profile and run.returncode==0:
 from summarize_saturn_profile import summarize
 profiles=list(work.glob('profile'+tag+'.*'))
 if len(profiles)!=1:raise SystemExit('Expected one fresh statistical profile')
 profile=summarize(exe,profiles[0]);(ROOT/('evidence/saturn_'+label+tag+'_samples.json')).write_text(json.dumps(profile,indent=2)+'\n')
if port_status.exists():r['port_status']=json.loads(port_status.read_text())
layout=work/('layout'+tag+'.json')
if layout.exists():r['layout']=json.loads(layout.read_text())
if args.scene_capture:
 r.update(scene_capture_only=True,full_gameplay_acceptance_claimed=False)
 r['passed']=r['passed'] and r['fields']==fields
if args.mednafen_cpu and args.neutral_fields is None and not args.scene_capture:
 state=r.get('port_status',{})
 r['scripted_combat_progress_passed']=state.get('game_mode')==10 and min(state.get('player_adjusted',[0,0]))>100 and not state.get('viewport_fault',1)
 if not r['scripted_combat_progress_passed']:r['passed']=False
if args.mednafen_cpu and args.neutral_fields is not None and args.neutral_fields>=1200:
 r['startup_scene_progress_passed']=r['source_commands']>=100000 and r['presentations']>=800
 if not r['startup_scene_progress_passed']:r['passed']=False
(ROOT/('evidence/saturn_'+label+tag+'_stream.json')).write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2));raise SystemExit(run.returncode or (0 if r['passed'] else 1))
