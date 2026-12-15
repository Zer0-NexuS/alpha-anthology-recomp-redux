#include "../src/naomi/presentation.h"
#include <cstdio>
#include <stdexcept>
int main()try{
 unsigned checks=0;auto need=[&](bool ok){++checks;if(!ok)throw std::runtime_error("NAOMI presentation migration failed");};
 auto defaults=alpha::naomi::presentation_defaults();need(defaults.filter==alpha::VideoFilter::Sharp&&defaults.original);
 need(alpha::PresentationOptions{}.filter==alpha::VideoFilter::Normal2x);
 auto old=alpha::PresentationOptions{};old.volume=55;old.windowWidth=1280;old.windowHeight=720;
 auto migrated=alpha::naomi::decode_presentation(old.encode());need(migrated.filter==alpha::VideoFilter::Sharp);need(migrated.volume==55&&migrated.windowWidth==1280&&migrated.windowHeight==720);
 auto reopened=alpha::naomi::decode_presentation(alpha::naomi::encode_presentation(migrated));need(reopened==migrated);
 need(migrated.renderMode==alpha::naomi::RenderMode::Original);
 auto full=defaults;full.renderMode=alpha::naomi::RenderMode::Full224;need(alpha::naomi::decode_presentation(alpha::naomi::encode_presentation(full))==full);
 need(alpha::naomi::decode_presentation("NAOMI1\n"+defaults.encode()).renderMode==alpha::naomi::RenderMode::Original);
 for(auto filter:{alpha::VideoFilter::Nearest,alpha::VideoFilter::Normal2x,alpha::VideoFilter::Bilinear,alpha::VideoFilter::Sharp,alpha::VideoFilter::CRT}){auto custom=defaults;custom.filter=filter;need(alpha::naomi::decode_presentation(alpha::naomi::encode_presentation(custom))==custom);}
 old.filter=alpha::VideoFilter::CRT;need(alpha::naomi::decode_presentation(old.encode()).filter==alpha::VideoFilter::CRT);
 defaults.integerPixels=true;need(alpha::naomi::decode_presentation(alpha::naomi::encode_presentation(defaults)).integerPixels);
 bool rejected=false;try{(void)alpha::naomi::decode_presentation("NAOMI2\ninvalid");}catch(...){rejected=true;}need(rejected);
 std::printf("{\"passed\":true,\"checks\":%u,\"default_filter\":\"SHARP BILINEAR\",\"legacy_default_migrated_once\":true,\"explicit_current_choices_preserved\":true}\n",checks);
}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}
