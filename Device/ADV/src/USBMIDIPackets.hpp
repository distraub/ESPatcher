#pragma once
#include <cstddef>
#include <cstdint>
namespace adv {
// Exclude only the two non-MIDI functions observed in the VA-UC010 dock.
// Do not reject class 0: composite MIDI devices (including BeatStep) use it.
inline bool enumerateUSBDevice(unsigned vendor,unsigned product,unsigned deviceClass){
    return !(deviceClass==0x11 || (vendor==0x0bda&&product==0x8153));
}
struct USBMIDIEndpoint {int interface=-1;unsigned endpoint=0,packetSize=0;};
inline USBMIDIEndpoint findUSBMIDIEndpoint(const uint8_t* bytes,size_t length){
    USBMIDIEndpoint found;int interface=-1;bool midi=false;
    for(size_t offset=0;offset+2<=length;){
        unsigned size=bytes[offset],type=bytes[offset+1];
        if(size<2||offset+size>length)return {};
        const auto* d=bytes+offset;
        if(type==4){
            midi=size>=9&&d[3]==0&&d[5]==1&&d[6]==3&&d[7]==0;
            interface=size>=9?d[2]:-1;
        }else if(type==5&&midi&&size>=7&&(d[2]&0x80)&&(d[3]&3)==2){
            unsigned packet=d[4]|(unsigned(d[5])<<8);
            if(packet&&packet<=64){found={interface,d[2],packet};return found;}
        }
        offset+=size;
    }
    return found;
}
template<class Sink> unsigned decodeUSBMIDI(const uint8_t* data,size_t length,Sink&& sink){
    unsigned rejected=length%4?1:0;
    for(size_t i=0;i+4<=length;i+=4){
        unsigned cin=data[i]&15,status=data[i+1],a=data[i+2],b=data[i+3];
        if((cin==8||cin==9||cin==11)&&(status>>4)==cin&&a<128&&b<128)sink(status,a,b);
        else if(cin==15&&(status==0xfa||status==0xfb||status==0xfc))sink(status,0,0);
        else if(cin==8||cin==9||cin==11)rejected++;
    }
    return rejected;
}
}
