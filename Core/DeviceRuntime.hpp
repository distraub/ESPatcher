#pragma once
#include "../Runtime/device.h"
#include "../Runtime/device_profiles.h"
#include "../Runtime/DrawList.hpp"
#include "../Vendor/wasm3/wasm3.h"
#include "../Vendor/wasm3/gs_sandbox.h"
#include <array>
#include <vector>
#include <string>
#include <stdexcept>
#include <cstring>
#include <cmath>
#include <algorithm>
static_assert(sizeof(EPControl)==48 && sizeof(EPPad)==12 && sizeof(EPFeedback)==2144);
namespace ep {
struct Descriptor { uint32_t abi=0,memory=0;std::string id,name,version,target; };
struct Snapshot {std::array<uint8_t,epdraw::maximumBytes> drawing{},auxiliaryDrawing{};uint32_t drawingBytes=0,auxiliaryDrawingBytes=0; uint64_t generation=0;std::array<uint16_t,EP_MAX_WIDTH*EP_MAX_HEIGHT> pixels{};uint32_t width=240,height=135;std::array<uint16_t,240*135> auxiliary{};uint32_t auxiliaryWidth=0,auxiliaryHeight=0;EPFeedback feedback{};std::array<uint32_t,8> ui{};bool hasUI=false;std::array<uint8_t,EP_STATE_MAX> state{};uint32_t stateBytes=0;bool faulted=false; };
class DeviceRuntime {
 std::vector<uint8_t> bytes;IM3Environment env=nullptr;IM3Runtime vm=nullptr;
 IM3Function uiFn{},initFn{},eventFn{},renderFn{},tickFn{},frameFn{},feedbackFn{},bufferFn{},saveFn{},loadFn{},auxiliaryFn{},drawFn{},drawSizeFn{},auxDrawFn{},auxDrawSizeFn{};
 bool failed=false;
 static uint32_t leb(const uint8_t*&p,const uint8_t*end){uint32_t n=0;for(unsigned i=0;i<5;i++){if(p==end)throw std::runtime_error("Truncated WASM");auto b=*p++;if(i==4&&(b&240))throw std::runtime_error("Invalid WASM integer");n|=uint32_t(b&127)<<(7*i);if(!(b&128))return n;}throw std::runtime_error("Invalid WASM integer");}
 static void check(M3Result e){if(e)throw std::runtime_error(e);}
 IM3Function function(const char*name,unsigned args,bool result=false){IM3Function f;check(m3_FindFunction(&f,vm,name));if(m3_GetArgCount(f)!=args||m3_GetRetCount(f)!=unsigned(result))throw std::runtime_error(std::string("Wrong device export: ")+name);for(unsigned i=0;i<args;i++)if(m3_GetArgType(f,i)!=c_m3Type_i32)throw std::runtime_error("Expected i32 export argument");if(result&&m3_GetRetType(f,0)!=c_m3Type_i32)throw std::runtime_error("Expected i32 export result");return f;}
 void budget(uint64_t fuel=2000000){gs_m3_budget(vm,fuel);}
 bool accept(M3Result e){if(e)failed=true;return !failed;}
 uint32_t pointer(IM3Function f){uint32_t p=0;budget();if(accept(m3_CallV(f)))accept(m3_GetResultsV(f,&p));return p;}
 uint8_t* range(uint32_t p,uint32_t n,unsigned alignment=1){uint32_t size=0;auto m=m3_GetMemory(vm,&size,0);if(!m||p%alignment||p>size||n>size-p){failed=true;return nullptr;}return m+p;}
 void drawingSnapshot(IM3Function pointerFn,IM3Function sizeFn,std::array<uint8_t,epdraw::maximumBytes>& out,uint32_t& bytes,unsigned width,unsigned height){
  bytes=0;if(!pointerFn)return;unsigned n=pointer(sizeFn);if(!n)return;
  if(n>epdraw::maximumBytes){failed=true;return;}auto p=pointer(pointerFn);
  if(auto m=range(p,n)){if(!epdraw::valid(m,n,width,height)){failed=true;return;}memcpy(out.data(),m,n);bytes=n;}
 }
 void cleanup(){if(vm)m3_FreeRuntime(vm);if(env)m3_FreeEnvironment(env);vm=nullptr;env=nullptr;}
public:
 Descriptor descriptor;
 static Descriptor inspect(const std::vector<uint8_t>&data){
  if(data.size()<8||data.size()>4*1024*1024||memcmp(data.data(),"\0asm\1\0\0\0",8))throw std::runtime_error("Expected an ESPatcher ABI 2 .epwasm module");
  const auto*p=data.data()+8,*end=data.data()+data.size();Descriptor d;unsigned descriptors=0,memories=0;uint32_t pages=0;
  auto str=[](const uint8_t*q,unsigned n){auto z=(const uint8_t*)memchr(q,0,n);if(!z||z==q)throw std::runtime_error("Invalid device descriptor text");for(auto x=q;x<z;x++)if(*x<32||*x>126)throw std::runtime_error("Descriptor text must be ASCII");return std::string((const char*)q,z-q);};
  while(p<end){auto section=*p++;auto n=leb(p,end);if(n>uint32_t(end-p))throw std::runtime_error("Truncated WASM section");auto stop=p+n;
   if(section==0){auto k=leb(p,stop);if(k>uint32_t(stop-p))throw std::runtime_error("Invalid section name");if(k==3&&!memcmp(p,"epd",3)){p+=3;if(++descriptors!=1||stop-p!=152)throw std::runtime_error("Invalid device descriptor");auto u=[](const uint8_t*x){return uint32_t(x[0])|uint32_t(x[1])<<8|uint32_t(x[2])<<16|uint32_t(x[3])<<24;};d.abi=u(p);d.memory=u(p+4);d.id=str(p+8,48);d.name=str(p+56,64);d.version=str(p+120,16);d.target=str(p+136,16);}}
   if(section==2&&leb(p,stop)!=0)throw std::runtime_error("Device imports are not allowed");
   if(section==8)throw std::runtime_error("Device start functions are not allowed");
   if(section==5){if(++memories!=1||leb(p,stop)!=1||leb(p,stop)!=1)throw std::runtime_error("Expected fixed device memory");pages=leb(p,stop);if(leb(p,stop)!=pages||p!=stop)throw std::runtime_error("Expected fixed device memory");}
   if(section==1||section==3||section==6||section==7||section==9||section==11){auto q=p;if(leb(q,stop)>2048)throw std::runtime_error("WASM section exceeds device limits");}
   if(section==4){auto q=p;auto count=leb(q,stop);if(count>1)throw std::runtime_error("Too many device tables");if(count){if(q==stop||*q++!=0x70)throw std::runtime_error("Unsupported table");auto flags=leb(q,stop),initial=leb(q,stop),maximum=flags==1?leb(q,stop):initial;if(flags>1||initial>256||maximum>256)throw std::runtime_error("Device table too large");}}
   p=stop;
  }
  if(descriptors!=1||memories!=1||d.abi!=2||!ep_device_profile(d.target.c_str()).width||d.memory<131072||d.memory>4194304||pages<2||pages>64||d.memory!=pages*65536)throw std::runtime_error("Unsupported device ABI, target or memory");
  for(char c:d.id)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'))throw std::runtime_error("Invalid device identity");return d;
 }
 DeviceRuntime(std::vector<uint8_t> data,unsigned rate):bytes(std::move(data)){
  try{descriptor=inspect(bytes);env=m3_NewEnvironment();if(!env)throw std::runtime_error("Cannot allocate device environment");vm=m3_NewRuntime(env,65536,nullptr);if(!vm)throw std::runtime_error("Cannot allocate device VM");gs_m3_limit(vm,descriptor.memory);budget();IM3Module module=nullptr;if(auto e=m3_ParseModule(env,&module,bytes.data(),uint32_t(bytes.size())))throw std::runtime_error(std::string("Parse: ")+e);auto err=m3_LoadModule(vm,module);if(err){m3_FreeModule(module);check(err);}if(auto e=m3_CompileModule(module))throw std::runtime_error(std::string("Compile: ")+e);
   IM3Function initialize;if(!m3_FindFunction(&initialize,vm,"_initialize")){initialize=function("_initialize",0);budget();check(m3_CallV(initialize));}
   auto profile=ep_device_profile(descriptor.target.c_str());
   IM3Function widthExport=nullptr,heightExport=nullptr;
   bool hasWidth=!m3_FindFunction(&widthExport,vm,"ep_frame_width"),hasHeight=!m3_FindFunction(&heightExport,vm,"ep_frame_height");
   if(hasWidth!=hasHeight||(!hasWidth&&descriptor.target!="cardputer-adv"))throw std::runtime_error("Missing display profile exports");
   if(hasWidth&&(pointer(function("ep_frame_width",0,true))!=profile.width||pointer(function("ep_frame_height",0,true))!=profile.height||failed))throw std::runtime_error("Device display profile mismatch");
   auto version=function("ep_version",0,true);if(pointer(version)!=2||failed)throw std::runtime_error("Device ABI export mismatch");
   initFn=function("ep_init",1);eventFn=function("ep_event",4);renderFn=function("ep_render",1,true);tickFn=function("ep_tick",1);frameFn=function("ep_frame",0,true);feedbackFn=function("ep_feedback",0,true);bufferFn=function("ep_state_buffer",0,true);saveFn=function("ep_save",0,true);loadFn=function("ep_load",1,true);
   IM3Function ui=nullptr;if(!m3_FindFunction(&ui,vm,"ep_ui_metadata"))uiFn=function("ep_ui_metadata",0,true);
   IM3Function aux=nullptr;if(!m3_FindFunction(&aux,vm,"ep_aux_frame")){if(descriptor.target!="sector-es1")throw std::runtime_error("Unsupported auxiliary display profile");auxiliaryFn=function("ep_aux_frame",0,true);}
   for(auto names:{std::array<const char*,2>{"ep_draw_list","ep_draw_list_size"},std::array<const char*,2>{"ep_aux_draw_list","ep_aux_draw_list_size"}}){
    IM3Function p=nullptr,n=nullptr;bool hp=!m3_FindFunction(&p,vm,names[0]),hn=!m3_FindFunction(&n,vm,names[1]);
    if(hp!=hn)throw std::runtime_error("Incomplete vector display exports");
    if(hp){auto pf=function(names[0],0,true),nf=function(names[1],0,true);if(names[0][3]=='d'){drawFn=pf;drawSizeFn=nf;}else{if(!auxiliaryFn)throw std::runtime_error("Vector guide without auxiliary display");auxDrawFn=pf;auxDrawSizeFn=nf;}}
   }
   prepare(rate);std::array<float,128> l{},r{};render(l.data(),r.data(),128);Snapshot scratch;tick(0,scratch);if(failed)throw std::runtime_error("Device warm-up failed");prepare(rate);
  }catch(...){cleanup();throw;}
 }
 ~DeviceRuntime(){cleanup();}DeviceRuntime(const DeviceRuntime&)=delete;
 bool faulted()const{return failed;}
 void prepare(unsigned rate){if(rate<8000||rate>192000)throw std::runtime_error("Unsupported host sample rate");failed=false;budget(8000000);check(m3_CallV(initFn,uint32_t(rate)));}
 void event(uint32_t type,uint32_t a=0,uint32_t b=0,uint32_t c=0){if(failed)return;budget();accept(m3_CallV(eventFn,type,a,b,c));}
 void render(float*l,float*r,unsigned frames){
  unsigned done=0;while(done<frames&&!failed){auto n=std::min(128u,frames-done);budget(5000000);uint32_t p=0;if(accept(m3_CallV(renderFn,n)))accept(m3_GetResultsV(renderFn,&p));auto m=range(p,n*8,4);if(m&&!failed){auto f=(float*)m;for(unsigned i=0;i<n;i++){if(!std::isfinite(f[i])||!std::isfinite(f[n+i])){failed=true;break;}l[done+i]=std::clamp(f[i],-1.f,1.f);r[done+i]=std::clamp(f[n+i],-1.f,1.f);}}done+=n;}
  if(failed){std::fill_n(l,frames,0);std::fill_n(r,frames,0);}
 }
 void tick(uint32_t ms,Snapshot&s){auto profile=ep_device_profile(descriptor.target.c_str());s.width=profile.width;s.height=profile.height;if(!failed){budget(5000000);accept(m3_CallV(tickFn,ms));s.auxiliaryWidth=s.auxiliaryHeight=0;if(auxiliaryFn){auto aux=pointer(auxiliaryFn);if(auto m=range(aux,sizeof(s.auxiliary),2)){memcpy(s.auxiliary.data(),m,sizeof(s.auxiliary));s.auxiliaryWidth=240;s.auxiliaryHeight=135;}}auto p=pointer(frameFn);if(auto m=range(p,s.width*s.height*2,2))memcpy(s.pixels.data(),m,s.width*s.height*2);p=pointer(feedbackFn);if(auto m=range(p,sizeof(s.feedback),4))memcpy(&s.feedback,m,sizeof(s.feedback));
   s.hasUI=false;s.ui.fill(0);if(uiFn){auto u=pointer(uiFn);if(auto m=range(u,sizeof(s.ui),4)){memcpy(s.ui.data(),m,sizeof(s.ui));s.hasUI=true;for(unsigned i=0;i<7;i++)if(s.ui[i]>65535)failed=true;if(s.ui[7]>255)failed=true;}}
   drawingSnapshot(drawFn,drawSizeFn,s.drawing,s.drawingBytes,s.width,s.height);drawingSnapshot(auxDrawFn,auxDrawSizeFn,s.auxiliaryDrawing,s.auxiliaryDrawingBytes,240,135);
   auto n=pointer(saveFn);s.stateBytes=0;if(n>EP_STATE_MAX)failed=true;else if(n){p=pointer(bufferFn);if(auto m=range(p,n)){memcpy(s.state.data(),m,n);s.stateBytes=n;}}
   for(auto&k:s.feedback.controls){k.label[15]=0;k.value[23]=0;if(!std::isfinite(k.position))failed=true;k.position=std::clamp(k.position,0.f,1.f);}for(auto&pad:s.feedback.pads)pad.label[7]=0;for(auto&h:s.feedback.hints)h[11]=0;s.feedback.title[31]=0;
  }s.faulted=failed;
 }
 void restore(const uint8_t*data,unsigned n){if(n>EP_STATE_MAX)throw std::runtime_error("Device state too large");auto p=pointer(bufferFn);auto m=range(p,n);if(!m||failed)throw std::runtime_error("Invalid device state buffer");memcpy(m,data,n);budget(8000000);uint32_t ok=0;check(m3_CallV(loadFn,uint32_t(n)));check(m3_GetResultsV(loadFn,&ok));if(ok!=1)throw std::runtime_error("Device rejected saved state");}
};
}
