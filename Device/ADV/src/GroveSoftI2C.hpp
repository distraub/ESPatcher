#pragma once
#include <Arduino.h>
// Dedicated software bus: hardware controllers remain on internal and EXT buses.
// Open-drain only; bounded clock-stretch wait. Single controller on Grove.
class GroveSoftI2C {
 static constexpr int SDA=2,SCL=1;
 static void pause(){delayMicroseconds(5);}
 static void sda(bool release){digitalWrite(SDA,release?HIGH:LOW);pause();}
 static void low(){digitalWrite(SCL,LOW);pause();}
 static bool high(){digitalWrite(SCL,HIGH);auto t=micros();while(!digitalRead(SCL)){if(uint32_t(micros()-t)>1000)return false;}pause();return true;}
 static bool start(){sda(true);if(!high()||!digitalRead(SDA))return false;sda(false);low();return true;}
 static bool stop(){low();sda(false);bool ok=high();sda(true);return ok;}
 static bool send(uint8_t b){for(int i=7;i>=0;i--){sda((b>>i)&1);if(!high())return false;low();}sda(true);if(!high())return false;bool ack=!digitalRead(SDA);low();return ack;}
 static bool receive(uint8_t &b,bool last){b=0;sda(true);for(int i=0;i<8;i++){if(!high())return false;b=uint8_t((b<<1)|digitalRead(SDA));low();}sda(last);if(!high())return false;low();sda(true);return true;}
 public:
 void begin(){digitalWrite(SDA,HIGH);digitalWrite(SCL,HIGH);pinMode(SDA,OUTPUT_OPEN_DRAIN);pinMode(SCL,OUTPUT_OPEN_DRAIN);}
 bool read(uint8_t reg,uint8_t *p,unsigned n){if(!p||!n||n>32)return false;bool ok=start()&&send(0x82)&&send(reg);bool ended=stop();if(!ok||!ended)return false;pause();ok=start()&&send(0x83);for(unsigned i=0;ok&&i<n;i++)ok=receive(p[i],i+1==n);ended=stop();return ok&&ended;}
};
