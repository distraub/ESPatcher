#pragma once
#include <array>
#include <cstdint>
#include "../../../Firmware/AMSynthScales.hpp"
namespace adv {
// UI-thread only. Snapshot pitches and share ownership with the keyboard/MIDI.
struct NeoTrellisPerformance {
 struct Held {std::array<uint8_t,4> notes{};unsigned count=0;};
 std::array<Held,16> keys{};
 uint16_t held=0,blocked=0;
 static constexpr unsigned degree(unsigned pad){return (3-pad/4)*4+pad%4;}
 void clear(){for(auto& k:keys)k.count=0;blocked=held;}
 template<class Controls,class Sink> void releaseAll(Controls& c,Sink&& emit){
  for(auto& k:keys){for(unsigned i=0;i<k.count;i++)c.release(k.notes[i],emit);k.count=0;}
  blocked=held;
 }
 template<class Controls,class Sink> void receive(unsigned pad,bool down,Controls& c,Sink&& emit){
  if(pad>=16)return;auto& k=keys[pad];const uint16_t bit=uint16_t(1u<<pad);
  if(!down){held&=~bit;blocked&=~bit;for(unsigned i=0;i<k.count;i++)c.release(k.notes[i],emit);k.count=0;return;}
  held|=bit;if((blocked&bit)||k.count||c.testChord)return;
  const int base=12*(c.octave+1);
  const int root=amsynth::Scale::padNote(base+int(degree(pad)),base,c.scale,c.root);
  static constexpr int chords[4][4]={{0,4,7,-1},{0,3,7,-1},{0,4,7,10},{0,3,7,10}};
  for(int v=0;v<(c.chordMode<0?1:4);v++){
   int interval=c.chordMode<0?0:chords[c.chordMode][v],pitch=root+interval;
   if(interval<0||pitch<0||pitch>127)continue;
   k.notes[k.count++]=uint8_t(pitch);c.press(pitch,emit,100);
  }
 }
};
}
