#include "../Firmware/arp.h"
#include <assert.h>
#include <stdio.h>
static unsigned clock_sample,on[256],off[256],ons,offs;
static void emit(unsigned note,unsigned velocity){assert(note==60);if(velocity){assert(ons<256);on[ons++]=clock_sample;}else{assert(offs<256);off[offs++]=clock_sample;}}
static void setup(GSArp* a,float swing,float hz){gs_arp_init(a);gs_arp_input(a,60,100);gs_arp_config(a,32000,0,hz,.5f,1,0);gs_arp_set_swing(a,swing);gs_arp_run(a,1);ons=offs=clock_sample=0;}
int main(void){GSArp a;
 setup(&a,0,4);for(;clock_sample<40000;clock_sample++)gs_arp_tick(&a,emit);assert(ons==5);for(unsigned i=0;i<5;i++){assert(on[i]==i*8000);assert(off[i]==i*8000+4000);}
 setup(&a,.5f,4);for(;clock_sample<40000;clock_sample++)gs_arp_tick(&a,emit);unsigned expected[]={0,12000,16000,28000,32000},gates[]={6000,2000,6000,2000,6000};assert(ons==5&&offs==5);for(unsigned i=0;i<5;i++){assert(on[i]==expected[i]);assert(off[i]-on[i]==gates[i]);}
 setup(&a,.37f,7);for(;clock_sample<640000;clock_sample++)gs_arp_tick(&a,emit);for(unsigned i=0;i+2<ons;i+=2)assert(fabs((double)on[i]-i*(32000./7))<=1.01);
 setup(&a,.5f,4);for(;clock_sample<1000;clock_sample++)gs_arp_tick(&a,emit);double progress=a.until_step/a.step_interval;gs_arp_set_swing(&a,.25f);assert(fabs(a.until_step/a.step_interval-progress)<1e-9);gs_arp_config(&a,32000,0,8,.5f,1,0);assert(fabs(a.until_step/a.step_interval-progress)<1e-9);assert(ons==1);
 gs_arp_run(&a,0);unsigned before=ons;for(unsigned i=0;i<20000;i++)gs_arp_tick(&a,emit);assert(ons==before);gs_arp_run(&a,1);clock_sample=0;gs_arp_tick(&a,emit);assert(a.step==1&&on[ons-1]==0);
 puts("Arp swing: straight timing, alternating intervals, proportional gates, fractional tempo stability, phase-preserving edits and transport reset passed");}
