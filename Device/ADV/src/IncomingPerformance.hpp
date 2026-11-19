#pragma once
#include "../../../Firmware/AMSynthScales.hpp"
#include <array>
namespace adv {
// Snapshot generated pitches per input channel/note. Never recalculate note-off
// from current scale/chord settings, and share ownership with physical keys.
struct IncomingPerformance {
    struct Held {std::array<unsigned char,4> notes{};unsigned char count=0;};
    std::array<Held,16*128> held{};
    void clear(){for(auto& key:held)key.count=0;}
    template<class Controls,class Sink> void receive(unsigned channel,unsigned note,unsigned velocity,bool down,Controls& controls,Sink&& emit){
        if(channel>15||note>127)return;
        auto& key=held[channel*128+note];
        if(!down||velocity==0){for(unsigned i=0;i<key.count;i++)controls.release(key.notes[i],emit);key.count=0;return;}
        if(key.count)return;
        int root=amsynth::Scale::padNote(int(note),controls.padBase,controls.scale,controls.root);
        static constexpr int intervals[4][4]={{0,4,7,-1},{0,3,7,-1},{0,4,7,10},{0,3,7,10}};
        for(int voice=0;voice<(controls.chordMode<0?1:4);voice++){
            int interval=controls.chordMode<0?0:intervals[controls.chordMode][voice];
            int pitch=root+interval;if(interval<0||pitch<0||pitch>127)continue;
            key.notes[key.count++]=unsigned(pitch);controls.press(pitch,emit,velocity);
        }
    }
};
}
