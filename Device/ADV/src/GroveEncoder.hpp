#pragma once
#include "GroveSoftI2C.hpp"
#include "EncoderState.hpp"
namespace adv {
class GroveEncoder {
 GroveSoftI2C bus;EncoderState counters[8];bool keys[8]={},candidate[8]={},keyInitialized[8]={};uint32_t keySince[8]={};
 uint32_t last=0,errors=0,maxPoll=0;unsigned channel=0;bool ready=false,fineMode=false;
public:
 bool online()const{return ready;}bool fine()const{return fineMode;}uint32_t errorCount()const{return errors;}uint32_t maxPollUs()const{return maxPoll;}
 bool begin(){bus.begin();uint8_t address=0,fw=0;ready=bus.read(0xff,&address,1)&&address==0x41&&bus.read(0xfe,&fw,1);return ready;}
 template<class Turn,class Press>void poll(uint32_t ms,Turn turn,Press press){
 if(!ready||ms-last<2)return;last=ms;auto started=micros();uint8_t b[4],key=1,sw=0;unsigned i=channel;channel=(channel+1)%8;
 bool ok=bus.read(i*4,b,4)&&bus.read(0x50+i,&key,1);if(ok&&i==0){ok=bus.read(0x60,&sw,1);if(ok)fineMode=sw!=0;}
 maxPoll=std::max(maxPoll,uint32_t(micros()-started));if(!ok){errors++;ready=false;return;}
 uint32_t value=uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);int steps=counters[i].update(value);if(steps)turn(i,steps,fineMode);
 bool down=key==0;if(!keyInitialized[i]){keys[i]=candidate[i]=down;keyInitialized[i]=true;keySince[i]=ms;return;}
 if(candidate[i]!=down){candidate[i]=down;keySince[i]=ms;}if(keys[i]!=candidate[i]&&ms-keySince[i]>=20){keys[i]=candidate[i];if(keys[i])press(i);}
 }
};
}
