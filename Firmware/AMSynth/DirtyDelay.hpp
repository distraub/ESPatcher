// Original AMSynth dirty delay/filter. MIT. Character model, not a circuit clone.
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include "../AMSynthParameters.h"
namespace amsynth {
class DirtyDelay {
 static constexpr unsigned size=8192,mask=size-1,fxRate=8000;
 int16_t line_[size]{};
 unsigned write_=0,clock_=0,delayClock_=0,rate_=32000;
 uint32_t random_=0x6d2b79f5;
 bool armed_=true,active_=false;
 float mix_=0,time_=200,feedback_=0,drive_=1,grime_=0,wow_=0,phase_=0;
 float currentEcho_=0,previousEcho_=0,delayInput_=0;
 float inverseRate_=1.f/32000,aa1_=0,aa2_=0,aaCoefficient_=.45f,wet_=0,previousWet_=0,loop_=0,dcIn_=0,dcOut_=0;
 float band_=0,low_=0,cutoff_=.65f,resonance_=.35f,g_=.3f,k_=1.3f,a1_=.6f;
 static inline __attribute__((always_inline)) float bound(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
 static inline __attribute__((always_inline)) float reciprocal(float x){uint32_t bits;memcpy(&bits,&x,4);bits=0x7ef311c3u-bits;float y;memcpy(&y,&bits,4);y*=2-x*y;y*=2-x*y;return y;}
 static inline __attribute__((always_inline)) float saturate(float x){x=bound(x,-3,3);float xx=x*x;return x*(27+xx)*reciprocal(27+9*xx);}
 inline __attribute__((always_inline)) float noise(){uint32_t n=random_;n^=n<<13;n^=n>>17;n^=n<<5;random_=n;return (n>>8)*(1.f/8388608.f)-1;}
 void clear(){memset(line_,0,sizeof line_);write_=clock_=delayClock_=0;currentEcho_=previousEcho_=delayInput_=0;aa1_=aa2_=wet_=previousWet_=loop_=dcIn_=dcOut_=band_=low_=0;}
 float tick(float input,float targetTime,float targetFeedback,float targetDrive,float targetGrime,float targetWow){
  // Slewed tap, not tap crossfading: turning time deliberately bends pitch.
  time_+=.002f*(targetTime-time_);feedback_+=.004f*(targetFeedback-feedback_);
  drive_+=.004f*(targetDrive-drive_);grime_+=.004f*(targetGrime-grime_);wow_+=.004f*(targetWow-wow_);
  phase_+=.17f/fxRate;if(phase_>=1)phase_-=1;
  float triangle=4*std::fabs(phase_-.5f)-1;
  float delay=bound(time_*(1+.025f*wow_*triangle),16,8000);
  bool updateDelay=(delayClock_++&1)==0;
  if(updateDelay){
   float position=float(write_)-delay;if(position<0)position+=size;unsigned index=unsigned(position);float fraction=position-index;
   previousEcho_=currentEcho_;currentEcho_=(line_[index]*(1-fraction)+line_[(index+1)&mask]*fraction)*(1.f/32768);
  }
  float echo=updateDelay?previousEcho_:.5f*(previousEcho_+currentEcho_);
  float hiss=noise();
  float signal=saturate(input*drive_+hiss*(resonance_>.98f?.00002f:0));
  // TPT state-variable lowpass with saturating integrators. Negative damping
  // at the top of resonance permits bounded self-oscillation, even without notes.
  float band=a1_*(band_+g_*(signal-low_));
  float low=low_+g_*band;
  band_=saturate(2*band-band_);low_=saturate(2*low-low_);
  float filtered=bound(low,-1,1);
  delayInput_+=.5f*(filtered-delayInput_);
  if(updateDelay){
  float dirty=saturate(delayInput_+currentEcho_*feedback_+hiss*grime_*grime_*(.0002f+.007f*delay/8000));
  loop_+=.65f*(dirty-loop_);
  unsigned bits=15-unsigned(grime_*8);float levels=float((1u<<bits)-1);
  static constexpr float inverseLevels[]={1.f/127,1.f/255,1.f/511,1.f/1023,1.f/2047,1.f/4095,1.f/8191,1.f/16383,1.f/32767};
  float quantized=float(int(loop_*levels+(loop_>=0?.5f:-.5f)))*inverseLevels[bits-7];
  // DC blocker inside the feedback path prevents accumulated offset.
  float centered=quantized-dcIn_+.995f*dcOut_;dcIn_=quantized;dcOut_=centered;
  line_[write_]=int16_t(bound(centered,-.95f,.95f)*32767);write_=(write_+1)&mask;
  }
  return bound(.65f*filtered+.75f*echo,-.9f,.9f);
 }
public:
 static float milliseconds(float normalized){return 20*std::exp2(bound(normalized,0,1)*5.64385619f);}
 static const char* division(unsigned index){static const char* const names[]={"1/4","1/8D","1/8","1/8T","1/16D","1/16","1/16T","1/32"};return names[index<8?index:2];}
 static float timeMilliseconds(const float* p){static const float beats[]={1,.75f,.5f,1.f/3,.375f,.25f,1.f/6,.125f};return p[39]>=.5f?60000/bound(p[14],40,300)*beats[unsigned(bound(p[40],0,7)+.5f)]:milliseconds(p[28]);}
 static float hertz(float normalized){return 80*std::exp2(bound(normalized,0,1)*5.12928302f);}
 void reset(unsigned rate){rate_=std::max(8000u,rate);inverseRate_=1.f/rate_;aaCoefficient_=1-std::exp(-6.2831853f*3000/rate_);clear();mix_=0;active_=false;armed_=true;time_=200;feedback_=0;drive_=1;grime_=wow_=phase_=0;cutoff_=.65f;resonance_=.35f;random_=0x6d2b79f5;}
 void panic(){clear();mix_=0;active_=false;armed_=false;}
 void wake(){armed_=true;}
 bool armed()const{return armed_;}
 void process(float* audio,unsigned frames,const float* p){
  float targetMix=bound(p[30],0,1);
  if(!armed_||(targetMix==0&&mix_<.00001f)){if(active_){clear();active_=false;}mix_=0;return;}
  if(!active_){active_=true;time_=timeMilliseconds(p)*4;}
  cutoff_+=.25f*(bound(p[31],0,1)-cutoff_);resonance_+=.25f*(bound(p[32],0,1)-resonance_);
  float angle=3.14159265f*hertz(cutoff_)/fxRate,xx=angle*angle;
  g_=angle*(10395+xx*(-1260+21*xx))/(10395+xx*(-4725+xx*(210-xx)));
  k_=2-2.05f*resonance_;a1_=1/(1+g_*(g_+k_));
  float targetTime=timeMilliseconds(p)*4,targetFeedback=bound(p[29],0,1.08f),targetDrive=1+7*bound(p[33],0,1);
  for(unsigned i=0;i<frames;i++){
   float dry=audio[i];mix_+=.0015f*(targetMix-mix_);
   aa1_+=aaCoefficient_*(dry-aa1_);aa2_+=aaCoefficient_*(aa1_-aa2_);
   clock_+=fxRate;if(clock_>=rate_){clock_-=rate_;previousWet_=wet_;wet_=tick(aa2_,targetTime,targetFeedback,targetDrive,bound(p[34],0,1),p[39]>=.5f?0:bound(p[35],0,1));}
   float wet=previousWet_+(wet_-previousWet_)*(float(clock_)*inverseRate_);
   audio[i]=bound(dry+mix_*(wet-dry),-.9f,.9f);
  }
 }
};
}
