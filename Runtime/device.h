/* ESPatcher virtual Cardputer ABI 2. MIT. No instrument semantics. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#ifndef EP_WIDTH
#define EP_WIDTH 240
#endif
#ifndef EP_HEIGHT
#define EP_HEIGHT 135
#endif
#define EP_STATE_MAX 16384
/* ASCII lowercase physical keys; special keys below. No OS shortcut translation. */
enum { EP_KEY=1, EP_ENCODER=2, EP_PAD=3, EP_MIDI=4, EP_PANIC=5, EP_CONTROL=6, EP_MODIFIERS=7 };
enum { EP_FN=1, EP_SHIFT=2, EP_OPT=4, EP_CTRL=8, EP_ALT=16 };
enum { EP_ESCAPE=256, EP_TAB, EP_ENTER, EP_BACKSPACE, EP_LEFT, EP_RIGHT, EP_UP, EP_DOWN };
typedef struct { char label[16],value[24]; float position; uint32_t enabled; } EPControl;
typedef struct { char label[8]; uint32_t color; } EPPad;
typedef struct { EPControl controls[8]; EPPad pads[16]; char hints[128][12]; char title[32]; } EPFeedback;
/* Optional ep_ui_metadata(): pointer to 8 uint32 words: seven RGB565 colors
   (accent, alternate, surface, text, inverse, background, chrome), selected
   control bitmask (bits 0..7). Older modules omit this export. */
uint32_t ep_version(void);
void ep_init(uint32_t sample_rate);
/* key: a=code,b=down,c=modifiers; encoder: a=0..7,b=signed ticks;
   pad: a=0..15,b=velocity (0 release); MIDI: a=status,b=data1,c=data2;
   control: a=0..7,b=absolute 0..65535. Host never assigns musical meanings. */
void ep_event(uint32_t type,uint32_t a,uint32_t b,uint32_t c);
/* Noninterleaved stereo float32: left[frames],right[frames], 1..128 frames. */
float *ep_render(uint32_t frames);
/* Called from the same owner as render/events, sample-clock driven at <=30 Hz. */
void ep_tick(uint32_t milliseconds);
uint16_t *ep_frame(void);
EPFeedback *ep_feedback(void);
/* Opaque state. Host copies bytes only; module validates its version/content.
   load occurs before publication, never concurrently with render. */
uint8_t *ep_state_buffer(void);
uint32_t ep_save(void);
uint32_t ep_load(uint32_t bytes);
#ifdef __cplusplus
}
#endif
