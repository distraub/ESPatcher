#include "../src/ControlState.hpp"
#include <cassert>
#include <vector>
#include <iostream>
int main(){
    adv::Controls controls;adv::Input input;std::vector<adv::Event> events;
    auto emit=[&](adv::Event e){events.push_back(e);};
    assert(controls.parameters[4]==.4f); // 80% of the 0...0.5 synth Level range.
    input.notes[0]=true;controls.scan(input,0,emit);assert(events.size()==1&&events[0].index==60&&events[0].value==100);
    events.clear();input.notes[0]=false;input.notes[2]=true;controls.scan(input,2,emit);
    assert(events.size()==2&&events[0].index==60&&events[0].value==0&&events[1].index==62&&events[1].value==100);
    events.clear();input.octaveUp=true;controls.scan(input,4,emit);assert(controls.octave==5&&events.empty());
    events.clear();input.octaveUp=false;controls.scan(input,6,emit);assert(events.empty()); // Held pitch continues through octave change.
    input.notes[2]=false;controls.scan(input,8,emit);assert(events.size()==1&&events[0].index==62&&events[0].value==0);input.notes[2]=true;controls.scan(input,10,emit);assert(events.back().index==74);
    events.clear();input.bell=true;controls.scan(input,12,emit);assert(controls.instrument==1&&events.back().kind==adv::Kind::Instrument&&events.back().index==1);
    input.bell=false;input.panic=true;controls.scan(input,14,emit);input.panic=false;events.clear();controls.scan(input,16,emit);assert(events.empty());
    input.notes.fill(false);input.plus=true;controls.scan(input,100,emit);assert(controls.parameters[4]>.2f);
    auto before=controls.parameters[4];controls.scan(input,499,emit);assert(controls.parameters[4]==before);controls.scan(input,500,emit);assert(controls.parameters[4]>before);
    for(uint32_t t=600;t<5000;t+=100)controls.scan(input,t,emit);assert(controls.parameters[4]==.5f);
    input.plus=false;input.next=true;controls.scan(input,5001,emit);assert(controls.selected==6);
    for(int n=0;n<20;n++){input.octaveUp=true;controls.scan(input,6000+n*2,emit);input.octaveUp=false;controls.scan(input,6001+n*2,emit);}assert(controls.octave==7);
    for(int n=0;n<20;n++){input.octaveDown=true;controls.scan(input,7000+n*2,emit);input.octaveDown=false;controls.scan(input,7001+n*2,emit);}assert(controls.octave==1);
    input=adv::Input{};events.clear();input.testChord=true;controls.scan(input,8000,emit);
    assert(controls.testChord&&controls.diagnostics&&events.size()==5);
    events.clear();input.testChord=false;controls.scan(input,8001,emit);assert(events.empty());
    controls.scan(input,9000,emit);assert(events.size()==4);
    events.clear();input.panic=true;controls.scan(input,9001,emit);assert(!controls.testChord&&events.back().kind==adv::Kind::Panic);
    input=adv::Input{};controls.scan(input,9002,emit);events.clear();
    int initialTheme=controls.theme;input.themeNext=true;controls.scan(input,9003,emit);assert(controls.theme==(initialTheme+1)%GS_THEME_COUNT&&events.empty());
    input.themeNext=false;input.themePrevious=true;controls.scan(input,9004,emit);assert(controls.theme==initialTheme&&events.empty());
    {
        adv::Controls c;adv::Input in;events.clear();
        in.chordSelect=0;c.scan(in,0,emit);assert(c.chordMode==0);
        in.chordSelect=-1;c.scan(in,1,emit);events.clear();
        in.notes[0]=true;c.scan(in,2,emit);
        assert(events.size()==3&&events[0].index==60&&events[1].index==64&&events[2].index==67);
        events.clear();in.notes[4]=true;c.scan(in,3,emit);
        assert(events.size()==2); // E is already owned by C major.
        events.clear();in.notes[0]=false;c.scan(in,4,emit);
        assert(events.size()==2&&c.noteOwners[64]==1); // E major still holds E.
        events.clear();in.notes[4]=false;c.scan(in,5,emit);assert(events.size()==3);
        for(unsigned owners:c.noteOwners)assert(owners==0);
        in.chordSelect=0;c.scan(in,6,emit);assert(c.chordMode==-1);
        for(int mode=1;mode<4;mode++){
            in.chordSelect=-1;c.scan(in,10+mode*4,emit);
            in.chordSelect=mode;c.scan(in,11+mode*4,emit);assert(c.chordMode==mode);
            in.notes[0]=true;events.clear();c.scan(in,12+mode*4,emit);
            assert(events.size()==(mode==1?3:4));
            in.notes[0]=false;events.clear();c.scan(in,13+mode*4,emit);
            assert(events.size()==(mode==1?3:4));
        }
        in=adv::Input{};in.navigation.numbers=1;c.scan(in,50,emit);
        assert(c.nav.editing);in.navigation.numbers=0;c.scan(in,51,emit);
        float cutoff=c.parameters[3];in.navigation.up=true;c.scan(in,52,emit);assert(c.parameters[3]>cutoff);
        in=adv::Input{};c.scan(in,53,emit);in.navigation.fn=true;in.navigation.numbers=8;c.scan(in,54,emit);
        assert(c.nav.page==gs::Page::Arp);
    }
    std::cout<<"PASS: chord modes, overlapping chord ownership/releases, persistent knob selection, Fn screen shortcuts\n";
    std::cout<<"PASS: equal-count key swaps, note releases, octave held-note continuity/panic suppression, instrument switch, repeat timing, parameter and octave bounds, four-note stress chord, theme changes without audio events\n";
}
