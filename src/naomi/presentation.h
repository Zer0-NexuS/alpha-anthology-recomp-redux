#pragma once
#include "../presentation_options.h"
#include "render_mode.h"
namespace alpha::naomi {
struct NativePresentationOptions:PresentationOptions {
    RenderMode renderMode=RenderMode::Original;
    bool operator==(const NativePresentationOptions&)const=default;
};
inline NativePresentationOptions presentation_defaults(){
    NativePresentationOptions out;out.original=true;out.filter=VideoFilter::Sharp;return out;
}
inline NativePresentationOptions decode_presentation(std::string_view text){
    constexpr std::string_view header="NAOMI1\n",next="NAOMI2\n";const bool current=text.starts_with(header)||text.starts_with(next);
    NativePresentationOptions out;
    if(text.starts_with(next)){
        text.remove_prefix(next.size());const auto end=text.find('\n');const auto mode=text.substr(0,end);
        if(mode=="render=full224")out.renderMode=RenderMode::Full224;
        else if(mode!="render=original")throw std::runtime_error("Invalid native render mode");
        if(end==text.npos)throw std::runtime_error("Missing native presentation settings");text.remove_prefix(end+1);
    }else if(text.starts_with(header))text.remove_prefix(header.size());
    static_cast<PresentationOptions&>(out)=PresentationOptions::decode(text);
    // Upgrade the old NAOMI default once. New-schema deliberate selections,
    // including Normal2x, remain explicit on subsequent launches.
    if(!current&&out.filter==VideoFilter::Normal2x)out.filter=VideoFilter::Sharp;
    out.original=true;return out;
}
inline std::string encode_presentation(NativePresentationOptions out){
    out.original=true;return std::string("NAOMI2\nrender=")+(out.renderMode==RenderMode::Full224?"full224\n":"original\n")+out.encode();
}
}
