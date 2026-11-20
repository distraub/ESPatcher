// MIT. Eight physical controls; independent of SD preset-library capacity.
#pragma once
#include <array>
namespace adv {
template<class Pressed>unsigned physicalKeyNumbers(const std::array<bool,8>& functions,Pressed&& pressed){
 constexpr char shifted[]="!@#$%^&*";unsigned mask=0;
 for(unsigned slot=0;slot<functions.size();slot++)if(pressed(char('1'+slot))||pressed(shifted[slot])||functions[slot])mask|=1u<<slot;
 return mask;
}
}
