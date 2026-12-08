// Optional ABI2 vector display stream (EDV1). Fixed storage, no allocation. MIT.
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <cmath>
namespace epdraw {
constexpr uint32_t magic=0x31564445,maximumBytes=32768,maximumCommands=1024;
struct Command {uint32_t op,color;float x,y,w,h,radius;uint32_t textBytes;};
static_assert(sizeof(Command)==32);
struct List {
 std::array<uint8_t,maximumBytes> data{};uint32_t bytes=16,count=0;bool overflow=false;
 void reset(unsigned w,unsigned h){bytes=16;count=0;overflow=false;uint32_t header[]={magic,w,h,0};memcpy(data.data(),header,16);}
 void add(uint32_t op,uint16_t color,float x,float y,float w,float h,float radius=0,const char* text=nullptr){
  unsigned n=text?unsigned(strlen(text)):0;
  if(overflow)return;
  if(n>159||count>=maximumCommands||bytes+sizeof(Command)+n>maximumBytes){overflow=true;return;}
  Command c{op,color,x,y,w,h,radius,n};memcpy(data.data()+bytes,&c,sizeof c);bytes+=sizeof c;
  if(n){memcpy(data.data()+bytes,text,n);bytes+=n;}++count;memcpy(data.data()+12,&count,4);
 }
 uint32_t size()const{return overflow?0:bytes;}
};
inline bool valid(const uint8_t* data,unsigned bytes,unsigned width,unsigned height){
 if(bytes<16||bytes>maximumBytes)return false;uint32_t header[4];memcpy(header,data,16);
 if(header[0]!=magic||header[1]!=width||header[2]!=height||header[3]>maximumCommands)return false;
 unsigned at=16;
 for(unsigned i=0;i<header[3];i++){
  if(bytes-at<sizeof(Command))return false;Command c;memcpy(&c,data+at,sizeof c);at+=sizeof c;
  if(c.op<1||c.op>4||c.color>65535||c.textBytes>159||c.textBytes>bytes-at||(c.op!=4&&c.textBytes))return false;
  for(float v:{c.x,c.y,c.w,c.h,c.radius})if(!std::isfinite(v)||std::abs(v)>4096)return false;
  if(c.op!=2&&(c.w<0||c.h<0||c.radius<0))return false;
  for(unsigned n=0;n<c.textBytes;n++)if(data[at+n]<32||data[at+n]>126)return false;
  at+=c.textBytes;
 }
 return at==bytes;
}
}
