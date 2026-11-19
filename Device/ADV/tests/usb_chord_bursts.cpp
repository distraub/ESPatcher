#include "../src/USBMIDIPackets.hpp"
#include "../src/USBMIDIMailbox.hpp"
#include "../src/IncomingPerformance.hpp"
#include "../src/ControlState.hpp"
#include "../../../Firmware/firmware.h"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <thread>
#include <vector>
int main(){
 unsigned permutations=0;
 for(int chord=-1;chord<4;chord++)for(int scale=0;scale<amsynth::Scale::count;scale++){
  std::array<int,3> onOrder{0,1,2};
  do{std::array<int,3> offOrder{0,1,2};do{
   adv::Controls controls;adv::IncomingPerformance incoming;adv::USBMIDIMailbox queue;
   controls.chordMode=chord;controls.scale=scale;controls.padBase=60;gs_init(32000);gs_parameter(2,.01f);
   auto emit=[](adv::Event e){if(e.kind==adv::Kind::Note)gs_note(e.index,unsigned(e.value));};
   auto drain=[&]{uint32_t msg;while(queue.pop(msg))incoming.receive(msg&15,(msg>>8)&127,(msg>>16)&127,(msg&0xf0)==0x90&&((msg>>16)&127),controls,emit);};
   std::vector<uint8_t> packets;
   for(int note:onOrder){uint8_t data[]={9,0x90,uint8_t(60+note),100};packets.insert(packets.end(),data,data+4);}
   // Three held pads can also stream pressure messages. They must not affect
   // the note parser or starve note-offs in the bounded receiver mailbox.
   for(unsigned n=0;n<100;n++){uint8_t pressure[]={10,0xa0,60,uint8_t(n%128)};packets.insert(packets.end(),pressure,pressure+4);}
   for(int note:offOrder){uint8_t data[]={uint8_t(note%2?9:8),uint8_t(note%2?0x90:0x80),uint8_t(60+note),0};packets.insert(packets.end(),data,data+4);}
   for(size_t offset=0;offset<packets.size();offset+=64){
    adv::decodeUSBMIDI(packets.data()+offset,std::min(size_t(64),packets.size()-offset),[&](unsigned s,unsigned a,unsigned b){queue.push(s,a,b);});
    // Let the real voices sound before later release packets arrive.
    if(offset==0){drain();gs_render(256);}
    // Later transfers accumulate while the display is busy.
   }
   drain();for(unsigned count:controls.noteOwners)assert(count==0);
   for(int n=0;n<10;n++)gs_render(256);assert(gs_active_voices()==0);
   assert(queue.noteOns==3&&queue.noteOffs==3&&queue.overflows==0);permutations++;
  }while(std::next_permutation(offOrder.begin(),offOrder.end()));}while(std::next_permutation(onOrder.begin(),onOrder.end()));
 }
 // Sweep every nonzero strike velocity, both release encodings, and every
 // release velocity. Pressure is a different message, including pressure zero.
 for(int chord=-1;chord<4;chord++)for(unsigned velocity=1;velocity<128;velocity++)for(unsigned release=0;release<128;release++){
  adv::Controls c;adv::IncomingPerformance input;c.chordMode=chord;
  auto emit=[](adv::Event e){if(e.kind==adv::Kind::Note)gs_note(e.index,unsigned(e.value));};
  gs_init(32000);gs_parameter(2,.01f);
  auto route=[&](unsigned status,unsigned note,unsigned value){input.receive(status&15,note,value,(status&0xf0)==0x90&&value,c,emit);};
  uint8_t on[]={9,0x90,60,uint8_t(velocity)};adv::decodeUSBMIDI(on,4,route);gs_render(16);
  uint8_t pressure[]={10,0xa0,60,0,10,0xa0,60,127,13,0xd0,0,0};
  adv::decodeUSBMIDI(pressure,sizeof(pressure),route);assert(c.noteOwners[60]==1);
  uint8_t off[]={8,0x80,60,uint8_t(release)};adv::decodeUSBMIDI(off,4,route);
  for(unsigned count:c.noteOwners)assert(count==0);
  adv::decodeUSBMIDI(on,4,route);
  uint8_t zero[]={9,0x90,60,0};adv::decodeUSBMIDI(zero,4,route);
  for(unsigned count:c.noteOwners)assert(count==0);
  for(int n=0;n<3;n++)gs_render(256);assert(gs_active_voices()==0);
 }
 std::cout<<"PASS: every strike velocity 1-127, release velocity 0-127, velocity-zero note-off, poly/channel pressure and all chord modes\n";
 adv::USBMIDIMailbox mailbox;
 for(unsigned n=0;n<mailbox.capacity+1;n++)mailbox.push(0x90,60,100);
 assert(mailbox.overflows==1&&mailbox.consumePanic());uint32_t message;assert(!mailbox.pop(message));
 // Exercise the actual producer/consumer concurrently with non-atomic payloads.
 adv::USBMIDIMailbox concurrent;constexpr unsigned total=100000;
 std::thread producer([&]{for(unsigned n=0;n<total;n++){
   while(concurrent.written.load()-concurrent.read.load()>=concurrent.capacity)std::this_thread::yield();
   concurrent.push(0xb0,n%128,(n/128)%128);
 }});
 for(unsigned n=0;n<total;n++){while(!concurrent.pop(message))std::this_thread::yield();assert(message==(0xb0u|((n%128)<<8)|(((n/128)%128)<<16)));}
 producer.join();assert(concurrent.overflows==0);
 std::cout<<"PASS: "<<permutations<<" three-pad chord/scale press-release permutations through USB decoder, mailbox, ownership and real four-voice DSP; aftertouch bursts; overflow panic; 100k concurrent mailbox messages\n";
}
