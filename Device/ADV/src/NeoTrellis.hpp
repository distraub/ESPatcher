#pragma once
#include <M5Unified.h>
namespace adv {
// Optional 0x2E NeoTrellis on EXT SDA13/SCL15. Never touched by the DSP task.
// A failed session stays offline until reboot, avoiding surprise retriggers.
class NeoTrellis {
 m5::I2C_Class bus;
 uint16_t held=0;
 uint32_t lastPoll=0,retries=0;
 uint8_t failedModule=0,failedRegister=0;
 bool ready=false;
 static constexpr uint8_t address=0x2e;
 bool write(uint8_t module,uint8_t reg,const uint8_t* payload=nullptr,unsigned n=0){
  if(n>5)return false;uint8_t data[7]={module,reg};
  for(unsigned i=0;i<n;i++)data[i+2]=payload[i];
  // Register writes are idempotent here. Always finish a failed transaction,
  // then give seesaw time to become ready before the next bounded attempt.
  for(unsigned attempt=0;attempt<3;attempt++){
   bool started=bus.start(address,false,100000);
   bool ok=started&&bus.write(data,n+2);bool stopped=bus.stop();
   delayMicroseconds(500);
   if(ok&&stopped)return true;
   retries++;delay(2);
  }
  failedModule=module;failedRegister=reg;return false;
 }
 bool read(uint8_t module,uint8_t reg,uint8_t* out,unsigned n,unsigned wait=500){
  if(!write(module,reg))return false;delayMicroseconds(wait);
  if(!bus.start(address,true,100000)){bus.stop();return false;}
  bool ok=bus.read(out,n,true);bool stopped=bus.stop();
  if(!ok||!stopped){failedModule=module;failedRegister=reg;}
  return ok&&stopped;
 }
 bool pixel(unsigned pad,bool down){
  const uint8_t data[]={0,uint8_t(pad*3),uint8_t(down?8:0),0,uint8_t(down?0:2)};
  return write(0x0e,4,data,5);
 }
public:
 bool online()const{return ready;}
 uint16_t heldMask()const{return held;}
 uint32_t retryCount()const{return retries;}
 bool begin(){
  // Bind at runtime: M5's reference members are not safe static initializers.
  const auto port=M5.In_I2C.getPort()==I2C_NUM_0?I2C_NUM_1:I2C_NUM_0;
  if(M5.Ex_I2C.isEnabled())M5.Ex_I2C.release();
  if(!bus.begin(port,13,15))return false;
  uint8_t id=0;if(!read(0,1,&id,1)||id!=0x55)return false;
  uint8_t reset=255;if(!write(0,0x7f,&reset,1))return false;delay(500);
  if(!read(0,1,&id,1)||id!=0x55)return false;
  uint8_t opts[4];if(!read(0,3,opts,4))return false;
  uint32_t flags=(uint32_t(opts[0])<<24)|(uint32_t(opts[1])<<16)|(uint32_t(opts[2])<<8)|opts[3];
  if(!(flags&(1u<<14))||!(flags&(1u<<16)))return false;
  uint8_t pin=3,speed=1,length[]={0,48};
  if(!write(14,1,&pin,1)||!write(14,2,&speed,1)||!write(14,3,length,2))return false;
  for(unsigned pad=0;pad<16;pad++)for(unsigned edge=2;edge<=3;edge++){
   const uint8_t event[]={uint8_t((pad/4)*8+pad%4),uint8_t(1u|(1u<<(edge+1)))};
   if(!write(16,1,event,2))return false;
  }
  uint8_t enable=1;if(!write(16,2,&enable,1))return false;
  for(unsigned pad=0;pad<16;pad++)if(!pixel(pad,false))return false;
  ready=write(14,5);return ready;
 }
 template<class Sink,class Failure> void poll(uint32_t ms,Sink&& event,Failure&& failure){
  if(!ready||ms-lastPoll<10)return;lastPoll=ms;
  uint8_t count=0;bool ok=false;
  // COUNT is safe to reread. FIFO is destructive: never retry a partial FIFO
  // read, since missing a release could leave a note stuck.
  for(unsigned attempt=0;attempt<3;attempt++){
   if(read(16,4,&count,1)){ok=true;break;}
   retries++;delay(2);
  }
  uint8_t events[16];unsigned take=count<16?count:16;
  if(ok&&take)ok=read(16,16,events,take,1000);
  bool changed=false;
  if(ok)for(unsigned i=0;i<take;i++){
   unsigned raw=events[i]>>2,edge=events[i]&3,row=raw/8,col=raw%8;
   if(row>=4||col>=4||(edge!=2&&edge!=3))continue;
   unsigned pad=row*4+col;bool down=edge==3;uint16_t bit=uint16_t(1u<<pad);
   if(bool(held&bit)==down)continue;
   if(down)held|=bit;else held&=~bit;
   event(pad,down);changed=true;
   if(!pixel(pad,down)){ok=false;break;}
  }
  if(ok&&changed)ok=write(14,5);
  if(!ok){ready=false;failure();if(Serial)Serial.printf("NeoTrellis I2C failure module=%02X reg=%02X retries=%lu\n",failedModule,failedRegister,(unsigned long)retries);}
 }
};
}
