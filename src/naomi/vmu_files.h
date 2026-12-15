#pragma once
// VMU filesystem / VMI / Nexus DCI formats: Marcus Comstedt's original format
// documentation (mc.pp.se/dc/vms) and GerbilSoft rom-properties dc_structs.h.
#include "dream/runtime/maple/maple.h"
#include "../native_language.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif
namespace alpha::naomi::vmu {
namespace fs=std::filesystem;using Bytes=std::vector<std::uint8_t>;
inline constexpr unsigned blockSize=512,imageSize=131072;
inline unsigned word(std::span<const std::uint8_t> d,unsigned p){if(p+2>d.size())throw std::runtime_error("Truncated VMU metadata");return d[p]|(d[p+1]<<8);}
inline unsigned dword(std::span<const std::uint8_t>d,unsigned p){return word(d,p)|(word(d,p+2)<<16);}
inline void put(Bytes& d,unsigned p,unsigned v){d.at(p)=v;d.at(p+1)=v>>8;}
inline Bytes read(const fs::path& path){std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f||f.tellg()<=0||f.tellg()>imageSize+32)throw std::runtime_error("Cannot read VMU image or save");Bytes out(std::size_t(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char*>(out.data()),out.size());if(!f)throw std::runtime_error("Incomplete VMU image or save");return out;}
inline void write(const fs::path& path,std::span<const std::uint8_t> bytes){
 if(bytes.size()!=imageSize)throw std::runtime_error("A VMU card must contain 128 KiB");if(!path.parent_path().empty())fs::create_directories(path.parent_path());
 static std::atomic<unsigned> serial=0;auto temp=path;
#ifdef _WIN32
 const auto process=GetCurrentProcessId();
#else
 const auto process=getpid();
#endif
 temp+=".tmp."+std::to_string(process)+"."+std::to_string(serial.fetch_add(1));
#ifdef _WIN32
 FILE* f=_wfopen(temp.c_str(),L"wb");
#else
 FILE* f=std::fopen(temp.c_str(),"wb");
#endif
 if(!f)throw std::runtime_error("Cannot create VMU save file");bool ok=std::fwrite(bytes.data(),1,bytes.size(),f)==bytes.size();if(std::fflush(f))ok=false;
#ifdef _WIN32
 if(ok&&_commit(_fileno(f)))ok=false;
#else
 if(ok&&fsync(fileno(f)))ok=false;
#endif
 if(std::fclose(f))ok=false;std::error_code error;
#ifdef _WIN32
 if(ok)ok=MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
 if(ok){fs::rename(temp,path,error);ok=!error;}
#endif
 if(!ok){fs::remove(temp,error);throw std::runtime_error("Cannot commit VMU save file");}
}
inline Bytes blank(){dream::maple::MemoryCard c;c.format();return c.image();}
struct Geometry{unsigned fat,directory,directoryBlocks,userBlocks;};
inline Geometry geometry(std::span<const std::uint8_t> d){
 if(d.size()!=imageSize||!std::all_of(d.begin()+255*512,d.begin()+255*512+16,[](auto v){return v==0x55;}))throw std::runtime_error("Individual saves require a formatted VMU");
 const unsigned root=255*512;Geometry g{word(d,root+0x46),word(d,root+0x4a),word(d,root+0x4c),word(d,root+0x50)};
 if(word(d,root+0x48)!=1||g.fat>=256||!g.directoryBlocks||g.directoryBlocks>g.directory+1||g.directory>=255||!g.userBlocks||g.userBlocks>g.directory+1-g.directoryBlocks)throw std::runtime_error("Invalid VMU filesystem geometry");return g;
}
inline unsigned crc16(std::span<const std::uint8_t> data){unsigned crc=0;for(unsigned i=0;i<data.size();++i){const unsigned v=i==70||i==71?0:data[i];crc^=v<<8;for(unsigned b=0;b<8;++b)crc=((crc<<1)^((crc&0x8000)?0x1021:0))&65535;}return crc;}
struct Save{Bytes data;std::array<std::uint8_t,32> entry{};};
inline Save save_file(const fs::path& path){
 auto file=read(path);std::string ext=path.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});Save s;unsigned declared=0;
 constexpr std::uint8_t importedStamp[]{0x20,0x26,0x12,0x06,0,0,0,6};std::copy_n(importedStamp,8,s.entry.begin()+16);
 auto metadata=[&](const fs::path& p){auto v=read(p);if(v.size()!=108)throw std::runtime_error("A VMI descriptor must contain 108 bytes");std::copy_n(v.data()+88,12,s.entry.data()+4);const auto mode=word(v,100);s.entry[0]=(mode&2)?0xcc:0x33;s.entry[1]=(mode&1)?255:0;s.entry[26]=(mode&2)?1:0;declared=dword(v,104);
  unsigned year=word(v,68);if(year>=1900&&year<=9999&&v[70]>=1&&v[70]<=12&&v[71]>=1&&v[71]<=31&&v[72]<24&&v[73]<60&&v[74]<60&&v[75]<7){auto bcd=[](unsigned n){return std::uint8_t((n/10)*16+n%10);};s.entry[16]=bcd(year/100);s.entry[17]=bcd(year%100);for(unsigned i=0;i<5;++i)s.entry[18+i]=bcd(v[70+i]);s.entry[23]=std::uint8_t((v[75]+6)%7);}return v;};
 if(ext==".dci"){
  if(file.size()<32||file.size()%512!=32)throw std::runtime_error("Invalid Nexus DCI size");std::copy_n(file.data(),32,s.entry.data());s.data.assign(file.begin()+32,file.end());for(unsigned i=0;i<s.data.size();i+=4){std::swap(s.data[i],s.data[i+3]);std::swap(s.data[i+1],s.data[i+2]);}
  declared=word(s.entry,24)*512;
 }else if(ext==".vmi"){
  auto v=metadata(path);std::string resource(reinterpret_cast<const char*>(v.data()+80),8);resource=resource.substr(0,resource.find('\0'));while(!resource.empty()&&resource.back()==' ')resource.pop_back();if(resource.empty()||resource.find_first_of("/\\:")!=std::string::npos||resource=="..")throw std::runtime_error("Invalid VMI resource filename");
  auto data=path.parent_path()/(resource+".vms");if(!fs::exists(data))data=path.parent_path()/(resource+".VMS");s.data=read(data);
 }else if(ext==".vms"){
  s.data=std::move(file);auto descriptor=path;descriptor.replace_extension(".vmi");if(!fs::exists(descriptor))descriptor.replace_extension(".VMI");
  if(fs::exists(descriptor))metadata(descriptor);else{auto name=path.stem().string();if(name.empty()||name.size()>12)throw std::runtime_error("Use the matching VMI descriptor or the original VMU filename (up to 12 characters)");s.entry[0]=0x33;std::copy(name.begin(),name.end(),s.entry.begin()+4);}
 }else throw std::runtime_error("Choose a VMU card image or a VMS, VMI or DCI save");
 if(s.entry[0]!=0x33&&s.entry[0]!=0xcc)throw std::runtime_error("Invalid VMU save type");bool hasName=false;for(unsigned i=4;i<16;++i){hasName|=s.entry[i]!=0;if(s.entry[i]&&s.entry[i]<32)throw std::runtime_error("Invalid VMU filename");}if(!hasName)throw std::runtime_error("Missing original VMU filename");
 if(s.data.empty()||s.data.size()>200*512||(declared&&declared!=s.data.size()))throw std::runtime_error("VMU save size disagrees with its metadata");
 const unsigned header=word(s.entry,26)*512;if(header+128>s.data.size())throw std::runtime_error("Truncated VMS header");
 if(s.entry[0]==0x33){const auto v=std::span(s.data).subspan(header);const auto icons=word(v,64),eye=word(v,68);constexpr unsigned eyebytes[]={0,8064,4544,2048};if(icons>3||eye>3)throw std::runtime_error("Invalid VMS graphics header");const std::uint64_t count=128ull+icons*512ull+eyebytes[eye]+dword(v,72);if(count>v.size()||(word(v,70)&&word(v,70)!=crc16(v.first(count))))throw std::runtime_error("VMS checksum or data length is invalid");}
 s.data.resize((s.data.size()+511)/512*512);s.entry[24]=s.data.size()/512;s.entry[25]=(s.data.size()/512)>>8;return s;
}
inline Bytes insert_save(Save save,Bytes image){
 auto g=geometry(image);unsigned directory=~0u;
 for(unsigned n=0;n<g.directoryBlocks*16;++n){unsigned pos=(g.directory-n/16)*512+(n%16)*32;
  if(!image[pos]&&directory==~0u)directory=pos;
  if(image[pos]&&std::equal(save.entry.begin()+4,save.entry.begin()+16,image.begin()+pos+4)){
   unsigned b=word(image,pos+2);std::array<bool,256> seen{};
   for(unsigned j=0;j<word(image,pos+24);++j){if(b>=g.userBlocks||seen[b])throw std::runtime_error("Corrupt VMU allocation chain");seen[b]=true;unsigned next=word(image,g.fat*512+b*2);put(image,g.fat*512+b*2,0xfffc);b=next;}
   directory=pos;break;
  }
 }
 if(directory==~0u)throw std::runtime_error("VMU directory is full");std::vector<unsigned> blocks;
 for(unsigned b=g.userBlocks;b>0&&blocks.size()*512<save.data.size();){--b;if(word(image,g.fat*512+b*2)==0xfffc)blocks.push_back(b);}
 if(blocks.size()*512<save.data.size())throw std::runtime_error("Not enough free VMU blocks");
 for(unsigned i=0;i<blocks.size();++i){std::copy_n(save.data.data()+i*512,512,image.data()+blocks[i]*512);put(image,g.fat*512+blocks[i]*2,i+1<blocks.size()?blocks[i+1]:0xfffa);}
 save.entry[2]=blocks[0];save.entry[3]=blocks[0]>>8;std::copy(save.entry.begin(),save.entry.end(),image.begin()+directory);return image;
}
inline Bytes import_save(const fs::path& path,Bytes image){
 auto file=read(path);auto ext=path.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});if(file.size()==imageSize&&ext!=".vms"&&ext!=".vmi"&&ext!=".dci"){geometry(file);return file;}return insert_save(save_file(path),std::move(image));
}
// Explicit import compatibility within the selected language's managed card.
// This never locates or copies another language's save directory. Matching
// Service uses the same portable protocol with either UI language.
inline Bytes prepare_naomi_card(Bytes image,GameLanguage language=GameLanguage::Japanese){
 auto g=geometry(image);unsigned source=~0u;const char* wanted="STFZERO3.SYS";
 for(unsigned n=0;n<g.directoryBlocks*16;++n){const unsigned pos=(g.directory-n/16)*512+(n%16)*32;if(!image[pos])continue;
  if(std::memcmp(image.data()+pos+4,wanted,12)==0)return image;
  const bool matching=std::memcmp(image.data()+pos+4,"SFZ3_MT_.SYS",12)==0;
  if(matching)return image;
  if(image[pos]==0x33&&word(image,pos+24)==24&&(matching||std::memcmp(image.data()+pos+4,"SFALPHA3.SYS",12)==0))source=pos;
 }
 if(source==~0u)return image;Save copy;std::copy_n(image.data()+source,32,copy.entry.data());std::copy_n(wanted,12,copy.entry.data()+4);
 std::array<bool,256> seen{};unsigned block=word(image,source+2);
 for(unsigned i=0;i<24;++i){if(block>=g.userBlocks||seen[block])throw std::runtime_error("Corrupt Dreamcast system save allocation chain");seen[block]=true;copy.data.insert(copy.data.end(),image.begin()+block*512,image.begin()+(block+1)*512);block=word(image,g.fat*512+block*2);}
 if(block!=0xfffa)throw std::runtime_error("Invalid Alpha 3 system save allocation chain");return insert_save(std::move(copy),std::move(image));
}
class Card final:public dream::maple::Device{
 Bytes image_;fs::path path_;dream::maple::MemoryCard identity_;
 static unsigned swap(unsigned v){return(v>>24)|((v>>8)&0xff00)|((v<<8)&0xff0000)|(v<<24);}
public:
 std::uint64_t reads=0,writes=0;std::array<std::uint8_t,192> lcd{};
 explicit Card(const fs::path& p):image_(read(p)),path_(p){if(image_.size()!=imageSize)throw std::runtime_error("A VMU card must contain 128 KiB");}
 bool has_file(const char* name)const{
  auto g=geometry(image_);for(unsigned n=0;n<g.directoryBlocks*16;++n){unsigned p=(g.directory-n/16)*512+(n%16)*32;if(image_[p]&&std::memcmp(image_.data()+p+4,name,12)==0)return true;}return false;
 }
 std::uint32_t functions()const noexcept override{return identity_.functions();}
 dream::maple::Reply handle(std::uint8_t cmd,const std::uint32_t* args,std::size_t n,dream::maple::Payload& out)override{
  using namespace dream::maple;
  if(cmd==kGetMediaInfo&&n&&args[0]==kStorage){out.u32(kStorage);for(unsigned i=0;i<24;++i)out.u8(image_[255*512+0x40+i]);return kDataTransfer;}
  if(cmd==kBlockRead){if(n<2||args[0]!=kStorage)return kFileError;unsigned block=swap(args[1])&65535;if(block>=256)return kFileError;++reads;out.u32(kStorage);out.u32(args[1]);for(unsigned i=0;i<512;++i)out.u8(image_[block*512+i]);return kDataTransfer;}
  if(cmd==kBlockWrite&&n>=2&&args[0]==kStorage){const auto request=swap(args[1]),block=request&65535,phase=(request>>16)&255;if(block>=256||phase>=4||n!=34)return kFileError;auto next=image_;std::memcpy(next.data()+block*512+phase*128,args+2,128);write(path_,next);image_=std::move(next);++writes;return kDeviceReply;}
  if(cmd==kBlockWrite&&n>=2&&args[0]==kLcd){if((n-2)*4!=lcd.size())return kFileError;std::memcpy(lcd.data(),args+2,lcd.size());return kDeviceReply;}
  return identity_.handle(cmd,args,n,out);
 }
};
}
