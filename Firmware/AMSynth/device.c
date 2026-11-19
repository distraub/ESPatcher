/* Legacy ABI 2 reference guest; not used by active builds. MIT.
 * Active hardware/emulator parity implementation: device_native.cpp. */
#include "../instrument.c"
#include "../../Runtime/drawing.h"
#include <stdio.h>
#include "themes.h"
static EPFeedback deviceFeedback;
static float stereo[256];static uint8_t saved[EP_STATE_MAX];
static unsigned page,selected,octave,transpose,scale,root,chord,theme;
static int learning;static uint32_t ccmap[19];
static uint8_t generated[2192][4],refs[128],held[128];
static const char*names[19]={"WAVEFORM","ATTACK","RELEASE","CUTOFF","VOLUME","RESONANCE","LFO RATE","LFO DEPTH","PLAY","ARP MODE","OLD RATE","GATE","OCTAVES","LATCH","TEMPO","ARP RATE","LFO SYNC","LFO RATE","LFO SHAPE"};
static const float low[19]={0,.005f,.01f,80,0,0,.05f,0,0,0,.25f,.05f,1,0,40,0,0,0,0};
static const float high[19]={2,2,3,16000,.5f,1,20,1,1,3,20,1,4,1,300,8,1,8,4};
static const int bindings[5][8]={{3,5,0,1,2,4,17,7},{14,-2,-1,-1,-1,-1,-3,-4},{0,1,2,3,5,4,-1,-1},{18,17,7,16,-1,-1,-1,-1},{9,15,11,12,13,8,-1,-1}};
static const char*pages[]={"HOME","GLOBAL","OSC","LFO","ARP"};
static const char*divisions[]={"1/1","1/2","1/4","1/8","1/8T","1/16","1/16T","1/32","1/32T"};
static const char*scales[]={"CHROMATIC","MAJOR","MINOR","DORIAN","PENTATONIC"};
static const char*notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static int binding(unsigned i){int a=bindings[page][i];return a==17&&parameters[16]<.5f?6:a;}
static int discrete(int a){return a==0||a==8||a==9||a==12||a==13||a==15||a>=16;}
static float normalized(int a){if(a<0)return 0;return (a==1||a==2||a==3||a==6||a==10)?logf(parameters[a]/low[a])/logf(high[a]/low[a]):(parameters[a]-low[a])/(high[a]-low[a]);}
static void setcontrol(unsigned slot,float v){if(slot>7)return;v=clamp(v,0,1);int a=binding(slot);if(a==-2){theme=(unsigned)roundf(v*(GS_THEME_COUNT-1));return;}if(a==-3){scale=(unsigned)roundf(v*4);return;}if(a==-4){root=(unsigned)roundf(v*11);return;}if(a<0)return;float value=(a==1||a==2||a==3||a==6||a==10)?low[a]*powf(high[a]/low[a],v):low[a]+v*(high[a]-low[a]);gs_parameter(a,discrete(a)?roundf(value):value);}
static int pitch(unsigned degree){static const unsigned offsets[4][7]={{0,2,4,5,7,9,11},{0,2,3,5,7,8,10},{0,2,3,5,7,9,10},{0,2,4,7,9,0,0}};unsigned count=scale==4?5:7;return 12*(int)octave+(int)transpose+(int)root+(scale?12*(degree/count)+offsets[scale-1][degree%count]:degree);}
static void release(unsigned source){if(source>=2192)return;for(unsigned i=0;i<4;i++){unsigned n=generated[source][i];if(n){n--;if(refs[n]&&!--refs[n])gs_note(n,0);generated[source][i]=0;}}}
static void play(unsigned source,int note,unsigned velocity){if(source>=2192)return;release(source);if(!velocity)return;static const int intervals[4][4]={{0,4,7,-1},{0,3,7,-1},{0,4,7,10},{0,3,7,10}};for(unsigned i=0;i<(chord?4:1);i++){int interval=chord?intervals[chord-1][i]:0;if(interval<0)continue;int n=note+interval;if(n<0||n>127)continue;generated[source][i]=n+1;if(!refs[n]++)gs_note(n,velocity);}}
uint32_t ep_version(void){return 2;}
void ep_init(uint32_t sample_rate){gs_init(sample_rate);static const float defaults[19]={1,.015f,.25f,5000,.4f,0,1,0,0,0,4,.5f,1,0,120,3,1,1,1};for(unsigned i=0;i<19;i++)gs_parameter(i,defaults[i]);page=selected=transpose=scale=root=chord=0;theme=GS_DEFAULT_THEME;octave=4;learning=-1;memset(ccmap,0,sizeof ccmap);memset(generated,0,sizeof generated);memset(refs,0,sizeof refs);memset(held,0,sizeof held);}
void ep_event(uint32_t type,uint32_t a,uint32_t b,uint32_t c){
 if(type==EP_PANIC){gs_parameter(8,0);gs_panic();memset(generated,0,sizeof generated);memset(refs,0,sizeof refs);memset(held,0,sizeof held);return;}
 if(type==EP_CONTROL){setcontrol(a,b/65535.f);return;}
 if(type==EP_ENCODER&&a<8){int address=binding(a),d=(int32_t)b;selected=a;if(address==-2)theme=(theme+GS_THEME_COUNT+(d>0?1:GS_THEME_COUNT-1))%GS_THEME_COUNT;else if(address==-3)scale=(scale+5+(d>0?1:4))%5;else if(address==-4)root=(root+12+(d>0?1:11))%12;else if(address>=0){if(discrete(address))gs_parameter(address,parameters[address]+(d>0?1:-1));else setcontrol(a,normalized(address)+d*.015f);}return;}
 if(type==EP_PAD&&a<16){play(128+a,pitch(a),b>127?127:b);return;}
 if(type==EP_MIDI){unsigned status=a&240,ch=a&15;if(status==0x90||status==0x80){unsigned velocity=status==0x80?0:c;/* Pad controller: consecutive notes are consecutive scale degrees. */int n=scale?pitch(b>=36?b-36:b):(int)b;play(144+ch*128+(b&127),n,velocity);}
  else if(status==0xb0){if(b==120||b==123){ep_event(EP_PANIC,0,0,0);return;}uint32_t code=1+(ch<<7)+b;if(learning>=0){ccmap[learning]=code;learning=-1;}for(unsigned i=0;i<19;i++)if(ccmap[i]==code){float v=c/127.f,value=(i==1||i==2||i==3||i==6||i==10)?low[i]*powf(high[i]/low[i],v):low[i]+v*(high[i]-low[i]);gs_parameter(i,discrete(i)?roundf(value):value);}}
  else if(a==0xfa||a==0xfb)gs_parameter(8,1);else if(a==0xfc)gs_parameter(8,0);return;}
 if(type!=EP_KEY||a==0)return;
 if(a<128&&!b){held[a]=0;release(a);return;}if(!b)return;
 if(a<128){if(held[a])return;held[a]=1;}
 if(a>='1'&&a<='8'){unsigned slot=a-'1';if(c&EP_FN){if(slot<5)page=slot;}else if(c&EP_CTRL)learning=binding(slot)>=0?binding(slot):-1;else if((c&EP_OPT)&&slot<4)chord=chord==slot+1?0:slot+1;else selected=slot;return;}
 if(a==EP_ESCAPE||a==EP_BACKSPACE){learning=-1;page=0;return;}
 if(a==EP_TAB){selected=(selected+1)%8;return;}
 if(a==EP_UP||a==EP_RIGHT||a==';'||a=='/'){ep_event(EP_ENCODER,selected,1,0);return;}
 if(a==EP_DOWN||a==EP_LEFT||a=='.'||a==','){ep_event(EP_ENCODER,selected,(uint32_t)-1,0);return;}
 if(a==' '){ep_event(EP_PANIC,0,0,0);return;}
 if(a=='-'){gs_parameter(8,parameters[8]<.5f);return;}
 if(a=='z'||a=='x'){int d=a=='x'?1:-1;if(c&EP_FN)transpose=(unsigned)(int32_t)clamp((int32_t)transpose+d,-48,48);else octave=(unsigned)clamp((int)octave+d,0,8);return;}
 const char*nav="cvbnm";const char*p=a<128?strchr(nav,a):0;if(p){page=(unsigned)(p-nav);return;}
 const char*keys="awsedftgyhujk";p=a<128?strchr(keys,a):0;if(p){unsigned degree=(unsigned)(p-keys);play(a,scale?pitch(degree):12*(int)octave+(int)transpose+degree,100);}
}
float*ep_render(uint32_t frames){if(frames>128)frames=128;float*s=gs_render(frames);for(unsigned i=0;i<frames;i++)stereo[i]=stereo[frames+i]=s[i];return stereo;}
uint16_t*ep_frame(void){return ep_pixels;}
EPFeedback*ep_feedback(void){return &deviceFeedback;}
static void format(int a,char*out,unsigned n){unsigned v=a>=0?(unsigned)roundf(parameters[a]):0;
 if(a==0)snprintf(out,n,"%s",INSTRUMENT?(const char*[]){"1:1","1:2","1:3"}[v%3]:(const char*[]){"SINE","SAW","SQUARE"}[v%3]);
 else if(a==1||a==2)snprintf(out,n,"%.0f MS",parameters[a]*1000);
 else if(a==3||a==6)snprintf(out,n,"%.1f HZ",parameters[a]);
 else if(a==15||a==17)snprintf(out,n,"%s",divisions[v%9]);
 else if(a==18)snprintf(out,n,"%s",(const char*[]){"SINE","TRIANGLE","SQUARE","SAW","RANDOM"}[v%5]);
 else if(a==8||a==13||a==16)snprintf(out,n,"%s",v?"ON":"OFF");
 else if(a==9)snprintf(out,n,"%s",(const char*[]){"UP","DOWN","UP-DOWN","RANDOM"}[v%4]);
 else if(a==14||a==12)snprintf(out,n,"%u",v);
 else if(a>=0)snprintf(out,n,"%.0f %%",parameters[a]*(a==4?200:100));else out[0]=0;
}
void ep_tick(uint32_t ms){(void)ms;memset(&deviceFeedback,0,sizeof deviceFeedback);snprintf(deviceFeedback.title,sizeof deviceFeedback.title,"AMSYNTH %s",INSTRUMENT?"FM":"ANALOG");
 for(unsigned i=0;i<8;i++){EPControl*k=&deviceFeedback.controls[i];int a=binding(i);k->enabled=a!=-1;if(a>=0){ep_copy(k->label,16,names[a]);format(a,k->value,24);k->position=normalized(a);}else if(a==-2){ep_copy(k->label,16,"THEME");ep_copy(k->value,24,gs_themes[theme].name);k->position=theme/(float)(GS_THEME_COUNT-1);}else if(a==-3){ep_copy(k->label,16,"SCALE");ep_copy(k->value,24,scales[scale]);k->position=scale/4.f;}else if(a==-4){ep_copy(k->label,16,"ROOT");ep_copy(k->value,24,notes[root]);k->position=root/11.f;}}
 for(unsigned i=0;i<16;i++){int n=pitch(i);snprintf(deviceFeedback.pads[i].label,8,"%s%d",notes[(n%12+12)%12],n/12-1);deviceFeedback.pads[i].color=0x18bfbf;}
 const char*nav="cvbnm";for(unsigned i=0;i<5;i++)ep_copy(deviceFeedback.hints[(unsigned)nav[i]],12,pages[i]);for(unsigned i=0;i<8;i++)snprintf(deviceFeedback.hints['1'+i],12,"KNOB %u",i+1);
 ep_copy(deviceFeedback.hints['z'],12,"OCT -");ep_copy(deviceFeedback.hints['x'],12,"OCT +");ep_copy(deviceFeedback.hints['-'],12,"PLAY");ep_copy(deviceFeedback.hints[' '],12,"PANIC");ep_copy(deviceFeedback.hints[';'],12,"UP");ep_copy(deviceFeedback.hints[','],12,"LEFT");ep_copy(deviceFeedback.hints['.'],12,"DOWN");ep_copy(deviceFeedback.hints['/'],12,"RIGHT");
 const char*keys="awsedftgyhujk";for(unsigned i=0;i<13;i++)ep_copy(deviceFeedback.hints[(unsigned)keys[i]],12,notes[i%12]);
 uint16_t bg=gs_themes[theme].background,fg=gs_themes[theme].text,accent=gs_themes[theme].accent;ep_rect(0,0,240,135,bg);ep_text(4,3,pages[page],accent);ep_text(65,3,deviceFeedback.title,fg);
 char line[40];snprintf(line,40,"OCT %u %u/4 %s %s",octave,gs_active_voices(),parameters[8]>.5f?"PLAY":"STOP",chord?"CHORD":"");ep_text(4,15,line,fg);
 if(learning>=0){snprintf(line,40,"LEARN %s",names[learning]);ep_text(4,30,line,accent);}
 else if(page==1){snprintf(line,40,"%s / %s",notes[root],scales[scale]);ep_text(4,35,line,accent);}
 else if(page==3){uint32_t status=gs_lfo_status();unsigned phase=status>>16;for(int x=0;x<232;x++){float p=x/231.f,y=gs_lfo_wave(p,(unsigned)parameters[18],lfo.held);ep_rect(4+x,43-(int)(y*12),1,1,accent);}ep_rect(4+phase*231/65536,29,1,28,fg);}
 else {float peak=.02f;for(unsigned i=0;i<128;i++)peak=fmaxf(peak,fabsf(stereo[i]));for(unsigned i=0;i<128;i++)ep_rect(4+i*231/127,43-(int)(stereo[i]/peak*13),1,1,accent);}
 for(unsigned i=0;i<8;i++){int x=4+(i%4)*60,y=67+(i/4)*27;char label[12];snprintf(label,12,"%u %.7s",i+1,deviceFeedback.controls[i].label);if(i==selected)ep_rect(x-1,y-2,59,25,0x2104);ep_text(x,y,label,accent);ep_text(x,y+11,deviceFeedback.controls[i].value,fg);}
 ep_text(4,125,"C V B N M PAGES  OPT 1-4 CHORD",fg);
}
uint8_t*ep_state_buffer(void){return saved;}
uint32_t ep_save(void){uint32_t magic=0x414d0002;memcpy(saved,&magic,4);memcpy(saved+4,parameters,sizeof parameters);uint32_t settings[]={page,selected,octave,transpose,scale,root,chord,theme};memcpy(saved+80,settings,sizeof settings);memcpy(saved+112,ccmap,sizeof ccmap);return 188;}
uint32_t ep_load(uint32_t bytes){uint32_t magic;if(bytes!=188)return 0;memcpy(&magic,saved,4);if(magic!=0x414d0002)return 0;float p[19];memcpy(p,saved+4,sizeof p);for(unsigned i=0;i<19;i++)if(!isfinite(p[i])||p[i]<low[i]||p[i]>high[i])return 0;uint32_t s[8];memcpy(s,saved+80,sizeof s);if(s[0]>4||s[1]>7||s[2]>8||(int32_t)s[3]<-48||(int32_t)s[3]>48||s[4]>4||s[5]>11||s[6]>4||s[7]>=GS_THEME_COUNT)return 0;for(unsigned i=0;i<19;i++)gs_parameter(i,i==8?0:p[i]);page=s[0];selected=s[1];octave=s[2];transpose=s[3];scale=s[4];root=s[5];chord=s[6];theme=s[7];memcpy(ccmap,saved+112,sizeof ccmap);return 1;}
