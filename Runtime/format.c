/* Small bounded guest-side formatter: strings, integers and fixed decimal. MIT. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
static void append(char*out,size_t cap,size_t*at,char c){if(*at+1<cap)out[*at]=c;(*at)++;}
static void number(char*out,size_t cap,size_t*at,uint64_t n,unsigned base){char b[32];unsigned k=0;do{b[k++]="0123456789abcdef"[n%base];n/=base;}while(n&&k<32);while(k)append(out,cap,at,b[--k]);}
static void paddedNumber(char*out,size_t cap,size_t*at,uint64_t n,unsigned base,unsigned width,char pad){
 uint64_t v=n;unsigned digits=1;while(v>=base){v/=base;digits++;}
 for(unsigned i=digits;i<width;i++)append(out,cap,at,pad);number(out,cap,at,n,base);
}
int ep_snprintf(char*out,size_t cap,const char*fmt,...){size_t at=0;va_list args;va_start(args,fmt);for(;*fmt;fmt++){
 if(*fmt!='%'){append(out,cap,&at,*fmt);continue;}fmt++;char pad=' ';if(*fmt=='0'){pad='0';fmt++;}unsigned width=0;while(*fmt>='0'&&*fmt<='9'){width=width<160?width*10+*fmt-'0':160;fmt++;}if(width>160)width=160;int precision=-1;if(*fmt=='.'){precision=0;fmt++;while(*fmt>='0'&&*fmt<='9'){precision=precision*10+*fmt-'0';fmt++;}}
 int lng=0;if(*fmt=='l'){lng=1;fmt++;}
 if(*fmt=='s'){const char*s=va_arg(args,const char*);if(!s)s="";for(int i=0;s[i]&&(precision<0||i<precision);i++)append(out,cap,&at,s[i]);}
 else if(*fmt=='d'||*fmt=='i'){int64_t v=lng?va_arg(args,long):va_arg(args,int);uint64_t magnitude=v<0?0-(uint64_t)v:(uint64_t)v;if(v<0){append(out,cap,&at,'-');if(width)width--;}paddedNumber(out,cap,&at,magnitude,10,width,pad);}
 else if(*fmt=='u'||*fmt=='x'){uint64_t v=lng?va_arg(args,unsigned long):va_arg(args,unsigned);paddedNumber(out,cap,&at,v,*fmt=='x'?16:10,width,pad);}
 else if(*fmt=='f'){double v=va_arg(args,double);if(v!=v||v>1e12||v< -1e12){append(out,cap,&at,'?');continue;}if(v<0){append(out,cap,&at,'-');v=-v;}unsigned p=precision<0?2:(precision>4?4:precision),factor=1;for(unsigned i=0;i<p;i++)factor*=10;uint64_t value=(uint64_t)(v*factor+.5);number(out,cap,&at,value/factor,10);if(p){append(out,cap,&at,'.');for(unsigned place=factor/10;place;place/=10)append(out,cap,&at,'0'+(value/place)%10);}}
 else if(*fmt=='c')append(out,cap,&at,(char)va_arg(args,int));else if(*fmt=='%')append(out,cap,&at,'%');else if(!*fmt)break;
 }va_end(args);if(cap)out[at<cap?at:cap-1]=0;return (int)at;}
