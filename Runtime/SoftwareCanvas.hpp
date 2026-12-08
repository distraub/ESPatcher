// MIT portable RGB565 canvas. Font2 data retains its upstream license in Fonts/.
#pragma once
#include "device.h"
#include "DrawList.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace epcanvas {
#pragma push_macro("PROGMEM")
#undef PROGMEM
#define PROGMEM
#include "Fonts/Font16.h"
#include "Fonts/glcdfont.h"
#undef PROGMEM
#pragma pop_macro("PROGMEM")
class Canvas {
 epdraw::List* drawing_;
 uint16_t* pixels_;bool external_,swapped_,largeFont_;int width_,height_,cx_=0,cy_=0,size_=1;uint16_t fg_=0xffff,bg_=0;
 int X(float v)const{return std::lround(v*(external_?320.f/240.f:1.f));}
 int Y(float v)const{return std::lround(v*(external_?240.f/135.f:1.f));}
 void pixel(int x,int y,uint16_t c){if(x>=0&&y>=0&&x<width_&&y<height_)pixels_[y*width_+x]=swapped_?uint16_t(c>>8|c<<8):c;}
 void rect(int x,int y,int w,int h,uint16_t c){for(int j=std::max(0,y);j<std::min(height_,y+h);j++)for(int i=std::max(0,x);i<std::min(width_,x+w);i++)pixel(i,j,c);}
public:
 Canvas(uint16_t* data,int width,int height,bool swapped=false,bool largeFont=false,epdraw::List* drawing=nullptr):drawing_(drawing),pixels_(data),external_(width==320),swapped_(swapped),largeFont_(width==320||largeFont),width_(width),height_(height){}
 void startWrite(){}void endWrite(){}void setTextWrap(bool){}
 void fillScreen(uint16_t c){if(drawing_){drawing_->reset(width_,height_);drawing_->add(1,c,0,0,width_,height_);}std::fill_n(pixels_,width_*height_,swapped_?uint16_t(c>>8|c<<8):c);}
 void setTextColor(uint16_t fg,uint16_t bg){fg_=fg;bg_=bg;}
 void setTextSize(int n){size_=n;}void setCursor(float x,float y){cx_=X(x);cy_=Y(y);}
 void fillRect(float x,float y,float w,float h,uint16_t c){if(drawing_)drawing_->add(1,c,X(x),Y(y),X(x+w)-X(x),Y(y+h)-Y(y));rect(X(x),Y(y),X(x+w)-X(x),Y(y+h)-Y(y),c);}
 void drawFastHLine(float x,float y,float w,uint16_t c){if(drawing_)drawing_->add(2,c,X(x),Y(y),X(x+w),Y(y));rect(X(x),Y(y),X(x+w)-X(x),1,c);}
 void drawFastVLine(float x,float y,float h,uint16_t c){if(drawing_)drawing_->add(2,c,X(x),Y(y),X(x),Y(y+h));rect(X(x),Y(y),1,Y(y+h)-Y(y),c);}
 void drawLine(float a,float b,float c,float d,uint16_t color){if(drawing_)drawing_->add(2,color,X(a),Y(b),X(c),Y(d));int x=X(a),y=Y(b),ex=X(c),ey=Y(d);int dx=std::abs(ex-x),sx=x<ex?1:-1,dy=-std::abs(ey-y),sy=y<ey?1:-1,err=dx+dy;for(;;){pixel(x,y,color);if(x==ex&&y==ey)break;int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}}
 void fillRoundRect(float a,float b,float w,float h,float radius,uint16_t color){if(drawing_)drawing_->add(3,color,X(a),Y(b),X(a+w)-X(a),Y(b+h)-Y(b),X(radius));int x=X(a),y=Y(b),ww=X(a+w)-x,hh=Y(b+h)-y,r=std::min({X(radius),ww/2,hh/2});for(int j=0;j<hh;j++)for(int i=0;i<ww;i++){int px=i<r?r-1-i:i>=ww-r?i-(ww-r):0,py=j<r?r-1-j:j>=hh-r?j-(hh-r):0;if(!px||!py||px*px+py*py<=r*r)pixel(x+i,y+j,color);}}
 void print(const char* text){const char* original=text;int start=cx_;for(;*text;text++){unsigned c=(unsigned char)*text;if(c<32||c>127)c=32;if(!largeFont_){rect(cx_,cy_,6*size_,8*size_,bg_);for(int x=0;x<5;x++)for(int y=0;y<8;y++)if(font[c*5+x]&(1<<y))rect(cx_+x*size_,cy_+y*size_,size_,size_,fg_);cx_+=6*size_;continue;}unsigned index=c-32;int w=widtbl_f16[index],stride=(w+6)>>3;auto* bits=chrtbl_f16[index];rect(cx_,cy_,w*size_,16*size_,bg_);for(int y=0;y<16;y++)for(int x=0;x<w-1;x++)if(bits[y*stride+x/8]&(0x80>>(x&7)))rect(cx_+x*size_,cy_+y*size_,size_,size_,fg_);cx_+=w*size_;}if(drawing_&&cx_>start){int height=(largeFont_?16:8)*size_;drawing_->add(1,bg_,start,cy_,cx_-start,height);drawing_->add(4,fg_,start,cy_,cx_-start,height,0,original);}}
 template<class... Args> void printf(const char* f,Args... args){char text[160];snprintf(text,sizeof text,f,args...);print(text);}
};
}
