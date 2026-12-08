#include "../../Core/PageMIDIMap.hpp"
// AMSynth portable device: hardware controls, MIDI ownership, DSP, and UI. MIT.
#include "../../Runtime/device.h"
#include "../../Runtime/SoftwareCanvas.hpp"
#include "DeviceUI.hpp"
#include "VirtualPresets.hpp"
#include "GuideUI.hpp"
#include "DirtyDelay.hpp"
#include "../../Device/ADV/src/IncomingPerformance.hpp"
#include "../../Core/MIDIMap.hpp"
#include "../../Core/Scope.hpp"
#include <new>
#ifndef INSTRUMENT
#define INSTRUMENT 0
#endif
extern "C" {
#define API(prefix) void prefix##_init(uint32_t);void prefix##_note(uint32_t,uint32_t);void prefix##_parameter(uint32_t,float);void prefix##_panic();float*prefix##_render(uint32_t);uint32_t prefix##_active_voices();uint32_t prefix##_arp_status();uint32_t prefix##_lfo_status();
API(analog) API(bell)
#undef API
}
namespace {
struct Engine{void(*init)(uint32_t);void(*note)(uint32_t,uint32_t);void(*parameter)(uint32_t,float);void(*panic)();float*(*render)(uint32_t);uint32_t(*voices)();uint32_t(*arp)();uint32_t(*lfo)();};
const Engine engines[]={{analog_init,analog_note,analog_parameter,analog_panic,analog_render,analog_active_voices,analog_arp_status,analog_lfo_status},{bell_init,bell_note,bell_parameter,bell_panic,bell_render,bell_active_voices,bell_arp_status,bell_lfo_status}};
amsynth::DirtyDelay dirtyDelay;adv::Controls controls;adv::IncomingPerformance incoming,pads;gs::MIDIMap midi;gs::PageMIDIMap pageMIDI;gs::Scope scope;
amsynth::VirtualPresets presetStore;amsynth::PresetMenu presetMenu;char presetStatus[40]{};
epdraw::List drawing;
amsynth::UIFrame frame{controls};EPFeedback feedback{};uint16_t pixels[EP_WIDTH*EP_HEIGHT];uint8_t state[EP_STATE_MAX];
#if EP_WIDTH==320
uint16_t companionPixels[240*135];epdraw::List guideDrawing;
#endif
bool held[272]{},padHeld[16]{},padLearn=false;uint8_t padNotes[16]{};uint32_t modifiers=0,now=0,hostRate=48000;
float*block=nullptr;unsigned blockAt=256;double phase=0;float leftSample=0,rightSample=0;bool primed=false;
void discardBlock(){blockAt=256;primed=false;phase=0;}
void emit(adv::Event e){const auto& engine=engines[controls.instrument];switch(e.kind){
 case adv::Kind::Note:if(e.value>0)dirtyDelay.wake();engine.note(e.index,unsigned(e.value));break;
 case adv::Kind::Parameter:if(e.index>=28&&e.index<=35)dirtyDelay.wake();engine.parameter(e.index,e.value);break;
 case adv::Kind::Panic:dirtyDelay.panic();engine.panic();incoming.clear();pads.clear();discardBlock();break;
 case adv::Kind::Instrument:dirtyDelay.reset(adv::sampleRate);engine.init(adv::sampleRate);for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++)engine.parameter(i,controls.parameters[i]);discardBlock();break;
}}
bool key(unsigned c){return c<272&&held[c];}
adv::Input input(){adv::Input i;bool fn=modifiers&EP_FN,opt=modifiers&EP_OPT,ctrl=modifiers&EP_CTRL;
 for(unsigned n=0;n<13;n++)i.notes[n]=!fn&&!opt&&!ctrl&&key(adv::noteKeys[n]);
 i.brightness=key('9')&&!ctrl&&!fn&&!opt;i.octaveDown=key('z');i.octaveUp=key('x');i.play=key('-');i.panic=key(' ');i.diagnostics=fn&&key('8');
 auto& nav=i.navigation;const char* pageKeys="cvbnmlr";for(int p=0;p<7;p++)if(key(pageKeys[p])&&!ctrl)nav.pageKey=p;
 for(unsigned n=0;n<8;n++)if(key('1'+n))nav.numbers|=1u<<n;
 if(opt&&!fn){for(int n=0;n<4;n++)if(nav.numbers&(1u<<n)){i.chordSelect=n;break;}nav.numbers=0;}
 if(ctrl&&!fn&&!opt)nav.numbers=0;
 nav.fn=fn;nav.fine=nav.reverse=modifiers&EP_SHIFT;nav.tab=key(EP_TAB);nav.enter=key(EP_ENTER);nav.escape=key(EP_ESCAPE)||key(EP_BACKSPACE)||key('`');
 nav.left=key(EP_LEFT)||key(',');nav.right=key(EP_RIGHT)||key('/');nav.up=key(EP_UP)||key(';');nav.down=key(EP_DOWN)||key('.');return i;
}
void scan(){if(presetMenu.open)return;bool before=controls.midiKnobMode;controls.scan(input(),now,emit);if(before!=controls.midiKnobMode){midi.learning=-1;pageMIDI.learning=-1;}}
int binding(unsigned slot){int a=adv::Controls::binding(controls.nav.page,int(slot),controls.parameters[39]>=.5f);return a==17&&controls.parameters[16]<.5f?6:a;}
void set(unsigned a,float value){if(a==19)controls.scale=std::clamp(int(value),0,amsynth::Scale::count-1);else if(a==20)controls.root=std::clamp(int(value),0,11);else if(a<AMSYNTH_PARAMETER_COUNT){if(a==3)value=std::min(value,adv::sampleRate*.45f);value=std::min(value,amsynth_parameter_max(a,controls.instrument));controls.parameters[a]=value;emit({adv::Kind::Parameter,uint8_t(a),value});}}
void panic(){controls.silence(input(),emit);controls.parameters[8]=0;emit({adv::Kind::Parameter,8,0});}
amsynth::Preset currentPreset(){
 amsynth::Preset p;p.parameters=controls.parameters;p.engine=controls.instrument;p.octave=controls.octave;
 p.scale=controls.scale;p.root=controls.root;p.chord=controls.chordMode+1;p.padBase=controls.padBase;return p;
}
void applyPreset(const amsynth::Preset& p){
 panic();midi.learning=-1;pageMIDI.learning=-1;padLearn=false;
 controls.parameters=p.parameters;controls.parameters[8]=0;controls.instrument=controls.nav.instrument=p.engine;
 controls.octave=p.octave;controls.scale=p.scale;controls.root=p.root;controls.chordMode=int(p.chord)-1;controls.padBase=p.padBase;
 controls.nav.go(gs::Page::Home);controls.brightnessEditing=false;
 emit({adv::Kind::Instrument,uint8_t(p.engine),0});
}
void servicePresets(){
 auto action=presetMenu.pending;presetMenu.pending=amsynth::PresetMenu::None;
 if(action==amsynth::PresetMenu::Scan){presetStore.scan(presetMenu);return;}
 if(action==amsynth::PresetMenu::Load){amsynth::Preset p;
  if(presetStore.load(presetMenu.slot,p)){applyPreset(p);presetMenu.open=false;snprintf(presetStatus,sizeof presetStatus,"Loaded %s",amsynth::factoryPresetName(presetMenu.slot));}
  else snprintf(presetStatus,sizeof presetStatus,"Empty or invalid preset");
 }else if(action==amsynth::PresetMenu::Save){
  if(presetStore.save(presetMenu.slot,currentPreset())){presetStore.scan(presetMenu);presetMenu.open=false;snprintf(presetStatus,sizeof presetStatus,"Saved slot %02u",presetMenu.slot+1);}
  else snprintf(presetStatus,sizeof presetStatus,"Preset save failed");
 }
}
void presetInput(){
 auto i=input();amsynth::PresetKeys keys;keys.numbers=(modifiers&EP_CTRL)?0:i.navigation.numbers;
 keys.up=i.navigation.up;keys.down=i.navigation.down;keys.left=i.navigation.left;keys.right=i.navigation.right;
 keys.enter=i.navigation.enter;keys.cancel=i.navigation.escape;keys.refresh=i.navigation.tab;
 unsigned priorSlot=presetMenu.slot;presetMenu.input(keys);if(priorSlot!=presetMenu.slot)presetStatus[0]=0;servicePresets();
 if(!presetMenu.open){controls.blocked=input().notes;controls.previous=input();}
}
float sample(){if(blockAt>=256){block=engines[controls.instrument].render(256);dirtyDelay.process(block,256,controls.parameters.data());scope.push(block,256);blockAt=0;}return block[blockAt++];}
void format(unsigned a,char* out,unsigned n){float v=controls.parameters[std::min(a,unsigned(AMSYNTH_PARAMETER_COUNT-1))];unsigned index=unsigned(std::max(0.f,v)+.5f);
 if(a==19){snprintf(out,n,"%s",amsynth::Scale::name(controls.scale));return;}if(a==20){snprintf(out,n,"%s",amsynth::Scale::rootName(controls.root));return;}
 if(a==0)snprintf(out,n,"%s",controls.instrument?(const char*[]){"1:1","2:1","3:1"}[index%3]:amsynth_wave_name(index));
 else if(a==21)snprintf(out,n,"%s",amsynth_wave_name(index));
 else if(a==22)snprintf(out,n,"%s%.0f st",v>=0?"+":"",v);else if(a==23)snprintf(out,n,"%s%.1f ct",v>=0?"+":"",v);else if(a==24){if(v==0)snprintf(out,n,"OFF");else snprintf(out,n,"%.0f %%",v*100);}
 else if(a==25)snprintf(out,n,"%s%.0f %%",v>=0?"+":"",v*100);else if(a==26||a==27)snprintf(out,n,"%.0f %%",v*100);
 else if(a==38)snprintf(out,n,"%s",amsynth_lfo_targets[index%8]);else if(a==39)snprintf(out,n,"%s",v>=.5f?"TEMPO":"FREE");else if(a==40)snprintf(out,n,"%s",amsynth::DirtyDelay::division(index));
 else if(a==35&&controls.parameters[39]>=.5f)snprintf(out,n,"FREE ONLY");
 else if(a==36)snprintf(out,n,"%.0fms",v*1000);else if(a==37)snprintf(out,n,"%.0f %%",v*100);
 else if(a==28)snprintf(out,n,"%.0fms",amsynth::DirtyDelay::milliseconds(v));else if(a==31)snprintf(out,n,"%.0fHz",amsynth::DirtyDelay::hertz(v));else if(a>=29)snprintf(out,n,a==30&&v==0?"OFF":"%.0f %%",v*100);
 else if(a==1||a==2)snprintf(out,n,"%.0fms",v*1000);else if(a==3){if(v>=1000)snprintf(out,n,"%.2fkHz",v/1000);else snprintf(out,n,"%.0fHz",v);}
 else if(a==6||a==10)snprintf(out,n,"%.2fHz",v);else if(a==15||a==17)snprintf(out,n,"%s",(const char*[]){"1/1","1/2","1/4","1/8","1/8T","1/16","1/16T","1/32","1/32T"}[index%9]);
 else if(a==18)snprintf(out,n,"%s",(const char*[]){"SINE","TRI","SQUARE","SAW","S&H"}[index%5]);
 else if(a==8||a==13||a==16)snprintf(out,n,"%s",index?"ON":"OFF");else if(a==9)snprintf(out,n,"%s",(const char*[]){"UP","DOWN","UP/DOWN","RANDOM"}[index%4]);
 else if(a==12||a==14)snprintf(out,n,"%.0f",v);else snprintf(out,n,"%.0f %%",v*((a==5||a==7||a==11||a==41)?100:200));
}
}
extern "C" uint32_t ep_version(){return 2;}
extern "C" void ep_init(uint32_t rate){hostRate=rate;presetStore=amsynth::VirtualPresets{};presetMenu=amsynth::PresetMenu{};presetStatus[0]=0;controls=adv::Controls{};dirtyDelay.reset(adv::sampleRate);controls.instrument=controls.nav.instrument=INSTRUMENT;controls.nav.theme=controls.nav.savedTheme=controls.nav.themeBefore=controls.theme;incoming.clear();pads.clear();for(auto&e:midi.entries)e.store(0);midi.learning=-1;for(auto&e:pageMIDI.entries)e=0;pageMIDI.learning=-1;memset(held,0,sizeof held);memset(padHeld,0,sizeof padHeld);modifiers=now=0;padLearn=false;discardBlock();for(auto&e:engines)e.init(adv::sampleRate);for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++)engines[controls.instrument].parameter(i,controls.parameters[i]);}
extern "C" void ep_event(uint32_t type,uint32_t a,uint32_t b,uint32_t c){
 if(type==EP_PANIC){panic();return;}
 if(type==EP_MODIFIERS){modifiers=a&31;if(presetMenu.open)presetInput();else scan();return;}
 if(type==EP_KEY&&a<272){modifiers=c;bool edge=b&&!held[a];held[a]=b;
  if(edge&&(c&EP_CTRL)&&!(c&(EP_FN|EP_OPT))&&(a=='s'||a=='l')){
   panic();memset(padHeld,0,sizeof padHeld);midi.learning=-1;pageMIDI.learning=-1;padLearn=false;controls.brightnessEditing=false;
   presetStatus[0]=0;presetMenu.begin(a=='s');servicePresets();return;
  }
  if(presetMenu.open){presetInput();return;}
  if(edge&&(c&EP_CTRL)&&!(c&(EP_FN|EP_OPT))){if(a=='9'){padLearn=true;midi.learning=-1;pageMIDI.learning=-1;}else if(a>='1'&&a<='8'){unsigned slot=a-'1';int address=binding(slot);if(controls.midiKnobMode||address>=0){if(c&EP_SHIFT){if(controls.midiKnobMode)pageMIDI.clear(slot);else midi.clear(address);midi.learning=-1;pageMIDI.learning=-1;}else{padLearn=false;if(controls.midiKnobMode)pageMIDI.learning=slot;else midi.learning=address;}}}}
  if(edge&&(a==EP_ESCAPE||a==EP_BACKSPACE)){midi.learning=-1;pageMIDI.learning=-1;padLearn=false;}
  scan();return;
 }
 if(presetMenu.open&&(type==EP_ENCODER||type==EP_CONTROL||type==EP_PAD||type==EP_MIDI))return;
 if(type==EP_ENCODER&&a<8){int ticks=std::clamp(int(int32_t(b)),-127,127);controls.nav.selectedRef()=a;controls.nav.editing=true;int address=binding(a);if(address<0)return;if(address==19||address==20)set(address,(address==19?controls.scale:controls.root)+ticks);else for(int n=0;n<std::abs(ticks);n++)set(address,gs::editParameter(address,controls.parameters[address],ticks>0?.02f:-.02f,adv::sampleRate*.45f));return;}
 if(type==EP_CONTROL&&a<8){int address=binding(a);if(address>=0){float v=std::min(b,65535u)/65535.f,lo=gs::MIDIMap::scale(address,0),hi=amsynth_parameter_max(address,controls.instrument);bool logarithmic=amsynth_parameter_logarithmic(address);float value=logarithmic?lo*std::pow(hi/lo,v):lo+(hi-lo)*v;bool discrete=amsynth_parameter_discrete(address);set(address,discrete?std::round(value):value);}return;}
 if(type==EP_PAD&&a<16){if(b){if(padHeld[a]||unsigned(controls.padBase)+a>127)return;padHeld[a]=true;padNotes[a]=controls.padBase+a;}else{if(!padHeld[a])return;padHeld[a]=false;}pads.receive(a,padNotes[a],std::min(127u,b),b!=0,controls,emit);return;}
 if(type==EP_MIDI){unsigned kind=a&0xf0,ch=a&15;if((kind==0x90||kind==0x80)&&b<128&&c<128){if(padLearn&&kind==0x90&&c){controls.padBase=b;padLearn=false;return;}incoming.receive(ch,b,c,kind==0x90&&c,controls,emit);}
  else if(kind==0xb0){if(b==120||b==123){panic();return;}unsigned address=0;float value=0;if(controls.midiKnobMode){unsigned slot=0;if(pageMIDI.receive(ch,b,c,slot)){int target=controls.pageMIDIAddress(slot);if(target>=0)set(unsigned(target),gs::PageMIDIMap::scale(unsigned(target),c,controls.instrument));}}else if(midi.receive(ch,b,c,address,value))set(address,value);}
  else if(a==0xfa||a==0xfb)set(8,1);else if(a==0xfc)set(8,0);
 }
}
extern "C" float*ep_render(uint32_t frames){static float out[256];frames=std::min(frames,128u);if(!primed){leftSample=sample();rightSample=sample();primed=true;}for(unsigned i=0;i<frames;i++){float v=leftSample+(rightSample-leftSample)*float(phase);out[i]=out[frames+i]=v;phase+=double(adv::sampleRate)/hostRate;while(phase>=1){phase-=1;leftSample=rightSample;rightSample=sample();}}return out;}
extern "C" uint16_t*ep_frame(){return pixels;}
extern "C" const uint8_t*ep_draw_list(){return drawing.data.data();}
extern "C" uint32_t ep_draw_list_size(){return drawing.size();}
extern "C" EPFeedback*ep_feedback(){return &feedback;}
extern "C" const uint32_t*ep_ui_metadata(){
 static uint32_t ui[8];const auto&t=gs_themes[controls.theme];
 uint32_t values[]={t.accent,t.alternate,t.surface,t.text,t.inverse,t.background,t.chrome,
     !presetMenu.open&&controls.nav.editing?1u<<controls.nav.selected():0u};
 std::copy(std::begin(values),std::end(values),ui);return ui;
}
#if EP_WIDTH==320
extern "C" uint16_t*ep_aux_frame(){return companionPixels;}
extern "C" const uint8_t*ep_aux_draw_list(){return guideDrawing.data.data();}
extern "C" uint32_t ep_aux_draw_list_size(){return guideDrawing.size();}
#endif
extern "C" void ep_tick(uint32_t ms){now=ms;scan();frame.external=EP_WIDTH==320;frame.hardwareTelemetry=false;frame.voiceCount=engines[controls.instrument].voices();frame.arpStatus=engines[controls.instrument].arp();frame.lfoStatus=engines[controls.instrument].lfo();frame.scope.samples=scope.snapshot();frame.midiMap.learning=controls.midiKnobMode?pageMIDI.learning.load():midi.learning.load();frame.learningPadBase=padLearn;epcanvas::Canvas canvas(pixels,EP_WIDTH,EP_HEIGHT,false,false,&drawing);frame.draw(canvas);
 const auto& presetTheme=gs_themes[controls.theme];presetMenu.draw(canvas,presetTheme.accent,presetTheme.text,presetTheme.background,presetTheme.surface);
 if(presetMenu.open&&presetStatus[0]){canvas.fillRect(0,110,240,12,presetTheme.background);canvas.setTextColor(presetTheme.accent,presetTheme.background);canvas.setCursor(6,110);canvas.print(presetStatus);}
#if EP_WIDTH==320
 epcanvas::Canvas guide(companionPixels,240,135,false,true,&guideDrawing);amsynth::drawGuide(guide,gs_themes[controls.theme].accent,gs_themes[controls.theme].background);
#endif
 memset(&feedback,0,sizeof feedback);snprintf(feedback.title,32,"AMSYNTH %s",controls.instrument?"FM":"ANALOG");static const char* labels[]={"WAVE","ATTACK","RELEASE","CUTOFF","LEVEL","RES","LFO RATE","LFO DEPTH","PLAY","PATTERN","RATE","GATE","OCTAVES","LATCH","TEMPO","ARP RATE","SYNC","LFO RATE","LFO SHAPE","SCALE","ROOT","WAVE 2","TUNE 2","FINE 2","MIX 2","PW OFFSET","PWM DEPTH","FOLD","TIME","FEEDBACK","FX MIX","FX CUTOFF","FX RES","DRIVE","GRIME","WOW","DECAY","SUSTAIN","TARGET","DELAY SYNC","DIVISION","SWING"};
 for(unsigned slot=0;slot<8;slot++){auto& f=feedback.controls[slot];int address=binding(slot);f.enabled=address>=0&&!(address==35&&controls.parameters[39]>=.5f);if(address>=0){snprintf(f.label,16,"%s",labels[address]);format(address,f.value,24);float v=address==19?controls.scale:address==20?controls.root:controls.parameters[address];float lo=gs::MIDIMap::scale(address,0),hi=amsynth_parameter_max(address,controls.instrument);bool logarithmic=amsynth_parameter_logarithmic(address);f.position=std::clamp(logarithmic?std::log(v/lo)/std::log(hi/lo):(v-lo)/(hi-lo),0.f,1.f);}}
 for(unsigned i=0;i<16;i++){int note=amsynth::Scale::padNote(controls.padBase+i,controls.padBase,controls.scale,controls.root);if(controls.padBase+int(i)>127)snprintf(feedback.pads[i].label,8,"--");else snprintf(feedback.pads[i].label,8,"%s%d",amsynth::Scale::rootName((note%12+12)%12),note/12-1);auto c=gs_themes[controls.theme].accent;feedback.pads[i].color=((c>>11)*255/31)<<16|(((c>>5)&63)*255/63)<<8|(c&31)*255/31;}
 const char* pageKeys="cvbnmlr";const char* pageNames[]={"HOME","GLOBAL","OSC","LFO","ARP","DIRTY FX","ENVELOPE"};for(unsigned i=0;i<7;i++)snprintf(feedback.hints[unsigned(pageKeys[i])],12,"%s",pageNames[i]);for(unsigned i=0;i<8;i++)snprintf(feedback.hints['1'+i],12,"KNOB %u",i+1);snprintf(feedback.hints[' '],12,"PANIC");if((modifiers&EP_CTRL)&&!(modifiers&(EP_FN|EP_OPT))){snprintf(feedback.hints['s'],12,"SAVE");snprintf(feedback.hints['l'],12,"LOAD");}snprintf(feedback.hints['z'],12,"OCT-/Fn PAD");snprintf(feedback.hints['x'],12,"OCT+/Fn PAD");
}
static_assert(332+amsynth::VirtualPresets::bytes<=EP_STATE_MAX,"Preset bank exceeds portable state budget");
struct Saved{uint32_t magic;float parameters[AMSYNTH_PARAMETER_COUNT];int32_t settings[24];uint32_t map[gs::MIDIMap::count];};
extern "C" uint8_t*ep_state_buffer(){return state;}
extern "C" uint32_t ep_save(){Saved s{};s.magic=0x414d0009;std::copy(controls.parameters.begin(),controls.parameters.end(),s.parameters);int32_t values[]={int(controls.nav.page),controls.octave,controls.instrument,controls.theme,controls.scale,controls.root,controls.chordMode,controls.padBase,controls.nav.section,controls.nav.menu,controls.nav.browser};std::copy(std::begin(values),std::end(values),s.settings);for(int i=0;i<5;i++)s.settings[11+i]=controls.nav.selection[i];s.settings[16]=controls.nav.fxSelection;s.settings[17]=controls.nav.envelopeSelection;s.settings[18]=controls.midiKnobMode;
 for(unsigned i=0;i<4;i++)s.settings[19+i]=int32_t(pageMIDI.entries[i*2].load()|(pageMIDI.entries[i*2+1].load()<<16));for(unsigned i=0;i<gs::MIDIMap::count;i++)s.map[i]=midi.entries[i].load();if(presetStore.modified())s.magic=0x414d000a;memcpy(state,&s,sizeof s);
 if(presetStore.modified()){presetStore.write(state+sizeof s);return sizeof s+amsynth::VirtualPresets::bytes;}return sizeof s;}
