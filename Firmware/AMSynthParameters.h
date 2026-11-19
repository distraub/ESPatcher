// AMSynth's shared parameter contract. MIT. 19/20 remain scale/root routing IDs.
#pragma once
#define AMSYNTH_PARAMETER_COUNT 42
#define AMSYNTH_WAVE_COUNT 7
static const char* const amsynth_wave_names[AMSYNTH_WAVE_COUNT]={"SINE","SAW","SQUARE","TRI","PULSE25","PULSE12","NOISE"};
static inline const char* amsynth_wave_name(unsigned wave){return amsynth_wave_names[wave<AMSYNTH_WAVE_COUNT?wave:0];}
static const float amsynth_parameter_low[AMSYNTH_PARAMETER_COUNT]={0,.005f,.01f,80,0,0,.05f,0,0,0,.25f,.05f,1,0,40,0,0,0,0,0,0,0,-24,-50,0,-.45f,0,0,0,0,0,0,0,0,0,0,.005f,0,0,0,0,0};
static const float amsynth_parameter_high[AMSYNTH_PARAMETER_COUNT]={6,2,3,16000,.5f,1,20,1,1,3,20,1,4,1,300,8,1,8,4,8,11,6,24,50,1,.45f,1,1,1,1.08f,1,1,1,1,1,1,4,1,7,1,7,.5f};
static inline int amsynth_parameter_discrete(unsigned a){return a==38||a==39||a==40||a==0||a==8||a==9||a==12||a==13||a==15||(a>=16&&a<=22);}

static inline float amsynth_parameter_max(unsigned a,unsigned instrument){return a==0&&instrument?2.f:amsynth_parameter_high[a];}

static const float amsynth_parameter_default[AMSYNTH_PARAMETER_COUNT]={1,.015f,.25f,5000,.4f,0,1,0,0,0,4,.5f,1,0,120,3,1,1,1,0,0,0,0,0,0,0,0,0,.65f,.4f,0,.65f,.35f,.15f,.2f,0,.2f,1,0,0,2,0};

static inline int amsynth_parameter_logarithmic(unsigned a){return a==1||a==2||a==3||a==6||a==10||a==36;}

static const char* const amsynth_lfo_targets[8]={"CUTOFF","OSC1 PIT","OSC2 PIT","BOTH PIT","OSC2 MIX","FOLD","WIDTH","LEVEL"};
