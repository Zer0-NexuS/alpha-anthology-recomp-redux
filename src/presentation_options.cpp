#include "presentation_options.h"
#include <sstream>
#include <stdexcept>

namespace alpha {
std::string PresentationOptions::encode() const {
    if(volume>100||(!original&&integerPixels)||unsigned(filter)>4||scanlines>100||windowWidth<640||windowWidth>8192||windowHeight<360||windowHeight>8192)throw std::runtime_error("Invalid presentation settings");
    return "ALPHA7\n"+std::to_string(original)+" "+std::to_string(muted)+" "+
           std::to_string(mono)+" "+std::to_string(volume)+" "+std::to_string(fullscreen)+" "+
           std::to_string(vibration[0])+" "+std::to_string(vibration[1])+" "+std::to_string(integerPixels)+" "+
           std::to_string(unsigned(filter))+" "+std::to_string(scanlines)+" "+std::to_string(vsync)+" "+
           std::to_string(windowWidth)+" "+std::to_string(windowHeight)+" "+std::to_string(bezel)+"\n";
}
PresentationOptions PresentationOptions::decode(std::string_view text) {
    if(text.size()>4096)throw std::runtime_error("Settings file is too large");
    std::istringstream in{std::string(text)};std::string magic,extra;
    unsigned original,mute,mono=0,volume=100,fullscreen=0,one=1,two=1,integer=0;
    unsigned filter=unsigned(VideoFilter::Normal2x),scanlines=35,vsync=1,width=1920,height=1080,bezel=1;
    if(!(in>>magic>>original>>mute) || magic.size()!=6 || !magic.starts_with("ALPHA") || magic[5]<'1' || magic[5]>'7')throw std::runtime_error("Invalid settings file");
    if(magic!="ALPHA1"&&!(in>>mono>>volume>>fullscreen))throw std::runtime_error("Incomplete settings file");
    if(magic!="ALPHA1"&&magic!="ALPHA2"&&!(in>>one>>two))throw std::runtime_error("Incomplete vibration settings");
    if(magic[5]>='4'&&!(in>>integer))throw std::runtime_error("Incomplete display settings");
    if(magic[5]>='5'&&!(in>>filter>>scanlines>>vsync>>width>>height))throw std::runtime_error("Incomplete video settings");
    if(magic[5]=='7'&&!(in>>bezel))throw std::runtime_error("Incomplete bezel setting");
    if(in>>extra || original>1 || mute>1 || mono>1 || fullscreen>1 || volume>100||one>1||two>1||integer>1||(!original&&integer)||filter>4||scanlines>100||vsync>1||width<640||width>8192||height<360||height>8192||bezel>1)throw std::runtime_error("Invalid settings value");
    // Upgrade the old default once; new-schema explicit Nearest stays explicit.
    if(magic=="ALPHA5"&&filter==unsigned(VideoFilter::Nearest))filter=unsigned(VideoFilter::Normal2x);
    return {bool(original),bool(mute),bool(mono),bool(fullscreen),volume,{bool(one),bool(two)},bool(integer),VideoFilter(filter),scanlines,bool(vsync),width,height,bool(bezel)};
}
}
