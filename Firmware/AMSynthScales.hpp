#pragma once
#include <algorithm>
namespace amsynth {
// Instrument-owned pitch mapping; the loader does not impose scales on drums.
struct Scale {
    static constexpr int count=9;
    static const char* name(int scale){static const char* names[]={"CHROMATIC","MAJOR","MINOR","DORIAN","MIXOLYDIAN","MAJ PENT","MIN PENT","BLUES","HARM MIN"};return names[std::clamp(scale,0,count-1)];}
    static const char* rootName(int root){static const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};return names[std::clamp(root,0,11)];}
    static bool contains(int note,int scale,int root){
        static constexpr unsigned masks[]={0xfff,0xab5,0x5ad,0x6ad,0x6b5,0x295,0x4a9,0x4e9,0x9ad};
        int pitch=((note-root)%12+12)%12;return masks[std::clamp(scale,0,count-1)]&(1u<<pitch);
    }
    static int quantize(int note,int scale,int root){
        note=std::clamp(note,0,127);
        for(int distance=0;distance<12;distance++){
            if(note-distance>=0&&contains(note-distance,scale,root))return note-distance;
            if(note+distance<=127&&contains(note+distance,scale,root))return note+distance;
        }
        return note;
    }
    static int padNote(int input,int base,int scale,int root){
        if(scale==0)return input;
        // Each successive controller note is a scale degree, anchored at pad 1.
        return (base/12)*12+degree(input-base,scale,root);
    }
    static int degree(int index,int scale,int root){
        int note=root;if(index<0){while(index){if(contains(--note,scale,root))index++;}}
        else while(index){if(contains(++note,scale,root))index--;}
        return note;
    }
};
}
