#include "../src/EncoderState.hpp"
#include "../src/EncoderControls.hpp"
#include <cassert>
#include <vector>
int main(){adv::EncoderState e;assert(e.update(100)==0);assert(e.update(103)==0);assert(e.update(104)==1);assert(e.update(100)==-1);assert(e.update(100000)==0);adv::EncoderState wrap;wrap.update(0xfffffffeu);assert(wrap.update(2)==1);
 adv::Controls c;std::vector<adv::Event> events;auto sink=[&](adv::Event e){events.push_back(e);};auto before=c.parameters[3];assert(adv::EncoderControls::turn(c,0,-1,false,sink));assert(c.parameters[3]<before);assert(events.size()==1&&events[0].index==3);for(unsigned i=0;i<7;i++)assert(adv::EncoderControls::pagePress(c,i));assert(c.nav.page==gs::Page::Global);assert(!adv::EncoderControls::pagePress(c,7));assert(!adv::EncoderControls::turn(c,0,1,false,sink));c.scale=0;assert(adv::EncoderControls::turn(c,6,-1,false,sink));assert(c.scale==0);adv::EncoderControls::pagePress(c,1);c.instrument=1;c.parameters[0]=2;adv::EncoderControls::turn(c,0,8,false,sink);assert(c.parameters[0]==2);
}
