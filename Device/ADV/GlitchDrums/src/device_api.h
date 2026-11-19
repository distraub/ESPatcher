/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void gdd_boot(void);
void gdd_tick(uint32_t ms);
void gdd_render(int16_t* output,unsigned frames);
void gdd_keys(uint32_t keys);
void gdd_buttons(uint32_t buttons);
void gdd_encoder(unsigned encoder,int delta);
void gdd_master(unsigned value);
void gdd_midi(unsigned status,unsigned a,unsigned b);
void gdd_panic(void);
void gdd_transport(int play);
void gdd_quality(unsigned quality);
uint32_t gdd_profile(unsigned stage);
void gdd_page(unsigned page);
void gdd_lane(unsigned lane);
void gdd_confirm(void);
void gdd_learn(unsigned knob);
unsigned gdd_view(void);
typedef struct {
 unsigned playing,recording,lane,step,bpm,page,theme;
 char labels[4][16],values[4][24];
 char notice[32],context[32];
 uint8_t steps[16];int16_t scope[64];
} GDDState;
void gdd_state(GDDState* state);
int gdd_settings_load(void* data,unsigned bytes);
int gdd_settings_save(const void* data,unsigned bytes);
#ifdef __cplusplus
}
#endif
