// SPDX-License-Identifier: GPL-3.0-or-later
// Native MAX font services. PGF codec and ABI reference: third_party/ppsspp-font.
#include "max_psp_firmware.h"
#include "../third_party/ppsspp-font/PGF.h"
#include <psprecomp/hle.h>
#include <psprecomp/dispatch.h>
#include <psprecomp/recomp_rt.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {
constexpr uint32_t noMemory=0x80460001u,badLibrary=0x80460002u,badParameter=0x80460003u,tooManyFonts=0x80460009u;
struct Params {uint32_t userData,numFonts,cacheData,allocFn,freeFn,openFn,closeFn,readFn,seekFn,errorFn,finishFn;};
struct Slot {unsigned index=0,refs=0;uint32_t allocation=0;};
struct Library {uint32_t handle=0;Params params{};std::array<Slot,9> slots{};};
std::array<Library,4> libraries;
std::array<std::unique_ptr<PGF>,18> faces;
std::array<PGFFontStyle,18> styles;
std::array<uint32_t,18> sizes;
constexpr std::array<uint32_t,18> stingySizes{145844,16680,16920,16872,17112,16648,16928,16792,17160,16192,16476,16300,16656,16176,16436,16272,16704,51856};
static_assert(sizeof(Params)==44 && sizeof(PGFFontStyle)==168 && sizeof(PGFFontInfo)==264 && sizeof(PGFCharInfo)==60 && sizeof(GlyphImage)==24);
uint32_t callback(uint32_t fn,uint32_t userData,uint32_t value){
    auto saved=psp_cpu;psp_cpu.r[PSP_REG_A0]=userData;psp_cpu.r[PSP_REG_A1]=value;
    psp_call_from_host(fn);uint32_t result=psp_cpu.r[PSP_REG_V0];psp_cpu=saved;return result;
}
Library *findLibrary(uint32_t handle){for(auto &lib:libraries)if(handle&&lib.handle==handle)return &lib;return nullptr;}
Slot *findSlot(uint32_t handle,Library **owner=nullptr){
    for(auto &lib:libraries)if(lib.handle)for(unsigned i=0;i<lib.params.numFonts;++i)
        if(handle==lib.handle+0x4cu+i*0x4cu&&lib.slots[i].refs){if(owner)*owner=&lib;return &lib.slots[i];}
    return nullptr;
}
bool errorAt(uint32_t address,uint32_t code){if(!psp_mem_ptr(address,4)){psp_ret(badParameter);return false;}psp_write32(address,code);return true;}
void releaseSlot(Library &lib,Slot &slot){uint32_t allocation=slot.allocation;slot={};if(allocation)callback(lib.params.freeFn,lib.params.userData,allocation);}
void newLibrary(){
    uint32_t paramsAddress=psp_arg(0),error=psp_arg(1);Params params;
    if(!errorAt(error,0))return;
    if(psp_mem_read_block(&params,paramsAddress,sizeof params)||!params.allocFn||!params.freeFn){
        errorAt(error,badParameter);psp_ret(0);return;
    }
    if(!psp_lookup(params.allocFn)||!psp_lookup(params.freeFn)){
        psp_unimplemented(!psp_lookup(params.allocFn)?params.allocFn:params.freeFn,"font callback missing from native AOT");return;
    }
    params.numFonts=std::min(params.numFonts,9u);
    Library *lib=nullptr;for(auto &candidate:libraries)if(!candidate.handle){lib=&candidate;break;}
    if(!lib){errorAt(error,noMemory);psp_ret(0);return;}
    uint32_t bytes=0x4c+params.numFonts*(0x4c+0x230)+18*0xa8;
    uint32_t handle=callback(params.allocFn,params.userData,bytes);
    if(!handle){errorAt(error,noMemory);psp_ret(0);return;}
    void *memory=psp_mem_ptr(handle,bytes);
    if(!memory){psp_unimplemented(handle,"font allocator returned unmapped storage");return;}
    *lib={};lib->handle=handle;lib->params=params;
    std::memset(memory,0,bytes);psp_mem_write_block(handle,&params,sizeof params);
    psp_write32(handle+0x2c,handle+0x4c);psp_write32(handle+0x30,handle+0x4c+params.numFonts*0x4c);
    psp_write_f32(handle+0x38,128.f);psp_write_f32(handle+0x3c,128.f);
    psp_write32(handle+0x40,18);uint32_t list=handle+0x4c+params.numFonts*(0x4c+0x230);psp_write32(handle+0x44,list);
    for(unsigned i=0;i<18;++i)psp_mem_write_block(list+i*sizeof(PGFFontStyle),&styles[i],sizeof(PGFFontStyle));
    errorAt(error,0);psp_ret(handle);
    std::fprintf(stderr,"MAX native font library %08X: %u slots, 18 original disc-updater faces\n",handle,params.numFonts);
}
void doneLibrary(){
    auto *lib=findLibrary(psp_arg(0));if(!lib){psp_ret(badLibrary);return;}
    for(auto &slot:lib->slots)if(slot.refs)releaseSlot(*lib,slot);
    auto params=lib->params;uint32_t handle=lib->handle;*lib={};callback(params.freeFn,params.userData,handle);psp_ret(0);
}
void numberFonts(){uint32_t error=psp_arg(1);if(!findLibrary(psp_arg(0))){errorAt(error,badLibrary);psp_ret(0);return;}if(errorAt(error,0))psp_ret(18);}
void fontList(){
    auto *lib=findLibrary(psp_arg(0));if(!lib){psp_ret(badLibrary);return;}
    unsigned count=unsigned(std::clamp(int32_t(psp_arg(2)),0,18));uint32_t target=psp_arg(1);
    if(!psp_mem_ptr(target,count*sizeof(PGFFontStyle))){psp_ret(badParameter);return;}
    for(unsigned i=0;i<count;++i)psp_mem_write_block(target+i*sizeof(PGFFontStyle),&styles[i],sizeof(PGFFontStyle));psp_ret(0);
}
void optimumFont(){
    auto *lib=findLibrary(psp_arg(0));uint32_t error=psp_arg(2);PGFFontStyle requested{};
    if(!lib){errorAt(error,badLibrary);psp_ret(0);return;}
    if(psp_mem_read_block(&requested,psp_arg(1),sizeof requested)){errorAt(error,badLibrary);psp_ret(0);return;}
    bool anyField=requested.fontFamily||requested.fontStyle||requested.fontLanguage||requested.fontCountry||requested.fontName[0]||requested.fontFileName[0];
    int best=0,nearestIndex=-1;float nearest=std::numeric_limits<float>::infinity();
    float hRes=requested.fontHRes>0?requested.fontHRes:128.f,vRes=requested.fontVRes>0?requested.fontVRes:128.f;
    for(unsigned i=0;i<18;++i){const auto &s=styles[i];
        if((requested.fontFamily&&requested.fontFamily!=s.fontFamily)||(requested.fontStyle&&requested.fontStyle!=s.fontStyle)||
           (requested.fontLanguage&&requested.fontLanguage!=s.fontLanguage)||(requested.fontCountry&&requested.fontCountry!=s.fontCountry)||
           (requested.fontName[0]&&std::strncmp(requested.fontName,s.fontName,64))||
           (requested.fontFileName[0]&&std::strncmp(requested.fontFileName,s.fontFileName,64)))continue;
        if(anyField)best=int(i);
        if(requested.fontH>0){float d=std::fabs(s.fontHRes*s.fontH-hRes*requested.fontH);if(d<nearest){nearest=d;nearestIndex=int(i);}}
        // Firmware compares requested H here too, including for the V metric.
        if(requested.fontV>0){float d=std::fabs(s.fontVRes*s.fontV-vRes*requested.fontH);if(d<nearest){nearest=d;nearestIndex=int(i);}}
    }
    if(errorAt(error,0))psp_ret(uint32_t(nearestIndex>=0?nearestIndex:best));
}
void openFont(){
    auto *lib=findLibrary(psp_arg(0));unsigned index=psp_arg(1),mode=psp_arg(2);uint32_t error=psp_arg(3);
    if(!errorAt(error,0))return;
    if(!lib||index>=18){errorAt(error,lib?badParameter:badLibrary);psp_ret(0);return;}
    unsigned chosen=9;
    for(unsigned i=0;i<lib->params.numFonts;++i)if(lib->slots[i].refs&&lib->slots[i].index==index){chosen=i;break;}
    if(chosen==9)for(unsigned i=0;i<lib->params.numFonts;++i)if(!lib->slots[i].refs){chosen=i;break;}
    if(chosen==9){errorAt(error,tooManyFonts);psp_ret(0);return;}
    auto &slot=lib->slots[chosen];
    if(!slot.refs){uint32_t allocation=callback(lib->params.allocFn,lib->params.userData,mode==1?sizes[index]+12:stingySizes[index]);
        if(!allocation){errorAt(error,noMemory);psp_ret(0);return;}slot.allocation=allocation;slot.index=index;}
    ++slot.refs;errorAt(error,0);psp_ret(lib->handle+0x4c+chosen*0x4c);
}
void closeFont(){Library *lib;auto *slot=findSlot(psp_arg(0),&lib);if(!slot){psp_ret(badParameter);return;}if(--slot->refs==0)releaseSlot(*lib,*slot);psp_ret(0);}
void fontInfo(){
    auto *slot=findSlot(psp_arg(0));PGFFontInfo info{};
    if(!slot||!psp_mem_ptr(psp_arg(1),sizeof info)){psp_ret(badParameter);return;}
    faces[slot->index]->GetFontInfo(&info);info.fontStyle=styles[slot->index];psp_mem_write_block(psp_arg(1),&info,sizeof info);psp_ret(0);
}
void charInfo(){
    auto *slot=findSlot(psp_arg(0));PGFCharInfo info{};
    if(!slot||!psp_mem_ptr(psp_arg(2),sizeof info)){psp_ret(badParameter);return;}
    faces[slot->index]->GetCharInfo(int(psp_arg(1)&0xffff),&info,0);psp_mem_write_block(psp_arg(2),&info,sizeof info);psp_ret(0);
}
void clippedGlyph(){
    auto *slot=findSlot(psp_arg(0));GlyphImage image{};
    if(!slot||psp_mem_read_block(&image,psp_arg(2),sizeof image)){psp_ret(badParameter);return;}
    faces[slot->index]->DrawCharacter(&image,int32_t(psp_arg(3)),int32_t(psp_arg(4)),int32_t(psp_arg(5)),int32_t(psp_arg(6)),int(psp_arg(1)&0xffff),0,FONT_PGF_CHARGLYPH);psp_ret(0);
}
}

