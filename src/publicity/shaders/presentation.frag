#version 450
layout(set=2,binding=0) uniform sampler2D sourceImage;
layout(set=3,binding=0,std140) uniform Settings {uvec4 sizes;uvec4 options;} settings;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 colour;
vec4 fetchPixel(ivec2 p){return texelFetch(sourceImage,clamp(p,ivec2(0),ivec2(settings.sizes.xy)-1),0);}
vec4 bilinear(vec2 p){ivec2 lo=ivec2(floor(p));vec2 f=fract(p);return mix(mix(fetchPixel(lo),fetchPixel(lo+ivec2(1,0)),f.x),mix(fetchPixel(lo+ivec2(0,1)),fetchPixel(lo+ivec2(1,1)),f.x),f.y);}
vec4 sharp(vec2 q,float factor){vec2 p=q*vec2(settings.sizes.xy)*factor-.5;ivec2 lo=ivec2(floor(p));vec2 f=fract(p);return mix(mix(fetchPixel(ivec2(floor(vec2(lo)/factor))),fetchPixel(ivec2(floor(vec2(lo+ivec2(1,0))/factor))),f.x),mix(fetchPixel(ivec2(floor(vec2(lo+ivec2(0,1))/factor))),fetchPixel(ivec2(floor(vec2(lo+ivec2(1,1))/factor))),f.x),f.y);}
void main(){
 uint mode=settings.options.x;
 float scale=(mode&1u)!=0u?2.:1.;
 colour=vec4(0.);float count=0.;
 if((mode&4u)!=0u){colour+=sharp(uv,float(max(1u,settings.options.z))*scale);count+=1.;}
 if((mode&8u)!=0u){colour+=scale==2.?sharp(uv,2.):bilinear(uv*vec2(settings.sizes.xy)-.5);count+=1.;}
 if((mode&16u)!=0u||count==0.){colour+=fetchPixel(ivec2(uv*vec2(settings.sizes.xy)));count+=1.;}
 colour/=count;
 if((mode&2u)!=0u){
  vec2 pos=uv*2.-1.;float strength=float(settings.options.y)/100.;float amplitude=(.13/.35)*strength;
  float scan=1.-amplitude-amplitude*cos(6.28318530718*uv.y*float(settings.sizes.y));float vignette=1.-(.12/.35)*strength*dot(pos,pos);
  uint x=uint(uv.x*float(settings.sizes.z));float muted=1.-(.06/.35)*strength;
  vec3 triad=vec3(x%3u==0u?1.:muted,x%3u==1u?1.:muted,x%3u==2u?1.:muted);
  colour.rgb*=scan*vignette*triad;
 }
 colour=vec4(clamp(colour.rgb,0.,1.),1.);
}
