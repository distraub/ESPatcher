#include "../Firmware/AMSynth/DirtyDelay.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <array>
#include <cstring>
static std::array<float,AMSYNTH_PARAMETER_COUNT> parameters(){std::array<float,AMSYNTH_PARAMETER_COUNT> p;std::copy(amsynth_parameter_default,amsynth_parameter_default+AMSYNTH_PARAMETER_COUNT,p.begin());return p;}
static void process(amsynth::DirtyDelay& fx,std::vector<float>& samples,const float* p){for(unsigned at=0;at<samples.size();){unsigned n=std::min(256u,unsigned(samples.size()-at));fx.process(samples.data()+at,n,p);at+=n;}}
static double energy(const std::vector<float>& samples,unsigned start,unsigned end){double sum=0;for(unsigned i=start;i<end;i++){assert(std::isfinite(samples[i])&&std::abs(samples[i])<=.901f);sum+=samples[i]*samples[i];}return sum;}
int main(){
 auto synced=parameters();synced[39]=1;synced[14]=120;synced[40]=2;assert(std::abs(amsynth::DirtyDelay::timeMilliseconds(synced.data())-250)<.01f);synced[14]=40;synced[40]=0;assert(std::abs(amsynth::DirtyDelay::timeMilliseconds(synced.data())-1500)<.01f);
 amsynth::DirtyDelay fx;fx.reset(32000);auto p=parameters();std::vector<float> dry(1024);for(unsigned i=0;i<dry.size();i++)dry[i]=.3f*std::sin(i*.13f);auto original=dry;process(fx,dry,p.data());assert(!memcmp(dry.data(),original.data(),dry.size()*4));
 p[28]=std::log2(5.f)/5.64385619f;p[29]=.6f;p[30]=1;p[31]=1;p[32]=0;p[33]=p[34]=p[35]=0;
 std::vector<float> warm(16000);process(fx,warm,p.data());std::vector<float> impulse(16000);impulse[0]=.7f;process(fx,impulse,p.data());assert(energy(impulse,3000,3700)>1e-7);assert(energy(impulse,6200,7000)>1e-8);assert(energy(impulse,1600,2500)<energy(impulse,3000,3700)*.01);
 // Long tempo-synced quarter at minimum BPM fits the fixed ring.
 fx.reset(32000);p=parameters();p[39]=1;p[14]=40;p[40]=0;p[29]=.5f;p[30]=1;p[31]=1;p[32]=p[33]=p[34]=p[35]=0;
 std::vector<float> syncWarm(32000);process(fx,syncWarm,p.data());std::vector<float> syncImpulse(100000);syncImpulse[0]=.7f;process(fx,syncImpulse,p.data());assert(energy(syncImpulse,47800,48800)>1e-7);assert(energy(syncImpulse,96000,97000)>1e-8);assert(energy(syncImpulse,45000,47000)<1e-9);
 // Resonant self-oscillation from silence, without intentional grime injection.
 fx.reset(32000);p=parameters();p[29]=0;p[30]=1;p[31]=.5f;p[32]=1;p[33]=p[34]=p[35]=0;
 std::vector<float> silence(128000);process(fx,silence,p.data());double tone=energy(silence,96000,128000);assert(tone>1e-5);
 unsigned crossings=0;for(unsigned i=96001;i<128000;i++)if(silence[i-1]<0&&silence[i]>=0)crossings++;assert(crossings>50);
 fx.panic();std::vector<float> stopped(16000);process(fx,stopped,p.data());assert(energy(stopped,0,stopped.size())==0);fx.wake();process(fx,stopped,p.data());
 // Full feedback/resonance/drive/grime and violent time sweeps remain bounded.
 p[29]=1.08f;p[32]=p[33]=p[34]=p[35]=1;std::array<float,256> block;
 for(unsigned b=0;b<1000;b++){p[28]=(b/16)&1;p[31]=(b/13)&1;for(unsigned i=0;i<block.size();i++)block[i]=.4f*std::sin((b*256+i)*.053f);fx.process(block.data(),block.size(),p.data());for(float x:block)assert(std::isfinite(x)&&std::abs(x)<=.901f);}
 p[30]=0;std::vector<float> fade(32000);process(fx,fade,p.data());assert(energy(fade,30000,32000)<1e-8);
 printf("Dirty delay: bit-exact bypass, timed repeats, self-oscillation (%u crossings/s), panic/rearm, feedback/time-sweep bounds passed\n",crossings);
}
