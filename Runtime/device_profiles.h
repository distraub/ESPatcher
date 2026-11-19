/* ESPatcher device profiles. MIT. No instrument policy. */
#pragma once
#include <stdint.h>
#include <string.h>
#define EP_MAX_WIDTH 320
#define EP_MAX_HEIGHT 240
typedef struct { uint32_t width,height; const char* name; } EPDeviceProfile;
static inline EPDeviceProfile ep_device_profile(const char* target){
 if(!strcmp(target,"cardputer-adv"))return (EPDeviceProfile){240,135,"Cardputer ADV"};
 if(!strcmp(target,"sector-es1"))return (EPDeviceProfile){320,240,"Sector ES-1"};
 return (EPDeviceProfile){0,0,"Unsupported device"};
}
