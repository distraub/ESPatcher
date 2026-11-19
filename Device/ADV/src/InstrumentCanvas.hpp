// SPDX-License-Identifier: MIT
#pragma once
#include <M5GFX.h>
#include <cmath>
namespace adv {
// Reflow logical instrument coordinates before rasterization; never rescale
// rendered pixels. Text uses an actual native font on the larger display.
class InstrumentCanvas {
 M5Canvas& canvas_;
 bool external_;
 int x(float v)const{return std::lround(v*(external_?320.f/240.f:1.f));}
 int y(float v)const{return std::lround(v*(external_?240.f/135.f:1.f));}
public:
 InstrumentCanvas(M5Canvas& c,bool external):canvas_(c),external_(external){}
 void startWrite(){canvas_.startWrite();if(external_)canvas_.setFont(&fonts::Font2);else canvas_.setFont(&fonts::Font0);}
 void endWrite(){canvas_.endWrite();}
 void fillScreen(uint16_t c){canvas_.fillScreen(c);}
 void setTextWrap(bool v){canvas_.setTextWrap(v);}
 void setTextSize(int v){canvas_.setTextSize(v);}
 void setTextColor(uint16_t a,uint16_t b){canvas_.setTextColor(a,b);}
 void setCursor(float a,float b){canvas_.setCursor(x(a),y(b));}
 template<class... Args> auto printf(const char* f,Args... args){return canvas_.printf(f,args...);}
 template<class T> auto print(T v){return canvas_.print(v);}
 void drawFastHLine(float a,float b,float w,uint16_t c){canvas_.drawFastHLine(x(a),y(b),x(a+w)-x(a),c);}
 void drawFastVLine(float a,float b,float h,uint16_t c){canvas_.drawFastVLine(x(a),y(b),y(b+h)-y(b),c);}
 void drawLine(float a,float b,float c,float d,uint16_t color){canvas_.drawLine(x(a),y(b),x(c),y(d),color);}
 void fillRect(float a,float b,float w,float h,uint16_t c){canvas_.fillRect(x(a),y(b),x(a+w)-x(a),y(b+h)-y(b),c);}
 void fillRoundRect(float a,float b,float w,float h,float r,uint16_t c){canvas_.fillRoundRect(x(a),y(b),x(a+w)-x(a),y(b+h)-y(b),x(r),c);}
};
}
