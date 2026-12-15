#pragma once
// Opt-in integration fixture and per-frame processing measurements.
// Capture I/O happens outside the measured game/audio/render interval.
static bool native_verify = std::getenv("HYPER_VERIFY") != nullptr;
static bool native_profile = std::getenv("HYPER_FRAME_PROFILE") != nullptr;
static std::ofstream native_verify_audio, native_profile_file;
static void NativeVerifyInput(uint16_t (&pad)[2]) {
 if(!native_verify)return;unsigned i=native_game->frame;
 pad[0]=i==1400||i==1850?0x800:(i>=2100&&i<=4500&&(i-2100)%400==0)?0x80:0;
 pad[1]=i>=2180&&i<=4580&&(i-2180)%400==0?0x80:0;
}
static void NativeProfileFrame(uint64_t before_instructions) {
 if(!native_profile)return;
 if(!native_profile_file.is_open()){
  native_profile_file.open("hyper_frames.csv");
  native_profile_file<<"frame,game_us,audio_update_us,mix_us,draw_us,asset_us,asset_bytes,assets,instructions\n";
 }
 native_profile_file<<native_game->frame;
 for(auto v:native_frame_us)native_profile_file<<','<<v;
 native_profile_file<<','<<native_game->frame_asset_us<<','<<native_game->frame_asset_bytes<<','
  <<native_game->frame_assets<<','<<(native_game->instructions-before_instructions)<<'\n';
}
static void NativeVerifyState() {
 auto& g=*native_game;std::vector<uint8_t> ram(g.memory.ram.size());g.memory.ram.read(0,ram.data(),ram.size());
 std::ofstream memory("hyper_final_ram.bin",std::ios::binary);memory.write((char*)ram.data(),ram.size());
 std::ofstream cpu("hyper_final_cpu.bin",std::ios::binary);auto& c=g.cpu;
 auto put=[&](const auto& value){cpu.write((const char*)&value,sizeof(value));};
 put(c.r);put(c.hi);put(c.lo);put(c.f);
 put(c.pc);put(c.next_pc);put(c.prev_pc);put(c.opcode);put(c.branch);put(c.branch_taken);put(c.delay_slot);
 put(c.count);put(c.total_cycles);put(c.status);put(c.cause);put(c.exception);put(c.fcr);put(c.a);put(c.sa);
 put(c.wired);put(c.taglo);put(c.epc);put(c.errorepc);put(g.scratch_bytes);
 for(auto* v:{c.vu0,c.vu1}){put(v->vf);put(v->vi);put(v->cr);put(v->vu_mem);}
}
static void NativeVerifyFrame() {
 if(!native_verify)return;
 if(!native_verify_audio.is_open())native_verify_audio.open("hyper_windows_audio.s16le",std::ios::binary);
 if(pBurnSoundOut&&nBurnSoundLen>0)native_verify_audio.write((char*)pBurnSoundOut,nBurnSoundLen*4);
 if(native_game->frame%300==0){
  char name[64];std::snprintf(name,sizeof(name),"hyper_sample_%04u.rgb565",native_game->frame);
  std::ofstream image(name,std::ios::binary);image.write((char*)native_game->video->frame.data(),native_game->video->frame.size()*2);
 }
 if(native_game->frame==5100) {
  native_game->render();std::ofstream image("hyper_windows_frame.rgb565",std::ios::binary);
  image.write((char*)native_game->video->frame.data(),native_game->video->frame.size()*2);image.close();native_verify_audio.close();
  NativeVerifyState();if(native_profile_file.is_open())native_profile_file.close();
  std::fprintf(stderr,"HYPER_FBNEO_VERIFIED frames=%u commands=%u music=%u effects=%u announcers=%u unmapped=%u fight=%u samples_per_frame=%d instructions=%llu\n",native_game->frame,native_sound->commands,native_sound->music_commands,native_sound->effect_commands,native_sound->announcer_commands,native_sound->unmapped,readmem<uint8_t>(&native_game->memory,0xb880ac),nBurnSoundLen,(unsigned long long)native_game->instructions);
  std::fflush(nullptr);std::exit(0);
 }
}
