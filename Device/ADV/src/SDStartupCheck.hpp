// SPDX-License-Identifier: MIT
#pragma once
#include <SPI.h>
#include <SD.h>
#include <M5GFX.h>

namespace adv {
// Startup-only diagnostic. The external LCD later owns these SPI signal pins.
// No formatting, file creation, or writes; this is not persistent SD support.
static bool sdStartupMounted=false,sdStartupRoot=false;
static uint64_t sdStartupCardMiB=0;
static void reportSDStartup(){
 Serial.printf("SD startup: mounted=%u root_read=%u card_MiB=%llu (probe released before display)\n",
  unsigned(sdStartupMounted),unsigned(sdStartupRoot),
  (unsigned long long)sdStartupCardMiB);
}
static void checkSDAtStartup(lgfx::LGFX_Device& internal){
 auto* bus=internal.panel()->getBus();
 if(!bus||bus->busType()!=lgfx::bus_type_t::bus_spi)return;
 auto used=static_cast<lgfx::Bus_SPI*>(bus)->config().spi_host;
 // Arduino S3 FSPI=SPI2, HSPI=SPI3. Keep the internal LCD's bus intact.
 SPIClass cardSPI(used==SPI2_HOST?HSPI:FSPI);
 pinMode(5,OUTPUT);digitalWrite(5,HIGH); // external display deselected
 pinMode(12,OUTPUT);digitalWrite(12,HIGH);
 cardSPI.begin(40,39,14,12);
 // Explicitly disable format-on-mount-failure. Start conservatively at 4 MHz.
 sdStartupMounted=SD.begin(12,cardSPI,4000000,"/sd",1,false);
 if(sdStartupMounted){
  sdStartupCardMiB=SD.cardSize()/(1024ULL*1024);
  // SD.totalBytes() also scans the FAT for free clusters: omit that
  // unbounded startup work. Raw card capacity needs only the card metadata.
  File root=SD.open("/",FILE_READ);
  sdStartupRoot=root&&root.isDirectory();
  if(root)root.close();
 }
 SD.end();cardSPI.end();
 pinMode(12,OUTPUT);digitalWrite(12,HIGH);
 reportSDStartup();
}
}
