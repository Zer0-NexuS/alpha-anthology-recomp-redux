#pragma once
#include <chrono>
#include "board_state.hpp"
#include "platform/guest_memory.hpp"
#include "platform/memory_bus.hpp"
static uint32_t get32(Memory& m,uint32_t a){return m.ram.load<uint32_t>(a);}
#include "platform/ee_kernel.hpp"
#include "platform/native_video.hpp"
#include "platform/native_menu.hpp"
#include "fbneo_machine.hpp"
#include "native_options.hpp"

class NativeGame {
public:
 using Loader=NativeBoard::Loader;
 ProgramState cpu{};std::array<uint8_t,16384> scratch_bytes{};ps2_ram scratch_bank{};
 std::unique_ptr<vu_state> vu0_owner,vu1_owner;Memory memory;std::unique_ptr<NativeBoard> board;
 using AssetView=std::function<const std::vector<uint8_t>*(const std::string&)>;
 EeKernel kernel;std::unique_ptr<UpperVideo> video;Loader load;AssetView asset_view;
 UpperMenu menu{memory};bool drawing_menu=false;
 uint64_t generation=0,instructions=0;unsigned frame=0;
 unsigned frame_assets=0;uint64_t frame_asset_bytes=0;double frame_asset_us=0;
 double tick_phase_us[2]={};
 unsigned credits=0,coin_units=0;bool coin_previous[2]={};uint16_t raw_previous[2]={};bool return_requested=false;unsigned restart_audio=0;
 bool final_bison[2]={},shin_akuma[2]={},character_grid_previous[2]={};
 unsigned debug_mode=0,debug_selection=0,debug_hold[2]={},debug_owner=0,debug_parent_mode=1;bool debug_latch[2]={};uint16_t debug_previous=0;int debug_save_status=0;
 std::array<uint8_t,64> debug_saved_state{};uint32_t debug_saved_callback=0;uint8_t debug_saved_flag=0;
 explicit NativeGame(Loader loader,AssetView view={}):kernel(memory),load(loader),asset_view(std::move(view)){
  scratch_bank.buf=scratch_bytes.data();scratch_bank.size=scratch_bytes.size();cpu.spr=&scratch_bank;
  vu1_owner.reset(vu_create());vu0_owner.reset(vu_create());
  vu_init(vu1_owner.get(),1,nullptr,nullptr,nullptr);vu_init(vu0_owner.get(),0,nullptr,nullptr,vu1_owner.get());
  cpu.vu0=vu0_owner.get();cpu.vu1=vu1_owner.get();cpu.r[28].ul64=0x193670;cpu.status=0x10001;cpu.fcr=0x1000001;
  memory.cpu=&cpu;auto initial=load("initial.bin");if(initial.size()!=memory.ram.size())throw std::runtime_error("initial_data_size");memory.ram.write(0,initial.data(),initial.size());
  board=std::make_unique<NativeBoard>(load);
  for(unsigned n=0;n<12;++n){uint32_t a=0x1dbc30+20+n*12,record=get32(memory,a);if(record>>16)asset(record>>16,get32(memory,a+4),(record&65535)==2);}
  call(0x1ca270,0);call(0x1d03e0,8);call(0x21fa40,0);call(0x22da00,0);
  for(uint32_t off:{0x39,0x3a,0x3b,0x3c,0x3d,0x3e,0x3f,0x40,0x43,0x44,0x45})writemem<uint8_t>(&memory,0x19d0800+off,0xff);
  writemem<uint8_t>(&memory,0x19d081f,1);writemem<uint8_t>(&memory,0x19d0829,1);
  video=std::make_unique<UpperVideo>(memory);
  std::array<uint8_t,UpperOptions::NvramSize> saved{};
  if(upper_options.load_nvram(saved))memory.ram.write(UpperOptions::NvramAddress,saved.data(),saved.size());
 }
 bool save_nvram(){
  std::array<uint8_t,UpperOptions::NvramSize> saved{};
  memory.ram.read(UpperOptions::NvramAddress,saved.data(),saved.size());
  return upper_options.save_nvram(saved);
 }
 bool save_settings(){bool config_ok=upper_options.save();bool nvram_ok=save_nvram();return config_ok&&nvram_ok;}
 void asset(unsigned index,uint32_t destination,bool decoded=false){
  auto began=std::chrono::steady_clock::now();
  // Original sound banks are loaded by the native Anthology audio device.
  if((index>=313&&index<=346)||index==287||index==288||index==388||index==389)return;
  char name[32];std::snprintf(name,sizeof(name),"X_%04u.%s",index,decoded?"dec":"raw");
  std::vector<uint8_t> fallback;
  const std::vector<uint8_t>* bytes=asset_view?asset_view(name):nullptr;
  if(!bytes){fallback=load(name);bytes=&fallback;}
  if(uint64_t(destination)+bytes->size()>memory.ram.size())throw std::runtime_error("asset_range");
  memory.ram.write(destination,bytes->data(),bytes->size());++generation;
  ++frame_assets;frame_asset_bytes+=bytes->size();
  frame_asset_us+=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-began).count();
 }
 bool device_service(){
  uint32_t pc=cpu.pc;auto done=[&](){cpu.r[2].ul64=0;cpu.pc=cpu.r[31].ul32;cpu.next_pc=cpu.pc+4;cpu.branch=cpu.branch_taken=cpu.delay_slot=cpu.exception=0;return true;};
  if(pc==0x150340){menu.text(cpu.r[4].ul32);return done();}
  if(pc==0x1507b0){menu.format(cpu);return done();}
  if(pc==0x14aee0){menu.sprite(cpu.r[4].ul32,int32_t(cpu.r[5].ul32),int32_t(cpu.r[6].ul32),int32_t(cpu.r[7].ul32),int32_t(cpu.r[8].ul32));return done();}
  if(pc==0x14a450){menu.rect(int32_t(cpu.r[4].ul32),int32_t(cpu.r[5].ul32),int32_t(cpu.r[7].ul32),int32_t(cpu.r[8].ul32),cpu.r[9].ul32);return done();}
  // Sound-chip transports are replaced by the board's native sound backend.
  if(pc==0x147c90||pc==0x147e10)return done();
  unsigned index;uint32_t destination;
  if(pc==0x155080){index=cpu.r[4].ul32;destination=cpu.r[5].ul32;}
  else if(pc==0x154b00||pc==0x154c10||pc==0x154d20||pc==0x154c90){
   if(cpu.r[4].ul32)throw std::runtime_error("non_X_archive");index=cpu.r[5].ul32;destination=cpu.r[6].ul32;
   if(pc==0x154c90){asset(index,destination);asset(index,cpu.r[7].ul32,true);writemem<uint8_t>(&memory,0x1a2450,0);return done();}
  }else return false;
  asset(index,destination);writemem<uint8_t>(&memory,0x1a2450,0);return done();
 }
 void call(uint32_t entry,uint32_t arg){
  if(kernel.current!=1)throw std::runtime_error("main_thread_not_current");
  cpu.pc=entry;cpu.next_pc=entry+4;cpu.branch=cpu.branch_taken=cpu.delay_slot=cpu.exception=0;cpu.r[4].ul64=arg;cpu.r[29].ul64=0x1effff0;cpu.r[31].ul64=0xf0000;
  uint64_t n=0;
  while(n<8000000){
   if(cpu.pc==0xf0000){instructions+=n;return;}
   if(cpu.pc==EeKernel::thread_return){kernel.exit(false);continue;}
   if(device_service()){++n;continue;}
   if(board->is_syscall(cpu.pc)){++n;kernel.syscall();continue;}
   n+=board->run(memory);
  }
  throw std::runtime_error("game_call_budget");
 }
 void debug_open(unsigned mode,unsigned owner){
  if(!debug_mode){for(unsigned i=0;i<64;++i)debug_saved_state[i]=readmem<uint8_t>(&memory,0x9a0b30+i);debug_saved_callback=get32(memory,0x19d04b8);debug_saved_flag=readmem<uint8_t>(&memory,0x19d082b);}
  debug_mode=mode;debug_owner=owner;debug_selection=0;debug_previous=0xffff;debug_save_status=0;
 }
 void debug_close(){for(unsigned i=0;i<64;++i)writemem<uint8_t>(&memory,0x9a0b30+i,debug_saved_state[i]);writemem<uint32_t>(&memory,0x19d04b8,debug_saved_callback);writemem<uint8_t>(&memory,0x19d082b,debug_saved_flag);debug_mode=0;}
 void debug_page(unsigned substate,unsigned page=0){debug_parent_mode=debug_mode;for(unsigned i=0;i<64;++i)writemem<uint8_t>(&memory,0x9a0b30+i,0);writemem<uint8_t>(&memory,0x9a0b31,1);writemem<uint8_t>(&memory,0x9a0b32,substate);writemem<uint8_t>(&memory,0x9a0b37,page);debug_mode=3;}
 void return_to_menu(){
  // Reset the native board's tasks, preserving the console settings at 19d1000.
  if(debug_mode)debug_close();writemem<uint32_t>(&memory,0x19d04b8,0);writemem<uint8_t>(&memory,0x19d082b,0);
  call(0x21fa40,0);call(0x22da00,0);
  for(unsigned a:{0x19d0839,0x19d083a,0x19d083b,0x19d083c,0x19d083d,0x19d083e,0x19d083f,0x19d0840})writemem<uint8_t>(&memory,a,255);
  // Let the original boot task enter its main menu, ending as soon as it
  // reports that state. No frontend/PS2 system menu is invoked.
  for(unsigned n=0;n<900;++n){
   writemem<uint8_t>(&memory,0x19d0824,1);writemem<uint16_t>(&memory,0x19e6a8,n%30==15?0x800:0);writemem<uint16_t>(&memory,0x19e704,0);
   call(0x21fe00,0);call(0x22ee30,0);sound_acknowledge();
   if(readmem<uint8_t>(&memory,0x19d081f)==2)break;
  }
  raw_previous[0]=raw_previous[1]=0;final_bison[0]=final_bison[1]=false;
  shin_akuma[0]=shin_akuma[1]=false;
  character_grid_previous[0]=character_grid_previous[1]=false;
  return_requested=false;++restart_audio;++generation;
 }
 void boss_selection(uint16_t (&pads)[2],const uint16_t (&previous)[2]){
  unsigned selecting=readmem<uint8_t>(&memory,0xb8808d);
  for(unsigned p=0;p<2;++p){
   uint32_t object=0xb88400+p*0x400;
   bool grid=(selecting&(1<<p))&&readmem<uint8_t>(&memory,object+4)==0&&
     readmem<uint8_t>(&memory,0x19d0839+p)==0xff;
   if(grid&&!character_grid_previous[p]){final_bison[p]=false;shin_akuma[p]=false;}
   character_grid_previous[p]=grid;
   if(!grid)continue;
   unsigned character=readmem<uint8_t>(&memory,object+0x102);
   if(final_bison[p]&&character!=10){final_bison[p]=false;writemem<uint8_t>(&memory,object+0x15d,0);}
   if(shin_akuma[p]&&character!=2&&character!=36)shin_akuma[p]=false;
   if(final_bison[p]&&character==10&&(pads[p]&0xfa)){
    // Keep the original blue Bison palette with any confirming attack.
    pads[p]=(pads[p]&~uint16_t(0xfa))|0x20;
   }
   if(!(pads[p]&0x800)||(previous[p]&0x800))continue;
   if(character==2||character==36){
    // Both portraits and playable move sets exist in the Anthology roster.
    unsigned chosen=character==2?36:2;
    shin_akuma[p]=chosen==36;
    writemem<uint8_t>(&memory,object+0x102,chosen);
    writemem<uint8_t>(&memory,object+0x116,chosen);
   }else if(character==10){
    // Final Bison is M. Bison with the original boss behavior flag. This
    // follows the verified Upper adaptation, with Hyper's player RAM base.
    final_bison[p]=!final_bison[p];
    auto modifier=readmem<uint8_t>(&memory,object+0x11b);
    writemem<uint8_t>(&memory,object+0x11b,final_bison[p]?modifier|0x80:modifier&~0x80);
    writemem<uint8_t>(&memory,object+0x15d,final_bison[p]?1:0);
   }
  }
 }
 void maintain_final_bison(){
  for(unsigned p=0;p<2;++p){uint32_t object=0xb88400+p*0x400;
   if(!final_bison[p])continue;
   bool alpha3=readmem<uint8_t>(&memory,object+0x117)==0x10;
   if(alpha3&&readmem<uint8_t>(&memory,object+0x102)==10)
    writemem<uint8_t>(&memory,object+0x15d,1);
   else writemem<uint8_t>(&memory,object+0x15d,0);
  }
 }
 void maintain_shin_akuma(){
  for(unsigned p=0;p<2;++p){uint32_t object=0xb88400+p*0x400;
   if(shin_akuma[p]&&readmem<uint8_t>(&memory,0x19d0839+p)==2&&
      readmem<uint8_t>(&memory,object+0x117)==0x10)
    writemem<uint8_t>(&memory,object+0x102,36);
  }
 }
 unsigned players_active(){return readmem<uint8_t>(&memory,0xb8808d)|readmem<uint8_t>(&memory,0xb880ac);}
 void tick(uint16_t p1,uint16_t p2,bool coin1=false,bool coin2=false){
  frame_assets=0;frame_asset_bytes=0;frame_asset_us=0;
  uint16_t pads[2]={p1,p2},previous[2]={raw_previous[0],raw_previous[1]};bool coins[2]={coin1,coin2};
  for(unsigned p=0;p<2;++p){if(upper_options.coin_op&&coins[p]&&!coin_previous[p]){if(++coin_units>=upper_options.coins_per_credit){coin_units=0;credits=std::min(99u,credits+1);}}coin_previous[p]=coins[p];
   if(!(pads[p]&0x800)){debug_hold[p]=0;debug_latch[p]=false;}else if(!debug_latch[p]){++debug_hold[p];if((pads[p]&0x60)==0x60){debug_open(2,p);debug_latch[p]=true;}else if(debug_hold[p]>=180){debug_open(1,p);debug_latch[p]=true;}}}
  writemem<uint8_t>(&memory,0xb84377,readmem<uint8_t>(&memory,0xb84377)|1);
  if(debug_mode){uint16_t pad=pads[debug_owner],edge=pad&~debug_previous;debug_previous=pad;
   if(debug_mode==4){if(edge&0x800){debug_mode=2;debug_selection=1;}}
   else if(debug_mode==3){
    if(edge&(0x20|0x100)){debug_save_status=save_nvram()?1:-1;debug_mode=debug_parent_mode;debug_selection=0;}
    else{writemem<uint8_t>(&memory,0x19d0824,1);writemem<uint16_t>(&memory,0x19e6a8,pad&~0x800);writemem<uint16_t>(&memory,0x19e704,0);call(0x21fe00,0);call(0x214be0,0x9a0b30);
     unsigned state=readmem<uint8_t>(&memory,0x9a0b32);if(state==2||state==5||state==8){debug_save_status=save_nvram()?1:-1;debug_mode=debug_parent_mode;debug_selection=0;}}
   }else{
    unsigned count=debug_mode==1?11:3;
    if(edge&0x1000)debug_selection=(debug_selection+count-1)%count;if(edge&0x4000)debug_selection=(debug_selection+1)%count;
    if(edge&(0x20|0x100)){debug_close();}
    else if(edge&(0x80|0x40|0xa000)){
     if(debug_mode==1){switch(debug_selection){
      case 0:debug_close();break;
      case 1:UpperVsync^=1;upper_options.save();break;
      case 2:UpperBilinear^=1;upper_options.save();break;
      case 3:debug_page(1);break;case 4:debug_page(4);break;
      case 5:case 6:case 7:debug_page(7,debug_selection-5);break;
      case 8:debug_mode=2;debug_selection=0;break;
      case 9:debug_save_status=save_settings()?1:-1;break;
      case 10:return_requested=true;break;
     }}else{switch(debug_selection){
      case 0:debug_page(1);break;case 1:debug_mode=4;break;case 2:debug_close();break;
     }}
    }
   }
   if(return_requested)return_to_menu();raw_previous[0]=p1;raw_previous[1]=p2;++frame;return;
  }
  // DEBUG owns the in-match Start hold. Do not first enter Anthology's
  // separate console pause page; selection still receives held Start for bosses.
  if(!upper_options.coin_op){unsigned fighting=readmem<uint8_t>(&memory,0xb880ac),selecting=readmem<uint8_t>(&memory,0xb8808d);for(unsigned p=0;p<2;++p)if((fighting&(1<<p))&&!(selecting&(1<<p)))pads[p]&=~0x800;}
  if(upper_options.coin_op){unsigned active=players_active();bool title=readmem<uint8_t>(&memory,0xb88083)==1;
   for(unsigned p=0;p<2;++p){
    // Coin-op starts commit on release, so holding Start for DEBUG never buys
    // a game. Held Start is still passed on the selection grid for boss picks.
    bool released=!(pads[p]&0x800)&&(raw_previous[p]&0x800);pads[p]&=~0x800;
    if(active&(1<<p)){if(readmem<uint8_t>(&memory,0xb8808d)&(1<<p))pads[p]|=(p?p2:p1)&0x800;}
    else if(released&&!debug_latch[p]&&debug_hold[p]<180){if(upper_options.free_play||credits){pads[p]|=0x800;if(!upper_options.free_play&&readmem<uint8_t>(&memory,0x19d081f)==2)--credits;}}
    if(title)pads[p]&=0x800; // console mode carousel is disabled
   }
  }
  boss_selection(pads,previous);
  raw_previous[0]=p1;raw_previous[1]=p2;
  writemem<uint8_t>(&memory,0x19d0824,1);writemem<uint16_t>(&memory,0x19e6a8,pads[0]);writemem<uint16_t>(&memory,0x19e704,pads[1]);
  maintain_final_bison();
  maintain_shin_akuma();
  static const bool trace=std::getenv("UPPER_FRAME_TRACE")!=nullptr;
  auto t0=trace?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
  call(0x21fe00,0);
  auto t1=trace?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
  call(0x22ee30,0);
  maintain_final_bison();
  maintain_shin_akuma();
  if(trace){auto t2=std::chrono::steady_clock::now();tick_phase_us[0]=std::chrono::duration<double,std::micro>(t1-t0).count();tick_phase_us[1]=std::chrono::duration<double,std::micro>(t2-t1).count();}
  ++frame;
 }
 void sound_acknowledge(){if(!readmem<uint8_t>(&memory,0xbe001f))writemem<uint8_t>(&memory,0xbe001f,255);}
 void render(){
  // Recolor Bison's sprite palette while the portrait is drawn. A screen-space
  // tint clips his outfit at the panel edges and also changes unrelated art.
  unsigned selecting=readmem<uint8_t>(&memory,0xb8808d);
  bool preview[2]={};
  for(unsigned p=0;p<2;++p){uint32_t object=0xb88400+p*0x400;
   preview[p]=final_bison[p]&&(selecting&(1<<p))&&readmem<uint8_t>(&memory,object+4)==0&&
              readmem<uint8_t>(&memory,object+0x102)==10;
  }
  video->set_bison_preview(preview[0],preview[1]);
  video->render(generation);menu.clear();
  if(debug_mode&&debug_mode!=3){
   uint32_t saved[7];for(unsigned i=0;i<7;++i)saved[i]=get32(memory,0x1a0d1c+i*4);auto flag=readmem<uint8_t>(&memory,0x19d082b);writemem<uint8_t>(&memory,0x19d082b,1);
   auto line=[&](int y,const std::string& text,bool selected=false){writemem<uint32_t>(&memory,0x1a0d1c,26);writemem<uint32_t>(&memory,0x1a0d20,24);writemem<uint32_t>(&memory,0x1a0d24,55);writemem<uint32_t>(&memory,0x1a0d28,y);writemem<uint32_t>(&memory,0x1a0d34,selected?0x80008080:0x80808080);menu.text(text);};
   line(26,debug_mode==1?"DEBUG - UPPER (PAUSED)":debug_mode==4?"SERVICE - INPUT TEST":"SERVICE MENU");
   if(debug_mode==4){char b[80];std::snprintf(b,sizeof(b),"P%u INPUT: %04X",debug_owner+1,debug_previous);line(130,b);line(210,"PRESS START TO RETURN");}
   else{
    std::vector<std::string> items;
    if(debug_mode==1)items={"RETURN TO GAME",std::string("VSYNC: ")+(UpperVsync?"ON":"OFF"),std::string("BILINEAR FILTER: ")+(UpperBilinear?"ON":"OFF"),"GAME OPTION","SECRET OPTION","EXTRA OPTION 1","EXTRA OPTION 2","EXTRA OPTION 3","SERVICE MENU","SAVE SETTINGS","EXIT GAME"};
    else items={"GAME OPTION","INPUT TEST","RETURN TO GAME"};
    for(unsigned i=0;i<items.size();++i)line(68+i*29,(i==debug_selection?"> ":"  ")+items[i],i==debug_selection);
    line(407,debug_save_status?(debug_save_status>0?"SETTINGS SAVED":"SAVE FAILED"):"D-PAD / A: SELECT / B: RETURN");
    if(UpperVideoStatus<0)line(440,"DISPLAY OPTION NOT SUPPORTED");
   }
   menu.draw(video->frame);for(unsigned i=0;i<7;++i)writemem<uint32_t>(&memory,0x1a0d1c+i*4,saved[i]);writemem<uint8_t>(&memory,0x19d082b,flag);return;
  }
  if(upper_options.coin_op&&readmem<uint8_t>(&memory,0xb88083)==1&&readmem<uint8_t>(&memory,0x19d081f)==2){
   uint16_t color=video->frame[200*384];std::fill(video->frame.begin()+188*384,video->frame.end(),color);
   uint32_t old[7];for(unsigned i=0;i<7;++i)old[i]=get32(memory,0x1a0d1c+i*4);
   writemem<uint32_t>(&memory,0x1a0d1c,24);writemem<uint32_t>(&memory,0x1a0d20,24);writemem<uint32_t>(&memory,0x1a0d24,170);writemem<uint32_t>(&memory,0x1a0d28,415);writemem<uint32_t>(&memory,0x1a0d34,0x80808080);
   menu.text(upper_options.free_play?"FREE PLAY - PRESS START":credits?"CREDITS "+std::to_string(credits)+" - PRESS START":"INSERT COIN");menu.draw(video->frame);menu.clear();for(unsigned i=0;i<7;++i)writemem<uint32_t>(&memory,0x1a0d1c+i*4,old[i]);
  }
  uint32_t callback=get32(memory,0x19d04b8);
  if(callback&&readmem<uint8_t>(&memory,0x19d082b)){
   // The original shared frontend invokes this callback after game rendering.
   // It was omitted from the standalone runtime, leaving every Option page blank.
   auto saved=cpu;drawing_menu=true;
   try{call(callback,0);}catch(...){drawing_menu=false;cpu=saved;throw;}
   drawing_menu=false;cpu=saved;menu.draw(video->frame);
  }
 }
};
