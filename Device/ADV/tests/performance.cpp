#include "../src/ControlState.hpp"
#include "../src/IncomingPerformance.hpp"
#include <cassert>
#include <vector>
#include <iostream>
int main(){
 for(int scale=0;scale<amsynth::Scale::count;scale++)for(int root=0;root<12;root++)for(int note=0;note<128;note++){
  int mapped=amsynth::Scale::quantize(note,scale,root);
  assert(mapped>=0&&mapped<=127&&amsynth::Scale::contains(mapped,scale,root));
  if(scale==0)assert(mapped==note);
 }
 assert(amsynth::Scale::quantize(61,1,0)==60);
 assert(amsynth::Scale::quantize(61,1,2)==61);
 assert(amsynth::Scale::degree(7,1,0)==12);
 for(int scale=1;scale<amsynth::Scale::count;scale++)for(int root=0;root<12;root++)for(int base:{36,48,60}){
  int previous=-1;
  for(int pad=0;pad<16;pad++){
   int note=amsynth::Scale::padNote(base+pad,base,scale,root);
   assert(note>previous&&amsynth::Scale::contains(note,scale,root));previous=note;
  }
 }
 assert(amsynth::Scale::padNote(60,60,1,0)==60);
 assert(amsynth::Scale::padNote(61,60,1,0)==62);
 assert(amsynth::Scale::padNote(62,60,1,0)==64);
 assert(amsynth::Scale::padNote(60,60,1,2)==62);
 assert(amsynth::Scale::padNote(61,60,0,2)==61);
 adv::Controls controls;adv::IncomingPerformance incoming;std::vector<adv::Event> events;
 auto emit=[&](adv::Event e){events.push_back(e);};
 controls.chordMode=0;incoming.receive(0,60,86,true,controls,emit);
 assert(events.size()==3&&events[0].index==60&&events[1].index==64&&events[2].index==67&&events[0].value==86);
 events.clear();incoming.receive(0,60,100,true,controls,emit);assert(events.empty());
 controls.chordMode=1;controls.scale=2;controls.root=3;
 incoming.receive(0,60,0,false,controls,emit);
 assert(events.size()==3&&events[0].index==60&&events[1].index==64&&events[2].index==67);
 controls.chordMode=-1;controls.scale=0;events.clear();
 incoming.receive(0,60,100,true,controls,emit);incoming.receive(1,60,90,true,controls,emit);assert(events.size()==1);
 incoming.receive(0,60,0,false,controls,emit);assert(events.size()==1&&controls.noteOwners[60]==1);
 incoming.receive(1,60,0,false,controls,emit);assert(events.size()==2&&controls.noteOwners[60]==0);
 events.clear();controls.press(60,emit);incoming.receive(0,60,100,true,controls,emit);
 incoming.receive(0,60,0,false,controls,emit);assert(events.size()==1&&controls.noteOwners[60]==1);controls.release(60,emit);assert(events.size()==2);
 events.clear();controls.chordMode=3;incoming.receive(0,126,100,true,controls,emit);assert(events.size()==1);
 incoming.receive(0,126,0,false,controls,emit);assert(events.size()==2);
 controls.chordMode=-1;controls.scale=1;controls.root=0;controls.padBase=60;events.clear();
 incoming.receive(0,61,100,true,controls,emit);assert(events[0].index==62);
 controls.root=2;incoming.receive(0,61,0,false,controls,emit);assert(events[1].index==62);
 for(unsigned owners:controls.noteOwners)assert(owners==0);
 adv::Input input;input.navigation.pageKey=1;controls.scan(input,0,emit);
 input.navigation.pageKey=-1;input.navigation.numbers=64;controls.scan(input,1,emit);
 input.navigation.numbers=0;controls.scan(input,2,emit);input.navigation.up=true;
 controls.scan(input,3,emit);assert(controls.scale==2); // Major -> Minor.
 input.navigation.up=false;input.navigation.numbers=128;controls.scan(input,4,emit);
 input.navigation.numbers=0;controls.scan(input,5,emit);input.navigation.up=true;
 controls.scan(input,6,emit);assert(controls.root==3);
 input=adv::Input{};controls.scan(input,10,emit);int octave=controls.octave,base=controls.padBase;
 input.navigation.fn=true;input.octaveUp=true;controls.scan(input,11,emit);assert(controls.octave==octave&&controls.padBase==base+12);
 input.octaveUp=false;controls.scan(input,12,emit);input.octaveDown=true;controls.scan(input,13,emit);assert(controls.padBase==base&&controls.octave==octave);
 std::cout<<"PASS: all scale/root/pitch bounds, snapshot releases, velocity, duplicate notes, overlapping MIDI channels and keyboard ownership, upper MIDI boundary, Global 7/8 scale/root edits\n";
}
