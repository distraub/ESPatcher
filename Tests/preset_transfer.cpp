#include "../Firmware/AMSynth/PresetTransfer.hpp"
#include <cassert>
#include <string>
#include <cstdio>
using T=amsynth::PresetTransfer;
T::Command send(T& p,const std::string&s){auto result=T::None;for(unsigned char c:s){auto r=p.feed(c);if(r!=T::None)result=r;}return result;}
int main(){T p;amsynth::Preset sound;uint8_t bytes[amsynth::presetBytes];assert(amsynth::encodePreset(sound,bytes));std::string hex;for(auto b:bytes){char s[3];snprintf(s,3,"%02x",b);hex+=s;}
for(int n=1;n<=64;n++){assert(send(p,"ESPATCHER PRESET EXPORT "+std::to_string(n)+"\n")==T::Export&&p.slot==unsigned(n-1));assert(send(p,"ESPATCHER PRESET IMPORT "+std::to_string(n)+" "+hex+"\n")==T::Import&&p.slot==unsigned(n-1));}
for(auto s:{"0","65","-1","100"})assert(send(p,"ESPATCHER PRESET IMPORT "+std::string(s)+" "+hex+"\n")==T::Invalid);
assert(send(p,"ESPATCHER PRESET IMPORT 1 "+hex.substr(2)+"\n")==T::Invalid);
auto bad=hex;bad[30]='z';assert(send(p,"ESPATCHER PRESET IMPORT 1 "+bad+"\n")==T::Invalid);
bad=hex;bad[30]=bad[30]=='0'?'1':'0';assert(send(p,"ESPATCHER PRESET IMPORT 1 "+bad+"\n")==T::Invalid);
assert(send(p,std::string(800,'a')+"ESPATCHER PRESET IMPORT 1 "+hex+"\n")==T::Invalid);
assert(send(p,"ESPATCHER PRESET EXPORT 1\r\n")==T::Export);
assert(send(p,"ESPATCHER OSC BENCH\n")==T::None);
assert(send(p,"ESPATCHER PRESET NAME 1 4c6971756964204d6f74696f6e\n")==T::Name&&!strcmp(p.name,"Liquid Motion"));
assert(send(p,"ESPATCHER PRESET NAME 64 41\n")==T::Name&&p.slot==63);
for(auto text:{"00","0a","7f","z1","123"})assert(send(p,"ESPATCHER PRESET NAME 1 "+std::string(text)+"\n")==T::Invalid);
assert(send(p,"ESPATCHER PRESET NAME 1 "+std::string(66,'4')+"\n")==T::Invalid);
uint8_t name[amsynth::presetNameBytes];char restored[33];assert(amsynth::encodePresetName(123,"Liquid Motion",name));
assert(amsynth::decodePresetName(name,sizeof name,123,restored)&&!strcmp(restored,"Liquid Motion"));
assert(!amsynth::decodePresetName(name,sizeof name,124,restored)&&!restored[0]);
assert(!amsynth::encodePresetName(123,"bad\nname",name));
assert(amsynth::encodePresetName(123,std::string(32,'A').c_str(),name));
assert(!amsynth::encodePresetName(123,std::string(33,'A').c_str(),name));
assert(!amsynth::decodePresetName(name,36,123,restored));
memset(name+4,'A',33);assert(!amsynth::decodePresetName(name,37,123,restored));
puts("Preset transfer: all slots, CRC/hex/length/slot/overflow rejection, CRLF and recovery passed");}
