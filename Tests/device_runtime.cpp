#include "../Core/DeviceHost.hpp"
#include <fstream>
#include <iostream>
#include <cassert>
#include <thread>
#include <filesystem>
std::vector<uint8_t>readFile(const char*name){std::ifstream f(name,std::ios::binary);assert(f);return {(std::istreambuf_iterator<char>(f)),{}};}
int main(){
 std::vector<std::string>files;for(const auto&entry:std::filesystem::directory_iterator("Firmware/Modules"))if(entry.path().extension()==".epwasm")files.push_back(entry.path().string());std::sort(files.begin(),files.end());assert(!files.empty());
 for(auto file:files){auto bytes=readFile(file.c_str());ep::DeviceRuntime m(bytes,48000);auto snap=std::make_unique<ep::Snapshot>();m.tick(0,*snap);assert(!snap->faulted);assert(snap->feedback.title[0]);auto profile=ep_device_profile(m.descriptor.target.c_str());assert(snap->width==profile.width&&snap->height==profile.height);if(m.descriptor.id=="sector-monitor")assert(snap->pixels[320*239+319]==0x1003);auto initial=snap->pixels;
  m.event(EP_PAD,0,100);std::array<float,128>l{},r{};double energy=0;for(unsigned block=0;block<80;block++){m.render(l.data(),r.data(),128);for(float x:l){assert(std::isfinite(x));energy+=x*x;}m.tick(block*3,*snap);}assert(energy>0.001);m.event(EP_PAD,0,0);m.event(EP_PANIC);for(unsigned block=0;block<20;block++)m.render(l.data(),r.data(),128);assert(!m.faulted());
  m.tick(1000,*snap);assert(snap->stateBytes&&snap->stateBytes<=EP_STATE_MAX);ep::DeviceRuntime restored(bytes,48000);restored.restore(snap->state.data(),snap->stateBytes);restored.tick(1000,*snap);assert(!restored.faulted());
  auto invalid=std::vector<uint8_t>(17,255);bool rejected=false;try{restored.restore(invalid.data(),invalid.size());}catch(...){rejected=true;}assert(rejected);
  std::cout<<m.descriptor.name<<": audio, display, panic, state round trip passed\n";
 }
 // AMSynth owns scale/root bindings; host knows only raw page/encoder inputs.
 auto bytes=readFile(files[0].c_str());ep::DeviceRuntime a(bytes,48000);auto s=std::make_unique<ep::Snapshot>();a.event(EP_KEY,'v',1,0);a.event(EP_KEY,'v',0,0);a.event(EP_ENCODER,6,1,0);a.tick(0,*s);assert(std::string(s->feedback.controls[6].value)=="MAJOR");assert(std::string(s->feedback.pads[1].label)=="D2");
 // Optional firmware palette and selected controls survive the native snapshot.
 assert(s->hasUI&&s->ui[7]==64);for(unsigned i=0;i<7;i++)assert(s->ui[i]<=65535);
 a.event(EP_KEY,'8',1,0);a.event(EP_KEY,'8',0,0);a.tick(1,*s);assert(s->ui[7]==128);
 // Fn octave shortcuts move only pads, clamp safely, and preserve held-note release.
 auto tap=[&](unsigned key,unsigned mods){a.event(EP_KEY,key,1,mods);a.event(EP_KEY,key,0,mods);};
 tap('x',EP_FN);a.tick(2,*s);assert(std::string(s->feedback.pads[0].label)=="C3");
 a.event(EP_PAD,0,100);tap('z',EP_FN);a.event(EP_PAD,0,0);a.tick(3,*s);assert(!s->faulted);assert(std::string(s->feedback.pads[0].label)=="C2");
 for(unsigned i=0;i<20;i++)tap('z',EP_FN);a.tick(4,*s);assert(std::string(s->feedback.pads[0].label)=="C-1");
 for(unsigned i=0;i<20;i++)tap('x',EP_FN);a.tick(5,*s);assert(std::string(s->feedback.pads[1].label)=="--");
 auto palette=s->ui;tap('v',0);tap(EP_DOWN,0);tap(EP_ENTER,0);tap(EP_DOWN,0);a.tick(6,*s);assert(s->ui[0]!=palette[0]);
 std::cout<<"Firmware palette, selected controls, pad octave bounds and held releases passed\n";
 // Native runtime snapshots retain the virtual SD bank without exhausting fuel.
 tap('s',EP_CTRL);tap(EP_RIGHT,0);tap('2',0);tap(EP_ENTER,0);a.tick(7,*s);
 assert(!s->faulted&&s->stateBytes>332&&s->stateBytes<=EP_STATE_MAX);
 ep::DeviceRuntime bankRestored(bytes,48000);bankRestored.restore(s->state.data(),s->stateBytes);bankRestored.tick(8,*s);assert(!s->faulted&&s->stateBytes>332);
 // Guest faults are contained after successful publication, with silence.
 for(unsigned kind=1;kind<=4;kind++){auto file="Tests/Fixtures/Device/fault-"+std::to_string(kind)+".epwasm";ep::DeviceRuntime bad(readFile(file.c_str()),48000);bad.event(EP_CONTROL,7,1,0);float l[128],r[128];if(kind==4)bad.tick(0,*s);bad.render(l,r,128);assert(bad.faulted());for(float x:l)assert(x==0);}
 std::cout<<"Fuel, invalid PCM/frame pointers, nonfinite audio: fail closed passed\n";
 // Actual legacy modules cannot silently masquerade as full device modules.
 bool legacyRejected=false;try{ep::DeviceRuntime old(readFile("Firmware/Modules/pocket_analog.gsm5"),48000);}catch(...){legacyRejected=true;}assert(legacyRejected);
 // Failed candidate never replaces the current module; fresh input survives switch.
 auto host=std::make_unique<ep::DeviceHost>();host->load(bytes);host->begin();host->render(0,128);auto prior=host->descriptor().id;
 bool bad=false;try{host->load({1,2,3});}catch(...){bad=true;}assert(bad&&host->descriptor().id==prior);
 host->load(readFile("Firmware/Modules/device-monitor.epwasm"));host->enqueue({EP_PAD,1,100,0});host->begin();host->render(0,128);assert(host->descriptor().id=="device-monitor");
 for(unsigned n=0;n<20;n++)host->render(0,128);auto captured=host->capture();assert(ep::DeviceRuntime::inspect(captured.module).id=="device-monitor");assert(!captured.state.empty());
 // Concurrent render/publication and UI snapshot consumption exercise ownership.
 std::atomic<bool>done=false;std::thread audio([&]{for(unsigned n=0;n<2000;n++){host->begin();host->render(0,128);}done.store(true);});
 while(!done.load()){host->snapshot(*s);for(auto&k:s->feedback.controls)assert(std::isfinite(k.position));}audio.join();assert(!s->faulted);
 std::cout<<"Generic host: switch preservation, raw inputs, snapshot ownership passed\n";
}
