// MIT. Fixed-size names tied to a preset fingerprint; stale labels never display.
#pragma once
#include "Preset.hpp"
namespace amsynth {
constexpr unsigned presetNameBytes=37,presetNameMax=32;
inline bool validPresetName(const char* name){unsigned n=0;while(n<=presetNameMax&&name[n]){if(name[n]<32||name[n]>126)return false;n++;}return n>0&&n<=presetNameMax;}
inline bool encodePresetName(uint32_t crc,const char* name,uint8_t* out){if(!validPresetName(name))return false;memset(out,0,presetNameBytes);presetPut(out,crc);memcpy(out+4,name,strlen(name));return true;}
inline bool decodePresetName(const uint8_t* data,unsigned count,uint32_t crc,char* out){out[0]=0;if(count!=presetNameBytes||presetGet(data)!=crc||!memchr(data+4,0,33))return false;const char* name=reinterpret_cast<const char*>(data+4);if(!validPresetName(name))return false;memcpy(out,name,strlen(name)+1);return true;}
}
