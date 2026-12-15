// Native Windows hardware rendering. No software/WARP device is accepted.
#include "d3d11_video.h"
#include "command_preparation.h"
#include "presentation_window.h"
#include "shaders/embedded.h"
#include "shaders/precompiled.h"
#include "startup_trace.h"
#include "../crash_report.h"
#include "../video_viewport.h"
#include "../gpu/d3d11_hardware.h"
#include <SDL3/SDL.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <utility>
#include <future>
#include <fstream>
#include <filesystem>
#include <sodium.h>
namespace alpha::saturn {
using Microsoft::WRL::ComPtr;
namespace {
void require(HRESULT result,const char *operation){if(FAILED(result)){char message[256];std::snprintf(message,sizeof(message),"%s failed (Direct3D 0x%08lX)",operation,(unsigned long)result);throw std::runtime_error(message);}}
struct Buffer {ComPtr<ID3D11Buffer> data;ComPtr<ID3D11ShaderResourceView> read;ComPtr<ID3D11UnorderedAccessView> write;unsigned words=0;};
struct Surface {
 ComPtr<ID3D11Texture2D> data;ComPtr<ID3D11ShaderResourceView> read;ComPtr<ID3D11UnorderedAccessView> write;SDL_Texture *wrapped=nullptr;unsigned width=0,height=0;
 Surface()=default;Surface(const Surface&)=delete;Surface& operator=(const Surface&)=delete;
 ~Surface(){if(wrapped)SDL_DestroyTexture(wrapped);}
};
HRESULT createProgram(ID3D11Device *device,const void *data,std::size_t size,ComPtr<ID3D11ComputeShader>& shader,const D3D11Video::Progress& progress,unsigned stage){
 if(device->GetCreationFlags()&D3D11_CREATE_DEVICE_SINGLETHREADED)return device->CreateComputeShader(data,size,nullptr,&shader);
 struct Result{HRESULT status;ComPtr<ID3D11ComputeShader> shader;};
 auto creating=std::async(std::launch::async,[=]{coreRole(1,"graphics-startup");Result r;r.status=device->CreateComputeShader(data,size,nullptr,&r.shader);return r;});const auto began=SDL_GetTicksNS();
 while(creating.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready){startup::mainStage("GPU program creation");SDL_PumpEvents();if(progress&&SDL_GetTicksNS()-began>UINT64_C(150000000))progress(stage,"Preparing graphics");SDL_Delay(2);}
 auto result=creating.get();shader=std::move(result.shader);return result.status;
}
ComPtr<ID3D11ComputeShader> compile(ID3D11Device *device,const char *name,const char *source,const D3D11Video::Progress& progress,unsigned stage,std::vector<unsigned char> *keepCode=nullptr){
 constexpr UINT flags=D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_IEEE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3;
 std::array<unsigned char,32> sourceHash{};crypto_hash_sha256_state hash;crypto_hash_sha256_init(&hash);const char target[]="alpha-d3d11-cs5-main-ieee-source-v2";crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(target),sizeof(target));crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(source),std::strlen(source));crypto_hash_sha256_final(&hash,sourceHash.data());char hex[65];sodium_bin2hex(hex,sizeof(hex),sourceHash.data(),sourceHash.size());
 std::filesystem::path cache;char *preferences=SDL_GetPrefPath("NativeRecomp","AlphaAnthology");if(preferences){cache=std::filesystem::u8path(preferences)/"d3d11-shaders"/(std::string(hex)+".cso");SDL_free(preferences);}
 const auto *saved=precompiled::find(sourceHash);
 auto identify=[&](const void *data,std::size_t size,const char *origin){std::array<unsigned char,32> digest{};crypto_hash_sha256(digest.data(),static_cast<const unsigned char*>(data),size);char codeHex[65];sodium_bin2hex(codeHex,sizeof(codeHex),digest.data(),digest.size());std::fprintf(stderr,"DIRECT3D_SHADER_ID name=%s origin=%s source_sha256=%s dxbc_sha256=%s bytes=%zu\n",name,origin,hex,codeHex,size);};
 ComPtr<ID3D11ComputeShader> shader;
 if(!cache.empty()){
  std::ifstream input(cache,std::ios::binary|std::ios::ate);auto size=input?input.tellg():std::streampos(0);
  if(size>=112&&size<16*1024*1024){std::vector<unsigned char> data(static_cast<std::size_t>(size));input.seekg(0);input.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size()));std::array<unsigned char,32> digest{};crypto_hash_sha256(digest.data(),data.data()+80,data.size()-80);
   const bool bound=!saved||(data.size()-80==saved->size&&!std::memcmp(data.data()+80,saved->bytes,saved->size));
   if(!bound)std::fprintf(stderr,"DIRECT3D_SHADER_CACHE rejected name=%s reason=precompiled_payload_changed\n",name);
   if(input&&bound&&!std::memcmp(data.data(),"AD3DCS01",8)&&!std::memcmp(data.data()+8,sourceHash.data(),32)&&!std::memcmp(data.data()+40,digest.data(),32)&&!std::memcmp(data.data()+80,"DXBC",4)&&SUCCEEDED(createProgram(device,data.data()+80,data.size()-80,shader,progress,stage))){if(keepCode)keepCode->assign(data.begin()+80,data.end());std::fprintf(stderr,"DIRECT3D_SHADER_CACHE hit name=%s\n",name);identify(data.data()+80,data.size()-80,"cache");return shader;}
  }
 }
 const auto began=SDL_GetTicksNS();if(progress)progress(stage,"Preparing graphics");std::vector<unsigned char> binary;
 if(saved){
  binary.assign(saved->bytes,saved->bytes+saved->size);std::fprintf(stderr,"DIRECT3D_SHADER_PREBUILT name=%s bytes=%zu source_bound=true\n",name,binary.size());
 }else{
  // Developer fallback for an altered source tree. Distributed builds verify
  // all four embedded programs before linking and do not take this path.
  startup::mainStage("shader compilation");std::fprintf(stderr,"DIRECT3D_SHADER_COMPILE begin name=%s\n",name);
  struct Result{ComPtr<ID3DBlob> binary,errors;HRESULT result;};auto compiling=std::async(std::launch::async,[=]{Result out;out.result=D3DCompile(source,std::strlen(source),name,nullptr,nullptr,"main","cs_5_0",flags,0,&out.binary,&out.errors);return out;});
  while(compiling.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready){startup::mainStage("shader compilation");SDL_PumpEvents();if(progress)progress(stage,"Preparing graphics");SDL_Delay(2);}
  auto result=compiling.get();if(FAILED(result.result)){std::string message="Direct3D shader ";message+=name;message+=" could not compile: ";if(result.errors)message.append(static_cast<const char*>(result.errors->GetBufferPointer()),std::min<std::size_t>(result.errors->GetBufferSize(),12000));throw std::runtime_error(message);}
  auto *p=static_cast<const unsigned char*>(result.binary->GetBufferPointer());binary.assign(p,p+result.binary->GetBufferSize());
 }
 require(createProgram(device,binary.data(),binary.size(),shader,progress,stage),"CreateComputeShader");if(keepCode)*keepCode=binary;
 identify(binary.data(),binary.size(),saved?"precompiled":"development-compiler");
 std::fprintf(stderr,"DIRECT3D_SHADER_READY name=%s bytes=%zu elapsed_ms=%.3f\n",name,binary.size(),double(SDL_GetTicksNS()-began)/1e6);if(progress)progress(stage+18,"Preparing graphics");
 if(!cache.empty()){
  std::error_code error;std::filesystem::create_directories(cache.parent_path(),error);if(!error){std::array<unsigned char,80> header{};std::memcpy(header.data(),"AD3DCS01",8);std::memcpy(header.data()+8,sourceHash.data(),32);crypto_hash_sha256(header.data()+40,binary.data(),binary.size());auto temporary=cache;temporary+=".tmp."+std::to_string(GetCurrentProcessId());std::ofstream output(temporary,std::ios::binary|std::ios::trunc);output.write(reinterpret_cast<const char*>(header.data()),header.size());output.write(reinterpret_cast<const char*>(binary.data()),std::streamsize(binary.size()));output.flush();const bool valid=bool(output);output.close();if(valid)MoveFileExW(temporary.c_str(),cache.c_str(),MOVEFILE_REPLACE_EXISTING);std::filesystem::remove(temporary,error);}
 }
 return shader;
}
}
struct D3D11Video::Impl {
 SDL_Renderer *renderer;ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
 ComPtr<ID3D11ComputeShader> sprites,backgrounds,filter,restore;
 std::vector<unsigned char> spriteCode,backgroundCode;
 D3D11Video::Progress progress;std::string verifiedKey;
 ComPtr<ID3D11SamplerState> linear;ComPtr<ID3D11Buffer> filterSettings,restoreSettings;
 Buffer material,vram,palette,params,commands,headers,references,sourceFb,sourceMesh,nativeFb,nativeMesh;
 std::uint64_t displayField=0;
 Surface scene;std::array<std::unique_ptr<Surface>,2> output;unsigned outputIndex=0;std::string name;
 std::array<std::uint32_t,800> frameParams{},displayParams{};std::uint64_t revision=0,filteredRevision=~UINT64_C(0);unsigned filteredFlags=~0u;
 struct ClockSample {ComPtr<ID3D11Query> range,start,sprites,backgrounds,end;bool pending=false;std::uint64_t field=0;std::uint32_t sceneKey=0;};
 std::array<ClockSample,8> clocks;bool profiling=false;int activeClock=-1;unsigned clockCursor=0,clockCount=0;double spriteMs=0,backgroundMs=0,filterMs=0,maxSpriteMs=0,maxBackgroundMs=0,maxFilterMs=0;std::uint32_t displaySceneKey=0;
 unsigned liveCaptures=0;CommandPreparation preparation;
 explicit Impl(SDL_Renderer *r,D3D11Video::Progress onProgress):renderer(r),progress(std::move(onProgress)){
  auto gpuDevice=alpha::gpu::hardwareDevice(r);device=std::move(gpuDevice.device);context=std::move(gpuDevice.context);name=std::move(gpuDevice.name);auto adapter=std::move(gpuDevice.adapter);const auto desc=gpuDevice.descriptor;
  std::array<std::vector<unsigned char>,4> codes;
  sprites=compile(device.Get(),"Saturn sprite raster",shaders::vdp1,progress,0,&codes[0]);backgrounds=compile(device.Get(),"Saturn background composition",shaders::vdp2,progress,18,&codes[1]);filter=compile(device.Get(),"Saturn presentation",shaders::presentation,progress,36,&codes[2]);restore=compile(device.Get(),"Saturn canvas reset",shaders::restore_canvas,progress,54,&codes[3]);
  crypto_hash_sha256_state identity;crypto_hash_sha256_init(&identity);for(const auto& code:codes)crypto_hash_sha256_update(&identity,code.data(),code.size());
#ifndef ALPHA_GPU_SELFTEST_REVISION
#define ALPHA_GPU_SELFTEST_REVISION "unversioned-development"
#endif
  constexpr char revision[]=ALPHA_GPU_SELFTEST_REVISION;crypto_hash_sha256_update(&identity,reinterpret_cast<const unsigned char*>(revision),sizeof(revision));
  LARGE_INTEGER driver{};adapter->CheckInterfaceSupport(__uuidof(ID3D11Device),&driver);std::array<std::uint64_t,5> hardware{desc.VendorId,desc.DeviceId,desc.SubSysId,desc.Revision,std::uint64_t(driver.QuadPart)};crypto_hash_sha256_update(&identity,reinterpret_cast<const unsigned char*>(hardware.data()),sizeof(hardware));std::array<unsigned char,32> digest{};crypto_hash_sha256_final(&identity,digest.data());char hex[65];sodium_bin2hex(hex,sizeof(hex),digest.data(),digest.size());verifiedKey=hex;spriteCode=std::move(codes[0]);backgroundCode=std::move(codes[1]);
  createBuffer(material,131072,false);createBuffer(vram,131072,false);createBuffer(palette,1024,false);createBuffer(params,800,false);createBuffer(headers,1024,false);
  for(auto *b:{&sourceFb,&sourceMesh,&nativeFb,&nativeMesh}){createBuffer(*b,262144,true);const UINT zero[4]{};context->ClearUnorderedAccessViewUint(b->write.Get(),zero);}
  D3D11_SAMPLER_DESC sample{};sample.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sample.AddressU=sample.AddressV=sample.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sample.MaxLOD=D3D11_FLOAT32_MAX;require(device->CreateSamplerState(&sample,&linear),"Create GPU sampler");
  D3D11_BUFFER_DESC constant{};constant.ByteWidth=32;constant.Usage=D3D11_USAGE_DEFAULT;constant.BindFlags=D3D11_BIND_CONSTANT_BUFFER;require(device->CreateBuffer(&constant,nullptr,&filterSettings),"Create filter settings");constant.ByteWidth=16;require(device->CreateBuffer(&constant,nullptr,&restoreSettings),"Create canvas settings");
  std::fprintf(stderr,"DIRECT3D_HARDWARE adapter=%s feature_level=%04x software_fallback=disabled\n",name.c_str(),unsigned(device->GetFeatureLevel()));
 }
 void unbind(){ID3D11ShaderResourceView *read[8]{};ID3D11UnorderedAccessView *write[4]{};context->CSSetShaderResources(0,8,read);context->CSSetUnorderedAccessViews(0,4,write,nullptr);context->CSSetShader(nullptr,nullptr,0);}
 void enableProfiling(){
  for(auto& c:clocks){D3D11_QUERY_DESC d{D3D11_QUERY_TIMESTAMP_DISJOINT,0};require(device->CreateQuery(&d,&c.range),"Create GPU clock range");d.Query=D3D11_QUERY_TIMESTAMP;for(auto *q:{std::addressof(c.start),std::addressof(c.sprites),std::addressof(c.backgrounds),std::addressof(c.end)})require(device->CreateQuery(&d,q->GetAddressOf()),"Create GPU timestamp");}
  profiling=true;
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
  auto directory=alpha::crash::currentPath.parent_path();if(directory.empty())directory="logs";std::filesystem::create_directories(directory);
  std::ofstream binary(directory/"saturn-background.dxbc",std::ios::binary|std::ios::trunc);binary.write(reinterpret_cast<const char*>(backgroundCode.data()),std::streamsize(backgroundCode.size()));
  ComPtr<ID3DBlob> assembly;if(SUCCEEDED(D3DDisassemble(backgroundCode.data(),backgroundCode.size(),0,nullptr,&assembly))){std::ofstream text(directory/"saturn-background-shader.txt",std::ios::binary|std::ios::trunc);text.write(static_cast<const char*>(assembly->GetBufferPointer()),std::streamsize(assembly->GetBufferSize()));}
#endif
 }
 void collectClocks(){
  if(!profiling)return;
  for(auto& c:clocks){if(!c.pending)continue;D3D11_QUERY_DATA_TIMESTAMP_DISJOINT range{};const auto ready=context->GetData(c.range.Get(),&range,sizeof(range),D3D11_ASYNC_GETDATA_DONOTFLUSH);if(ready==S_FALSE)continue;require(ready,"Read GPU clock range");
   if(range.Disjoint||!range.Frequency){c.pending=false;continue;}
   std::array<UINT64,4> ts{};ID3D11Query *queries[]{c.start.Get(),c.sprites.Get(),c.backgrounds.Get(),c.end.Get()};bool complete=true;
   for(unsigned i=0;i<4;++i){auto result=context->GetData(queries[i],&ts[i],sizeof(ts[i]),D3D11_ASYNC_GETDATA_DONOTFLUSH);if(result==S_FALSE){complete=false;break;}require(result,"Read GPU timestamp");}
   if(!complete)continue;c.pending=false;if(!std::is_sorted(ts.begin(),ts.end()))continue;
   const double scale=1000.0/double(range.Frequency),sp=double(ts[1]-ts[0])*scale,bg=double(ts[2]-ts[1])*scale,fp=double(ts[3]-ts[2])*scale;
   spriteMs+=sp;backgroundMs+=bg;filterMs+=fp;maxSpriteMs=std::max(maxSpriteMs,sp);maxBackgroundMs=std::max(maxBackgroundMs,bg);maxFilterMs=std::max(maxFilterMs,fp);
   if(sp+bg+fp>=8.0)std::fprintf(stderr,"DIRECT3D_GPU_SPIKE field=%llu scene_key=%08x sprite_ms=%.6f background_ms=%.6f filter_ms=%.6f timestamp_queries=true includes_upload_and_command_gaps=true\n",(unsigned long long)c.field,c.sceneKey,sp,bg,fp);
   if(++clockCount==300){std::fprintf(stderr,"DIRECT3D_GPU_TIMING samples=%u last_field=%llu scene_key=%08x mean_sprite_phase_ms=%.6f mean_background_phase_ms=%.6f mean_filter_phase_ms=%.6f max_sprite_phase_ms=%.6f max_background_phase_ms=%.6f max_filter_phase_ms=%.6f timestamp_queries=true includes_upload_and_command_gaps=true\n",clockCount,(unsigned long long)c.field,c.sceneKey,spriteMs/clockCount,backgroundMs/clockCount,filterMs/clockCount,maxSpriteMs,maxBackgroundMs,maxFilterMs);clockCount=0;spriteMs=backgroundMs=filterMs=maxSpriteMs=maxBackgroundMs=maxFilterMs=0;}
  }
 }
 void beginClock(const GpuFrame& frame){
  if(!profiling||activeClock>=0)return;collectClocks();for(unsigned n=0;n<clocks.size();++n){unsigned i=(clockCursor+n)%clocks.size();if(clocks[i].pending)continue;activeClock=int(i);clockCursor=(i+1)%clocks.size();clocks[i].field=frame.field;clocks[i].sceneKey=frame.sceneKey;context->Begin(clocks[i].range.Get());context->End(clocks[i].start.Get());break;}
 }
 std::vector<std::uint32_t> readBuffer(const Buffer& buffer){
  D3D11_BUFFER_DESC d{};buffer.data->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;d.StructureByteStride=0;
  ComPtr<ID3D11Buffer> copy;require(device->CreateBuffer(&d,nullptr,&copy),"Create diagnostic resource readback");context->CopyResource(copy.Get(),buffer.data.Get());D3D11_MAPPED_SUBRESOURCE mapped{};require(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&mapped),"Read diagnostic GPU resource");
  auto *begin=static_cast<const std::uint32_t*>(mapped.pData);std::vector<std::uint32_t> result(begin,begin+buffer.words);context->Unmap(copy.Get(),0);return result;
 }
 void captureStartupFailure(const std::filesystem::path& directory)noexcept{
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
  try{
   std::filesystem::create_directories(directory);
   auto program=[&](const char *stem,const std::vector<unsigned char>& code){std::ofstream binary(directory/(std::string(stem)+".dxbc"),std::ios::binary|std::ios::trunc);binary.write(reinterpret_cast<const char*>(code.data()),std::streamsize(code.size()));if(!binary)throw std::runtime_error("Cannot save failed startup shader");ComPtr<ID3DBlob> assembly;if(SUCCEEDED(D3DDisassemble(code.data(),code.size(),0,nullptr,&assembly))){std::ofstream text(directory/(std::string(stem)+"-shader.txt"),std::ios::binary|std::ios::trunc);text.write(static_cast<const char*>(assembly->GetBufferPointer()),std::streamsize(assembly->GetBufferSize()));}};
   program("saturn-startup-sprite",spriteCode);program("saturn-startup-background",backgroundCode);
   std::ofstream out(directory/"saturn-gpu-startup.agpu",std::ios::binary|std::ios::trunc);out.write("ASTART01",8);
   auto block=[&](const char *name,const std::vector<std::uint32_t>& values){std::array<char,16> tag{};std::snprintf(tag.data(),tag.size(),"%s",name);const std::uint32_t count=std::uint32_t(values.size());out.write(tag.data(),tag.size());out.write(reinterpret_cast<const char*>(&count),4);out.write(reinterpret_cast<const char*>(values.data()),std::streamsize(values.size()*4));};
   for(const auto& item:{std::pair{"material",&material},{"params",&params},{"commands",&commands},{"headers",&headers},{"references",&references},{"source_fb",&sourceFb},{"source_mesh",&sourceMesh},{"native_fb",&nativeFb},{"native_mesh",&nativeMesh},{"backgrounds",&vram},{"palette",&palette}})if(item.second->data)block(item.first,readBuffer(*item.second));
   block("pixels",readback());out.flush();if(!out)throw std::runtime_error("Cannot save failed startup resources");std::fprintf(stderr,"DIRECT3D_STARTUP_CAPTURE saved=1 file=saturn-gpu-startup.agpu bytes=%lld\n",(long long)out.tellp());
  }catch(const std::exception& e){std::fprintf(stderr,"DIRECT3D_STARTUP_CAPTURE saved=0 error=%s\n",e.what());}catch(...){std::fprintf(stderr,"DIRECT3D_STARTUP_CAPTURE saved=0 error=unknown\n");}
#else
  (void)directory;
#endif
 }
 void captureLive(const GpuFrame& frame){
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
  if(!profiling||liveCaptures>=2||frame.field<(liveCaptures?800u:600u))return;
  ++liveCaptures;const auto begin=SDL_GetTicksNS();
  const auto gpuVram=readBuffer(vram),gpuPalette=readBuffer(palette),gpuParams=readBuffer(params),gpuFb=readBuffer(nativeFb),gpuMesh=readBuffer(nativeMesh);const auto pixels=readback();
  const bool vramOk=!std::memcmp(gpuVram.data(),frame.backgrounds.data(),frame.backgrounds.size()),paletteOk=!std::memcmp(gpuPalette.data(),frame.palette.data(),frame.palette.size()),paramsOk=!std::memcmp(gpuParams.data(),frameParams.data(),sizeof(frameParams));
  auto directory=alpha::crash::currentPath.parent_path();if(directory.empty())directory="logs";std::filesystem::create_directories(directory);auto path=directory/("saturn-gpu-field-"+std::to_string(frame.field)+".agpu");
  std::ofstream out(path,std::ios::binary|std::ios::trunc);auto bytes=[&](const void *p,std::size_t n){out.write(static_cast<const char*>(p),std::streamsize(n));};
  const std::array<std::uint32_t,4> header{frame.width,frame.height,unsigned(frame.field),unsigned(frame.field>>32)};bytes("AGPUSN01",8);bytes(header.data(),sizeof(header));bytes(gpuParams.data(),gpuParams.size()*4);bytes(gpuVram.data(),gpuVram.size()*4);bytes(gpuPalette.data(),gpuPalette.size()*4);bytes(gpuFb.data(),gpuFb.size()*4);bytes(gpuMesh.data(),gpuMesh.size()*4);bytes(pixels.data(),pixels.size()*4);out.flush();
  std::fprintf(stderr,"DIRECT3D_LIVE_CAPTURE field=%llu file=%s bytes=%lld written=%d vram_upload_exact=%d palette_upload_exact=%d registers_upload_exact=%d diagnostic_readback_ms=%.6f\n",(unsigned long long)frame.field,path.filename().string().c_str(),(long long)out.tellp(),int(bool(out)),int(vramOk),int(paletteOk),int(paramsOk),double(SDL_GetTicksNS()-begin)/1e6);
#else
  (void)frame;
#endif
 }
 void captureFrame(const std::filesystem::path& path)noexcept{
  try{
   const auto gpuVram=readBuffer(vram),gpuPalette=readBuffer(palette),gpuFb=readBuffer(nativeFb),gpuMesh=readBuffer(nativeMesh),pixels=readback();
   if(pixels.size()!=std::size_t(displayParams[256])*displayParams[257])throw std::runtime_error("Displayed GPU capture dimensions changed");
   std::ofstream out(path,std::ios::binary|std::ios::trunc);
   auto bytes=[&](const void *p,std::size_t n){out.write(static_cast<const char*>(p),std::streamsize(n));};
   const std::array<std::uint32_t,4> header{displayParams[256],displayParams[257],unsigned(displayField),unsigned(displayField>>32)};
   bytes("AGPUSN01",8);bytes(header.data(),sizeof(header));bytes(displayParams.data(),sizeof(displayParams));
   for(const auto *data:{&gpuVram,&gpuPalette,&gpuFb,&gpuMesh,&pixels})bytes(data->data(),data->size()*4);
   // Preserve the simultaneously rendered original hardware sprite banks.
   // Existing composition readers can ignore this tagged diagnostic tail.
   const auto original=readBuffer(sourceFb),originalMesh=readBuffer(sourceMesh);
   bytes("ASOURCE1",8);bytes(original.data(),original.size()*4);bytes(originalMesh.data(),originalMesh.size()*4);
   out.flush();if(!out)throw std::runtime_error("Cannot write GPU scene capture");
   std::fprintf(stderr,"DIRECT3D_MANUAL_CAPTURE file=%s field=%llu bytes=%lld saved=1 original_sprite_banks=true\n",path.filename().string().c_str(),(unsigned long long)displayField,(long long)out.tellp());
  }catch(const std::exception& e){std::fprintf(stderr,"DIRECT3D_MANUAL_CAPTURE saved=0 error=%s\n",e.what());}
 }
 void createBuffer(Buffer& b,unsigned words,bool writable){
  if(!words||words>4194304u)throw std::runtime_error("GPU buffer size is outside the validated limit");b=Buffer{};D3D11_BUFFER_DESC d{};d.ByteWidth=words*4;d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_SHADER_RESOURCE|(writable?D3D11_BIND_UNORDERED_ACCESS:0);d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;d.StructureByteStride=4;
  require(device->CreateBuffer(&d,nullptr,&b.data),"Create GPU buffer");D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_UNKNOWN;srv.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;srv.Buffer.NumElements=words;require(device->CreateShaderResourceView(b.data.Get(),&srv,&b.read),"Create GPU buffer view");
  if(writable){D3D11_UNORDERED_ACCESS_VIEW_DESC uav{};uav.Format=DXGI_FORMAT_UNKNOWN;uav.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;uav.Buffer.NumElements=words;require(device->CreateUnorderedAccessView(b.data.Get(),&uav,&b.write),"Create GPU write view");}b.words=words;
 }
 void upload(Buffer& b,const void *data,unsigned bytes){if(bytes>b.words*4)throw std::runtime_error("GPU upload exceeds its buffer");if(!bytes)return;D3D11_BOX box{0,0,0,bytes,1,1};context->UpdateSubresource(b.data.Get(),0,&box,data,0,0);}
 void reserve(Buffer& b,unsigned words){if(b.words>=words)return;unsigned capacity=1;while(capacity<words)capacity*=2;createBuffer(b,capacity,false);}
 void createSurface(Surface& s,unsigned w,unsigned h,bool wrap){
  if(!w||!h||w>8192||h>8192)throw std::runtime_error("Invalid GPU surface dimensions");if(s.width==w&&s.height==h)return;
  if(s.wrapped){SDL_DestroyTexture(s.wrapped);s.wrapped=nullptr;}s.data.Reset();s.read.Reset();s.write.Reset();
  D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=d.ArraySize=1;d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
  require(device->CreateTexture2D(&d,nullptr,&s.data),"Create GPU image");require(device->CreateShaderResourceView(s.data.Get(),nullptr,&s.read),"Create GPU image view");require(device->CreateUnorderedAccessView(s.data.Get(),nullptr,&s.write),"Create GPU image write view");
  if(wrap){auto props=SDL_CreateProperties();if(!props)throw std::runtime_error(SDL_GetError());SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER,SDL_PIXELFORMAT_ABGR8888);SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER,w);SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER,h);SDL_SetPointerProperty(props,SDL_PROP_TEXTURE_CREATE_D3D11_TEXTURE_POINTER,s.data.Get());s.wrapped=SDL_CreateTextureWithProperties(renderer,props);SDL_DestroyProperties(props);if(!s.wrapped)throw std::runtime_error(SDL_GetError());SDL_SetTextureBlendMode(s.wrapped,SDL_BLENDMODE_NONE);SDL_SetTextureScaleMode(s.wrapped,SDL_SCALEMODE_NEAREST);}
  s.width=w;s.height=h;
 }
 void drawBatch(const PreparedCommands& plan,Buffer& fb,Buffer& mesh){
  if(plan.ops.empty())return;reserve(commands,unsigned(plan.ops.size()*25));reserve(references,std::max(1u,unsigned(plan.references.size())));upload(commands,plan.ops.data(),unsigned(plan.ops.size()*sizeof(plan.ops[0])));upload(headers,plan.headers.data(),sizeof(plan.headers));upload(references,plan.references.data(),unsigned(plan.references.size()*4));frameParams[259]=unsigned(plan.ops.size());upload(params,frameParams.data(),sizeof(frameParams));
  unbind();ID3D11ShaderResourceView *read[]{material.read.Get(),params.read.Get(),commands.read.Get(),headers.read.Get(),references.read.Get()};ID3D11UnorderedAccessView *write[]{fb.write.Get(),mesh.write.Get()};context->CSSetShader(sprites.Get(),nullptr,0);context->CSSetShaderResources(0,5,read);context->CSSetUnorderedAccessViews(0,2,write,nullptr);context->Dispatch(64,32,1);unbind();
 }
 void resetNative(const GpuBatch& batch){
  unbind();auto geometry=batch.restoreGeometry;context->UpdateSubresource(restoreSettings.Get(),0,nullptr,geometry.data(),0,0);ID3D11Buffer *settings=restoreSettings.Get();ID3D11ShaderResourceView *read[]{sourceFb.read.Get(),sourceMesh.read.Get()};ID3D11UnorderedAccessView *write[]{nativeFb.write.Get(),nativeMesh.write.Get()};context->CSSetShader(restore.Get(),nullptr,0);context->CSSetConstantBuffers(0,1,&settings);context->CSSetShaderResources(0,2,read);context->CSSetUnorderedAccessViews(0,2,write,nullptr);context->Dispatch(64,32,1);unbind();
 }
 void submit(GpuFrame& frame){
  const auto submitBegin=SDL_GetTicksNS();
  if((frame.width!=384&&frame.width!=512)||frame.height!=224||(frame.present&&(frame.backgrounds.size()!=524288||frame.palette.size()!=4096)))throw std::runtime_error("Invalid native GPU frame inputs");if(!SDL_FlushRenderer(renderer))throw std::runtime_error(SDL_GetError());frameParams=frame.params;frameParams[256]=frame.width;frameParams[257]=frame.height;frameParams[269]=frameParams[270]=1;frameParams[271]=0;
  if(frame.present)beginClock(frame);for(const auto& batch:frame.batches){if(batch.kind==GpuBatch::Kind::RestoreNativeFromSource){resetNative(batch);continue;}auto sourcePlan=preparation.start(0,batch.source),nativePlan=preparation.start(1,batch.native);for(const auto& patch:batch.material){if(patch.offset%4||patch.bytes.size()%4||patch.offset+patch.bytes.size()>524288)throw std::runtime_error("Invalid GPU material patch");D3D11_BOX box{patch.offset,0,0,UINT(patch.offset+patch.bytes.size()),1,1};context->UpdateSubresource(material.data.Get(),0,&box,patch.bytes.data(),0,0);}drawBatch(sourcePlan.get(),sourceFb,sourceMesh);drawBatch(nativePlan.get(),nativeFb,nativeMesh);}
  if(frame.readback){D3D11_BUFFER_DESC d{};sourceFb.data->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;d.StructureByteStride=0;ComPtr<ID3D11Buffer> staging;require(device->CreateBuffer(&d,nullptr,&staging),"Create hardware framebuffer readback");context->CopyResource(staging.Get(),sourceFb.data.Get());D3D11_MAPPED_SUBRESOURCE map{};require(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map),"Read hardware framebuffer");frame.feedback.assign(static_cast<const std::uint32_t*>(map.pData),static_cast<const std::uint32_t*>(map.pData)+262144);context->Unmap(staging.Get(),0);}
  if(!frame.present)return;
  displaySceneKey=frame.sceneKey;
  if(activeClock>=0)context->End(clocks[activeClock].sprites.Get());
  createSurface(scene,frame.width,frame.height,false);upload(vram,frame.backgrounds.data(),unsigned(frame.backgrounds.size()));upload(palette,frame.palette.data(),unsigned(frame.palette.size()));upload(params,frameParams.data(),sizeof(frameParams));
  unbind();ID3D11ShaderResourceView *read[]{vram.read.Get(),palette.read.Get(),params.read.Get(),nativeFb.read.Get(),nativeMesh.read.Get()};auto *write=scene.write.Get();context->CSSetShader(backgrounds.Get(),nullptr,0);context->CSSetShaderResources(0,5,read);context->CSSetUnorderedAccessViews(0,1,&write,nullptr);context->Dispatch((frame.width+7)/8,(frame.height+7)/8,1);unbind();if(activeClock>=0)context->End(clocks[activeClock].backgrounds.Get());displayParams=frameParams;displayField=frame.field;++revision;captureLive(frame);
  const auto submitNs=SDL_GetTicksNS()-submitBegin;if(submitNs>=4000000ull)std::fprintf(stderr,"DIRECT3D_SUBMIT_SPIKE field=%llu scene_key=%08x wall_ms=%.6f kernel_time_measured=false\n",(unsigned long long)frame.field,frame.sceneKey,double(submitNs)/1e6);
 }
 void draw(const SDL_FRect& dst,unsigned flags){
  startup::mainStage("GPU output preparation");
  if(!scene.data)return;unsigned w=unsigned(std::max(1l,std::lround(dst.w))),h=unsigned(std::max(1l,std::lround(dst.h)));bool resize=!output[0]||output[0]->width!=w||output[0]->height!=h;
  if(resize){if(!SDL_FlushRenderer(renderer))throw std::runtime_error(SDL_GetError());startup::mainStage("GPU texture wrapping");for(auto& s:output){s=std::make_unique<Surface>();createSurface(*s,w,h,true);}filteredRevision=~UINT64_C(0);}
  if(filteredRevision!=revision||filteredFlags!=flags){if(!SDL_FlushRenderer(renderer))throw std::runtime_error(SDL_GetError());outputIndex^=1;auto& surface=*output[outputIndex];const auto crop=presentationWindow(scene.width,scene.height,displayParams[788]!=0,displayParams[784],displayParams[785],displayParams[786],displayParams[787]);std::array<std::uint32_t,8> settings{scene.width,scene.height,w,h,flags,std::clamp(std::min(w/crop.width,h/crop.height),1u,8u),packedOrigin(crop),packedSize(crop)};context->UpdateSubresource(filterSettings.Get(),0,nullptr,settings.data(),0,0);unbind();auto *read=scene.read.Get();auto *write=surface.write.Get();auto *constant=filterSettings.Get();auto *sampler=linear.Get();context->CSSetShader(filter.Get(),nullptr,0);context->CSSetShaderResources(0,1,&read);context->CSSetUnorderedAccessViews(0,1,&write,nullptr);context->CSSetConstantBuffers(0,1,&constant);context->CSSetSamplers(0,1,&sampler);context->Dispatch((w+7)/8,(h+7)/8,1);unbind();filteredRevision=revision;filteredFlags=flags;}
  if(activeClock>=0){auto& c=clocks[activeClock];context->End(c.end.Get());context->End(c.range.Get());c.pending=true;activeClock=-1;}collectClocks();
  startup::mainStage("SDL texture queue");if(!SDL_RenderTexture(renderer,output[outputIndex]->wrapped,nullptr,&dst))throw std::runtime_error(SDL_GetError());
 }
 std::vector<std::uint32_t> readback(){
  if(!scene.data)return {};D3D11_TEXTURE2D_DESC d{};scene.data->GetDesc(&d);d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ComPtr<ID3D11Texture2D> staging;require(device->CreateTexture2D(&d,nullptr,&staging),"Create GPU diagnostic readback");context->CopyResource(staging.Get(),scene.data.Get());D3D11_MAPPED_SUBRESOURCE map{};require(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map),"Read GPU image");std::vector<std::uint32_t> pixels(std::size_t(d.Width)*d.Height);
  for(unsigned y=0;y<d.Height;++y){auto *row=static_cast<const unsigned char*>(map.pData)+std::size_t(y)*map.RowPitch;for(unsigned x=0;x<d.Width;++x)pixels[std::size_t(y)*d.Width+x]=0xff000000u|(unsigned(row[x*4])<<16)|(unsigned(row[x*4+1])<<8)|row[x*4+2];}context->Unmap(staging.Get(),0);return pixels;
 }
};
D3D11Video::D3D11Video(SDL_Renderer *renderer,Progress progress):impl_(std::make_unique<Impl>(renderer,std::move(progress))){}
D3D11Video::~D3D11Video()=default;
void D3D11Video::submit(GpuFrame& frame){impl_->submit(frame);}
void D3D11Video::draw(const SDL_FRect& rect,unsigned flags){impl_->draw(rect,flags);}
std::vector<std::uint32_t> D3D11Video::readback(){return impl_->readback();}
void D3D11Video::verifyPresentation(){
 startup::mainStage("presentation self-test clear");if(!SDL_SetRenderDrawColor(impl_->renderer,0,0,0,255)||!SDL_RenderClear(impl_->renderer))throw std::runtime_error(SDL_GetError());
 impl_->draw({0,0,1024,448},1);
 startup::mainStage("presentation self-test readback");SDL_Surface *surface=SDL_RenderReadPixels(impl_->renderer,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());
 Uint8 r=0,g=0,b=0,a=0;bool ok=SDL_ReadSurfacePixel(surface,32,32,&r,&g,&b,&a)&&r==0&&g==255&&b==0;SDL_DestroySurface(surface);if(!ok)throw std::runtime_error("Direct3D/SDL presentation self-test did not retain its green test pixel");
 startup::mainStage("presentation self-test present");if(!SDL_RenderPresent(impl_->renderer))throw std::runtime_error(SDL_GetError());std::fprintf(stderr,"DIRECT3D_PRESENTATION_SELFTEST passed gpu_filtering=true native_texture=true\n");
}
void D3D11Video::verifyIntroPresentation(){
 int w,h;if(!SDL_GetRenderOutputSize(impl_->renderer,&w,&h))throw std::runtime_error(SDL_GetError());
 auto v=alpha::VideoViewport(w,h,384,224,alpha::DisplayMode::Authentic);
 if(!rasterIntro()||!SDL_SetRenderDrawColor(impl_->renderer,0,0,0,255)||!SDL_RenderClear(impl_->renderer))throw std::runtime_error("Cannot prepare intro crop check");
 impl_->draw({float(v.x),float(v.y),float(v.width),float(v.height)},1);
 SDL_Surface *surface=SDL_RenderReadPixels(impl_->renderer,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());
 bool ok=true;auto pixel=[&](int x,int y,unsigned expected){Uint8 r=0,g=0,b=0,a=0;ok=ok&&SDL_ReadSurfacePixel(surface,x,y,&r,&g,&b,&a)&&r==((expected>>16)&255)&&g==((expected>>8)&255)&&b==(expected&255);};
 // Both selected formats retain all authored rows and exclude canvas wings.
 // Black side bars verify the centred 4:3 viewport.
 for(int x:{v.x+2,v.x+v.width/2,v.x+v.width-3}){pixel(x,v.y+v.height/2,0x00ff00);pixel(x,v.y+2,0xff0000);pixel(x,v.y+v.height-3,0xff0000);}
 if(v.x>=2){pixel(v.x-2,v.y+v.height/2,0);pixel(v.x+v.width+1,v.y+v.height/2,0);}
 SDL_DestroySurface(surface);if(!ok)throw std::runtime_error("Direct3D intro crop/aspect check failed");
 const auto crop=presentationWindow(impl_->scene.width,impl_->scene.height,true,impl_->displayParams[784],impl_->displayParams[785],impl_->displayParams[786],impl_->displayParams[787]);
 std::fprintf(stderr,"DIRECT3D_INTRO_SELFTEST passed aspect=%s crop_width=%u crop_height=%u\n","4:3",crop.width,crop.height);
}
void D3D11Video::enableProfiling(){impl_->enableProfiling();}
std::uint64_t D3D11Video::frameField()const{return impl_->displayField;}
std::uint32_t D3D11Video::sceneKey()const{return impl_->displaySceneKey;}
void D3D11Video::captureStartupFailure(const std::filesystem::path& directory)noexcept{impl_->captureStartupFailure(directory);}
void D3D11Video::captureFrame(const std::filesystem::path& path)noexcept{impl_->captureFrame(path);}
std::string D3D11Video::deviceName()const{return impl_->name;}
bool D3D11Video::rasterIntro()const{return impl_->displayParams[788]!=0;}
std::string D3D11Video::validationKey()const{return impl_->verifiedKey;}
void D3D11Video::startupProgress(unsigned value,const char *label){if(impl_->progress)impl_->progress(value,label);}
}
