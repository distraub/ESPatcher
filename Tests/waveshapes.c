// Inspect the actual oscillator before filtering, without adding a runtime API.
#include "../Firmware/instrument.c"
#include <assert.h>
#include <stdio.h>
static double component(const float* samples,unsigned count,unsigned bin){double real=0,imaginary=0;for(unsigned i=0;i<count;i++){double a=6.283185307179586*i*bin/count;real+=samples[i]*cos(a);imaginary-=samples[i]*sin(a);}return hypot(real,imaginary)/count;}
int main(void){
 gs_init(32000);
 for(int sign=-1;sign<=1;sign+=2)for(float value=.0001f;value<16;value*=1.01f)assert(fabsf(bounded_inverse(sign*value)*(sign*value)-1)<.00001f);
 for(int shape=0;shape<AMSYNTH_WAVE_COUNT;shape++){
  double sum=0,power=0;uint32_t noise=123456789;
  for(unsigned i=0;i<65536;i++){float phase=(i%1024)/1024.f,x=oscillator(phase,1.f/1024,shape,&noise,0,1024);assert(isfinite(x)&&fabsf(x)<=1.001f);sum+=x;power+=x*x;}
  assert(fabs(sum/65536)<(shape==6?.02:1e-4));assert(power/65536>.01);
 }
 // Width offsets remain bounded and zero-mean, including their clamp extremes.
 for(int shape=2;shape<=5;shape++)if(shape!=3)for(int offset=-2;offset<=2;offset++){
  double sum=0;uint32_t seed=1;
  for(unsigned i=0;i<16384;i++){float x=oscillator((i%1024)/1024.f,1.f/1024,shape,&seed,offset*.225f,1024);assert(isfinite(x)&&fabsf(x)<=1.001f);sum+=x;}
  assert(fabs(sum/16384)<1e-4);
 }
 // The folder remains finite for constant inputs and signals crossing many folds.
 Voice foldingVoice={0};for(unsigned i=0;i<100000;i++){float input=7*sinf(i*.083f),x=fold_process(&foldingVoice,input);assert(isfinite(x)&&fabsf(x)<=1.001f);}
 for(int i=-140;i<=140;i++){float input=i*.05f;foldingVoice.fold_ready=0;fold_process(&foldingVoice,input);float x=fold_process(&foldingVoice,input);assert(fabsf(x-fold_value(input))<.001f);}
 // Noise streams reproduce with the same seed and decorrelate with different seeds.
 uint32_t a=123,b=123,c=456;double cross=0,power=0;
 for(unsigned i=0;i<32768;i++){float x=oscillator(0,.01f,6,&a,0,100),y=oscillator(0,.01f,6,&b,0,100),z=oscillator(0,.01f,6,&c,0,100);assert(x==y);cross+=x*z;power+=x*x;}
 assert(fabs(cross/power)<.04);
 // Compare a folded high triangle harmonic against its naive counterpart.
 float corrected[4096],naive[4096];uint32_t seed=1;const unsigned bin=119;
 for(unsigned i=0;i<4096;i++){float phase=((i*bin)%4096)/4096.f;naive[i]=4*fabsf(phase-.5f)-1;corrected[i]=oscillator(phase,bin/4096.f,3,&seed,0,4096.f/bin);}
 unsigned folded=4096-19*bin;double originalAlias=component(naive,4096,folded),fixedAlias=component(corrected,4096,folded);
 assert(fixedAlias<originalAlias*.6);
 printf("Waveshapes: finite bounds, zero DC, noise independence and triangle alias reduction (%.1f dB at tested folded harmonic) passed\n",20*log10(fixedAlias/originalAlias));
}
