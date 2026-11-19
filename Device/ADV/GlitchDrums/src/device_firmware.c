/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../../../Instruments/GlitchDrums/port/names.h"
#include <string.h>
#include <stdio.h>
#include "device_api.h"
#include "main.c"
void gdd_state(GDDState* s){
 memset(s,0,sizeof(*s));s->playing=playing;s->recording=recording;
 s->lane=selected;s->step=playhead&15;s->bpm=ui.bpm;s->page=view;s->theme=ui.theme;
 for(unsigned k=0;k<4;k++){
  GDControl c;int value;control_info(k,&c,&value);
  strncpy(s->labels[k],c.name,sizeof(s->labels[k])-1);format_value(s->values[k],c,value);
 }
 if(notice_until)strncpy(s->notice,notice,sizeof(s->notice)-1);
 if(fx_surface())strncpy(s->context,gd_punch_names[fx_selected],sizeof(s->context)-1);
 if(view==V_PRESETS){
  if(preset_slot<factory_count())snprintf(s->context,sizeof(s->context),"%s / %s",preset_type==0?"VOICE":preset_type==1?"KIT":"FX",preset_type==0?gd_factory_voice_names[selected][preset_slot]:preset_type==1?gd_factory_kit_names[preset_slot]:gd_factory_scene_names[preset_slot]);
  else snprintf(s->context,sizeof(s->context),"USER %u",preset_slot-factory_count()+1);
 }
 if(view==V_GLOBAL&&page%2)snprintf(s->values[0],24,"%s",(ui.reserved&3)==2?"ECO 1X":(ui.reserved&3)==1?"HIGH 4X":"BAL 2X");
 memcpy(s->steps,ui.track[selected].step,16);
 for(unsigned i=0;i<64;i++)s->scope[i]=scope_monitor[(scope_write-128+i*2)&127];
}
void gdd_page(unsigned n){
 static const unsigned views[]={V_HOME,V_GLOBAL,V_VOICE,V_LFO,V_FX,V_STEP,V_PUNCH,V_PRESETS};
 if(n<8){view=views[n];need_full=1;}
}
void gdd_lane(unsigned n){if(n<8){selected=n;display_lane=n;mix_bank=n/4;need_full=1;}}
void gdd_panic(void){
 playing=0;recording=0;audio_running=0;gd_clear(&engine,sizeof engine);q_read=q_write;
 gd_clear(&effects,sizeof effects);gd_clear(&punch,sizeof punch);gd_clear(&punch_gate,sizeof punch_gate);
 gd_clear(gd_delay,sizeof gd_delay);gd_clear(gd_roll,sizeof gd_roll);gd_clear(gd_punch_tape,sizeof gd_punch_tape);
 for(unsigned l=0;l<8;l++)engine.delay_send[l]=delay_send[l];
 punch_latched=punch_request=0;
 memset(held_note,0,sizeof held_note);memset(held_lane,0,sizeof held_lane);
}

void gdd_transport(int play){set_play(play!=0);}

void gdd_quality(unsigned q){if(q<3){unsigned voices=(ui.reserved>>2)&3u;if(!voices)voices=4;if(voices>GD_DEVICE_SYNTH_VOICES)voices=GD_DEVICE_SYNTH_VOICES;ui.reserved=((voices==4?0:voices)<<2)|q;live.reserved=ui.reserved;}}

void gdd_confirm(void){if(view==V_PRESETS)load_preset();else if(fx_surface()){punch_latched^=1u<<fx_selected;need_header=need_controls=1;message(punch_latched&(1u<<fx_selected)?"FX ON - ENTER TO RELEASE":"FX OFF");}}
unsigned gdd_view(void){return view;}
void gdd_learn(unsigned k){if(k<4){midi_learn_on=1;midi_pick_knob(k);message("LEARN: TURN MIDI KNOB");}}
