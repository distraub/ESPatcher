#include "../src/USBMIDIPackets.hpp"
#include "../src/USBPendingDevices.hpp"
#include <cassert>
#include <vector>
#include <iostream>
int main(){
 assert(!adv::enumerateUSBDevice(0x0bda,0x8153,0)); // Observed dock Ethernet.
 assert(!adv::enumerateUSBDevice(0x2109,0x8888,0x11)); // Billboard AV function.
 assert(adv::enumerateUSBDevice(0x1c75,0x0206,0)); // Composite BeatStep retained.
 assert(adv::enumerateUSBDevice(0x1234,0x5678,9)); // Hubs retained.
 assert(adv::enumerateUSBDevice(0x1234,0x5678,1)); // Audio/MIDI retained.
 assert(adv::enumerateUSBDevice(0x0bda,0x1234,0)); // No vendor-wide block.
 adv::USBPendingDevices pending;pending.add(3);pending.add(1);pending.add(2);pending.add(2);pending.add(0);pending.add(128);
 assert(pending.take()==1&&pending.take()==2&&pending.take()==3&&pending.take()==0);
 pending.add(2);assert(pending.take()==2); // Reconnect can be enumerated again.
 std::vector<uint8_t> descriptor={9,2,34,0,1,1,0,0x80,50,9,4,2,0,1,1,3,0,0,7,0x24,1,0,1,7,0,9,5,0x81,2,64,0,0,0,0};
 auto endpoint=adv::findUSBMIDIEndpoint(descriptor.data(),descriptor.size());assert(endpoint.interface==2&&endpoint.endpoint==0x81&&endpoint.packetSize==64);
 for(size_t n=0;n<descriptor.size();n++)assert(adv::findUSBMIDIEndpoint(descriptor.data(),n).interface==-1);
 auto invalid=descriptor;invalid[15]=2;assert(adv::findUSBMIDIEndpoint(invalid.data(),invalid.size()).interface==-1);
 invalid=descriptor;invalid[0]=0;assert(adv::findUSBMIDIEndpoint(invalid.data(),invalid.size()).interface==-1);
 invalid=descriptor;invalid[29]=0;invalid[30]=2;assert(adv::findUSBMIDIEndpoint(invalid.data(),invalid.size()).interface==-1);
 unsigned events=0;auto sink=[&](unsigned s,unsigned a,unsigned b){if(events==0)assert(s==0x90&&a==60&&b==100);if(events==1)assert(s==0xb1&&a==74&&b==90);if(events==2)assert(s==0xfc);events++;};
 uint8_t packets[]={9,0x90,60,100,0x1b,0xb1,74,90,15,0xfc,0,0,0,0,0,0,8,0x90,60,0,9,0x90,128,0,9,0x90};
 auto rejected=adv::decodeUSBMIDI(packets,sizeof(packets),sink);assert(events==3&&rejected==3);
 std::cout<<"PASS: USB MIDI interface selection, descriptor bounds/malformed input, bulk IN size, cable/channel packet decoding, incomplete/invalid packet rejection\n";
}
