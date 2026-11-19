// MIT. Bounded serial preset transfer; validates full payload before publishing.
#pragma once
#include "Preset.hpp"
namespace amsynth {
struct PresetTransfer {
 enum Command {None,Export,Import,Invalid};
 char line[464]{};unsigned used=0,slot=0;bool overflow=false;Preset preset{};
 static int hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
 Command feed(uint8_t c){
  if(c=='\r')return None;
  if(c!='\n'){if(used<sizeof(line)-1&&!overflow)line[used++]=char(c);else overflow=true;return None;}
  line[used]=0;unsigned n=used;bool tooLong=overflow;used=0;overflow=false;
  if(tooLong)return Invalid;
  constexpr char exp[]="ESPATCHER PRESET EXPORT ",imp[]="ESPATCHER PRESET IMPORT ";
  if(n==sizeof(exp)&&!memcmp(line,exp,sizeof(exp)-1)&&line[sizeof(exp)-1]>='1'&&line[sizeof(exp)-1]<='8'){
   slot=unsigned(line[sizeof(exp)-1]-'1');return Export;
  }
  if(n==sizeof(imp)+1+presetBytes*2&&!memcmp(line,imp,sizeof(imp)-1)&&line[sizeof(imp)-1]>='1'&&line[sizeof(imp)-1]<='8'&&line[sizeof(imp)]==' '){
   uint8_t bytes[presetBytes];for(unsigned i=0;i<presetBytes;i++){int hi=hex(line[sizeof(imp)+1+i*2]),lo=hex(line[sizeof(imp)+2+i*2]);if(hi<0||lo<0)return Invalid;bytes[i]=uint8_t(hi*16+lo);}
   Preset next;if(!decodePreset(bytes,sizeof(bytes),next))return Invalid;
   slot=unsigned(line[sizeof(imp)-1]-'1');preset=next;return Import;
  }
  return n>=16&&!memcmp(line,"ESPATCHER PRESET",16)?Invalid:None;
 }
};
}
