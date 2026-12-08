// SPDX-License-Identifier: MIT
#pragma once
#include <M5GFX.h>
#include <lgfx/v1/panel/Panel_LCD.hpp>

namespace adv {
// DEVMO red 2.8-inch SPI V1.2 board, tested wiring. No touch/SD access here.
// VCC=5VOUT, GND=GND; all data and backlight control are 3.3V GPIOs.
// M5GFX's bundled panels do not include ILI9341. Use its standard LCD transport
// with the power/sleep sequence already tested on this physical panel.
class ILI9341Panel : public lgfx::Panel_LCD {
protected:
 const uint8_t* getInitCommands(uint8_t n) const override {
  static constexpr uint8_t init[]={
   0x28,0, 0xc0,1,0x23, 0xc1,1,0x10, 0xc5,2,0x3e,0x28,
   0xc7,1,0x86, 0x3a,1,0x55, 0xb1,2,0,0x18,
   0xb6,3,8,0x82,0x27, 0x11,uint8_t(CMD_INIT_DELAY),150,
   0x29,uint8_t(CMD_INIT_DELAY),20, 0xff,0xff
  };
  return n==0?init:nullptr;
 }
};
class ExternalILI9341 : public lgfx::LGFX_Device {
 lgfx::Bus_SPI bus_;
 ILI9341Panel panel_;
public:
 // UI core only, after the current strip/frame has finished.
 void suspendForSD(){waitDMA();endWrite();digitalWrite(5,HIGH);bus_.release();}
 bool resumeAfterSD(){digitalWrite(12,HIGH);return bus_.init();}
 void brightness(unsigned percent){
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(6,(percent*percent*255u+5000u)/10000u);
#endif
 }
 bool begin(lgfx::LGFX_Device& internal) {
  pinMode(6,OUTPUT);digitalWrite(6,LOW);
  pinMode(12,OUTPUT);digitalWrite(12,HIGH); // built-in SD CS, inactive
  // The two displays have different SPI pins: never reconfigure the internal bus.
  auto* internalBus=internal.panel()->getBus();
  if(!internalBus || internalBus->busType()!=lgfx::bus_type_t::bus_spi)return false;
  auto used=static_cast<lgfx::Bus_SPI*>(internalBus)->config().spi_host;
  auto b=bus_.config();b.spi_host=used==SPI2_HOST?SPI3_HOST:SPI2_HOST;
  b.pin_sclk=40;b.pin_mosi=14;b.pin_miso=-1;b.pin_dc=4;
  // Long jumper wiring corrupted both synth frames and fixed color bars at 40MHz.
  // The same panel/wiring passed at 10MHz; use the verified conservative speed.
  b.freq_write=10000000;b.freq_read=1000000;b.spi_mode=0;b.spi_3wire=false;
  bus_.config(b);panel_.setBus(&bus_);
  auto p=panel_.config();p.pin_cs=5;p.pin_rst=3;p.pin_busy=-1;
  p.panel_width=240;p.panel_height=320;p.memory_width=240;p.memory_height=320;
  p.readable=false;p.bus_shared=false;panel_.config(p);setPanel(&panel_);
  if(!init())return false;
  // Panel_LCD rotation 1 adds MX/MH, mirroring this module. Rotation 5
  // keeps landscape MV with no X reflection (MADCTL 0x28 including BGR).
  setRotation(5);fillScreen(TFT_BLACK);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  if(!ledcAttach(6,20000,8))return false;
  brightness(60);
#else
  digitalWrite(6,HIGH);
#endif
  return true;
 }
};
}
