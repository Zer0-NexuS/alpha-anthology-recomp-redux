// Private diagnostic: Alpha3 GPU menu composition versus its own independent CPS2 raster.
#include "native_options/original_color_video.h"
#include "../third_party/cps2recomp/video/video.h"
#include <SDL3/SDL.h>
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <array>
#include <vector>
#include <filesystem>
#include <cstring>
#include <algorithm>
using namespace alpha::native_options;
namespace {
std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error(p.string());std::vector<uint8_t> b(f.tellg());f.seekg(0);f.read((char*)b.data(),b.size());if(!f)throw std::runtime_error("read");return b;}
unsigned le(const uint8_t*p,unsigned n=2){unsigned v=0;for(unsigned i=0;i<n;i++)v|=unsigned(p[i])<<(8*i);return v;}
void be(uint8_t*p,unsigned v){p[0]=v>>8;p[1]=v;}
void require(bool ok){if(!ok)throw std::runtime_error(SDL_GetError());}
void identity(const std::vector<uint8_t>& bytes,const char* expected){std::array<uint8_t,32> hash{};char text[65];crypto_hash_sha256(hash.data(),bytes.data(),bytes.size());sodium_bin2hex(text,65,hash.data(),32);if(std::strcmp(text,expected))throw std::runtime_error("reference identity");}
}
int main(int argc,char**argv){try{
    if(argc!=3)throw std::runtime_error("source-root output-directory");
    const std::filesystem::path root=argv[1],out=argv[2];std::filesystem::create_directories(out);
    auto records=read(root/"cache/tests/alpha3_color_preview_vectors181.bin");
    identity(records,"7d801d7aef1f5e84c426c25523438b4cf47730ebc666aa72879a305227371364");
    if(std::memcmp(records.data(),"A3NCLR01",8))throw std::runtime_error("records header");
    const auto graphics=read(root/"cache/tests/alpha3_color_graphics181.bin");
    identity(graphics,"f98ffd599956c3107c598774beceabc877e1ea1ce5d7ccc168139c36e7150663");
    std::array<std::vector<uint8_t>,4> bankTables;
    bankTables[0]=read(root/"cache/tests/alpha3_color_bank0_table181.bin");
    identity(bankTables[0],"cbfbd12cff76767adf672487c6deba7da643314023224357f53caf37489114f2");
    std::vector<uint8_t> vram(0x30000),objects(0x2000);
    std::array<uint16_t,32> a{},b{};std::array<uint16_t,6> registers{};b[0x30/2]=1;registers[4]=64;registers[5]=16;
    cps2recomp::Video::Sources sources; sources.graphics=graphics.data();sources.graphicsSize=graphics.size();sources.videoRam=vram.data();sources.cpsA=a.data();sources.cpsB=b.data();sources.objectRegs=registers.data();
    cps2recomp::Video reference(sources);reference.anthology=true;reference.layerMask=1;reference.markObjects=true;
    require(SDL_Init(SDL_INIT_VIDEO));auto* surface=SDL_CreateSurface(384,224,SDL_PIXELFORMAT_RGBA32);if(!surface)throw std::runtime_error(SDL_GetError());
    auto* renderer=SDL_CreateSoftwareRenderer(surface);if(!renderer)throw std::runtime_error(SDL_GetError());
    unsigned comparisons=0,negativePixels=0;
    constexpr std::array<unsigned,31> sampleCounts={6,6,6,6,4,6,4,6,6,6,6,6,6,6,6,6,6,6,2,2,6,6,0,6,6,6,6,6,6,6,6};
    std::array<std::array<bool,6>,31> covered{};
    {
    OriginalColorVideo gpu(renderer,root/"cache/menu/native-options",OriginalMenuTitle::Alpha3);
    std::vector<uint32_t> expected(384*224);
    for(size_t at=8;at<records.size();){
        if(at+168>records.size())throw std::runtime_error("record truncated");
        const auto* header=records.data()+at;const unsigned character=header[0],sample=header[1],field=le(header+2),count=le(header+4,4);at+=8;
        const auto* actor=records.data()+at;at+=64;const auto* palette=records.data()+at;at+=96;const auto* packet=records.data()+at;at+=count;
        if(at>records.size()||count<36)throw std::runtime_error("packet truncated");
        if(field!=31)continue; // All32 fields have the same original static pose.
        if(character>=31||sample>=sampleCounts[character])throw std::runtime_error("record indices");
        if(covered[character][sample])throw std::runtime_error("duplicate sample");
        covered[character][sample]=true;
        for(unsigned variant=0;variant<5;variant++){
            std::vector<uint8_t> pal(palette,palette+96),obj(packet,packet+count);
            // Independent negative controls: flips, changed brightness/RGB and
            // overlapping opaque objects. These exercise beyond the static pose.
            if(variant==1||variant==2)for(unsigned n=32;n+8<=count-4;n+=8)obj[n+6]^=variant==1?32:64;
            if(variant==3)for(unsigned n=0;n<48;n++){const unsigned v=0x1000u*(n%16)|((n*257+0x591)&0xFFF);pal[n*2]=v;pal[n*2+1]=v>>8;}
            if(variant==4 && count>=52){obj[40]=obj[32];obj[41]=obj[33];obj[42]=obj[34];obj[43]=obj[35];}
            for(unsigned n=0;n<48;n++)be(vram.data()+n*2,le(pal.data()+n*2));
            std::fill(objects.begin(),objects.end(),0);size_t dst=0;
            for(unsigned n=32;n+8<=count-4;n+=8){
                unsigned x=le(obj.data()+n),y=le(obj.data()+n+2),code=le(obj.data()+n+4),attr=le(obj.data()+n+6);
                const unsigned bank=y>>13&7;
                if(bank>=bankTables.size()||code*4+4>bankTables[bank].size())throw std::runtime_error("Alpha3 original resource bank");
                code=le(bankTables[bank].data()+code*4,4);
                // The original PS2 packet has a logical resource-bank tag;
                // convert it to the board's expanded tile-number fields.
                x=(x&0xF3FF)|((code>>8)&0xC00);y=(y&0x1FFF)|((code>>3)&0x6000);
                be(objects.data()+dst,x);be(objects.data()+dst+2,y);be(objects.data()+dst+4,code);be(objects.data()+dst+6,attr);dst+=8;
            }
            be(objects.data()+dst,0x8000);be(objects.data()+dst+2,0x8000);
            reference.CopyPalette();reference.LatchObjects(objects.data());for(int line=0;line<224;line++)reference.RenderLine(line,expected.data()+line*384);
            require(SDL_SetRenderDrawColor(renderer,0,0,0,255));require(SDL_RenderClear(renderer));
            ColorPreviewData data;data.active=true;data.character=character;data.sample=sample;data.actor={actor,64};data.palette=pal;data.objects=obj;
            gpu.draw(data,SDL_FRect{0,0,384,224},false);require(SDL_RenderPresent(renderer));
            unsigned differences=0;int firstX=-1,firstY=-1;
            for(unsigned y=0;y<224;y++){const auto* got=(const uint8_t*)surface->pixels+y*surface->pitch;for(unsigned x=0;x<384;x++){
                const uint32_t value=expected[y*384+x];const uint8_t r=value,g=value>>8,bl=value>>16;
                if(got[x*4]!=r||got[x*4+1]!=g||got[x*4+2]!=bl||got[x*4+3]!=255){differences++;if(firstX<0){firstX=x;firstY=y;}}
            }}
            if(differences){SDL_SaveBMP(surface,(out/"GPU_Failed.bmp").c_str());std::cerr<<"COLOR_MISMATCH character="<<character<<" sample="<<sample<<" variant="<<variant<<" pixels="<<differences<<" first="<<firstX<<","<<firstY<<"\n";return 2;}
            comparisons++;
            if(variant==0){
                // A deliberately missing preview must fail visibly for every
                // character/sample; alpha-only image comparisons cannot hide it.
                unsigned ink=0;for(auto pixel:expected)if(pixel&0xFFFFFF)ink++;
                if(!ink)throw std::runtime_error("blank reference preview");negativePixels+=ink;
                if(sample==0)SDL_SaveBMP(surface,(out/("Character_"+std::to_string(character)+".bmp")).c_str());
            }
        }
    }
    if(comparisons!=840)throw std::runtime_error("comparison coverage");
    for(unsigned c=0;c<covered.size();++c)for(unsigned s=0;s<6;++s)
        if(covered[c][s]!=(s<sampleCounts[c]))throw std::runtime_error("character/sample coverage");
    }
    SDL_DestroyRenderer(renderer);SDL_DestroySurface(surface);SDL_Quit();
    std::cout<<"ALPHA3_COLOR_REFERENCE_PASS characters=30 source_descriptors=31 distinct_samples=168 variants=5 exact_rgb_alpha_comparisons="<<comparisons<<" missing_preview_negative_pixels="<<negativePixels<<" private_software_diagnostic=true windows_runtime_verified=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
