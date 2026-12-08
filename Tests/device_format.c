#include <assert.h>
#include <stdio.h>
#include <string.h>
int ep_snprintf(char*,size_t,const char*,...);
#define CHECK(format,...) do{char actual[160],expected[160];int a=ep_snprintf(actual,sizeof actual,format,__VA_ARGS__);int b=snprintf(expected,sizeof expected,format,__VA_ARGS__);assert(a==b);assert(!strcmp(actual,expected));}while(0)
int main(void){
 CHECK("%s SD %02u-%02u / %u","LOAD",1u,8u,64u);
 CHECK("%c%02u %.32s",'>',1u,"Velvet Sub");
 CHECK("%c%02u %.32s",' ',64u,"Saved");
 CHECK("Saved slot %02u",9u);CHECK("%04x",255u);
 CHECK("%02d",-3);CHECK("%lu/4 O%d",0ul,4);
 CHECK("%.2f",2.126);CHECK("%.1f",-0.26);
 char out[5];assert(ep_snprintf(out,sizeof out,"%02u %s",1u,"Saved")==8);assert(!strcmp(out,"01 S"));
 puts("Guest formatter: hardware preset-menu fields, zero padding, precision and truncation passed");
}
