#pragma once
#include <cstdint>
namespace adv {
// Mac bridge framing: F5, status, data1, data2, low-seven-bit XOR.
// F5 is not emitted as a supported MIDI status. Corrupt/partial frames resync.
struct SerialMIDI {
    unsigned position=0;uint8_t bytes[4]{};uint32_t lastByte=0;
    template<class Sink> void feed(uint8_t byte,uint32_t now,Sink&& sink){
        if(position&&uint32_t(now-lastByte)>100)position=0;
        lastByte=now;
        if(byte==0xf5){position=1;return;}
        if(!position)return;
        bytes[position-1]=byte;
        if(++position<5)return;
        position=0;
        if(bytes[0]<0x80||bytes[1]>127||bytes[2]>127||bytes[3]>127)return;
        if(((bytes[0]^bytes[1]^bytes[2])&127)!=bytes[3])return;
        unsigned type=bytes[0]&0xf0;
        if(type==0x80||type==0x90||type==0xb0||bytes[0]==0xf8||bytes[0]==0xfa||bytes[0]==0xfb||bytes[0]==0xfc)sink(bytes[0],bytes[1],bytes[2]);
    }
};
}
