#include "../src/PhysicalKeyNumbers.hpp"
#include "../src/ControlState.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
 std::array<bool,8> functions{};
 // Modifier-only and unrelated keys never synthesize physical knob presses.
 for(char only:{'\0','\t','\r','c','s','l','9','0'})assert(adv::physicalKeyNumbers(functions,[&](char key){assert(strchr("12345678!@#$%^&*",key));return key==only;})==0);
 for(unsigned n=0;n<8;n++){
  assert(adv::physicalKeyNumbers(functions,[&](char k){return k==char('1'+n);})==(1u<<n));
  assert(adv::physicalKeyNumbers(functions,[&](char k){return k=="!@#$%^&*"[n];})==(1u<<n));
 }
 for(unsigned mask=0;mask<256;mask++){for(unsigned i=0;i<8;i++)functions[i]=mask&(1u<<i);assert(adv::physicalKeyNumbers(functions,[](char){return false;})==mask);}
 functions.fill(false);adv::Controls controls;adv::Input in;
 // Ctrl alone contributes no learn-number mask; Tab still advances selection.
 in.navigation.numbers=adv::physicalKeyNumbers(functions,[](char){return false;});assert(in.navigation.numbers==0);
 auto emit=[](adv::Event){};controls.scan(in,0,emit);int before=controls.nav.selected();in.navigation.tab=true;controls.scan(in,1,emit);assert(controls.nav.selected()==(before+1)%8);
 puts("Physical keys: eight number/shift/F keys, all masks, modifier-only silence and Tab navigation passed");
}
