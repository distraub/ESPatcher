#pragma once
#include <array>
#include "Themes.h"
#include "../../../Firmware/AMSynthScales.hpp"
#include "../../../Core/Navigation.hpp"
#include <algorithm>
#include <cstdint>

namespace adv {
constexpr unsigned sampleRate=32000, blockFrames=256;
constexpr char noteKeys[]="awsedftgyhujk";
enum class Kind:uint8_t { Note, Parameter, Panic, Instrument };
struct Event { Kind kind; uint8_t index; float value; };
struct Input {
    gs::NavInput navigation{};
    std::array<bool,13> notes{};
    bool play=false,brightness=false;
    int chordSelect=-1;
    bool octaveDown=false,octaveUp=false,analog=false,bell=false;
    bool themeNext=false,themePrevious=false;
    bool next=false,minus=false,plus=false,panic=false,diagnostics=false,testChord=false;
};
struct Controls {
    gs::Navigation nav;
    int octave=4,instrument=0,selected=4,theme=GS_DEFAULT_THEME;
    bool diagnostics=false,testChord=false,brightnessEditing=false,midiKnobMode=false;
    int brightness=60;uint32_t brightnessRepeat=0;
    int chordMode=-1;
    int scale=0,root=0,padBase=36;
    static int binding(gs::Page page,int slot,bool synced=false){static const int oscillator[8]={0,21,22,23,24,25,26,27};return page==gs::Page::LFO&&slot==4?38:page==gs::Page::FX&&slot==0&&synced?40:page==gs::Page::OSC&&slot>=0&&slot<8?oscillator[slot]:page==gs::Page::Global&&slot>=6?19+slot-6:gs::Navigation::binding(page,slot);}
    int pageMIDIAddress(unsigned slot)const{
        if(slot>=8||(nav.page==gs::Page::Global&&slot<6)||(nav.page==gs::Page::FX&&slot==7&&parameters[39]>=.5f))return -1;
        int address=binding(nav.page,int(slot),parameters[39]>=.5f);
        return address==17&&parameters[16]<.5f?6:address;
    }
    std::array<std::array<int,3>,13> chordMidi{};
    std::array<unsigned,128> noteOwners{};
    std::array<float,AMSYNTH_PARAMETER_COUNT> parameters{};
    std::array<int,13> midi{};
    std::array<bool,13> blocked{};
    Input previous{};
    uint32_t repeatAt=0,nextTestChord=0;
    Controls(){std::copy(amsynth_parameter_default,amsynth_parameter_default+AMSYNTH_PARAMETER_COUNT,parameters.begin());nav.dualOscillator=true;midi.fill(-1);for(auto& notes:chordMidi)notes.fill(-1);}
    template<class Sink> void press(int note,Sink&& emit,unsigned velocity=100){if(noteOwners[note]++==0)emit(Event{Kind::Note,uint8_t(note),float(velocity)});}
    template<class Sink> void release(int note,Sink&& emit){if(noteOwners[note]&&--noteOwners[note]==0)emit(Event{Kind::Note,uint8_t(note),0});}
    template<class Sink> void silence(const Input& input,Sink&& emit){
        emit(Event{Kind::Panic,0,0});midi.fill(-1);for(auto& notes:chordMidi)notes.fill(-1);noteOwners.fill(0);blocked=input.notes;testChord=false;
    }
    template<class Sink> void scan(const Input& input,uint32_t ms,Sink&& emit){
        for(unsigned i=0;i<13;i++){
            if(!input.notes[i]){
                blocked[i]=false;
                if(midi[i]>=0){release(midi[i],emit);midi[i]=-1;}
                for(int& note:chordMidi[i])if(note>=0){release(note,emit);note=-1;}
            }
        }
        bool reset=false;
        if(input.chordSelect>=0&&input.chordSelect!=previous.chordSelect){
            chordMode=chordMode==input.chordSelect?-1:input.chordSelect;
            silence(input,emit);reset=true;
        }
        if(input.play&&!previous.play){parameters[8]=parameters[8]>=.5f?0:1;emit(Event{Kind::Parameter,8,parameters[8]});}
        nav.delaySynced=parameters[39]>=.5f;
        auto navigation=input.navigation;
        if(nav.page==gs::Page::Global&&input.brightness&&!previous.brightness){nav.section=nav.section==4?0:4;nav.editing=false;}
        brightnessEditing=nav.page==gs::Page::Global&&nav.section==4;
        if(navigation.pageKey>=0||navigation.numbers||navigation.tab||navigation.escape)brightnessEditing=false;
        if(brightnessEditing){
            bool up=navigation.up||navigation.right,down=navigation.down||navigation.left;
            bool wasUp=previous.navigation.up||previous.navigation.right,wasDown=previous.navigation.down||previous.navigation.left;
            bool edge=(up&&!wasUp)||(down&&!wasDown);
            if((up||down)&&(edge||int32_t(ms-brightnessRepeat)>=0)){
                brightness=std::clamp(brightness+(up?1:-1)*(navigation.fine?1:5),10,100);brightnessRepeat=ms+(edge?400:100);
            }
            navigation.up=navigation.down=navigation.left=navigation.right=false;
        }
        int previousTheme=nav.theme;auto previousPage=nav.page;nav.scan(navigation,ms);
        if(nav.midiKnobToggle)midiKnobMode=!midiKnobMode;
        if(nav.delaySyncToggle){parameters[39]=parameters[39]>=.5f?0:1;nav.delaySynced=parameters[39]>=.5f;emit(Event{Kind::Parameter,39,parameters[39]});}
        if(!input.navigation.fn&&(input.navigation.numbers&~previous.navigation.numbers))nav.editing=true;
        brightnessEditing=nav.page==gs::Page::Global&&nav.section==4;
        if(nav.page!=previousPage)diagnostics=false;
        if(nav.theme!=previousTheme)theme=nav.theme;
        if(nav.editAddress>=0){
            unsigned address=unsigned(nav.editAddress);
            if(nav.page==gs::Page::Global&&nav.selected()>=6){
                int& value=nav.selected()==6?scale:root;
                value=std::clamp(value+(nav.delta>0?1:-1),0,nav.selected()==6?amsynth::Scale::count-1:11);
                nav.editAddress=-1;
            }else{
            if(address==17&&parameters[16]<.5f)address=6;
            parameters[address]=std::min(gs::editParameter(address,parameters[address],nav.delta,sampleRate*.45f),amsynth_parameter_max(address,instrument));
            selected=int(address);emit(Event{Kind::Parameter,uint8_t(address),parameters[address]});
            }
        }
        if(nav.loadInstrument>=0){
            instrument=nav.loadInstrument;silence(input,emit);emit(Event{Kind::Instrument,uint8_t(instrument),0});reset=true;
        }
        if(input.panic&&!previous.panic){silence(input,emit);reset=true;}
        if((input.analog&&!previous.analog)||(input.bell&&!previous.bell)){
            instrument=input.bell?1:0;silence(input,emit);emit(Event{Kind::Instrument,uint8_t(instrument),0});reset=true;
        }
        if((input.octaveDown&&!previous.octaveDown)||(input.octaveUp&&!previous.octaveUp)){
            if(input.navigation.fn)padBase=std::clamp(padBase+(input.octaveUp?12:-12),0,127);
            else octave=std::clamp(octave+(input.octaveUp?1:-1),1,7);
        }
        if(input.next&&!previous.next)selected=selected==3?5:selected==5?0:selected==2?4:selected==4?6:selected==6?7:selected==7?3:selected+1;
        if(input.themeNext&&!previous.themeNext)theme=(theme+1)%GS_THEME_COUNT;
        if(input.themePrevious&&!previous.themePrevious)theme=(theme+GS_THEME_COUNT-1)%GS_THEME_COUNT;
        if(input.diagnostics&&!previous.diagnostics){diagnostics=!diagnostics;if(diagnostics)nav.go(gs::Page::Home);}
        bool edge=(input.minus&&!previous.minus)||(input.plus&&!previous.plus);
        bool repeat=(input.minus||input.plus)&&int32_t(ms-repeatAt)>=0;
        if(edge||repeat){
            int direction=input.plus?1:-1;
            const float* lo=amsynth_parameter_low;const float* hi=amsynth_parameter_high;
            auto& v=parameters[selected];
            if(selected==0)v+=direction;
            else if(selected==4||selected==5||selected==7)v+=direction*.025f;
            else v*=direction>0?1.2f:1.f/1.2f;
            v=std::clamp(v,lo[selected],amsynth_parameter_max(selected,instrument));emit(Event{Kind::Parameter,uint8_t(selected),v});
            repeatAt=ms+(edge?400:100);
        }
        if(input.testChord&&!previous.testChord){
            bool enable=!testChord;silence(input,emit);testChord=enable;diagnostics=true;reset=true;
            nextTestChord=ms;
        }
        if(testChord&&int32_t(ms-nextTestChord)>=0){
            for(int interval:{0,4,7,11})emit(Event{Kind::Note,uint8_t(12*(octave+1)+interval),100});
            nextTestChord=ms+1000;
        }
        if(!reset&&!testChord)for(unsigned i=0;i<13;i++)if(input.notes[i]&&!blocked[i]&&midi[i]<0){
            midi[i]=12*(octave+1)+int(i);press(midi[i],emit);
            if(chordMode>=0){
                static constexpr int intervals[4][3]={{4,7,-1},{3,7,-1},{4,7,10},{3,7,10}};
                for(int voice=0;voice<3;voice++)if(intervals[chordMode][voice]>=0){
                    int note=midi[i]+intervals[chordMode][voice];
                    if(note<128){chordMidi[i][voice]=note;press(note,emit);}
                }
            }
        }
        if(instrument&&parameters[0]>2){parameters[0]=2;emit(Event{Kind::Parameter,0,2});}
        previous=input;
    }
};
}
