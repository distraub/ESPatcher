// MIT. UI-core-only SD operations; the caller releases/restores the LCD SPI bus.
#pragma once
#include "SDStartupCheck.hpp"
#include "../../../Firmware/AMSynth/Preset.hpp"
#include "../../../Firmware/AMSynth/PresetName.hpp"
namespace adv {
class SDPresets {
 SPIClass spi_;
 bool mounted_=false;
 static void path(char* out,unsigned slot,const char* suffix="es1p"){snprintf(out,80,"/ESPatcher/Presets/AMSynth/slot-%02u.%s",slot+1,suffix);}
public:
 explicit SDPresets(lgfx::LGFX_Device& internal):spi_(static_cast<lgfx::Bus_SPI*>(internal.panel()->getBus())->config().spi_host==SPI2_HOST?HSPI:FSPI){
  pinMode(5,OUTPUT);digitalWrite(5,HIGH);pinMode(12,OUTPUT);digitalWrite(12,HIGH);
  spi_.begin(40,39,14,12);mounted_=SD.begin(12,spi_,4000000,"/sd",2,false);
 }
 ~SDPresets(){SD.end();spi_.end();pinMode(12,OUTPUT);digitalWrite(12,HIGH);}
 bool mounted()const{return mounted_;}
 bool exists(unsigned slot){char p[80],backup[80];path(p,slot);path(backup,slot,"bak");return mounted_&&(SD.exists(p)||SD.exists(backup));}
 bool load(unsigned slot,amsynth::Preset& preset){
  if(!mounted_||slot>=amsynth::presetSlotCount)return false;
  char p[80],backup[80];path(p,slot);path(backup,slot,"bak");
  // Interrupted replacement may leave only the previous good backup.
  File f=SD.open(SD.exists(p)?p:backup,FILE_READ);
  if(!f||(f.size()!=amsynth::presetBytes&&f.size()!=amsynth::routingPresetBytes&&f.size()!=amsynth::envelopePresetBytes&&f.size()!=amsynth::effectsPresetBytes&&f.size()!=amsynth::shapingPresetBytes&&f.size()!=amsynth::previousPresetBytes&&f.size()!=amsynth::legacyPresetBytes))return false;
  uint8_t bytes[amsynth::presetBytes];size_t expected=f.size();size_t n=f.read(bytes,expected);f.close();
  return amsynth::decodePreset(bytes,n,preset);
 }
 // Read exact validated file bytes for USB backup. Never creates or writes files.
 bool exportBytes(unsigned slot,uint8_t* bytes,unsigned& count,bool& fromBackup){
  count=0;fromBackup=false;if(!mounted_||slot>=amsynth::presetSlotCount)return false;
  char p[80],backup[80];path(p,slot);path(backup,slot,"bak");
  fromBackup=!SD.exists(p);File f=SD.open(fromBackup?backup:p,FILE_READ);
  if(!f||f.size()>amsynth::presetBytes)return false;
  unsigned n=f.size();if(f.read(bytes,n)!=n){f.close();return false;}f.close();
  amsynth::Preset check;if(!amsynth::decodePreset(bytes,n,check))return false;
  count=n;return true;
 }
 bool getName(unsigned slot,char* name){
  name[0]=0;uint8_t preset[amsynth::presetBytes],data[amsynth::presetNameBytes];unsigned n;bool backup;
  if(!exportBytes(slot,preset,n,backup))return false;
  char p[80];path(p,slot,"name");File f=SD.open(p,FILE_READ);
  if(!f||f.size()!=sizeof data||f.read(data,sizeof data)!=sizeof data)return false;f.close();
  return amsynth::decodePresetName(data,sizeof data,amsynth::presetGet(preset+n-4),name);
 }
 bool setName(unsigned slot,const char* name){
  uint8_t preset[amsynth::presetBytes],data[amsynth::presetNameBytes];unsigned n;bool backup;
  if(!exportBytes(slot,preset,n,backup)||!amsynth::encodePresetName(amsynth::presetGet(preset+n-4),name,data))return false;
  char final[80],temp[80],old[80];path(final,slot,"name");path(temp,slot,"ntmp");path(old,slot,"nbak");
  if(SD.exists(temp)&&!SD.remove(temp))return false;
  File f=SD.open(temp,FILE_WRITE);if(!f)return false;
  bool ok=f.write(data,sizeof data)==sizeof data;f.flush();f.close();
  uint8_t check[sizeof data];File verify=SD.open(temp,FILE_READ);
  ok=ok&&verify&&verify.size()==sizeof data&&verify.read(check,sizeof check)==sizeof check&&!memcmp(data,check,sizeof check);if(verify)verify.close();if(!ok)return false;
  bool had=SD.exists(final);if(had&&SD.exists(old)&&!SD.remove(old))return false;
  if(had&&!SD.rename(final,old))return false;
  if(!SD.rename(temp,final)){if(had)SD.rename(old,final);return false;}return true;
 }
 bool save(unsigned slot,const amsynth::Preset& preset){
  if(!mounted_||slot>=amsynth::presetSlotCount)return false;
  uint8_t bytes[amsynth::presetBytes];if(!amsynth::encodePreset(preset,bytes))return false;
  for(auto dir:{"/ESPatcher","/ESPatcher/Presets","/ESPatcher/Presets/AMSynth"})if(!SD.exists(dir)&&!SD.mkdir(dir))return false;
  char final[80],temp[80],backup[80];path(final,slot);path(temp,slot,"tmp");path(backup,slot,"bak");
  if(SD.exists(temp)&&!SD.remove(temp))return false;
  File f=SD.open(temp,FILE_WRITE);if(!f)return false;
  bool written=f.write(bytes,sizeof bytes)==sizeof bytes;f.flush();f.close();
  // Read back and validate before touching the existing slot.
  File check=SD.open(temp,FILE_READ);uint8_t verify[amsynth::presetBytes];
  bool good=written&&check&&check.size()==sizeof verify&&check.read(verify,sizeof verify)==sizeof verify&&memcmp(bytes,verify,sizeof bytes)==0;
  if(check)check.close();
  if(!good)return false;
  bool had=SD.exists(final);
  if(had&&SD.exists(backup)&&!SD.remove(backup))return false;
  if(had&&!SD.rename(final,backup))return false;
  if(!SD.rename(temp,final)){if(had)SD.rename(backup,final);return false;}
  // Keep the prior generation as backup; never delete it after publication.
  return true;
 }
};
}
