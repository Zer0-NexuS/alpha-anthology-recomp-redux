#include "nvram.h"
#include <iostream>
static unsigned checks=0;void need(bool b){++checks;if(!b)throw std::runtime_error("VMU policy "+std::to_string(checks));}
int main(int argc,char**argv)try{
 alpha::naomi::Jvs j;constexpr std::uint8_t data[]={0x30,0x59,0x43,0x42,0,1,0,1,0,1,1,1,0,0,1,0,0,0,1,1,1,1,0,0};
 need(j.game_crc(data)==std::array<std::uint8_t,2>{0xbe,0x1f});
 for(unsigned r=0;r<2;++r){auto*h=j.eeprom.data()+36+r*4;auto*d=j.eeprom.data()+44+r*24;std::copy_n(data,24,d);d[4]=7+r;auto crc=j.game_crc(d);h[0]=crc[0];h[1]=crc[1];h[2]=h[3]=24;}
 auto before=j.eeprom;j.enforce_vmu_mode();need(before==j.eeprom);j.vmu_enabled=true;j.enforce_vmu_mode();
 for(unsigned r=0;r<2;++r){auto*h=j.eeprom.data()+36+r*4;auto*d=j.eeprom.data()+44+r*24;need(d[12]==1);auto crc=j.game_crc(d);need(h[0]==crc[0]&&h[1]==crc[1]);}
 for(unsigned i=0;i<128;++i)if(i!=36&&i!=37&&i!=40&&i!=41&&i!=56&&i!=80)need(before[i]==j.eeprom[i]);
 auto enabled=j.eeprom;j.enforce_vmu_mode();need(enabled==j.eeprom);j.eeprom=before;j.eeprom[36]^=1;auto invalid=j.eeprom;j.enforce_vmu_mode();need(std::equal(invalid.begin()+44,invalid.begin()+68,j.eeprom.begin()+44));need(j.eeprom[36]==invalid[36]);need(j.eeprom[80]==1);
 j.eeprom=enabled;j.enforce_free_play();need(j.eeprom[9]==26&&j.eeprom[27]==26);need(std::equal(enabled.begin()+36,enabled.end(),j.eeprom.begin()+36));if(argc==2){auto path=std::filesystem::path(argv[1])/"existing.save";std::filesystem::create_directories(path.parent_path());{std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char*>(before.data()),before.size());}alpha::naomi::Jvs saved;saved.vmu_enabled=true;alpha::naomi::load_eeprom(path,before,saved);need(saved.eeprom[56]==1&&saved.eeprom[80]==1);auto expected=saved.eeprom;saved.eeprom[48]=4;auto crc=saved.game_crc(saved.eeprom.data()+44);saved.eeprom[36]=crc[0];saved.eeprom[37]=crc[1];saved.on_eeprom_write();alpha::naomi::Jvs again;again.vmu_enabled=true;alpha::naomi::load_eeprom(path,before,again);need(again.eeprom==saved.eeprom);need(again.eeprom[48]==4);need(std::filesystem::file_size(path)==128);for(const auto&e:std::filesystem::directory_iterator(path.parent_path()))need(e.path().extension()==".save");}std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"independent_game_crc\":true,\"unrelated_settings_preserved\":true,\"malformed_record_preserved\":true}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
