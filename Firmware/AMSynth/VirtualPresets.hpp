// Portable SD substitute. Menu/codec are shared with hardware; no host sound logic.
#pragma once
#include <cstdio>
#include "FactoryPresets.hpp"
#include "PresetMenu.hpp"
namespace amsynth {
struct VirtualPresets {
 std::array<uint8_t,presetSlotCount> changed{};
 std::array<std::array<uint8_t,presetBytes>,presetSlotCount> slots{};
 std::array<uint8_t,presetBytes> backup{};
 uint32_t backupSlot=presetSlotCount;
 static constexpr unsigned bytes=presetSlotCount*(1+presetBytes)+presetBytes+4;
 bool exists(unsigned slot)const{return slot<presetSlotCount&&(changed[slot]||slot<factoryPresetCount);}
 bool modified()const{for(auto flag:changed)if(flag)return true;return false;}
 bool load(unsigned slot,Preset& p)const{
  if(!exists(slot))return false;
  if(changed[slot])return decodePreset(slots[slot].data(),presetBytes,p);
  p=factoryPreset(slot);return validPreset(p);
 }
 bool save(unsigned slot,const Preset& p){
  if(slot>=presetSlotCount||!validPreset(p))return false;
  Preset prior;if(load(slot,prior)){encodePreset(prior,backup.data());backupSlot=slot;}
  if(!encodePreset(p,slots[slot].data()))return false;
  changed[slot]=1;return true;
 }
 void scan(PresetMenu& menu)const{
  unsigned first=menu.slot/8*8;
  for(unsigned i=first;i<first+8;i++){menu.occupied[i]=exists(i);snprintf(menu.names[i].data(),33,"%s",exists(i)?factoryPresetName(i):"");}
  menu.scanned();
 }
 void write(uint8_t* out)const{
  memcpy(out,changed.data(),changed.size());out+=changed.size();
  memcpy(out,slots.data(),sizeof slots);out+=sizeof slots;
  memcpy(out,backup.data(),backup.size());presetPut(out+backup.size(),backupSlot);
 }
 static bool valid(const uint8_t* in){
  Preset p;for(unsigned i=0;i<presetSlotCount;i++)if(in[i]>1||(in[i]&&!decodePreset(in+presetSlotCount+i*presetBytes,presetBytes,p)))return false;
  auto b=in+presetSlotCount+sizeof(slots);unsigned slot=presetGet(b+presetBytes);
  return slot==presetSlotCount||(slot<presetSlotCount&&decodePreset(b,presetBytes,p));
 }
 void read(const uint8_t* in){
  memcpy(changed.data(),in,changed.size());in+=changed.size();
  memcpy(slots.data(),in,sizeof slots);in+=sizeof slots;
  memcpy(backup.data(),in,backup.size());backupSlot=presetGet(in+backup.size());
 }
};
}
