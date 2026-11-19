#pragma once
#include <Arduino.h>
#include <esp_attr.h>
#include <esp_log.h>
#include <Preferences.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
namespace adv::usbtrace {
// Capture stays in RTC memory. An explicit save-and-reboot writes one NVS snapshot.
// No logging, allocation, locks or storage calls run in the audio render task.
struct Storage { uint32_t magic, written; char bytes[4096]; };
static RTC_NOINIT_ATTR Storage saved;
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static bool capturing=false;
static vprintf_like_t previous=nullptr;
static bool exportStarted=false,exportFinished=false;
static uint32_t exportCursor=0,exportEnd=0;
inline bool valid(){return saved.magic==0x55534232;}
inline void append(const char* bytes,size_t count){
    portENTER_CRITICAL(&mux);
    for(size_t i=0;i<count;i++)saved.bytes[(saved.written++)%sizeof(saved.bytes)]=bytes[i];
    portEXIT_CRITICAL(&mux);
}
inline int sdkPrint(const char* format,va_list args){
    if(!capturing)return previous?previous(format,args):0;
    char text[256];int n=vsnprintf(text,sizeof(text),format,args);
    if(n>0)append(text,std::min(size_t(n),sizeof(text)-1));return n;
}
inline void log(const char* format,...){
    if(!capturing)return;
    char text[256];int prefix=snprintf(text,sizeof(text),"[%lu] ",(unsigned long)millis());
    va_list args;va_start(args,format);int n=vsnprintf(text+prefix,sizeof(text)-prefix,format,args);va_end(args);
    if(n>=0)append(text,std::min(size_t(prefix+n),sizeof(text)-1));
}
inline void start(){
    saved.magic=0;saved.written=0;saved.magic=0x55534232;capturing=true;
    previous=esp_log_set_vprintf(sdkPrint);
    esp_log_level_set("USB HOST",ESP_LOG_DEBUG);esp_log_level_set("HCD DWC",ESP_LOG_DEBUG);
    esp_log_level_set("USBH",ESP_LOG_DEBUG);esp_log_level_set("HUB",ESP_LOG_DEBUG);
    log("capture start SDK %s; ring=4096 bytes\n",ESP.getSdkVersion());
}
// UI-side transition only. Copy under the capture lock, write flash outside it.
// A saved snapshot survives a physical power cycle if serial PHY recovery fails.
inline bool persist(){
    static Storage snapshot;
    portENTER_CRITICAL(&mux);memcpy(&snapshot,&saved,sizeof(snapshot));portEXIT_CRITICAL(&mux);
    if(snapshot.magic!=0x55534232||!snapshot.written)return false;
    Preferences prefs;if(!prefs.begin("usb-trace",false))return false;
    bool ok=prefs.putBytes("last",&snapshot,sizeof(snapshot))==sizeof(snapshot);
    prefs.end();return ok;
}
inline bool restore(){
    if(valid()&&saved.written)return true;
    Preferences prefs;if(!prefs.begin("usb-trace",true))return false;
    bool ok=prefs.getBytesLength("last")==sizeof(saved)&&prefs.getBytes("last",&saved,sizeof(saved))==sizeof(saved);
    prefs.end();
    if(!ok||!valid()){saved.magic=0;saved.written=0;return false;}
    return saved.written!=0;
}
// Mac-mode maintenance only; binary MIDI frame/status bytes reset this matcher.
// Removes only this trace key, preserving MIDI mappings and other settings.
inline bool clear(){
    if(capturing)return false;
    Preferences prefs;if(!prefs.begin("usb-trace",false))return false;
    bool ok=!prefs.isKey("last")||prefs.remove("last");prefs.end();
    if(!ok)return false;
    memset(&saved,0,sizeof(saved));exportStarted=false;exportFinished=true;
    exportCursor=exportEnd=0;return true;
}
inline void maintenanceByte(uint8_t byte){
    static constexpr char command[]="ESPATCHER CLEAR USB TRACE\n";
    static unsigned matched=0;
    if(capturing)return;
    if(byte==uint8_t(command[matched]))matched++;
    else matched=byte==uint8_t(command[0])?1:0;
    if(matched==sizeof(command)-1){
        matched=0;Serial.println(clear()?"USB trace cleared":"USB trace clear FAILED");
    }
}
inline void requestExport(){exportStarted=exportFinished=false;exportCursor=exportEnd=0;}
// Called only in Mac mode, when no USB-host writer exists. Stream in bounded chunks.
inline void exportToMac(){
    if(exportFinished||!Serial||!valid()||!saved.written)return;
    if(!exportStarted){
        exportEnd=saved.written;exportCursor=exportEnd>sizeof(saved.bytes)?exportEnd-sizeof(saved.bytes):0;
        Serial.printf("\n--- USB TRACE BEGIN (bytes=%lu, overwritten=%lu) ---\n",(unsigned long)exportEnd,(unsigned long)exportCursor);
        exportStarted=true;
    }
    char chunk[128];size_t n=std::min(size_t(exportEnd-exportCursor),sizeof(chunk));
    n=std::min(n,size_t(std::max(0,Serial.availableForWrite())));
    for(size_t i=0;i<n;i++)chunk[i]=saved.bytes[(exportCursor+i)%sizeof(saved.bytes)];
    if(n)exportCursor+=Serial.write(reinterpret_cast<const uint8_t*>(chunk),n);
    if(exportCursor==exportEnd){Serial.println("\n--- USB TRACE END ---");exportFinished=true;}
}
}
