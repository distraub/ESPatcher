#include "../src/ControlState.hpp"
#include "../src/NeoTrellisPerformance.hpp"
#include <cassert>
#include <vector>
#include <iostream>
int main(){
 adv::Controls c;adv::NeoTrellisPerformance p;std::vector<adv::Event> events;
 auto emit=[&](adv::Event e){events.push_back(e);};
 // Physical silk pads 13..16, 9..12, 5..8, 1..4 ascend from bottom-left.
 for(unsigned i=0;i<16;i++){
  events.clear();p.receive(i,true,c,emit);p.receive(i,true,c,emit);
  assert(events.size()==1&&events[0].index==60+p.degree(i)&&events[0].value==100);
  p.receive(i,false,c,emit);assert(events.size()==2&&events[1].index==events[0].index&&events[1].value==0);
 }
 // Keyboard and pads own the same pitch independently.
 events.clear();c.press(60,emit);p.receive(12,true,c,emit);p.receive(12,false,c,emit);
 assert(events.size()==1&&c.noteOwners[60]==1);c.release(60,emit);assert(events.size()==2);
 // Changing octave, scale, root and chord never changes releases of held notes.
 events.clear();c.chordMode=0;p.receive(12,true,c,emit);assert(events.size()==3);
 c.octave=6;c.scale=2;c.root=3;c.chordMode=3;p.receive(12,false,c,emit);
 assert(events.size()==6);for(unsigned i=0;i<3;i++)assert(events[i].index==events[i+3].index&&events[i+3].value==0);
 // Bus loss releases only the pad notes, leaving keyboard notes alive.
 c.chordMode=-1;c.scale=0;c.octave=4;events.clear();c.press(60,emit);p.receive(12,true,c,emit);p.receive(13,true,c,emit);
 p.releaseAll(c,emit);assert(c.noteOwners[60]==1&&c.noteOwners[61]==0);
 c.release(60,emit);p.receive(12,false,c,emit);p.receive(13,false,c,emit);
 // Panic invalidates snapshots and requires a release before held pads retrigger.
 events.clear();p.receive(12,true,c,emit);p.clear();c.noteOwners.fill(0);events.clear();
 p.receive(12,true,c,emit);assert(events.empty());p.receive(12,false,c,emit);assert(events.empty());
 p.receive(12,true,c,emit);assert(events.size()==1);p.receive(12,false,c,emit);
 // Scale degrees and MIDI upper bound across every supported setting.
 for(int octave=1;octave<=7;octave++)for(int scale=0;scale<9;scale++)for(int root=0;root<12;root++)for(int chord=-1;chord<4;chord++){
  c.octave=octave;c.scale=scale;c.root=root;c.chordMode=chord;
  for(unsigned pad=0;pad<16;pad++){events.clear();p.receive(pad,true,c,emit);auto n=events.size();p.receive(pad,false,c,emit);
   assert(events.size()==2*n);for(unsigned i=0;i<n;i++)assert(events[i].index<=127&&events[i].index==events[i+n].index&&events[i+n].value==0);
  }
 }
 for(unsigned owners:c.noteOwners)assert(owners==0);
 assert(p.held==0);
 std::cout<<"PASS: NeoTrellis layout, duplicates, keyboard overlap, snapshot releases, bus loss, panic gating, all octave/scale/root/chord bounds\n";
}
