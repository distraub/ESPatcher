#pragma once
#include "ControlState.hpp"
namespace adv {
struct EncoderControls {
 static bool pagePress(Controls &c,unsigned slot){static constexpr gs::Page pages[]={gs::Page::Home,gs::Page::OSC,gs::Page::Envelope,gs::Page::LFO,gs::Page::Arp,gs::Page::FX,gs::Page::Global};if(slot>=7)return false;c.nav.go(pages[slot]);c.diagnostics=false;c.brightnessEditing=false;return true;}
 template<class Sink>static bool turn(Controls &c,unsigned slot,int steps,bool fine,Sink emit){
 if(!steps||slot>=8)return false;int address=c.pageMIDIAddress(slot);if(address<0)return false;
 if(address==19||address==20){int &v=address==19?c.scale:c.root;v=std::clamp(v+steps,0,address==19?amsynth::Scale::count-1:11);return true;}
 float value=c.parameters[address];int direction=steps>0?1:-1;for(int i=0;i<std::min(8,std::abs(steps));i++)value=std::min(gs::editParameter(address,value,direction*(fine?.002f:.02f),sampleRate*.45f),amsynth_parameter_max(address,c.instrument));
 c.parameters[address]=value;c.selected=address;c.nav.selectedRef()=int(slot);emit(Event{Kind::Parameter,uint8_t(address),value});return true;
 }
};
}
