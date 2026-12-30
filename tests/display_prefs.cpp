#define SDL_MAIN_HANDLED
#include "filter_view.h"
#include "handheld_video.h"
#include "anthology_carousel.h"
#include "menu_brand.h"
#include "publicity/options_page.h"
#include <cassert>
#include <iostream>
#include <set>
#include <map>
using namespace alpha;
using namespace rhk::ui;
namespace fs=std::filesystem;
std::vector<unsigned char> read(SDL_Surface* s){
 auto p=(unsigned char*)s->pixels;return {p,p+s->h*s->pitch};
}
int main(int argc,char**argv){
 assert(argc==3);assert(SDL_Init(0));auto dir=fs::path(argv[2]);
 using D=DisplayPrefs;
 std::vector<std::string> names;
 for(auto& card:collectionCards)names.push_back(card.id);
 names.push_back("sfz3mix");names.push_back("naomi");names.push_back("dreamcast");
 assert(names.size()==18);
 std::set<fs::path> paths;
 unsigned total=0,portable=0,locked=0;
 for(const auto& name:names){
  D d;d.load(dir,name,VideoFilter::Sharp);assert(!d.configured&&d.flags==D::sharp&&!d.fill);
  assert(paths.insert(d.path).second);
  bool wide=true;
  Menu m([&](auto){return d.page(m,[&]{wide=false;},wide);});
  m.open(true);
  for(bool f:{false,true}){
   if(d.fill!=f){m.select(0);m.key(Key::Accept);assert(d.fill==f&&!wide);}
   for(unsigned bits=0;bits<32;bits++){
    int i=0;for(auto flag:{D::normal,D::crt,D::linear,D::sharp,D::nearest}){
     m.select(++i);if((bits^d.flags)&flag)m.key(bits&flag?Key::Right:Key::Left);
    }
    assert(bits==d.flags);if(!d.configured)d.set(f,bits);
    D loaded;loaded.load(dir,name,VideoFilter::Normal2x);assert(loaded.flags==bits&&loaded.fill==f);
    auto v=d.view(VideoViewport(1920,1080,384,224,DisplayMode::Authentic),1920,1080,false);
    assert(v.height==1080&&v.x==(f?0:240)&&v.width==(f?1920:1440));
    for(bool isWide:{false,true}){
      Row art;art.value=[](){return "ON";};bool toggled=false;art.activate=[&]{toggled=true;};
      D::guard(art,d.allowArt(isWide));
      if(isWide||f){assert(art.value()=="OFF"&&art.enabled&&!art.enabled()&&!art.activate&&!art.adjust);++locked;}
      else{art.activate();assert(toggled);}
    }
    if(auto* p=handheldProfile(name)){
      auto l=gameLayout(*p,1920,1080,d);
      auto cfg=portableConfig(*p,l,"runtime",dir,false,d);
      assert(cfg.find("video_filter = ")==cfg.npos&&cfg.find("video_shader_enable = true")!=cfg.npos);
      assert((cfg.find("input_overlay_enable = false")!=cfg.npos)==f);
      if(f)assert(l.game.x==0&&l.game.y==0&&l.game.w==1920&&l.game.h==1080&&cfg.find("video_scale_integer = false")!=cfg.npos);
      ++portable;
    }
    ++total;
   }
  }
  d.set(false,unsigned(paths.size()));
 }
 for(unsigned i=0;i<names.size();i++){D d;d.load(dir,names[i],VideoFilter::Normal2x);assert(d.flags==i+1&&!d.fill);}
 std::cout<<total<<" mode and filter combinations across "<<names.size()<<" independent keys, "<<portable<<" portable configs, "<<locked<<" disabled bezel assertions PASS\n";
 for(auto& p:{gbaAlpha3,gbcAlpha,snesAlpha2}){
    D d;d.load(dir,"stock",VideoFilter::Normal2x);auto l=gameLayout(p,1920,1080,d);
    auto cfg=portableConfig(p,l,"runtime",dir,false,d);
    assert(cfg.find("input_overlay_enable = true")!=cfg.npos);
    assert((cfg.find("video_filter = ")==cfg.npos)==p.lcd);
    assert((cfg.find("video_shader_enable = true")!=cfg.npos)==p.lcd);
    assert(cfg.find("input_toggle_fullscreen = \"enter\"")!=cfg.npos);
 }
 D v;v.load(dir,"publicity",VideoFilter::Normal2x);PresentationOptions opts;opts.original=false;opts.bezel=true;
 Menu cp([&](auto id){if(id=="publicity-filters")return v.page(cp,[&]{opts.original=true;},!opts.original);return publicity::optionsPage(true,opts,[]{},[](auto){assert(false);},nullptr,&v,&cp);});
 cp.open(true);cp.select(6);cp.key(Key::Accept);assert(opts.bezel);
 cp.select(1);cp.key(Key::Accept);assert(cp.page()=="publicity-filters");
 cp.key(Key::Accept);assert(opts.original&&v.fill);
 cp.key(Key::Back);cp.select(6);cp.key(Key::Accept);assert(opts.bezel);
 for(int i=0;i<32;i++)std::ofstream(dir/("shader"+std::to_string(i)+".glsl"))<<portableFilter(i);
 auto s=SDL_CreateSurface(1280,720,SDL_PIXELFORMAT_RGBA32);assert(s);
 auto r=SDL_CreateSoftwareRenderer(s);assert(r);
 {
  SdlOverlay o(r);MenuBrand b(r,argv[1]);o.set_brand(b.texture());
  D d;d.load(dir,"qa",VideoFilter::Normal2x);Menu m([&](auto){return d.page(m);});m.open(true);
  m.select(0);m.key(Key::Accept);m.select(2);m.key(Key::Accept);m.select(4);m.key(Key::Accept);
  assert(d.fill&&d.flags==7);
  SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderClear(r);o.draw(m);
  assert(SDL_RenderPresent(r));assert(SDL_SavePNG(s,(dir/"filter-menu.png").string().c_str()));
 }
 SDL_DestroyRenderer(r);SDL_DestroySurface(s);
 auto canvas=SDL_CreateSurface(571,327,SDL_PIXELFORMAT_RGBA32);assert(canvas);r=SDL_CreateSoftwareRenderer(canvas);assert(r);
 {
  FilterView fv;std::vector<uint32_t> raw(384*224),rep;
  // Deterministic high-frequency edges exercise the filters without game media.
  for(unsigned y=0;y<224;y++)for(unsigned x=0;x<384;x++)
   raw[384*y+x]=0xff000000u|((x^y)&255u)|((x*17u&255u)<<8)|((y*29u&255u)<<16);
  SDL_FRect dest{0,0,571,327};
  std::map<unsigned,std::vector<unsigned char>> result;
  for(int run=0;run<2;++run)for(unsigned n=0;n<32;n++){
   unsigned flags=run?31-n:n;
   int multi=FilterPixels(raw,384,224,flags&1?VideoFilter::Normal2x:VideoFilter::Nearest,rep);
   auto tex=SDL_CreateTexture(r,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STREAMING,384*multi,224*multi);assert(tex);
   SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_NONE);
   assert(SDL_UpdateTexture(tex,nullptr,multi==1?raw.data():rep.data(),384*4*multi));SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderClear(r);
   fv.draw(r,tex,384*multi,224*multi,dest,flags);
   if(flags&2){
    auto mask=CRTMask(224,35);auto crt=SDL_CreateTexture(r,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STATIC,1,896);
    assert(SDL_UpdateTexture(crt,nullptr,mask.data(),4));SDL_SetTextureBlendMode(crt,SDL_BLENDMODE_BLEND);SDL_SetTextureScaleMode(crt,SDL_SCALEMODE_NEAREST);
    SDL_RenderTexture(r,crt,nullptr,&dest);SDL_DestroyTexture(crt);
   }
   SDL_RenderPresent(r);
   auto bytes=read(canvas);
   if(!run)result[flags]=bytes;else assert(bytes==result[flags]);SDL_DestroyTexture(tex);
  }
  for(unsigned m=0;m<32;m++)if(!(m&2))assert(result[m]!=result[m|2]);
  for(unsigned m:{4u,8u,12u})assert(result[m]!=result[m|16]&&result[m]!=result[m|1]);
  assert(result[4]!=result[12]&&result[8]!=result[12]);
  std::cout<<"PASS 32 SDL outputs, forward and reverse; CRT, 2x and mixed sampling verified\n";
 }
 SDL_DestroyRenderer(r);SDL_DestroySurface(canvas);SDL_Quit();
}
