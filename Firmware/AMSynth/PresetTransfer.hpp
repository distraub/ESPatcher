// MIT. Bounded serial transfer; validate complete command before publishing.
#pragma once
#include "Preset.hpp"
#include "PresetName.hpp"
namespace amsynth {
struct PresetTransfer {
 enum Command {None,Export,Import,Name,Invalid};
 char line[464]{},name[33]{};unsigned used=0,slot=0;bool overflow=false;Preset preset{};
 static int hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
 Command feed(uint8_t c){
  if(c=='\r')return None;
  if(c!='\n'){if(used<sizeof(line)-1&&!overflow)line[used++]=char(c);else overflow=true;return None;}
  line[used]=0;unsigned n=used;bool tooLong=overflow;used=0;overflow=false;if(tooLong)return Invalid;
  constexpr char prefix[]="ESPATCHER PRESET ";constexpr unsigned start=sizeof(prefix)-1;
  if(n<start||memcmp(line,prefix,start))return None;
  Command cmd=None;unsigned at=start;
  if(!strncmp(line+at,"EXPORT ",7)){cmd=Export;at+=7;}else if(!strncmp(line+at,"IMPORT ",7)){cmd=Import;at+=7;}else if(!strncmp(line+at,"NAME ",5)){cmd=Name;at+=5;}else return Invalid;
  unsigned value=0,digits=0;while(at<n&&line[at]>='0'&&line[at]<='9'){if(++digits>2)return Invalid;value=value*10+unsigned(line[at++]-'0');}
  if(!digits||!value||value>presetSlotCount)return Invalid;
  if(cmd==Export){if(at!=n)return Invalid;slot=value-1;return Export;}
  if(at>=n||line[at++]!=' ')return Invalid;
  unsigned length=n-at;if(cmd==Import){
   if(length!=presetBytes*2)return Invalid;uint8_t bytes[presetBytes];
   for(unsigned i=0;i<presetBytes;i++){int hi=hex(line[at+i*2]),lo=hex(line[at+i*2+1]);if(hi<0||lo<0)return Invalid;bytes[i]=uint8_t(hi*16+lo);}
   Preset next;if(!decodePreset(bytes,sizeof(bytes),next))return Invalid;preset=next;
  }else{
   if(!length||length%2||length>64)return Invalid;char next[33]{};
   for(unsigned i=0;i<length/2;i++){int hi=hex(line[at+i*2]),lo=hex(line[at+i*2+1]);if(hi<0||lo<0)return Invalid;int byte=hi*16+lo;if(byte<32||byte>126)return Invalid;next[i]=char(byte);}
   memcpy(name,next,sizeof name);
  }
  slot=value-1;return cmd;
 }
};
}
