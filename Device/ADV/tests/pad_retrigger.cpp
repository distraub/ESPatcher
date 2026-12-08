#include "../src/ControlState.hpp"
#include "../src/IncomingPerformance.hpp"
#include "../../../Firmware/arp.h"
#include <cassert>
#include <iostream>
int main(){
 for(unsigned anchor=0;anchor<16;anchor++)for(unsigned other=0;other<16;other++)if(anchor!=other){
  adv::Controls controls;adv::IncomingPerformance pads;GSArp arp;gs_arp_init(&arp);
  auto emit=[&](adv::Event e){if(e.kind==adv::Kind::Note)gs_arp_input(&arp,e.index,unsigned(e.value));};
  auto config=[&]{gs_arp_config(&arp,32000,0,4,.5f,1,0);};
  pads.receive(anchor,36+anchor,100,true,controls,emit);config();assert(arp.count==1);
  for(unsigned strike=0;strike<100;strike++){
   pads.receive(other,36+other,100,true,controls,emit);config();assert(arp.count==2&&arp.held[36+other]&&arp.held[36+anchor]);
   pads.receive(other,36+other,0,false,controls,emit);config();assert(arp.count==1&&!arp.held[36+other]&&arp.held[36+anchor]);
  }
  pads.receive(anchor,36+anchor,0,false,controls,emit);config();assert(arp.count==0);
  for(unsigned owners:controls.noteOwners)assert(owners==0);
 }
 std::cout<<"PASS: 24,000 firmware pad retriggers reach the actual arp while another pad stays held; no stranded note owners\n";
}
