// MIT. Eight page-following CC assignments, separate from fixed parameter learn.
#pragma once
#include "MIDIMap.hpp"
namespace gs {
struct PageMIDIMap {
 static constexpr unsigned count=8;
 std::array<std::atomic<uint32_t>,count> entries{};
 std::atomic<int> learning{-1};std::atomic<uint32_t> revision{0};
 static bool valid(uint32_t e){return !e||((e&0xfffff800u)==0x8000u&&MIDIMap::allowed(e&127));}
 static uint32_t pack(unsigned channel,unsigned cc){return 0x8000u|(channel<<7)|cc;}
 static float scale(unsigned address,unsigned cc,unsigned instrument){
  return address==0?std::round(std::min(cc,127u)/127.f*amsynth_parameter_max(address,instrument)):MIDIMap::scale(address,cc);
 }
 void clear(unsigned slot){if(slot<count&&entries[slot].exchange(0))revision.fetch_add(1);}
 bool receive(unsigned channel,unsigned cc,unsigned value,unsigned& slot){
  if(channel>15||value>127||!MIDIMap::allowed(cc))return false;
  int target=learning.exchange(-1);uint32_t packed=pack(channel,cc);
  if(target>=0&&target<int(count)){
   for(unsigned i=0;i<count;i++)if(i!=unsigned(target)&&entries[i].load()==packed)entries[i].store(0);
   entries[target].store(packed);revision.fetch_add(1);return false;
  }
  for(unsigned i=0;i<count;i++)if(entries[i].load()==packed){slot=i;return true;}return false;
 }
};
}
