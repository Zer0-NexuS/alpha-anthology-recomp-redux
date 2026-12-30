#pragma once
#include "display_prefs.h"
#include "handheld_profile.h"
namespace alpha {
inline HandheldLayout gameLayout(const HandheldProfile& p,int w,int h,const DisplayPrefs& settings){
    if(settings.fill)return {w,h,0,{0,0,w,h},{0,0,w,h}};
    return handheldLayout(p,w,h);
}
inline std::string portableConfig(const HandheldProfile& p,const HandheldLayout &l,const std::filesystem::path& runtime,const std::filesystem::path& prefs,bool mute,const DisplayPrefs& settings){
    auto text=handheldConfig(p,l,runtime,prefs,mute);
    auto replace=[&](std::string key,std::string value){
        auto start=text.find(key+" = ");
        if(start==std::string::npos)return;
        auto end=text.find('\n',start);
        text.replace(start,end+1-start,value.empty()?"":key+" = "+value+"\n");
    };
    // Preserve the disabled game and menu hotkeys, apart from Alt+Enter.
    replace("input_enable_hotkey","\"alt\"");
    replace("input_toggle_fullscreen","\"enter\"");
    text+="video_window_show_decorations = true\nvideo_window_custom_size_enable = true\n";
    text+="video_window_width = "+std::to_string(l.width*3/4)+"\nvideo_window_height = "+std::to_string(l.height*3/4)+"\n";
    if(!settings.configured)return text;
    if(settings.fill){
        replace("video_scale_integer","false");
        replace("input_overlay_enable","false");
    }
    replace("video_shader_enable","true");
    replace("video_filter","");
    return text;
}
inline std::string portableFilter(unsigned flags){
    return "#version 130\n#define MASK "+std::to_string(flags)+"\n"+R"GLSL(
#if defined(VERTEX)
uniform mat4 MVPMatrix;
in vec4 VertexCoord;
in vec2 TexCoord;
out vec2 tc;
void main(){gl_Position=MVPMatrix*VertexCoord;tc=TexCoord;}
#elif defined(FRAGMENT)
uniform sampler2D Texture;
uniform vec2 InputSize,OutputSize,TextureSize;
in vec2 tc;
out vec4 FragColor;
vec3 pixel(vec2 p){
 return texture(Texture,(clamp(p,vec2(0.),InputSize-1.)+.5)/TextureSize).rgb;
}
vec3 sampleGrid(vec2 p,float scale){
 vec2 q=p*scale-.5,lo=floor(q),f=fract(q);
 return mix(mix(pixel(floor(lo/scale)),pixel(floor((lo+vec2(1.,0.))/scale)),f.x),
            mix(pixel(floor((lo+vec2(0.,1.))/scale)),pixel(floor((lo+1.)/scale)),f.x),f.y);
}
void main(){
 vec2 p=tc*TextureSize,uv=p/InputSize;
 float scale=(MASK&1)!=0?2.:1.;
 vec3 c=vec3(0.);float cnt=0.;
 if((MASK&8)!=0){c+=sampleGrid(p,scale);cnt+=1.;}
 if((MASK&4)!=0){vec2 factor=floor(OutputSize/InputSize);c+=sampleGrid(p,scale*clamp(min(factor.x,factor.y),1.,8.));cnt+=1.;}
 if((MASK&16)!=0||cnt==0.){c+=pixel(floor(p));cnt+=1.;}
 c/=cnt;
 if((MASK&2)!=0){
  vec2 q=uv*2.-1.;float x=mod(floor(uv.x*OutputSize.x),3.);
  c*= (.87-.13*cos(6.28318530718*p.y))*(1.-.12*dot(q,q))*vec3(x==0.?1.:.94,x==1.?1.:.94,x==2.?1.:.94);
 }
 FragColor=vec4(c,1.);
}
#endif
)GLSL";
}
inline std::string portablePreset(){
    return "shaders = 1\nshader0 = \"x4.glsl\"\nfilter_linear0 = false\nscale_type0 = \"viewport\"\nscale0 = 1.0\n";
}
}
