#include "../src/SerialMIDI.hpp"
#include "../../../Core/MIDIMap.hpp"
#include <cassert>
#include <iostream>
int main(){
 adv::SerialMIDI parser;int messages=0;auto receive=[&](unsigned s,unsigned a,unsigned b){assert(s==0x90&&a==60&&b==100);messages++;};
 auto packet=[&](unsigned time){for(unsigned c:{0xf5u,0x90u,60u,100u,(0x90u^60u^100u)&127u})parser.feed(c,time,receive);};
 parser.feed(55,0,receive);packet(1);assert(messages==1);
 for(unsigned c:{0xf5u,0x90u,60u,100u,0u})parser.feed(c,2,receive);assert(messages==1);
 parser.feed(0xf5,3,receive);parser.feed(0x90,4,receive);parser.feed(60,200,receive);packet(201);assert(messages==2);
 parser.feed(0xf5,202,receive);parser.feed(0x90,202,receive);packet(203);assert(messages==3);
 gs::MIDIMap map;unsigned address=99;float value=-1;
 map.learning.store(3);assert(!map.receive(0,64,127,address,value)&&map.learning.load()==3);
 assert(!map.receive(0,74,100,address,value));assert(map.learning.load()==-1&&map.mapping(3));
 assert(map.receive(0,74,0,address,value)&&address==3&&value==80);
 assert(map.receive(0,74,127,address,value)&&value>15999);
 assert(!map.receive(1,74,100,address,value));
 map.learning.store(5);assert(!map.receive(0,74,70,address,value));assert(!map.mapping(3)&&map.mapping(5));
 map.clear(5);assert(!map.mapping(5));
 std::cout<<"PASS: serial framing, checksum, timeout/resync, MIDI learn capture without movement, channel matching, range endpoints and relearn conflicts\n";
}
