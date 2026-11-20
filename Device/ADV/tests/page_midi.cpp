#include "../../../Core/PageMIDIMap.hpp"
#include "../src/ControlState.hpp"
#include <cassert>
#include <cstdio>
int main(){
 gs::PageMIDIMap m;gs::MIDIMap fixed;unsigned slot=99;float v=0;
 fixed.learning=3;unsigned a=0;assert(!fixed.receive(0,74,100,a,v));auto original=fixed.mapping(3);
 m.learning=0;assert(!m.receive(0,64,100,slot)&&m.learning==0);assert(!m.receive(0,74,100,slot)&&m.learning==-1);
 assert(m.receive(0,74,127,slot)&&slot==0);assert(!m.receive(1,74,100,slot));assert(fixed.mapping(3)==original);
 for(unsigned cc:{0u,32u}){
  gs::PageMIDIMap page;gs::MIDIMap parameter;unsigned target=99;float value=-1;
  parameter.learning=3;assert(!parameter.receive(0,cc,41,target,value));assert(parameter.receive(0,cc,127,target,value)&&target==3&&value==16000);assert(gs::MIDIMap::valid(parameter.mapping(3)));
  page.learning=0;assert(!page.receive(0,cc,41,target));assert(page.receive(0,cc,127,target)&&target==0);assert(gs::PageMIDIMap::valid(page.entries[0]));assert(!page.receive(1,cc,127,target));
 }
 adv::Controls c;c.nav.go(gs::Page::Home);assert(c.pageMIDIAddress(slot)==3);c.nav.go(gs::Page::OSC);assert(c.pageMIDIAddress(slot)==0);
 c.nav.go(gs::Page::LFO);assert(c.pageMIDIAddress(0)==18);assert(c.pageMIDIAddress(1)==17);c.parameters[16]=0;assert(c.pageMIDIAddress(1)==6);
 c.nav.go(gs::Page::FX);assert(c.pageMIDIAddress(0)==28);c.parameters[39]=1;assert(c.pageMIDIAddress(0)==40&&c.pageMIDIAddress(7)==-1);
 c.nav.go(gs::Page::Envelope);assert(c.pageMIDIAddress(0)==1&&c.pageMIDIAddress(1)==36&&c.pageMIDIAddress(4)==-1);
 c.nav.go(gs::Page::Global);assert(c.pageMIDIAddress(0)==-1&&c.pageMIDIAddress(6)==19&&c.pageMIDIAddress(7)==20);
 assert(c.pageMIDIAddress(8)==-1);assert(gs::PageMIDIMap::scale(0,64,0)==3&&gs::PageMIDIMap::scale(0,64,1)==1);
 m.learning=7;assert(!m.receive(0,74,22,slot)&&m.entries[0]==0);assert(m.receive(0,74,22,slot)&&slot==7);m.clear(7);assert(!m.receive(0,74,22,slot));
 for(unsigned i=0;i<8;i++){m.learning=i;assert(!m.receive(2,70+i,127,slot));assert(gs::PageMIDIMap::valid(m.entries[i]));}
 for(unsigned i=0;i<8;i++)assert(m.receive(2,70+i,0,slot)&&slot==i);
 assert(!gs::PageMIDIMap::valid(0x10000)&&!gs::PageMIDIMap::valid(0x8000|64)&&!gs::PageMIDIMap::valid(0x8801));
 c.nav.menu=5;adv::Input in;in.navigation.enter=true;c.scan(in,0,[](adv::Event){});assert(c.midiKnobMode);c.scan(in,1,[](adv::Event){});assert(c.midiKnobMode);in.navigation.enter=false;c.scan(in,2,[](adv::Event){});in.navigation.enter=true;c.scan(in,3,[](adv::Event){});assert(!c.midiKnobMode);
 assert(fixed.mapping(3)==original);puts("Page MIDI: independent maps, no learn jump, channels, eight slots, page/sync routing, inactive controls and Global mode toggle passed");
}
