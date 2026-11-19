// AMSynth presets v7; reads v1-v6. MIT. Little-endian fields and CRC32.
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../Core/MIDIMap.hpp"
#include "../AMSynthScales.hpp"
namespace amsynth {
constexpr unsigned presetSlotCount=64;
struct Preset {
 std::array<float,AMSYNTH_PARAMETER_COUNT> parameters{};
 uint32_t engine=0,octave=4,scale=0,root=0,chord=0,padBase=36;
 Preset(){for(unsigned i=0;i<parameters.size();i++)parameters[i]=amsynth_parameter_default[i];}
};
constexpr unsigned presetBytes=208,routingPresetBytes=204,envelopePresetBytes=192,effectsPresetBytes=184,shapingPresetBytes=152,previousPresetBytes=140,legacyPresetBytes=116;
inline uint32_t presetCRC(const uint8_t* data,unsigned bytes){uint32_t c=~0u;for(unsigned i=0;i<bytes;i++){c^=data[i];for(int b=0;b<8;b++)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return ~c;}
inline void presetPut(uint8_t* p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=uint8_t(n>>(8*i));}
inline uint32_t presetGet(const uint8_t* p){uint32_t n=0;for(unsigned i=0;i<4;i++)n|=uint32_t(p[i])<<(8*i);return n;}
inline bool validPreset(const Preset& p){
 for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++)if(!std::isfinite(p.parameters[i])||p.parameters[i]<gs::MIDIMap::scale(i,0)||p.parameters[i]>gs::MIDIMap::scale(i,127))return false;
 return p.engine<2&&(!p.engine||p.parameters[0]<=2)&&p.octave>=1&&p.octave<=7&&p.scale<amsynth::Scale::count&&p.root<12&&p.chord<=4&&p.padBase<128;
}
inline bool encodePreset(const Preset& p,uint8_t* bytes){
 if(!validPreset(p))return false;
 memcpy(bytes,"ES1AMPR7",8);presetPut(bytes+8,7);
 for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++){float v=i==8?0:p.parameters[i];uint32_t bits;memcpy(&bits,&v,4);presetPut(bytes+12+i*4,bits);}
 uint32_t settings[]={p.engine,p.octave,p.scale,p.root,p.chord,p.padBase};
 for(unsigned i=0;i<6;i++)presetPut(bytes+180+i*4,settings[i]);
 presetPut(bytes+204,presetCRC(bytes,204));return true;
}
inline bool decodePreset(const uint8_t* bytes,unsigned count,Preset& result){
 unsigned stored=0;
 if(count==legacyPresetBytes&&!memcmp(bytes,"ES1AMPR1",8)&&presetGet(bytes+8)==1)stored=19;
 if(count==previousPresetBytes&&!memcmp(bytes,"ES1AMPR2",8)&&presetGet(bytes+8)==2)stored=25;
 if(count==shapingPresetBytes&&!memcmp(bytes,"ES1AMPR3",8)&&presetGet(bytes+8)==3)stored=28;
 if(count==effectsPresetBytes&&!memcmp(bytes,"ES1AMPR4",8)&&presetGet(bytes+8)==4)stored=36;
 if(count==envelopePresetBytes&&!memcmp(bytes,"ES1AMPR5",8)&&presetGet(bytes+8)==5)stored=38;
 if(count==routingPresetBytes&&!memcmp(bytes,"ES1AMPR6",8)&&presetGet(bytes+8)==6)stored=41;
 if(count==presetBytes&&!memcmp(bytes,"ES1AMPR7",8)&&presetGet(bytes+8)==7)stored=AMSYNTH_PARAMETER_COUNT;
 if(!stored||presetGet(bytes+count-4)!=presetCRC(bytes,count-4))return false;
 Preset candidate;unsigned settings=12+stored*4;
 for(unsigned i=0;i<stored;i++){uint32_t bits=presetGet(bytes+12+i*4);memcpy(&candidate.parameters[i],&bits,4);}
 candidate.engine=presetGet(bytes+settings);candidate.octave=presetGet(bytes+settings+4);candidate.scale=presetGet(bytes+settings+8);candidate.root=presetGet(bytes+settings+12);candidate.chord=presetGet(bytes+settings+16);candidate.padBase=presetGet(bytes+settings+20);
 if(!validPreset(candidate))return false;
 candidate.parameters[8]=0;result=candidate;return true;
}
}
