// Compare native execution of the shared guest with browser WASM, not a mirrored model.
#include "../Runtime/device.h"
#include <cstdio>
#include "../Runtime/SoftwareCanvas.hpp"
#include <cassert>
#include <array>
extern "C" void ep_init(uint32_t);extern "C" void ep_event(uint32_t,uint32_t,uint32_t,uint32_t);extern "C" void ep_tick(uint32_t);extern "C" EPFeedback*ep_feedback();
#if EP_WIDTH==320
extern "C" uint16_t*ep_aux_frame();
#endif
extern "C" uint16_t*ep_frame();
static void key(unsigned code,unsigned mods=0){ep_event(EP_KEY,code,1,mods);ep_event(EP_KEY,code,0,mods);}
static void snapshot(const char* name,unsigned ms){ep_tick(ms);uint32_t hash=2166136261u;for(unsigned i=0;i<EP_WIDTH*EP_HEIGHT;i++){auto p=ep_frame()[i];hash=(hash^(p&255))*16777619u;hash=(hash^(p>>8))*16777619u;}
#if EP_WIDTH==320
for(unsigned i=0;i<240*135;i++){auto p=ep_aux_frame()[i];hash=(hash^(p&255))*16777619u;hash=(hash^(p>>8))*16777619u;}
#endif
printf("%s %08x %s\n",name,hash,ep_feedback()->controls[6].value);}
int main(){
 std::array<uint16_t,EP_WIDTH*EP_HEIGHT> native{},wire{};
 epcanvas::Canvas a(native.data(),EP_WIDTH,EP_HEIGHT),b(wire.data(),EP_WIDTH,EP_HEIGHT,true);
 a.fillScreen(0x1861);b.fillScreen(0x1861);a.drawLine(1,1,31,50,0xffff);b.drawLine(1,1,31,50,0xffff);
 a.setCursor(5,4);b.setCursor(5,4);a.print("Sector ES-1");b.print("Sector ES-1");
 for(unsigned i=0;i<native.size();i++)assert(native[i]==uint16_t(wire[i]>>8|wire[i]<<8));
 ep_init(48000);snapshot("home",0);key('v');snapshot("global",30);ep_event(EP_ENCODER,6,1,0);snapshot("scale",60);key(EP_ENTER);snapshot("browser",90);key(EP_ESCAPE);key('n');snapshot("lfo",120);key('b');snapshot("osc",150);ep_event(EP_ENCODER,2,uint32_t(-7),0);ep_event(EP_CONTROL,3,24576,0);ep_event(EP_CONTROL,4,32768,0);snapshot("osc2",165);ep_event(EP_CONTROL,0,65535,0);ep_event(EP_CONTROL,1,43690,0);snapshot("waves",170);key('m');snapshot("arp",180);key('l');snapshot("fx",200);key('r');snapshot("adsr",220);key('n');ep_event(EP_CONTROL,4,28086,0);snapshot("lfoTarget",240);key('v');for(int i=0;i<4;i++)key(EP_TAB);key(EP_ENTER);snapshot("delaySync",260);key('l');snapshot("division",280);key('7',EP_FN);snapshot("globalLast",300);key('m');ep_event(EP_CONTROL,6,39321,0);snapshot("swing",320);key('v');key(EP_TAB);key(EP_ENTER);snapshot("pageKnobs",340);key('c');key('1',EP_CTRL);snapshot("learnSlot",360);ep_event(EP_MIDI,0xb0,74,0);key('b');ep_event(EP_MIDI,0xb0,74,127);snapshot("mappedPage",380);key('l',EP_CTRL);snapshot("presetBrowser",400);key('4');key(EP_ENTER);snapshot("factoryFM",420);key('s',EP_CTRL);key(EP_RIGHT);key('2');snapshot("presetSave",440);key(EP_ENTER);snapshot("presetSaved",460);}
