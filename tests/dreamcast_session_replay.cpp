// Private strict-native integration host; CPU-only runs cannot accept graphics.
#include "../src/dreamcast/session.h"
#include "naomi_compute_device.h"
#include <sodium.h>
#include "../src/naomi/vmu_files.h"
#include <iostream>
#include <sstream>
int main(int argc,char**argv)try{
 if(argc<5||argc>6)throw std::runtime_error("Usage: disc work fields input-script [shader-directory]");
 const std::filesystem::path work=argv[2];std::filesystem::create_directories(work);const auto limit=std::stoull(argv[3]);
 auto image=alpha::dreamcast::load_game(argv[1]);
 struct Event{std::uint64_t field;std::uint32_t bits;};std::vector<Event>events;std::ifstream script(argv[4]);std::string line;while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream s(line);Event e;if(!(s>>e.field>>std::hex>>e.bits))throw std::runtime_error("Invalid Dreamcast input event");events.push_back(e);}
 std::unique_ptr<alpha::naomi::test::ComputeDevice>gpu;if(argc==6)gpu=std::make_unique<alpha::naomi::test::ComputeDevice>(std::string(argv[5])+"/draw.spv",std::string(argv[5])+"/encode.spv");
 std::vector<unsigned> captureFields; if(const auto* list=std::getenv("ALPHA_DC_CAPTURE_FIELDS")){std::istringstream values(list);unsigned n;while(values>>n)captureFields.push_back(n);}unsigned captureIndex=0;
 const bool sparseReview=std::getenv("ALPHA_DC_SPARSE_REVIEW")!=nullptr;
 std::uint64_t field=0,renders=0,nonzero[2]{},samples=0,lastCapture=0;std::size_t event=0;std::uint32_t bits=0;crypto_hash_sha256_state hash;crypto_hash_sha256_init(&hash);
 auto card=work/"card.bin";if(!std::filesystem::exists(card))alpha::naomi::vmu::write(card,alpha::naomi::vmu::blank());
 alpha::dreamcast::HostCallbacks host;host.language=std::getenv("ALPHA_DC_LANGUAGE")?alpha::parseGameLanguage(std::getenv("ALPHA_DC_LANGUAGE")):alpha::GameLanguage::Japanese;host.vmu_cards=[&]{return std::array<std::filesystem::path,2>{card,{}};};host.input=[&](unsigned p){return p?0:bits;};host.stopping=[&]{return field>=limit;};
 host.inspect=[&](auto f,auto ram){if((!captureFields.empty()&&std::find(captureFields.begin(),captureFields.end(),unsigned(f))!=captureFields.end())||(std::getenv("ALPHA_DC_CAPTURE_RAM")&&(f==600||f==1800||f==6000))){std::ofstream out(work/("ram-"+std::to_string(f)+".bin"),std::ios::binary);out.write(reinterpret_cast<const char*>(ram.data()),ram.size());}};
 host.vblank=[&](auto f){field=f;while(event<events.size()&&events[event].field<=f){bits=events[event].bits;++event;}if(f%600==0)std::cout<<"DC_PROGRESS field="<<f<<" renders="<<renders<<'\n'<<std::flush;};
 host.audio=[&](auto data){crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(data.data()),data.size_bytes());samples+=data.size()/2;for(unsigned i=0;i<data.size();i+=2){nonzero[0]+=data[i]!=0;nonzero[1]+=data[i+1]!=0;}};
 // Sparse mode is ONLY menu-navigation review: uncaptured feedback is zero, so
 // it cannot establish complete graphics correctness or gameplay acceptance.
 host.render=[&](auto packet){++renders;const bool captureDue=captureFields.empty()?field/600>lastCapture:(captureIndex<captureFields.size()&&field>=captureFields[captureIndex]);if(gpu&&(!sparseReview||captureDue)){auto feedback=gpu->submit(packet);if(captureDue){lastCapture=field/600;++captureIndex;std::ofstream video(work/("vram-"+std::to_string(field)+".bin"),std::ios::binary);video.write(static_cast<const char*>(packet.videoData()),packet.videoBytes());std::ofstream regs(work/("regs-"+std::to_string(field)+".bin"),std::ios::binary);regs.write(reinterpret_cast<const char*>(packet.registers.data()),packet.registers.size()*4);std::ofstream cmd(work/("commands-"+std::to_string(field)+".bin"),std::ios::binary);cmd.write(reinterpret_cast<const char*>(packet.commands.data()),packet.commands.size()*sizeof(packet.commands[0]));std::ofstream out(work/("field-"+std::to_string(field)+".rgba"),std::ios::binary);out.write(reinterpret_cast<const char*>(gpu->pixels.data()),gpu->pixels.size()*4);}return feedback;}const auto&f=packet.destination;unsigned format=unsigned(f.format),bpp=format==2?3:format==3?4:2;return std::vector<std::uint32_t>((std::size_t(f.width)*f.height*bpp+3)/4);};
 alpha::dreamcast::run_game(image,work/"platform.save",host);unsigned char digest[32];char hex[65];crypto_hash_sha256_final(&hash,digest);sodium_bin2hex(hex,sizeof(hex),digest,sizeof(digest));
 std::cout<<"DC_REPLAY fields="<<field<<" renders="<<renders<<" samples="<<samples<<" left="<<nonzero[0]<<" right="<<nonzero[1]<<" audio_sha256="<<hex<<" graphics="<<bool(gpu)<<" sparse_navigation_only="<<sparseReview<<" Windows_execution=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
