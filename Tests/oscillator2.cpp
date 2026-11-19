#include "../Firmware/AMSynthParameters.h"
#include <array>
#include <vector>
#include <cassert>
#include <cmath>
#include <cstdio>
extern "C" {void analog_init(unsigned);void analog_parameter(unsigned,float);void analog_note(unsigned,unsigned);void analog_panic();float* analog_render(unsigned);unsigned analog_active_voices();}
static void init(){analog_init(32000);std::array<float,AMSYNTH_PARAMETER_COUNT> p{{0,.005f,.01f,14000,.2f,0,1,0,0,0,4,.5f,1,0,120,3,1,1,1}};p[36]=.2f;p[37]=1;for(unsigned i=0;i<p.size();i++)analog_parameter(i,p[i]);}
static float frequency(float semitone,float cents,float mix){
 init();analog_parameter(22,semitone);analog_parameter(23,cents);analog_parameter(24,mix);analog_note(69,100);
 for(int i=0;i<64;i++)analog_render(256);
 double first=0,last=0;unsigned crossings=0;float before=0;
 for(int block=0;block<128;block++){auto* p=analog_render(256);for(unsigned i=0;i<256;i++){assert(std::isfinite(p[i]));if(before<0&&p[i]>=0){double at=block*256+i-1+(-before)/(p[i]-before);if(!crossings)first=at;last=at;crossings++;}before=p[i];}}
 assert(crossings>10);return float((crossings-1)*32000/(last-first));
}
int main(){
 assert(std::abs(frequency(0,0,0)-440)<.1f);
 assert(std::abs(frequency(12,0,1)-880)<.1f);
 assert(std::abs(frequency(-12,0,1)-220)<.1f);
 float expected=440*std::exp2(7.f/12.f+25.f/1200.f);assert(std::abs(frequency(7,25,1)-expected)<.2f);
 // All waveform combinations, four voices, extreme pitches, LFO and high resonance.
 for(unsigned one=0;one<AMSYNTH_WAVE_COUNT;one++)for(unsigned two=0;two<AMSYNTH_WAVE_COUNT;two++){
  init();analog_parameter(0,one);analog_parameter(21,two);analog_parameter(22,24);analog_parameter(23,50);analog_parameter(24,.5f);analog_parameter(5,1);analog_parameter(7,1);analog_parameter(25,-.2f);analog_parameter(26,1);analog_parameter(27,1);
  for(unsigned note:{36,60,96,127})analog_note(note,127);assert(analog_active_voices()==4);
  for(unsigned block=0;block<100;block++){auto* p=analog_render(256);for(unsigned i=0;i<256;i++)assert(std::isfinite(p[i])&&std::abs(p[i])<=.901f);}
  for(unsigned note:{36,60,96,127})analog_note(note,0);for(int i=0;i<20;i++)analog_render(256);assert(analog_active_voices()==0);
 }
 puts("Oscillator 2: pitch, semitone/fine tuning, four-voice waveform/resonance bounds and note release passed");
}
