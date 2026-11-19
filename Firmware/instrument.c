/* Four-voice portable instruments. Original code by Alex Matheu. */
#include "firmware.h"
#include "AMSynthParameters.h"
#include "ladder.h"
#include "arp.h"
#include "lfo.h"
#include <math.h>
#include <string.h>
#ifndef INSTRUMENT
#define INSTRUMENT 0
#endif
#ifndef GS_VOICE_COUNT
#define GS_VOICE_COUNT 4
#endif
#if GS_VOICE_COUNT < 1 || GS_VOICE_COUNT > 8
#error GS_VOICE_COUNT must be between 1 and 8
#endif
#define PI_F 3.14159265358979323846f
#define SINE_SIZE 1024u
#define STEAL_FADE 32u

typedef struct {
    float phase,mod_phase,phase2,step,inverse_step,level,velocity,strike,fold_input,fold_integral,release_level;
    GSLadderState filter;
    float last,fade_from;
    uint32_t age,noise1,noise2;
    uint8_t note,active,held,fade,fold_ready,envelope_stage;
} Voice;
static Voice voices[GS_VOICE_COUNT];
static float output[4096],sine_table[SINE_SIZE+1];
static float parameters[AMSYNTH_PARAMETER_COUNT]={1,.015f,.25f,5000,.2f,0,1,0,0,0,4,.5f,1,0,120,3,1,1,1,0,0,0,0,0,0,0,0,0,.65f,.4f,0,.65f,.35f,.15f,.2f,0,.2f,1,0,0,2};
static float rate=48000,gain=0,coefficient=0,feedback=0;
static GSLadderCoefficients ladder;
static GSArp arp;
static GSLFO lfo;
static float lfo_rate=1,lfo_depth=0,lfo_target=0;
static unsigned lfo_tick=0;
static float osc2_ratio=1,osc2_mix=0,pulse_offset=0,pwm_depth=0,pwm_target=0,pwm_wave=0,fold_amount=0,lfo_sample=0,route_mod=0,pitch1_factor=1,pitch2_factor=1,pitch_target=1,level_factor=1;
static uint32_t serial=0;
static int table_ready=0;
// Inputs on this path are finite and bounded. Avoid out-of-line libc calls
// in the per-sample envelope, oscillator clamp, and folding helpers.
static inline __attribute__((always_inline)) float finite_min(float a,float b){return a<b?a:b;}
static inline __attribute__((always_inline)) float finite_max(float a,float b){return a>b?a:b;}
static inline __attribute__((always_inline)) float bounded_floor(float value){float whole=(float)(int)value;return whole>value?whole-1:whole;}
// Bounded nonzero DSP values only: two Newton steps avoid software divide
// in new oscillator/folder paths. Existing sine/saw/square bypass math is kept.
static inline __attribute__((always_inline)) float bounded_inverse(float value){
    uint32_t bits;memcpy(&bits,&value,4);uint32_t sign=bits&0x80000000u;
    bits=0x7ef311c3u-(bits&0x7fffffffu);float inverse;memcpy(&inverse,&bits,4);
    float magnitude=fabsf(value);inverse*=2-magnitude*inverse;inverse*=2-magnitude*inverse;
    return sign?-inverse:inverse;
}
static inline __attribute__((always_inline)) float clamp(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static inline __attribute__((always_inline)) float sine(float phase){
    /* All callers keep the input between -0.5 and 1.5 cycles. */
    if(phase<0)phase+=1;
    if(phase>=1)phase-=1;
    float position=phase*SINE_SIZE;unsigned index=(unsigned)position;
    float fraction=position-index;
    return sine_table[index]+fraction*(sine_table[index+1]-sine_table[index]);
}
static inline __attribute__((always_inline)) float blep(float t,float step){
    if(t<step){float x=t/step;return x+x-x*x-1;}
    if(t>1-step){float x=(t-1)/step;return x*x+x+x+1;}return 0;
}
static inline __attribute__((always_inline)) float fast_blep(float t,float step,float inverse){
    if(t<step){float x=t*inverse;return x+x-x*x-1;}
    if(t>1-step){float x=(t-1)*inverse;return x*x+x+x+1;}return 0;
}
// Integral of PolyBLEP: correct triangle's derivative discontinuities.
static inline __attribute__((always_inline)) float blamp(float t,float step,float inverse){
    if(t<step){float x=t*inverse-1;return -x*x*x*(1.f/3);}
    if(t>1-step){float x=(t-1)*inverse+1;return x*x*x*(1.f/3);}return 0;
}
static inline __attribute__((always_inline)) float oscillator(float phase,float step,int shape,uint32_t* noise,float width_offset,float inverse){
    if(shape==0)return sine(phase);
    if(shape==2&&width_offset==0){float shifted=phase+.5f;if(shifted>=1)shifted-=1;return (phase<.5f?1.f:-1.f)+blep(phase,step)-blep(shifted,step);}
    if(shape==3){float shifted=phase+.5f;if(shifted>=1)shifted-=1;return 4*fabsf(phase-.5f)-1+4*step*(blamp(shifted,step,inverse)-blamp(phase,step,inverse));}
    if(shape==2||shape==4||shape==5){
        float duty=clamp((shape==2?.5f:shape==4?.25f:.125f)+width_offset,.03f,.97f),shifted=phase-duty;if(shifted<0)shifted+=1;
        float pulse=(phase<duty?1.f:-1.f)+fast_blep(phase,step,inverse)-fast_blep(shifted,step,inverse);
        float centered=pulse-(2*duty-1);
        if(width_offset==0)return centered*(shape==4?(2.f/3.f):(4.f/7.f));
        return centered*bounded_inverse(2*finite_max(duty,1-duty)); // zero DC, normalized positive peak
    }
    if(shape==6){uint32_t n=*noise;n^=n<<13;n^=n>>17;n^=n<<5;*noise=n;return (n>>8)*(1.f/8388608.f)-1;}
    return 2*phase-1-blep(phase,step);
}
// First-order antiderivative anti-aliasing for a periodic triangle folder.
static inline __attribute__((always_inline)) float fold_primitive(float input){
    float t=input-4*bounded_floor((input+1)*.25f);
    return t<=1?.5f*t*t:-.5f*t*t+2*t-1;
}
static inline __attribute__((always_inline)) float fold_value(float input){float t=input-4*bounded_floor((input+1)*.25f);return t<=1?t:2-t;}
static inline __attribute__((always_inline)) float fold_process(Voice* voice,float input){
    float integral=fold_primitive(input),difference=input-voice->fold_input;
    float result=voice->fold_ready&&fabsf(difference)>.0001f?(integral-voice->fold_integral)*bounded_inverse(difference):fold_value(.5f*(input+(voice->fold_ready?voice->fold_input:input)));
    voice->fold_input=input;voice->fold_integral=integral;voice->fold_ready=1;
    return clamp(result,-1,1);
}
uint32_t gs_version(void){return 1;}
const char *gs_id(void){return INSTRUMENT?"fm_bell":"pocket_analog";}
uint32_t gs_voice_limit(void){return GS_VOICE_COUNT;}
uint32_t gs_active_voices(void){unsigned count=0;for(unsigned i=0;i<GS_VOICE_COUNT;i++)count+=voices[i].active!=0;return count;}
uint32_t gs_lfo_status(void){return gs_lfo_monitor(&lfo,(unsigned)(parameters[18]+.5f));}
uint32_t gs_arp_status(void){return gs_arp_monitor(&arp);}
void gs_panic(void){memset(voices,0,sizeof voices);serial=0;unsigned running=arp.running,latch=arp.latch;gs_arp_init(&arp);arp.running=running;arp.latch=latch;}
void gs_init(uint32_t sample_rate){
    rate=clamp(sample_rate,8000,192000);osc2_ratio=1;osc2_mix=0;pulse_offset=pwm_depth=pwm_target=pwm_wave=fold_amount=lfo_sample=route_mod=0;pitch1_factor=pitch2_factor=pitch_target=level_factor=1;gs_lfo_init(&lfo);lfo_rate=1;lfo_depth=0;lfo_tick=0;gain=coefficient=feedback=0;gs_arp_init(&arp);gs_panic();gs_arp_run(&arp,parameters[8]>=.5f);gs_ladder_init();
    /* One-time table generation, never in the sample loop or on note-on. */
    if(!table_ready){for(unsigned i=0;i<=SINE_SIZE;i++)sine_table[i]=sinf((2*PI_F*i)/SINE_SIZE);table_ready=1;}
}
static void voice_note(unsigned note,unsigned velocity){
    if(note>127)return;
    if(!velocity){for(unsigned i=0;i<GS_VOICE_COUNT;i++)if(voices[i].active&&voices[i].note==note)voices[i].held=0;return;}
    if(!gs_active_voices()){
        gain=parameters[4];coefficient=gs_ladder_target(parameters[3],rate);feedback=4.2f*parameters[5];
        gs_ladder_coefficients(&ladder,coefficient,feedback);
    }
    Voice *chosen=0;
    /* Retrigger the same held pitch, then use an idle slot. */
    for(unsigned i=0;i<GS_VOICE_COUNT;i++)if(voices[i].active&&voices[i].held&&voices[i].note==note){chosen=&voices[i];break;}
    if(!chosen)for(unsigned i=0;i<GS_VOICE_COUNT;i++)if(!voices[i].active){chosen=&voices[i];break;}
    /* Prefer a quiet release tail over interrupting a held key. */
    if(!chosen){float quietest=2;for(unsigned i=0;i<GS_VOICE_COUNT;i++)if(!voices[i].held){float score=voices[i].level*voices[i].velocity*(INSTRUMENT?voices[i].strike:1);if(score<quietest){quietest=score;chosen=&voices[i];}}}
    /* Otherwise steal the oldest held note; unsigned ages survive wraparound. */
    if(!chosen){uint32_t oldest=0;for(unsigned i=0;i<GS_VOICE_COUNT;i++){uint32_t age=serial-voices[i].age;if(!chosen||age>oldest){oldest=age;chosen=&voices[i];}}}
    float tail=chosen->active?chosen->last:0;
    memset(chosen,0,sizeof *chosen);
    chosen->active=chosen->held=1;chosen->note=(uint8_t)note;chosen->age=++serial;
    chosen->velocity=clamp(velocity,1,127)/127.f;chosen->strike=1;
    chosen->noise1=0x6d2b79f5u^(note*0x9e3779b9u)^(serial*0x85ebca6bu);if(!chosen->noise1)chosen->noise1=1;
    chosen->noise2=chosen->noise1^0xa511e9b3u;if(!chosen->noise2)chosen->noise2=1;
    chosen->step=finite_min(.45f,(440.f*powf(2.f,((int)note-69)/12.f))/rate);
    chosen->inverse_step=1/chosen->step;
    chosen->fade_from=tail;chosen->fade=tail!=0?STEAL_FADE:0;
}
void gs_note(uint32_t note,uint32_t velocity){
    if(note>127)return;
    gs_arp_input(&arp,note,(unsigned)clamp(velocity,0,127));
    if(!arp.running)voice_note(note,velocity);
}
void gs_parameter(uint32_t address,float value){
    if(address<AMSYNTH_PARAMETER_COUNT&&address!=19&&address!=20&&isfinite(value)){
        parameters[address]=clamp(value,amsynth_parameter_low[address],amsynth_parameter_max(address,INSTRUMENT));
        if(address==8&&arp.running!=(unsigned)(parameters[8]>=.5f)){
            // Stop/re-route held voices without erasing their release tails.
            for(unsigned i=0;i<GS_VOICE_COUNT;i++)voices[i].held=0;
            gs_arp_run(&arp,parameters[8]>=.5f);
        }
        if(address==13)gs_arp_config(&arp,rate,(unsigned)(parameters[9]+.5f),gs_arp_synced_rate(parameters[14],(unsigned)(parameters[15]+.5f)),parameters[11],(unsigned)(parameters[12]+.5f),parameters[13]>=.5f);
    }
}
float *gs_render(uint32_t frames){
    if(frames>4096)return 0;
#if GS_TEST_BAD
    int bad_note=0;for(unsigned i=0;i<GS_VOICE_COUNT;i++)if(voices[i].active&&voices[i].note==69)bad_note=1;
#if GS_TEST_BAD == 1
    if(bad_note){volatile unsigned spin=0;for(;;)spin++;}
#elif GS_TEST_BAD == 2
    if(bad_note)return (float *)(uintptr_t)262140;
#elif GS_TEST_BAD == 3
    if(bad_note)__builtin_trap();
#endif
#endif

    gs_arp_set_swing(&arp,parameters[41]);
    gs_arp_config(&arp,rate,(unsigned)(parameters[9]+.5f),gs_arp_synced_rate(parameters[14],(unsigned)(parameters[15]+.5f)),parameters[11],(unsigned)(parameters[12]+.5f),parameters[13]>=.5f);
    /* Expensive coefficients are shared by all voices and calculated per block. */
    float attack=1/(parameters[1]*rate),release=1/(parameters[2]*rate);
    float sustain=parameters[37],envelope_decay=(1-sustain)/(parameters[36]*rate);
    float target=gs_ladder_target(parameters[3],rate),target_feedback=4.2f*parameters[5];
    float smooth=1-expf(-1/(.01f*rate)),decay=expf(-1/(parameters[2]*rate));
    int shape=(int)(parameters[0]+.5f),shape2=(int)(parameters[21]+.5f);
    // One pitch-ratio calculation per block, never pow/exp per oscillator sample.
    float ratio_target=exp2f((parameters[22]+parameters[23]*.01f)/12.f);
    unsigned destination=(unsigned)(parameters[38]+.5f);
    int pulse_mod=parameters[25]!=0||parameters[26]!=0||fabsf(pulse_offset)>.000001f||pwm_depth>.000001f||(destination==6&&parameters[7]>0);
    int folding=parameters[27]>0||fold_amount>.000001f||(destination==5&&parameters[7]>0);
    if(!pulse_mod)pulse_offset=pwm_depth=pwm_wave=0;
    if(!folding)fold_amount=0;
    int second=parameters[24]>0||osc2_mix>.000001f||(destination==4&&parameters[7]>0);
    if(!second)osc2_mix=0;
    float target_rate=parameters[16]>=.5f?gs_arp_synced_rate(parameters[14],(unsigned)(parameters[17]+.5f)):parameters[6];
    for(unsigned i=0;i<frames;i++){
        gs_arp_tick(&arp,voice_note);
        float sum=0;
        if(parameters[16]>=.5f)lfo_rate=target_rate;else lfo_rate+=smooth*(target_rate-lfo_rate);
        lfo_depth+=smooth*(parameters[7]-lfo_depth);
        gs_lfo_advance(&lfo,lfo_rate,rate);
        // One shared triangle LFO; at most +/- three octaves of cutoff travel.
        // Update the expensive mapping at 1/16 sample rate, then smooth it.
        if(lfo_tick==0){
            float modulation=gs_lfo_wave((float)lfo.phase,(unsigned)(parameters[18]+.5f),lfo.held);
            lfo_sample=modulation;
            pitch_target=destination>=1&&destination<=3?exp2f(modulation*lfo_depth):1;
            if(pulse_mod)pwm_target=modulation;
            float cutoff=destination==0?parameters[3]*exp2f(modulation*lfo_depth*3):parameters[3];
            lfo_target=gs_ladder_target(clamp(cutoff,80,finite_min(16000,.45f*rate)),rate);
        }
        lfo_tick=(lfo_tick+1)&15;
        float filter_target=(destination!=0||(parameters[7]==0&&lfo_depth<.000001f))?target:lfo_target;
        if(pulse_mod){pulse_offset+=smooth*(parameters[25]-pulse_offset);pwm_depth+=smooth*(parameters[26]-pwm_depth);pwm_wave+=smooth*(pwm_target-pwm_wave);}
        if(destination>=4)route_mod+=smooth*(lfo_sample*lfo_depth-route_mod);else route_mod=0;
        if(destination==1||destination==3||fabsf(pitch1_factor-1)>.000001f)pitch1_factor+=smooth*((destination==1||destination==3?pitch_target:1)-pitch1_factor);else pitch1_factor=1;
        if(destination==2||destination==3||fabsf(pitch2_factor-1)>.000001f)pitch2_factor+=smooth*((destination==2||destination==3?pitch_target:1)-pitch2_factor);else pitch2_factor=1;
        float width=pulse_offset+.45f*pwm_depth*pwm_wave+(destination==6?.45f*route_mod:0);
        float fold_drive=1,fold_mix=0;
        if(folding){fold_amount+=smooth*(parameters[27]-fold_amount);float amount=clamp(fold_amount+(destination==5?.5f*route_mod:0),0,1);fold_drive=1+6*amount;fold_mix=finite_min(1,amount*10);}
        if(second){osc2_ratio+=smooth*(ratio_target-osc2_ratio);osc2_mix+=smooth*(parameters[24]-osc2_mix);}
        else osc2_ratio=ratio_target;
        float effective_ratio=osc2_ratio*pitch2_factor;
        float inverse_pitch=pitch1_factor==1?1:bounded_inverse(pitch1_factor);
        float effective_mix=clamp(osc2_mix+(destination==4?.5f*route_mod:0),0,1);
        float inverse_ratio=second&&(shape2>=3||(shape2==2&&width!=0))?bounded_inverse(effective_ratio):1;
        float amplitude=destination==7?clamp(1-.5f*lfo_depth+.5f*route_mod,0,1):1;
        if(destination==7||fabsf(level_factor-1)>.000001f)level_factor+=smooth*(amplitude-level_factor);else level_factor=1;
        gain+=smooth*(parameters[4]-gain);
        coefficient+=smooth*(filter_target-coefficient);feedback+=smooth*(target_feedback-feedback);
        if(coefficient!=ladder.g||feedback!=ladder.k){
            if(second||folding||pulse_mod||destination){ladder.g=coefficient;ladder.g2=coefficient*coefficient;ladder.g3=ladder.g2*coefficient;ladder.g4=ladder.g2*ladder.g2;ladder.k=feedback;ladder.one_minus_g=1-coefficient;ladder.inverse=bounded_inverse(1+feedback*ladder.g4);}
            else gs_ladder_coefficients(&ladder,coefficient,feedback);
        }
        for(unsigned j=0;j<GS_VOICE_COUNT;j++){
            Voice *v=&voices[j];if(!v->active)continue;
            if(!v->held){if(v->envelope_stage!=3){v->release_level=sustain>=1?1:v->level;v->envelope_stage=3;}v->level=finite_max(0,v->level-v->release_level*release);}
            else if(sustain>=1){v->level=finite_min(1,v->level+attack);v->envelope_stage=v->level>=1?1:0;}
            else if(v->envelope_stage==0){v->level=finite_min(1,v->level+attack);if(v->level>=1)v->envelope_stage=1;}
            else if(v->envelope_stage==1){if(v->level>=sustain){v->level=finite_max(sustain,v->level-envelope_decay);if(v->level<=sustain)v->envelope_stage=2;}else{v->envelope_stage=2;v->level+=smooth*(sustain-v->level);}}
            else v->level+=smooth*(sustain-v->level);
            float step1=pitch1_factor==1?v->step:finite_min(.45f,v->step*pitch1_factor);
            float inverse1=step1<.45f?v->inverse_step*inverse_pitch:(1.f/.45f);
            float x;
            if(INSTRUMENT){
                x=sine(v->phase+(3.f/(2*PI_F))*v->strike*sine(v->mod_phase))*v->strike;
                v->strike*=decay;v->mod_phase+=step1*(shape+1);
                while(v->mod_phase>=1)v->mod_phase-=1;
            }else x=oscillator(v->phase,step1,shape,&v->noise1,width,inverse1);
            v->phase+=step1;if(v->phase>=1)v->phase-=1;
            if(second){
                float step2=finite_min(.45f,v->step*effective_ratio);
                float x2=oscillator(v->phase2,step2,shape2,&v->noise2,width,step2<.45f?v->inverse_step*inverse_ratio:(1.f/.45f));
                if(INSTRUMENT)x2*=v->strike;
                x+=effective_mix*(x2-x); // normalized crossfade, no doubled level
                v->phase2+=step2;if(v->phase2>=1)v->phase2-=1;
            }
            if(fold_mix>0)x+=fold_mix*(fold_process(v,x*fold_drive)-x);else v->fold_ready=0;
            float y=gs_ladder_process(&v->filter,&ladder,x)*v->level*v->velocity;
            if(v->fade){float old=v->fade/(float)STEAL_FADE;y=y*(1-old)+v->fade_from*old;--v->fade;}
            v->last=y;sum+=y;
            if((!v->held&&v->level<=0&&!v->fade)||(INSTRUMENT&&v->strike<.00001f&&!v->fade))v->active=0;
        }
        /* Fixed 6 dB headroom: note releases never pump the remaining voices. */
        float y=sum*gain*level_factor*.5f,magnitude=fabsf(y);
        if(magnitude>.75f){float excess=magnitude-.75f;y=copysignf(.75f+((second||folding||pulse_mod||destination)?.15f*excess*bounded_inverse(.15f+excess):.15f*excess/(.15f+excess)),y);}
        output[i]=y;
    }
    return output;
}
