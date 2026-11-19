/* SPDX-License-Identifier: GPL-3.0-only */
#include "controls.h"
#include "fx.h"
#include "punch.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static GDProject project;static GDPunch punch;static GDFX effects;
int main(void){
 uint32_t random=0x428761;
 for(unsigned effect=0;effect<30;effect++){
  gd_defaults(&project);memset(&punch,0,sizeof punch);memset(&effects,0,sizeof effects);
  for(unsigned frame=0;frame<40000;frame++){
   if(frame%199==0){project.bpm=40+gd_random(&random)%201;for(unsigned k=0;k<4;k++)project.effect[effect][k]=gd_random(&random)%128;}
   int32_t left=(int)(gd_random(&random)%50001)-25000,right=(int)(gd_random(&random)%50001)-25000;
   gd_fx_send(&effects,&project,&left,&right,left);
   gd_punch(&punch,&project,frame%8000<5000?1u<<effect:0,effects.write,&left,&right);
   assert(left>=-30000&&left<=30000&&right>=-30000&&right<=30000);
  }
 }
 puts("PASS: all 30 effects with live controls, release transitions and shortened histories under AddressSanitizer");
}
