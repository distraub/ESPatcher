/* SPDX-License-Identifier: GPL-3.0-only
 * GlitchDrums Cardputer adapter, loaded by the unmodified ABI 2 host. */
#include "../../Device/ADV/GlitchDrums/src/device_firmware.c"
#include "../../Device/ADV/GlitchDrums/src/device_controls.h"
#include "../../Runtime/drawing.h"
static EPFeedback ep_info;static uint8_t ep_state[EP_STATE_MAX],ep_project[EP_STATE_MAX];static unsigned ep_project_size;
static float ep_audio[256];static int16_t ep_source[64];static unsigned ep_source_at=32,ep_knob=3,ep_level=800,ep_page=0;
static uint32_t ep_key_bits,ep_button_bits,ep_mapped[128],ep_pad_keys[16],ep_pad_notes[16],ep_time;static uint64_t ep_source_frames;static double ep_fraction,ep_ratio;static float ep_prev[2],ep_next[2];
int gdd_settings_load(void*data,unsigned n){if(n!=ep_project_size)return -1;memcpy(data,ep_project,n);return 0;}
int gdd_settings_save(const void*data,unsigned n){if(n>EP_STATE_MAX)return -1;memcpy(ep_project,data,n);ep_project_size=n;return 0;}
static void ep_sync(void){ep_key_bits=0;for(unsigned i=0;i<128;i++)ep_key_bits|=ep_mapped[i];for(unsigned i=0;i<16;i++)ep_key_bits|=ep_pad_keys[i];gdd_keys(ep_key_bits);gdd_buttons(ep_button_bits);gdd_tick(ep_time);}
static int ep_sequence_surface(void){unsigned v=gdd_view();return v==V_STEP||v==V_REMIX||v==V_PATTERNS||v==V_CHAIN;}
static void ep_press(unsigned button){ep_button_bits|=1u<<button;ep_sync();ep_button_bits&=~(1u<<button);ep_sync();}
/* Use original FM-1 button edges, including remembered and contextual pages. */
static void ep_screen(unsigned slot){
 static const unsigned buttons[]={BTN_HOME,BTN_GLO,BTN_EDIT,BTN_LFO,BTN_FX,BTN_SEQ};
 ep_page=slot;if(slot<6)ep_press(buttons[slot]);
 else if(slot==6){if(fx_surface())ep_press(BTN_EDIT);else gdd_page(6);}
 else if(slot==7)gdd_page(7);
}
static const char*ep_screen_name(void){
 switch(view){
 case V_HOME:case V_MIX:return mix_mode==2?"HOME SENDS":mix_mode==1?"HOME TRACK":"HOME LEVELS";
 case V_GLOBAL:return page==2?"GLOBAL MIDI":page==1?"GLOBAL SYSTEM":"GLOBAL";
 case V_VOICE:return lock_edit?"VOICE LOCKS":voice_focus?"VOICE SCOPE":"VOICE ROWS";
 case V_LFO:return lfo_display==2?"LFO ORBITS":lfo?"LFO 2":"LFO 1";
 case V_FX:return page%3==2?"FX 3":page%3==1?"FX 2":"FX 1";
 case V_PUNCH:return "PUNCH";case V_FXEDIT:return "FX EDIT";
 case V_STEP:return "SEQ";case V_REMIX:return "SLICE";case V_PATTERNS:return "PATTERNS";
 case V_CHAIN:return "CHAIN";case V_PRESETS:return "PRESETS";default:return "PROFILE";
 }
}
static void ep_turn(unsigned i,int d){static const unsigned enc[]={0,0,1,2,3,4,5,6};if(i==0){ep_level=(unsigned)gd_clamp((int)ep_level+d*12,0,1023);gdd_master(ep_level);}else if(i<8)gdd_encoder(enc[i],d);ep_sync();}
static void ep_selector(unsigned slot,unsigned*value,unsigned*maximum){
 if(slot==1){*value=view==V_CHAIN?chain_cursor:view==V_PATTERNS?pattern_cursor:fx_surface()?fx_slot:view==V_GLOBAL&&page==2?midi_map_cursor:selected;*maximum=view==V_CHAIN||view==V_PATTERNS?15:fx_surface()?26:view==V_GLOBAL&&page==2?15:7;}
 else if(slot==2){*value=view==V_CHAIN?(chain_ui.row[chain_cursor]&15):view==V_PATTERNS?pattern_cursor:view==V_REMIX?remix_ui.mode:view==V_STEP?step_selected:view==V_PRESETS?preset_type:fx_surface()?fx_slot:(view==V_HOME||view==V_MIX)?mix_bank:page;*maximum=view==V_CHAIN||view==V_PATTERNS?15:view==V_REMIX?10:view==V_STEP?15:view==V_PRESETS?2:fx_surface()?26:(view==V_HOME||view==V_MIX)?1:view==V_GLOBAL||view==V_LFO?2:sound_pages()-1;}
 else{*value=preset_slot;*maximum=preset_count()-1;}
}
static void ep_control_info(unsigned k,GDControl*c,int*value){
 if(view==V_CHAIN){static const char*names[]={"ROW","PATTERN","REPEATS","MODE"};*c=(GDControl){names[k],k==3?2:15,F_NUMBER};*value=k==0?chain_cursor:k==1?chain_ui.row[chain_cursor]&15:k==2?chain_ui.row[chain_cursor]>>4:chain_ui.mode;}
 else if(view==V_PATTERNS){*c=(GDControl){k==0?"PATTERN":"",k==0?15:0,F_NUMBER};*value=k==0?pattern_cursor:0;}
 else if(view==V_GLOBAL&&page==2){*c=(GDControl){k==0?"LEARN":k==1?"MAP":"",k==0?1:k==1?15:0,F_NUMBER};*value=k==0?midi_learn_on:k==1?midi_map_cursor:0;}
 else control_info(k,c,value);
}
uint32_t ep_version(void){return 2;}
void ep_init(uint32_t sr){ep_ratio=44100.0/sr;ep_fraction=0;ep_source_at=32;ep_source_frames=ep_time=0;ep_key_bits=ep_button_bits=0;memset(ep_mapped,0,sizeof ep_mapped);memset(ep_pad_keys,0,sizeof ep_pad_keys);memset(ep_pad_notes,0,sizeof ep_pad_notes);memset(ep_prev,0,sizeof ep_prev);memset(ep_next,0,sizeof ep_next);gdd_panic();gdd_boot();gdd_master(ep_level);ep_sync();gdd_page(0);ep_page=0;pending_save=1;gd_flush_pending_save();notice_until=0;}
void ep_event(uint32_t type,uint32_t a,uint32_t b,uint32_t c){
 if(type==EP_PANIC){gdd_panic();ep_key_bits=ep_button_bits=0;memset(ep_mapped,0,sizeof ep_mapped);memset(ep_pad_keys,0,sizeof ep_pad_keys);memset(ep_pad_notes,0,sizeof ep_pad_notes);ep_sync();return;}
 if(type==EP_ENCODER){ep_turn(a,(int32_t)b);return;}
 if(type==EP_CONTROL&&a<8){if(a==0){ep_level=b*1023/65535;gdd_master(ep_level);}else if(a>=3&&a<=6){GDControl control;int value;ep_control_info(a-3,&control,&value);edit_control(a-3,(int)(b*control.max/65535)-value);}else{unsigned current,max;ep_selector(a,&current,&max);ep_turn(a,(int)(b*max/65535)-(int)current);}ep_sync();return;}
 if(type==EP_PAD&&a<16){
  if(b){if(ep_pad_keys[a]||ep_pad_notes[a])return;
   if(ep_sequence_surface())ep_pad_keys[a]=1u<<gdd_step_keys[a];
   else{gdd_lane(a&7);ep_pad_notes[a]=61+(a>=8?12:0);gdd_midi(0x90+(a&7),ep_pad_notes[a]-1,b>127?127:b);}
  }else{ep_pad_keys[a]=0;if(ep_pad_notes[a]){gdd_midi(0x90+(a&7),ep_pad_notes[a]-1,0);ep_pad_notes[a]=0;}}
  ep_sync();return;
 }
 if(type==EP_MIDI){if((a&240)==0x90||(a&240)==0x80){if((a&15)==0&&b>=36&&b<52){unsigned pad=b-36;a=(a&240)+(pad&7);b=60+(pad>=8?12:0);}}gdd_midi(a,b,c);ep_sync();return;}
 if(type!=EP_KEY||a==0)return;
 if(a<128&&!b){uint32_t bit=ep_mapped[a];ep_mapped[a]=0;ep_key_bits&=~bit;}
 if(a=='-'||a=='='||a=='z'||a=='x'){unsigned button=a=='-'?12:a=='='?13:a=='z'?0:1;if(b)ep_button_bits|=1u<<button;else ep_button_bits&=~(1u<<button);ep_sync();return;}
 if(!b){ep_sync();return;}
 if(a>='1'&&a<='8'){unsigned slot=a-'1';if(c&EP_FN){ep_screen(slot);}else if(c&EP_OPT)gdd_lane(slot);else if((c&EP_CTRL)&&slot>=3&&slot<=6)gdd_learn(slot-3);else ep_knob=slot;ep_sync();return;}
 if((c&EP_FN)&&a=='s'){pending_save=1;gd_flush_pending_save();return;}
 if(a==' '){ep_event(EP_PANIC,0,0,0);return;}
 if(a==EP_TAB){ep_knob=(ep_knob+1)%8;return;}
 if(a==EP_ENTER){if(gdd_view()==V_REMIX||gdd_view()==V_PATTERNS||gdd_view()==V_CHAIN||(gdd_view()==V_GLOBAL&&page==2))ep_press(BTN_SEL);else gdd_confirm();ep_sync();return;}
 if(a==EP_ESCAPE||a==EP_BACKSPACE){ep_page=0;gdd_page(0);return;}
 if(a==EP_UP||a==EP_RIGHT||a==';'||a=='/'){ep_turn(ep_knob,1);return;}
 if(a==EP_DOWN||a==EP_LEFT||a=='.'||a==','){ep_turn(ep_knob,-1);return;}
 const char*nav="cvbnm";const char*p=a<128?strchr(nav,a):0;if(p){ep_screen((unsigned)(p-nav));return;}if(a=='l'){ep_page=7;gdd_page(7);return;}
 const char*keys=ep_sequence_surface()?gdd_sequence_keys:"awsedftgyhujk";p=a<128?strchr(keys,a):0;if(p){unsigned index=(unsigned)(p-keys),note=ep_sequence_surface()?gdd_step_keys[index]:7+index;ep_mapped[a]=1u<<note;ep_key_bits|=ep_mapped[a];ep_sync();}
}
static void ep_sample(float out[2]){if(ep_source_at>=32){gdd_tick(ep_time);gdd_render(ep_source,32);ep_source_at=0;ep_source_frames+=32;ep_time=(uint32_t)(ep_source_frames*1000/44100);}out[0]=ep_source[ep_source_at*2]/32768.f;out[1]=ep_source[ep_source_at*2+1]/32768.f;ep_source_at++;}
float*ep_render(uint32_t n){if(n>128)n=128;for(unsigned i=0;i<n;i++){ep_audio[i]=ep_prev[0]+(ep_next[0]-ep_prev[0])*(float)ep_fraction;ep_audio[n+i]=ep_prev[1]+(ep_next[1]-ep_prev[1])*(float)ep_fraction;ep_fraction+=ep_ratio;while(ep_fraction>=1){ep_fraction-=1;ep_prev[0]=ep_next[0];ep_prev[1]=ep_next[1];ep_sample(ep_next);}}return ep_audio;}
uint16_t*ep_frame(void){return ep_pixels;}EPFeedback*ep_feedback(void){return &ep_info;}
void ep_tick(uint32_t ms){(void)ms;GDDState s;gdd_state(&s);memset(&ep_info,0,sizeof ep_info);ep_copy(ep_info.title,32,"GLITCHDRUMS");const char*screen=ep_screen_name();snprintf(ep_info.title,32,"GLITCHDRUMS / %s",screen);
 static const char*labels[]={"LEVEL","SELECT","PAGE","CONTROL 1","CONTROL 2","CONTROL 3","CONTROL 4","PRESET"};for(unsigned i=0;i<8;i++){ep_copy(ep_info.controls[i].label,16,labels[i]);ep_info.controls[i].enabled=1;ep_info.controls[i].position=.5f;}
 for(unsigned j=0;j<3;j++){unsigned i=(unsigned[]){1,2,7}[j],value,max;ep_selector(i,&value,&max);ep_info.controls[i].position=max?(float)value/max:0;snprintf(ep_info.controls[i].value,24,"%u / %u",value+1,max+1);}
 if(view==V_REMIX){ep_copy(ep_info.controls[2].label,16,"SLICE MODE");ep_copy(ep_info.controls[2].value,24,gd_remix_names[remix_ui.mode]);}
 if(view==V_PRESETS){ep_copy(ep_info.controls[2].label,16,"PRESET TYPE");ep_copy(ep_info.controls[2].value,24,(const char*[]){"VOICE","KIT","FX"}[preset_type%3]);}
 if(view!=V_PATTERNS&&view!=V_CHAIN&&!fx_surface()&&!(view==V_GLOBAL&&page==2))ep_copy(ep_info.controls[1].value,24,gd_lane_names[selected]);
 ep_info.controls[0].position=ep_level/1023.f;snprintf(ep_info.controls[0].value,24,"%u %%",ep_level*100/1023);
 for(unsigned k=0;k<4;k++){EPControl*d=&ep_info.controls[k+3];GDControl control;int value;ep_control_info(k,&control,&value);ep_copy(d->label,16,s.labels[k]);ep_copy(d->value,24,s.values[k]);d->position=control.max?(float)value/control.max:0;
 if(view==V_CHAIN||view==V_PATTERNS){ep_copy(d->label,16,control.name);d->enabled=control.max!=0;
  if(view==V_PATTERNS&&k>0)d->value[0]=0;
  else if((view==V_PATTERNS&&k==0)||(view==V_CHAIN&&k==1))snprintf(d->value,24,"%c",'A'+value);
  else if(view==V_CHAIN&&k==3)ep_copy(d->value,24,(const char*[]){"OFF","LOOP","ONCE"}[value%3]);
  else snprintf(d->value,24,"%u",(unsigned)value+1);
  ep_copy(s.labels[k],sizeof s.labels[k],d->label);ep_copy(s.values[k],sizeof s.values[k],d->value);
 }}
 if(view==V_GLOBAL&&page==2){for(unsigned k=0;k<4;k++){EPControl*d=&ep_info.controls[k+3];ep_copy(d->label,16,k==0?"LEARN":k==1?"MAP":"");d->enabled=k<2;d->position=k==0?(float)midi_learn_on:k==1?midi_map_cursor/15.f:0;if(k==0)ep_copy(d->value,24,midi_learn_on?"ON":"OFF");else if(k==1)snprintf(d->value,24,"%u / 16",midi_map_cursor+1);else d->value[0]=0;ep_copy(s.labels[k],sizeof s.labels[k],d->label);ep_copy(s.values[k],sizeof s.values[k],d->value);}}
 if(view==V_LFO&&lfo_display==2)for(unsigned k=3;k<7;k++)ep_info.controls[k].enabled=0;
 for(unsigned i=0;i<16;i++){
  if(view==V_STEP)snprintf(ep_info.pads[i].label,8,"S%u %s",i+1,s.steps[i]?"ON":"OFF");
  else if(view==V_REMIX)snprintf(ep_info.pads[i].label,8,"ROLL %u",i+1);
  else if(view==V_PATTERNS)snprintf(ep_info.pads[i].label,8,"%c%s",'A'+i,i==active_pattern?" LIVE":"");
  else if(view==V_CHAIN)snprintf(ep_info.pads[i].label,8,"ROW %u",i+1);
  else snprintf(ep_info.pads[i].label,8,"%u %.3s",i+1,(const char*[]){"KIK","SNR","CH","OH","CLP","PRC","GLI","ANA"}[i&7]);
  ep_info.pads[i].color=view==V_STEP&&!s.steps[i]?0x304047:0x24cfcf;
 }
 const char*nav="cvbnm";for(unsigned i=0;i<5;i++)ep_copy(ep_info.hints[(unsigned)nav[i]],12,(const char*[]){"HOME","GLOBAL","VOICE","LFO","FX"}[i]);ep_copy(ep_info.hints['l'],12,"PRESETS");for(unsigned i=0;i<8;i++)snprintf(ep_info.hints['1'+i],12,"K%u",i+1);ep_copy(ep_info.hints['-'],12,"PLAY");ep_copy(ep_info.hints['='],12,"REC");ep_copy(ep_info.hints[' '],12,"PANIC");ep_copy(ep_info.hints['z'],12,"OCT -");ep_copy(ep_info.hints['x'],12,"OCT +");ep_copy(ep_info.hints[';'],12,"UP");ep_copy(ep_info.hints[','],12,"LEFT");ep_copy(ep_info.hints['.'],12,"DOWN");ep_copy(ep_info.hints['/'],12,"RIGHT");
 const char*keys=ep_sequence_surface()?gdd_sequence_keys:"awsedftgyhujk";for(unsigned i=0;keys[i];i++){if(ep_sequence_surface())snprintf(ep_info.hints[(unsigned)keys[i]],12,"%s %u",view==V_REMIX?"ROLL":view==V_PATTERNS?"PATTERN":view==V_CHAIN?"ROW":"STEP",i+1);else ep_copy(ep_info.hints[(unsigned)keys[i]],12,(const char*[]){"C","C#","D","D#","E","F","F#","G","G#","A","A#","B","C"}[i]);}
 ep_rect(0,0,240,135,0x0842);char text[48];snprintf(text,48,"%s / GLITCHDRUMS",screen);ep_text(3,3,text,0x07ff);snprintf(text,48,"%u %s %u BPM %s %s",s.lane+1,gd_lane_names[s.lane],s.bpm,s.playing?"PLAY":"STOP",s.recording?"REC":"");ep_text(3,15,text,0xffff);
 if(view==V_REMIX){snprintf(s.context,sizeof s.context,"%s %s",gd_remix_names[remix_ui.mode],remix_latch?"LATCH":"ENTER: LATCH");}
 if(view==V_PATTERNS)snprintf(s.context,sizeof s.context,"PATTERN %c CURSOR %c",'A'+active_pattern,'A'+pattern_cursor);
 if(view==V_CHAIN)snprintf(s.context,sizeof s.context,"CHAIN ROW %u",chain_cursor+1);
 if(view==V_GLOBAL&&page==2){unsigned mapping=midi_map[midi_map_cursor].cc;snprintf(s.context,sizeof s.context,"MAP %u %s",midi_map_cursor+1,mapping&128?"BOUND":"EMPTY");}
 if(view==V_LFO&&lfo_display==2){for(unsigned k=0;k<2;k++){int cx=k?155:85,radius=k?17:12;for(unsigned n=0;n<64;n++){uint32_t phase=n*67108864u;ep_rect(cx+gd_sine(phase)*radius/32768,43-gd_sine(phase+0x40000000u)*radius/32768,1,1,0x4208);}uint32_t phase=lfo_phase_monitor[selected][k];ep_rect(cx+gd_sine(phase)*radius/32768-1,43-gd_sine(phase+0x40000000u)*radius/32768-1,3,3,k?0xf81f:0x07ff);}}
 else if(s.context[0])ep_text(3,28,s.context,0x07ff);else for(unsigned i=0;i<64;i++)ep_rect(3+i*233/63,42-s.scope[i]*12/32768,1,1,0x07ff);
 for(unsigned i=0;i<16;i++)ep_rect(3+i*14,54,11,5,s.step==i&&s.playing?0xffff:s.steps[i]?0x07ff:0x2104);
 for(unsigned i=0;i<4;i++){int x=3+(i%2)*119,y=66+(i/2)*22;snprintf(text,48,"%u %.10s %.8s",i+4,s.labels[i],s.values[i]);ep_text(x,y,text,i+3==ep_knob?0x07ff:0xffff);}
 ep_text(3,112,s.notice[0]?s.notice:ep_sequence_surface()?"FN 6 NEXT PAGE  PADS EDIT":"OPT 1-8 LANE  FN 1-8 PAGE",0x07ff);snprintf(text,48,"K%u %s  FN S SAVE",ep_knob+1,labels[ep_knob]);ep_text(3,125,text,0xffff);
}
uint8_t*ep_state_buffer(void){return ep_state;}
uint32_t ep_save(void){if(ep_project_size)memcpy(ep_state,ep_project,ep_project_size);return ep_project_size;}
uint32_t ep_load(uint32_t n){if(n!=sizeof save_scratch.current)return 0;memcpy(&save_scratch.current,ep_state,n);if(pattern_save.magic!=GD16_SAVE_MAGIC||pattern_save.version!=8)return 0;memcpy(ep_project,ep_state,n);ep_project_size=n;gdd_panic();gdd_boot();gdd_transport(0);ep_sync();return 1;}
