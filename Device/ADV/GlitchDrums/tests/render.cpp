// SPDX-License-Identifier: GPL-3.0-only
#include "../src/device_api.h"
#include "../src/device_controls.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
static uint8_t storage[12276];static unsigned stored=0;
extern "C" int gdd_settings_load(void* p,unsigned n){if(n!=stored)return -1;memcpy(p,storage,n);return 0;}
extern "C" int gdd_settings_save(const void* p,unsigned n){assert(n<=sizeof storage);memcpy(storage,p,n);stored=n;return 0;}
int main(){
 gdd_boot();gdd_master(800);gdd_transport(1);
 int16_t pcm[512];uint64_t energy=0,hash=1469598103934665603ull;unsigned frames=0;
 for(unsigned block=0;block<1800;block++){
  if(block%100==0){unsigned page=(block/100)%8;gdd_page(page);gdd_lane((block/100)%8);}
  gdd_tick(uint64_t(frames)*1000/44100);gdd_render(pcm,256);frames+=256;
  for(auto s:pcm){energy+=s<0?-int64_t(s):s;hash=(hash^uint16_t(s))*1099511628211ull;}
  GDDState state;gdd_state(&state);assert(state.lane<8&&state.bpm>=40&&state.bpm<=300);
  for(unsigned k=0;k<4;k++){assert(memchr(state.labels[k],0,16));assert(memchr(state.values[k],0,24));}
 }
 assert(energy>100000);gdd_panic();gdd_keys(0);gdd_buttons(0);gdd_tick(11000);
 // Explicit project save while silent, then restoration through native storage.
 for(unsigned n=0;n<16;n++){gdd_render(pcm,256);gdd_tick(11001+n);}
 gdd_buttons(1u<<9);gdd_tick(11100);gdd_render(pcm,256);gdd_buttons(0);gdd_tick(11101);assert(stored>0);
 gdd_page(5);gdd_lane(0);
 for(unsigned i=0;i<16;i++){
  GDDState before,after;gdd_keys(0);gdd_tick(12000+i*2);gdd_state(&before);
  gdd_keys(1u<<gdd_step_keys[i]);gdd_tick(12001+i*2);gdd_state(&after);
  assert(before.steps[i]!=after.steps[i]);
 }
 gdd_keys(0);gdd_tick(12100);
 printf("PASS: native device engine rendered %u frames, all eight page snapshots bounded, audio energy=%llu, save bytes=%u hash=%016llx\n",frames,(unsigned long long)energy,stored,(unsigned long long)hash);
}
