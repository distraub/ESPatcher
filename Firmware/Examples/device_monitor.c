/* Deliberately non-synth ABI 2 example: raw input monitor and stereo test tone. MIT. */
#include "../../Runtime/drawing.h"
#include <math.h>
#include <stdio.h>
#ifndef EP_TEST_BAD
#define EP_TEST_BAD 0
#endif
static unsigned test_fault;
static EPFeedback info;static uint8_t state[EP_STATE_MAX];static float audio[256],phase,rate,frequency=220,level;static unsigned lastType,lastA,lastB,lastC;
uint32_t ep_version(void){return 2;}
void ep_init(uint32_t sr){test_fault=0;rate=sr;phase=level=0;lastType=lastA=lastB=lastC=0;frequency=220;}
void ep_event(uint32_t t,uint32_t a,uint32_t b,uint32_t c){if(EP_TEST_BAD&&t==EP_CONTROL&&a==7)test_fault=1;lastType=t;lastA=a;lastB=b;lastC=c;if(t==EP_PANIC)level=0;if(t==EP_KEY&&a==' ')level=b?.1f:0;if(t==EP_PAD)level=b?.1f:0;if(t==EP_ENCODER&&a==0)frequency=fminf(2000,fmaxf(40,frequency+(int32_t)b*10));if(t==EP_CONTROL&&a==0)frequency=40+b*(1960.f/65535);}
float*ep_render(uint32_t n){
#if EP_TEST_BAD==1
 if(test_fault){volatile unsigned n=0;for(;;)n++;}
#elif EP_TEST_BAD==2
 if(test_fault)return (float*)(uintptr_t)0xfffffff0u;
#elif EP_TEST_BAD==3
 if(test_fault){audio[0]=NAN;return audio;}
#endif
if(n>128)n=128;for(unsigned i=0;i<n;i++){float v=sinf(phase*6.2831853f)*level;phase+=frequency/rate;if(phase>=1)phase-=1;audio[i]=v;audio[n+i]=-v;}return audio;}
void ep_tick(uint32_t ms){memset(&info,0,sizeof info);ep_copy(info.title,32,"DEVICE MONITOR");ep_copy(info.controls[0].label,16,"TEST FREQUENCY");snprintf(info.controls[0].value,24,"%.0f HZ",frequency);info.controls[0].position=(frequency-40)/1960;info.controls[0].enabled=1;ep_copy(info.hints[' '],12,"HOLD TONE");ep_rect(0,0,EP_WIDTH,EP_HEIGHT,0x1003);ep_text(8,8,"ESPATCHER DEVICE MONITOR",0xf81f);ep_text(8,28,"RAW INPUT - NO SYNTH PROFILE",0xffff);char text[40];snprintf(text,40,"EVENT %u A %u B %u C %u",lastType,lastA,lastB,lastC);ep_text(8,50,text,0x07ff);snprintf(text,40,"CLOCK %u MS",ms);ep_text(8,70,text,0xffff);ep_text(8,95,"HOLD SPACE OR PAD FOR TONE",0xffff);for(unsigned i=0;i<16;i++){snprintf(info.pads[i].label,8,"%u",i+1);info.pads[i].color=0xb433aa;}}
uint16_t*ep_frame(void){if(EP_TEST_BAD==4&&test_fault)return (uint16_t*)(uintptr_t)0xfffffff0u;return ep_pixels;}EPFeedback*ep_feedback(void){return &info;}uint8_t*ep_state_buffer(void){return state;}uint32_t ep_save(void){memcpy(state,&frequency,4);return 4;}uint32_t ep_load(uint32_t n){float f;if(n!=4)return 0;memcpy(&f,state,4);if(!isfinite(f)||f<40||f>2000)return 0;frequency=f;return 1;}
