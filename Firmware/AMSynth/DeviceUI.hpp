// AMSynth instrument-owned UI, shared by native hardware and portable guests. MIT.
#pragma once
#include "../../Device/ADV/src/ControlState.hpp"
#include "../lfo.h"
#include "DirtyDelay.hpp"
#include <cstdio>
#include <cstring>
namespace amsynth {
template<class T=uint32_t> struct UIValue { T value{}; T load()const{return value;} UIValue& operator=(T v){value=v;return *this;} };
struct UIFrame {
 const adv::Controls& controls;
 bool hardwareTelemetry=true;
 bool external=true,usbHostSelected=false,usbHostConfirm=false,learningPadBase=false;
 UIValue<> voiceCount,arpStatus,lfoStatus,renderMaxUs,lateBlocks,starvations,overflows,audioError;
 struct {UIValue<int> learning{-1};} midiMap;
 struct {UIValue<> noteOns,noteOffs,overflows;} usbMIDIMailbox;
 struct USB {
  UIValue<> rootState,lastDevice,libraryDevices,seenDevices,openAttempts,lastClass,lastError,badPackets;
  char status[40]{};
  void copyStatus(char* out)const{memcpy(out,status,sizeof status);out[39]=0;}
 } usbMIDIHost;
 struct {std::array<float,128> samples{};auto snapshot()const{return samples;}} scope;
 struct {uint32_t heap=0;uint32_t getFreeHeap()const{return heap;}} ESP;
 template<class Canvas> void draw(Canvas& lcd){
    const auto& theme=gs_themes[controls.theme];
    lcd.startWrite();lcd.fillScreen(theme.background);lcd.setTextWrap(false);lcd.setTextSize(1);lcd.setTextColor(theme.accent,theme.background);
    lcd.setCursor(5,4);static const char* pages[]={"HOME","GLOBAL","OSC","LFO","ARP","DIRTY FX","ENVELOPE"};
    lcd.printf("%s / %s",pages[int(controls.nav.page)],controls.instrument?"FM BELL":"ANALOG");
    lcd.setTextColor(theme.alternate,theme.background);lcd.setCursor(178,4);lcd.printf("%lu/4 O%d",(unsigned long)voiceCount.load(),controls.octave);
    if(controls.nav.page==gs::Page::Global){
        auto &nav=controls.nav;
        lcd.setTextColor(theme.accent,theme.background);lcd.setCursor(5,24);
        lcd.print(nav.section==0?"GLOBAL":nav.section==1?"INSTRUMENTS":nav.section==2?"THEMES / PREVIEW":nav.section==4?"GLOBAL / BRIGHTNESS":"GLOBAL / TEMPO");
        if(nav.section==4){
            lcd.setTextSize(3);lcd.setCursor(10,55);lcd.printf("%d%%",controls.brightness);
            lcd.setTextSize(1);lcd.setCursor(5,105);lcd.print("Arrows 5% / Shift 1%");lcd.setCursor(5,123);lcd.print("OK back / Esc back");
        }else if(nav.section==3){
            lcd.setCursor(5,25);lcd.print("GLOBAL / TEMPO");lcd.setTextSize(3);lcd.setCursor(10,55);lcd.printf("%.1f",controls.parameters[14]);
            lcd.setTextSize(1);lcd.print(" BPM");lcd.setCursor(5,105);lcd.print("Arrows 1 BPM / Shift 0.1");lcd.setCursor(5,123);lcd.print("OK back / Esc back");
        }else{
        int count=nav.section==2?GS_THEME_COUNT:nav.section==0?6:2;
        int selected=nav.section==0?nav.menu:nav.section==1?nav.browser:nav.theme;
        int first=std::max(0,std::min(count-4,selected-1));
        for(int i=first;i<std::min(count,first+4);i++){
            int y=nav.section==0?35+(i-first)*14:44+(i-first)*17;bool active=i==selected&&!(nav.section==0&&nav.editing&&nav.selected()>=6);
            if(active)lcd.fillRect(3,y-2,234,14,theme.surface);
            lcd.setTextColor(active?theme.accent:theme.text,active?theme.surface:theme.background);lcd.setCursor(6,y);
            const char *label=nav.section==0?(i==0?"INSTRUMENT":i==1?"THEME":i==2?"TEMPO":i==3?"BRIGHTNESS":i==5?(controls.midiKnobMode?"MIDI LEARN / PAGE KNOBS":"MIDI LEARN / PARAMETER"):controls.parameters[39]>=.5f?"DELAY SYNC / TEMPO":"DELAY SYNC / FREE"):nav.section==1?(i==0?"AMSYNTH ANALOG":"AMSYNTH FM"):gs_themes[i].name;
            lcd.printf("%c %s",active?'>':' ',label);
        }
        if(nav.section==0){
            for(int slot=6;slot<8;slot++){
                int y=96+(slot-6)*13;bool active=nav.editing&&nav.selected()==slot;
                if(active)lcd.fillRect(3,y-2,234,13,theme.surface);
                lcd.setTextColor(active?theme.accent:theme.text,active?theme.surface:theme.background);lcd.setCursor(6,y);
                if(slot==6)lcd.printf("%c7 SCALE %s",active?'>':' ',amsynth::Scale::name(controls.scale));
                else lcd.printf("%c8 ROOT %s PAD1:%d",active?'>':' ',amsynth::Scale::rootName(controls.root),controls.padBase);
            }
        }
        lcd.setCursor(4,123);lcd.setTextColor(theme.chrome,theme.background);
        lcd.print(nav.section==2?"Arrows preview OK save Esc back":"Arrows select OK open Esc home");
        }
    }else if(controls.diagnostics&&!hardwareTelemetry){
        lcd.setCursor(5,36);lcd.print("EMULATOR / HARDWARE METRICS");
        lcd.setCursor(5,56);lcd.print("CPU / USB / POWER NOT MODELLED");
        lcd.setCursor(5,76);lcd.print("Check deadlines on the device");
    }else if(controls.diagnostics&&usbHostSelected){
        unsigned port=usbMIDIHost.rootState.load(),id=usbMIDIHost.lastDevice.load();
        lcd.setCursor(5,28);lcd.printf("Link %u Enable %u Power %u",port&1,(port>>2)&1,(port>>12)&1);
        lcd.setCursor(5,42);lcd.printf("Devices %u Seen %u Try %u",usbMIDIHost.libraryDevices.load(),usbMIDIHost.seenDevices.load(),usbMIDIHost.openAttempts.load());
        lcd.setCursor(5,56);lcd.printf("Last %04X:%04X Class %02X",id>>16,id&65535,usbMIDIHost.lastClass.load());
        lcd.setCursor(5,70);lcd.printf("Err %X Bad %u Drop %lu",usbMIDIHost.lastError.load(),usbMIDIHost.badPackets.load(),(unsigned long)usbMIDIMailbox.overflows.load());
        lcd.setCursor(5,84);lcd.printf("On %lu Off %lu Qov %lu",(unsigned long)usbMIDIMailbox.noteOns.load(),(unsigned long)usbMIDIMailbox.noteOffs.load(),(unsigned long)overflows.load());
        lcd.setCursor(5,98);lcd.printf("DSP %luus Late %lu",(unsigned long)renderMaxUs.load(),(unsigned long)lateBlocks.load());
    }else if(controls.diagnostics){
        lcd.setCursor(5,40);lcd.printf("DSP max %lu / 8000 us",(unsigned long)renderMaxUs.load());
        lcd.setCursor(5,54);lcd.printf("Late %lu  Q gap %lu",(unsigned long)lateBlocks.load(),(unsigned long)starvations.load());
        lcd.setCursor(5,68);lcd.printf("Voices %lu/4  Heap %u",(unsigned long)voiceCount.load(),ESP.getFreeHeap());
        lcd.setCursor(5,82);lcd.printf("Queue overflow %lu USB bad %u",(unsigned long)overflows.load(),usbMIDIHost.badPackets.load());
        lcd.setCursor(5,98);lcd.printf("USB on:%lu off:%lu drop:%lu",(unsigned long)usbMIDIMailbox.noteOns.load(),(unsigned long)usbMIDIMailbox.noteOffs.load(),(unsigned long)usbMIDIMailbox.overflows.load());
    }else{
        if(controls.nav.page==gs::Page::LFO){
            static float history[96]{};static unsigned write=0,lastShape=99;
            unsigned shape=unsigned(controls.parameters[18]+.5f);uint32_t status=lfoStatus.load();
            float phase=(status>>16)/65536.f,raw=int16_t(status&65535)/32767.f,depth=controls.parameters[7];
            if(shape!=lastShape){for(float &v:history)v=0;write=0;lastShape=shape;}
            history[write++%96]=raw;
            lcd.setCursor(5,16);lcd.setTextColor(theme.chrome,theme.background);lcd.printf("LFO > %s",amsynth_lfo_targets[unsigned(controls.parameters[38]+.5f)%8]);
            lcd.drawFastHLine(5,43,230,theme.surface);
            float previous=43,refPrevious=43;
            const unsigned plotPoints=external?310:128;
            for(unsigned i=0;i<plotPoints;i++){
                float value=shape==4?history[(write+i*95/(plotPoints-1))%96]:gs_lfo_wave(float(i)/plotPoints,shape,0);
                float x=5.f+i*230.f/(plotPoints-1),y=43.f-value*depth*17.f,ref=43.f-value*17.f;
                if(i){float px=5.f+(i-1)*230.f/(plotPoints-1);lcd.drawLine(px,refPrevious,x,ref,theme.chrome);lcd.drawLine(px,previous,x,y,theme.accent);}
                previous=y;refPrevious=ref;
            }
            float cursor=shape==4?235.f:5.f+phase*230.f;
            lcd.drawFastVLine(cursor,25,38,theme.alternate);lcd.fillRect(cursor-1,42.f-raw*depth*17.f,3,3,theme.text);
        }else if(controls.nav.page==gs::Page::Envelope){
            lcd.setCursor(5,16);lcd.setTextColor(theme.chrome,theme.background);lcd.print("ADSR / SHAPE PREVIEW");
            float total=controls.parameters[1]+controls.parameters[36]+controls.parameters[2];
            float attackX=15+170*controls.parameters[1]/total,decayX=attackX+10+170*controls.parameters[36]/total;
            float sustainY=64-36*controls.parameters[37];
            lcd.drawFastHLine(5,64,230,theme.surface);lcd.drawLine(5,64,attackX,28,theme.accent);lcd.drawLine(attackX,28,decayX,sustainY,theme.accent);lcd.drawLine(decayX,sustainY,decayX+30,sustainY,theme.accent);lcd.drawLine(decayX+30,sustainY,235,64,theme.accent);
        }else{
        auto samples=scope.snapshot();float amplitude=.02f;
        for(float sample:samples)amplitude=std::max(amplitude,std::abs(sample));
        lcd.setTextColor(theme.chrome,theme.background);lcd.setCursor(5,15);
        if(controls.nav.page==gs::Page::Arp){
            uint32_t status=arpStatus.load();unsigned step=(status>>8)&0x7fffff;
            lcd.printf("%s %.1f BPM STEP %u",(status&0x80000000)?"PLAY":"STOP",controls.parameters[14],step);
            for(unsigned i=0;i<8;i++)lcd.fillRect(5+i*29,66,25,3,step&&((step-1)%8)==i&&(status&0x80000000)?theme.accent:theme.surface);
        }else if(controls.nav.page==gs::Page::FX){if(controls.parameters[39]>=.5f)lcd.printf("TEMPO %s / %.0fms",DirtyDelay::division(unsigned(controls.parameters[40]+.5f)),DirtyDelay::timeMilliseconds(controls.parameters.data()));else lcd.print(controls.parameters[30]==0?"DIRTY DELAY / BYPASS":"FILTER > DELAY / DIRTY");}else lcd.print("OUT / AUTO");
        lcd.drawFastHLine(5,43,230,theme.surface);
        for(int x=5;x<=235;x+=46)lcd.drawFastVLine(x,25,38,theme.surface);
        float px=5,py=43.f-samples[0]/amplitude*17.f;
        for(unsigned i=1;i<128;i++){
            float x=5.f+i*230.f/127.f,y=43.f-samples[i]/amplitude*17.f;
            lcd.drawLine(px,py,x,y,theme.accent);px=x;py=y;
        }

        }
        static const char* labels[]={"SHAPE","ATTACK","RELEASE","CUTOFF","LEVEL","RES","RATE","DEPTH","PLAY","PATTERN","RATE","GATE","OCTAVES","LATCH","TEMPO","RATE","SYNC","RATE","SHAPE","SCALE","ROOT","WAVE2","TUNE2","FINE2","MIX2","PW OFF","PWM","FOLD","TIME","FDBK","MIX","CUTOFF","RES","DRIVE","GRIME","WOW","DECAY","SUSTAIN","TARGET","DLY SYNC","DIVISION","SWING"};
        for(unsigned slot=0;slot<8;slot++){
            int address=adv::Controls::binding(controls.nav.page,int(slot),controls.parameters[39]>=.5f);
            if(address==17&&controls.parameters[16]<.5f)address=6;
            int x=int(slot%4)*60+3,y=int(slot/4)*29+75;
            if(address<0){lcd.setTextColor(theme.chrome,theme.background);lcd.setCursor(x,y);lcd.printf("%u UNUSED",slot+1);lcd.setCursor(x,y+11);lcd.print("--");continue;}
            unsigned p=unsigned(address);bool selected=int(slot)==controls.nav.selected();
            if(selected)lcd.fillRoundRect(x-2,y-2,58,26,2,theme.surface);
            lcd.setTextColor(selected?theme.accent:theme.chrome,selected?theme.surface:theme.background);
            lcd.setCursor(x,y);lcd.printf("%u %s",slot+1,p==0?(controls.instrument?"RATIO":"WAVE"):labels[p]);
            lcd.setTextColor(theme.text,selected?theme.surface:theme.background);lcd.setCursor(x,y+11);
            float value=controls.parameters[p];
            if(p==0){static const char* bell[]={"1:1","2:1","3:1"};lcd.print(controls.instrument?bell[std::clamp(int(value),0,2)]:amsynth_wave_name(unsigned(value+.5f)));}
            else if(p==21)lcd.print(amsynth_wave_name(unsigned(value+.5f)));
            else if(p==22)lcd.printf("%s%.0fst",value>=0?"+":"",value);
            else if(p==23)lcd.printf("%s%.1fct",value>=0?"+":"",value);
            else if(p==24){if(value==0)lcd.print("OFF");else lcd.printf("%.0f%%",value*100);}
            else if(p==25)lcd.printf("%s%.0f%%",value>=0?"+":"",value*100);
            else if(p==26||p==27)lcd.printf("%.0f%%",value*100);
            else if(p==38)lcd.print(amsynth_lfo_targets[unsigned(value+.5f)%8]);
            else if(p==39)lcd.print(value>=.5f?"TEMPO":"FREE");
            else if(p==40)lcd.print(DirtyDelay::division(unsigned(value+.5f)));
            else if(p==35&&controls.parameters[39]>=.5f)lcd.print("FREE ONLY");
            else if(p==36)lcd.printf("%.0fms",value*1000);
            else if(p==37)lcd.printf("%.0f%%",value*100);
            else if(p==28)lcd.printf("%.0fms",DirtyDelay::milliseconds(value));
            else if(p==31)lcd.printf("%.0fHz",DirtyDelay::hertz(value));
            else if(p>=29){if(p==30&&value==0)lcd.print("OFF");else lcd.printf("%.0f%%",value*100);}
            else if(p==1||p==2)lcd.printf("%.0fms",value*1000);
            else if(p==8)lcd.print(value>=.5f?"PLAY":"STOP");
            else if(p==9){static const char* patterns[]={"UP","DOWN","UP/DOWN","RANDOM"};lcd.print(patterns[int(value+.5f)]);}
            else if(p==12)lcd.printf("%u OCT",unsigned(value+.5f));
            else if(p==13)lcd.print(value>=.5f?"ON":"OFF");
            else if(p==16)lcd.print(value>=.5f?"SYNC":"FREE");
            else if(p==18){static const char* shapes[]={"SINE","TRI","SQUARE","SAW","S&H"};lcd.print(shapes[int(value+.5f)]);}
            else if(p==15||p==17){static const char *divisions[]={"1/1","1/2","1/4","1/8","1/8T","1/16","1/16T","1/32","1/32T"};lcd.print(divisions[int(value+.5f)]);}
            else if(p==6||p==10)lcd.printf("%.2fHz",value);
            else if(p==3){if(value>=1000)lcd.printf("%.2fkHz",value/1000);else lcd.printf("%.0fHz",value);}
            else lcd.printf("%.0f%%",value*((p==5||p==7||p==11)?100:200));
        }
    }
    if(controls.diagnostics){
    lcd.setTextColor(audioError.load()?0xf800:theme.chrome,theme.background);lcd.setCursor(5,113);
    lcd.print(audioError.load()?"AUDIO ERROR - reboot":"C V B N pages  Fn8 info");lcd.setCursor(5,125);if(controls.chordMode>=0){static const char* chords[]={"MAJ","MIN","7","m7"};lcd.printf("Chord %s  Opt1-4",chords[controls.chordMode]);}
    else lcd.print("Z/X octave  Opt1-4 chord");
    }
    if(usbHostSelected){
        lcd.fillRect(0,15,240,10,theme.background);lcd.setCursor(5,16);lcd.setTextColor(theme.accent,theme.background);char status[40];usbMIDIHost.copyStatus(status);lcd.print(status);
    }
    if(usbHostConfirm){
        lcd.fillRect(0,15,240,119,theme.background);lcd.setTextColor(theme.accent,theme.background);lcd.setCursor(6,26);
#if CONFIG_USB_HOST_HUBS_SUPPORTED
        lcd.print("USB MIDI / HUB SUPPORT");
#else
        lcd.print("DIRECT USB MIDI");
#endif
        if(usbHostSelected){
            lcd.setTextColor(theme.text,theme.background);lcd.setCursor(6,46);lcd.print("Save log and leave USB MIDI?");
            lcd.setCursor(6,70);lcd.print("Enter: save and reboot");
            lcd.setCursor(6,94);lcd.print("Esc / Del: keep playing");
        }else{
        lcd.setTextColor(theme.text,theme.background);lcd.setCursor(6,46);lcd.print("Disconnect Mac USB first");
        lcd.setCursor(6,62);lcd.print("Connect powered controller");lcd.setCursor(6,86);lcd.print("Enter: start host mode");
        lcd.setCursor(6,102);lcd.print("Esc: keep Mac bridge");lcd.setCursor(6,118);lcd.print("Reboot returns to Mac mode");
        }
    }else if(learningPadBase){
        lcd.fillRect(0,40,240,34,theme.surface);lcd.setTextColor(theme.accent,theme.surface);lcd.setCursor(6,44);
        lcd.print("LEARN PAD START");lcd.setCursor(6,59);lcd.print("Hit pad 1 / Esc cancel");
    }else if(midiMap.learning.load()>=0){
        lcd.fillRect(0,40,240,34,theme.surface);lcd.setTextColor(theme.accent,theme.surface);lcd.setCursor(6,44);
        static const char* names[]={"WAVE","ATTACK","RELEASE","CUTOFF","LEVEL","RESONANCE","LFO RATE","LFO DEPTH","PLAY","ARP PATTERN","ARP RATE","ARP GATE","ARP OCTAVES","ARP LATCH","TEMPO","ARP DIVISION","LFO SYNC","LFO DIVISION","LFO SHAPE","SCALE","ROOT","WAVE 2","TUNE 2","FINE 2","MIX 2","PULSE WIDTH","PWM DEPTH","WAVEFOLD","DELAY TIME","FEEDBACK","FX MIX","FX CUTOFF","FX RES","DRIVE","GRIME","WOW","DECAY","SUSTAIN","TARGET","DLY SYNC","DIVISION","SWING"};
        if(controls.midiKnobMode)lcd.printf("LEARN KNOB %d / PAGE",midiMap.learning.load()+1);else lcd.printf("LEARN %s",names[midiMap.learning.load()]);lcd.setCursor(6,59);lcd.print("Turn CC knob / Esc cancel");
    }else if(midiMap.learning.load()==-2){lcd.setCursor(5,60);lcd.print("MIDI mapping table full");}
    if(audioError.load()){lcd.fillRect(0,65,240,10,0xf800);lcd.setCursor(5,66);lcd.setTextColor(0xffff,0xf800);lcd.print("AUDIO ERROR - reboot");}
    lcd.endWrite();
 }
};
}
