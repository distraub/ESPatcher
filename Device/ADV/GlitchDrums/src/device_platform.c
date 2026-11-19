/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../../../Instruments/GlitchDrums/port/names.h"
#include "fm1.h"
#include "output.h"
#include "device_api.h"
#include "../../../../Instruments/GlitchDrums/port/profile.h"
#include <string.h>
#include <stdio.h>
static uint32_t time_ms,held_keys,held_buttons,previous_keys,previous_buttons;
static uint32_t pressed_keys,released_keys,pressed_buttons,released_buttons;
static int32_t turns[ENC_COUNT];static unsigned master=800;
static GDOutput output_state={65536};static int32_t pcm[512];
static uint32_t midi[128],midi_write,midi_read_index;
static void fmt_int(char* out,int32_t v){snprintf(out,12,"%ld",(long)v);}
#include "sound_helpers.c"
uint32_t millis(void){return time_ms;}
uint32_t micros(void){return time_ms*1000u;}
uint32_t keys(void){return held_keys;}
int key_held(int k){return k>=0&&k<27?((held_keys>>k)&1):0;}
int key_pressed(int k){return k>=0&&k<27?((pressed_keys>>k)&1):0;}
int key_released(int k){return k>=0&&k<27?((released_keys>>k)&1):0;}
uint32_t buttons(void){return held_buttons;}
int button_held(int b){return b>=0&&b<BTN_COUNT?((held_buttons>>b)&1):0;}
int button_pressed(int b){return b>=0&&b<BTN_COUNT?((pressed_buttons>>b)&1):0;}
int button_released(int b){return b>=0&&b<BTN_COUNT?((released_buttons>>b)&1):0;}
int32_t encoder(int e){if((unsigned)e>=ENC_COUNT)return 0;int v=turns[e];turns[e]=0;return v;}
uint32_t master_knob(void){return master;}
void led_key(int k,int on){(void)k;(void)on;}
void led_button(int b,int on){(void)b;(void)on;}
void led_backlight(int level){(void)level;}
// The original 240x240 editor is replaced by the compact native snapshot UI.
void rect(int x,int y,int w,int h,uint16_t c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void clear(uint16_t c){(void)c;}
void pixel(int x,int y,uint16_t c){(void)x;(void)y;(void)c;}
void frame(int x,int y,int w,int h,uint16_t c){rect(x,y,w,h,c);}
void line(int a,int b,int c,int d,uint16_t e){(void)a;(void)b;(void)c;(void)d;(void)e;}
int text_width(const char* s,int font){return strlen(s)*(font?16:8);}
int text_height(int font){return font?32:16;}
int text(int x,int y,const char* s,uint16_t color,int font){(void)y;(void)color;return x+text_width(s,font);}
int settings_load(void* p,uint32_t n){return gdd_settings_load(p,n);}
int settings_save(const void* p,uint32_t n){return gdd_settings_save(p,n);}
int midi_read(uint8_t* status,uint8_t* a,uint8_t* b){
 if(midi_read_index==midi_write)return 0;uint32_t m=midi[midi_read_index++&127];
 *status=m;*a=m>>8;*b=m>>16;return MIDI_USB;
}
void midi_send(uint8_t s,uint8_t a,uint8_t b){(void)s;(void)a;(void)b;}
void midi_frame(uint32_t at){(void)at;}
void print(const char* text){(void)text;}
void println(const char* text){(void)text;}
void gdd_boot(void){gdfw_setup();gdd_quality(2);}
void gdd_keys(uint32_t keys){held_keys=keys;}
void gdd_buttons(uint32_t buttons){held_buttons=buttons;}
void gdd_encoder(unsigned e,int delta){if(e<ENC_COUNT)turns[e]+=delta;}
void gdd_master(unsigned v){master=v>1023?1023:v;}
void gdd_midi(unsigned s,unsigned a,unsigned b){
 if(midi_write-midi_read_index>=128){gdd_panic();midi_read_index=midi_write;return;}
 midi[midi_write++&127]=s|((a&127)<<8)|((b&127)<<16);
}
void gdd_tick(uint32_t ms){
 time_ms=ms;pressed_keys=held_keys&~previous_keys;released_keys=previous_keys&~held_keys;
 pressed_buttons=held_buttons&~previous_buttons;released_buttons=previous_buttons&~held_buttons;
 previous_keys=held_keys;previous_buttons=held_buttons;gdfw_loop();
}
void gdd_render(int16_t* out,unsigned frames){
 if(frames>256)return;
#if GD_PORT_PROFILE
 gdp_profile_begin();uint32_t started=gdp_clock_us();
#endif
 memset(pcm,0,frames*2*sizeof(int32_t));audio(pcm,frames);
#if GD_PORT_PROFILE
 gdp_profile_end(gdp_clock_us()-started);
#endif
 uint32_t gain=(master*master)>>8;
 for(unsigned i=0;i<frames;i++){
  gd_output_frame(&output_state,&pcm[2*i],&pcm[2*i+1],gain);
  out[2*i]=pcm[2*i];out[2*i+1]=pcm[2*i+1];
 }
}

uint32_t gdd_profile(unsigned stage){
#if GD_PORT_PROFILE
 return stage<13?gdp_peaks[stage]:0;
#else
 (void)stage;return 0;
#endif
}
