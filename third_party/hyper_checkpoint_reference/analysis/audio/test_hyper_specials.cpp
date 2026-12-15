#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>
#include <string>
#include <set>
#include "game_platform.hpp"
#include "native_audio.hpp"
extern "C" void upper_trap(uint32_t code){throw std::runtime_error("guest_trap_"+std::to_string(code));}
extern "C" void ps2_gif_fifo_write(ps2_gif*,uint128_t,int){throw std::runtime_error("PS2_GIF_output");}
int main(int argc,char** argv){
  if(argc!=3){std::fprintf(stderr,"usage: test_hyper_boot BANK_DIRECTORY X_DIRECTORY\n");return 2;}
  std::set<std::string> loaded;
  auto load=[&](const std::string& name){
    loaded.insert(name);
    std::filesystem::path p=std::filesystem::path(argv[1])/name;
    if(!std::filesystem::exists(p))p=std::filesystem::path(argv[2])/name;
    if(!std::filesystem::exists(p))p=std::filesystem::path("hyper_project/build/hyper_audio")/name;
    if(!std::filesystem::exists(p))throw std::runtime_error("missing_asset_"+name);
    std::ifstream f(p,std::ios::binary);return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});
  };
  try{
    NativeGame game(load);NativeSound sound(load);std::vector<int16_t> samples(805*2);std::ofstream recording("hyper_project/build/hyper_specials_audio.s16le",std::ios::binary);uint64_t energy=0;
    std::printf("HYPER_INIT_OK pc=%x\n",game.cpu.pc);
    for(unsigned i=0;i<6800;++i){uint16_t p1=i==1400||i==1850?0x800:(i>=2100&&i<=4500&&(i-2100)%400==0)?0x80:0,p2=i>=2180&&i<=4580&&(i-2180)%400==0?0x80:0;if(i>=4000){unsigned t=(i-4000)%180;if(t<4)p1=0x4000;else if(t<8)p1=0x6000;else if(t<12)p1=0x2000;else if(t==12)p1=0x2080;else if(t==70)p1=0x2008;else p1=0;p2=0;}game.tick(p1,p2);sound.tick(game);sound.mix(samples.data(),805,48000);recording.write((char*)samples.data(),samples.size()*2);for(auto v:samples)energy+=std::abs(int(v));if(i%300==299)std::printf("HYPER_FRAME=%u pc=%x instructions=%llu assets=%u bytes=%llu state=%u context=%08x mode=%u select=%u fight=%u\n",i+1,game.cpu.pc,(unsigned long long)game.instructions,game.frame_assets,(unsigned long long)game.frame_asset_bytes,readmem<uint8_t>(&game.memory,0x19d081f),readmem<uint32_t>(&game.memory,0x1dc078),readmem<uint8_t>(&game.memory,0xb88083),readmem<uint8_t>(&game.memory,0xb8808d),readmem<uint8_t>(&game.memory,0xb880ac));}
    std::printf("AUDIO_RESULT commands=%u music=%u effects=%u announcers=%u unmapped=%u energy=%llu\n",sound.commands,sound.music_commands,sound.effect_commands,sound.announcer_commands,sound.unmapped,(unsigned long long)energy);game.render();
    for(uint32_t addr:{0x19d081fu,0xb88083u,0xbe2146u,0x1dc078u,0xbe2100u,0xbe2114u})
      std::printf("STATE %08x=%08x\n",addr,readmem<uint32_t>(&game.memory,addr));
    auto context=readmem<uint32_t>(&game.memory,0x1dc078);
    for(unsigned b=0;b<8;++b)std::printf("VIDEO_BANK %u base=%08x kind=%08x\n",b,readmem<uint32_t>(&game.memory,context+0x30+b*4),readmem<uint32_t>(&game.memory,context+0x50+b*4));
    std::printf("VIDEO control=%04x priority=%04x object_base=%08x object_flag=%02x menu_callback=%08x\n",readmem<uint16_t>(&game.memory,0xbe2146),readmem<uint16_t>(&game.memory,0xbe2186),readmem<uint32_t>(&game.memory,0xbe2180),readmem<uint8_t>(&game.memory,0xbe21a0),readmem<uint32_t>(&game.memory,0x19d04b8));
    std::ofstream image("hyper_project/build/hyper_specials_frame.rgb565",std::ios::binary);
    image.write(reinterpret_cast<const char*>(game.video->frame.data()),game.video->frame.size()*2);
    std::printf("HYPER_FRAME_PIXELS=%zu\n",game.video->frame.size());
    for(const auto& name:loaded)std::printf("LOAD %s\n",name.c_str());
  }catch(const std::exception& e){std::fprintf(stderr,"HYPER_BOOT_FAIL %s\n",e.what());return 1;}
}