extern "C" int alpha_max_font_prepare(const char *root){
    for(unsigned i=0;i<18;++i){
        std::string name=i==0?"jpn0.pgf":i==17?"kr0.pgf":"ltn"+std::to_string(i-1)+".pgf";
        std::string path=std::string(root)+"/flash/font/"+name;FILE *file=std::fopen(path.c_str(),"rb");if(!file)return -1;
        std::fseek(file,0,SEEK_END);long size=std::ftell(file);std::rewind(file);
        if(size<392||size>8*1024*1024){std::fclose(file);return -1;}
        std::vector<u8> data(static_cast<size_t>(size));bool read=std::fread(data.data(),1,data.size(),file)==data.size();std::fclose(file);
        auto face=std::make_unique<PGF>();if(!read||std::memcmp(data.data()+4,"PGF0",4)||!face->ReadPtr(data.data(),data.size()))return -1;
        auto &s=styles[i];s={};s.fontH=s.fontV=(i>=9&&i<=16)?7.f:10.125f;s.fontHRes=s.fontVRes=128.f;
        s.fontFamily=(i>=1&&i<=16&&((i-1)%2))?FONT_FAMILY_SERIF:FONT_FAMILY_SANS_SERIF;
        s.fontStyle=i==0?FONT_STYLE_DB:i==17?FONT_STYLE_REGULAR:((i-1)%8<2?FONT_STYLE_REGULAR:(i-1)%8<4?FONT_STYLE_ITALIC:(i-1)%8<6?FONT_STYLE_BOLD:FONT_STYLE_BOLD_ITALIC);
        s.fontLanguage=i==0?FONT_LANGUAGE_JAPANESE:i==17?FONT_LANGUAGE_KOREAN:FONT_LANGUAGE_LATIN;s.fontCountry=i==17?3:1;
        std::memcpy(s.fontName,face->header.fontName,64);std::snprintf(s.fontFileName,sizeof s.fontFileName,"%s",name.c_str());
        faces[i]=std::move(face);sizes[i]=uint32_t(size);
    }
    for(auto &lib:libraries)lib={};
#define REG(nid,name,fn) psp_hle_register(nid,"sceLibFont",name,fn)
    REG(0x67F17ED7u,"sceFontNewLib",newLibrary);REG(0x574B6FBCu,"sceFontDoneLib",doneLibrary);
    REG(0x27F6E642u,"sceFontGetNumFontList",numberFonts);REG(0xBC75D85Bu,"sceFontGetFontList",fontList);
    REG(0x099EF33Cu,"sceFontFindOptimumFont",optimumFont);REG(0xA834319Du,"sceFontOpen",openFont);
    REG(0x3AEA8CB6u,"sceFontClose",closeFont);REG(0x0DA7535Eu,"sceFontGetFontInfo",fontInfo);
    REG(0xDCC80C2Fu,"sceFontGetCharInfo",charInfo);REG(0xCA1E6945u,"sceFontGetCharGlyphImage_Clip",clippedGlyph);
#undef REG
    std::fprintf(stderr,"MAX native font assets: 18 original updater faces parsed\n");return 0;
}