extern "C" uint32_t ep_load(uint32_t bytes){
 if(bytes<4)return 0;uint32_t magic;memcpy(&magic,state,4);unsigned stored=magic==0x414d0003?19:magic==0x414d0004?25:magic==0x414d0005?28:magic==0x414d0006?36:magic==0x414d0007?38:magic==0x414d0008?41:(magic==0x414d0009||magic==0x414d000a)?AMSYNTH_PARAMETER_COUNT:0;
 bool hasSlots=magic==0x414d000a;
 if(!stored||bytes!=4+stored*4+24*4+gs::MIDIMap::count*4+(hasSlots?amsynth::VirtualPresets::bytes:0))return 0;
 if(hasSlots&&!amsynth::VirtualPresets::valid(state+sizeof(Saved)))return 0;
 Saved s{};std::copy(amsynth_parameter_default,amsynth_parameter_default+AMSYNTH_PARAMETER_COUNT,s.parameters);
 memcpy(s.parameters,state+4,stored*4);memcpy(s.settings,state+4+stored*4,sizeof s.settings);memcpy(s.map,state+4+stored*4+sizeof s.settings,sizeof s.map);
 for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++)if(!std::isfinite(s.parameters[i])||s.parameters[i]<gs::MIDIMap::scale(i,0)||s.parameters[i]>gs::MIDIMap::scale(i,127))return 0;
 if(s.settings[2]==1&&s.parameters[0]>2)return 0;auto*v=s.settings;
 if(v[0]<0||v[0]>6||v[1]<1||v[1]>7||v[2]<0||v[2]>1||v[3]<0||v[3]>=GS_THEME_COUNT||v[4]<0||v[4]>=amsynth::Scale::count||v[5]<0||v[5]>11||v[6]<-1||v[6]>3||v[7]<0||v[7]>127||v[8]<0||v[8]>4||v[9]<0||v[9]>5||v[10]<0||v[10]>1)return 0;
 bool hasPageMap=magic==0x414d0009||hasSlots;uint32_t pageEntries[8]{};
 if(hasPageMap){if(v[18]<0||v[18]>1)return 0;for(unsigned i=0;i<8;i++){pageEntries[i]=(uint32_t(v[19+i/2])>>((i%2)*16))&65535u;if(!gs::PageMIDIMap::valid(pageEntries[i]))return 0;}}
 for(int i=0;i<7;i++)if(v[11+i]<0||v[11+i]>7)return 0;for(auto entry:s.map)if(!gs::MIDIMap::valid(entry))return 0;
 presetMenu=amsynth::PresetMenu{};presetStore=amsynth::VirtualPresets{};if(hasSlots)presetStore.read(state+sizeof(Saved));presetStatus[0]=0;
 panic();midi.learning=-1;pageMIDI.learning=-1;controls.midiKnobMode=hasPageMap&&v[18];for(unsigned i=0;i<8;i++)pageMIDI.entries[i]=pageEntries[i];dirtyDelay.reset(adv::sampleRate);controls.nav.page=gs::Page(v[0]);controls.octave=v[1];controls.instrument=controls.nav.instrument=v[2];controls.theme=controls.nav.theme=controls.nav.savedTheme=controls.nav.themeBefore=v[3];controls.scale=v[4];controls.root=v[5];controls.chordMode=v[6];controls.padBase=v[7];controls.nav.section=v[8];controls.nav.menu=v[9];controls.nav.browser=v[10];
 for(int i=0;i<5;i++)controls.nav.selection[i]=v[11+i];controls.nav.fxSelection=v[16];controls.nav.envelopeSelection=v[17];engines[controls.instrument].init(adv::sampleRate);
 for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++)if(i!=19&&i!=20)set(i,i==8?0:s.parameters[i]);for(unsigned i=0;i<gs::MIDIMap::count;i++)midi.entries[i]=s.map[i];return 1;
}
