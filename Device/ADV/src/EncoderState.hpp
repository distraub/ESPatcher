#pragma once
#include <cstdint>
#include <algorithm>
namespace adv {
// Counter baselines prevent a jump at boot. Four quadrature counts per detent.
struct EncoderState {
 uint32_t previous=0;int remainder=0;bool initialized=false;
 int update(uint32_t value){if(!initialized){previous=value;initialized=true;return 0;}uint32_t bits=value-previous;previous=value;int64_t delta=bits<=0x7fffffffu?int64_t(bits):int64_t(bits)-0x100000000ll;
 if(delta>128||delta< -128){remainder=0;return 0;}remainder+=int(delta);int steps=std::clamp(remainder/4,-8,8);remainder-=steps*4;if(remainder>3||remainder< -3)remainder=0;return steps;}
};
}
