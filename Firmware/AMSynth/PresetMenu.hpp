// MIT. Portable preset-slot interaction; storage is supplied by the platform.
#pragma once
#include <array>
#include <algorithm>
namespace amsynth {
struct PresetKeys {unsigned numbers=0;bool up=false,down=false,enter=false,cancel=false;};
struct PresetMenu {
 enum Action {None,Scan,Save,Load,Verify,Export,Import};
 bool open=false,saving=false,confirm=false;unsigned slot=0;
 std::array<bool,8> occupied{};PresetKeys previous{};Action pending=None;
 void begin(bool save){open=true;saving=save;confirm=false;previous={};pending=Scan;}
 void input(PresetKeys keys){
  if(!open)return;
  if(keys.cancel&&!previous.cancel){open=false;pending=None;}
  unsigned edges=keys.numbers&~previous.numbers;
  for(unsigned i=0;i<8;i++)if(edges&(1u<<i)){slot=i;confirm=false;break;}
  if(keys.up&&!previous.up){slot=(slot+7)%8;confirm=false;}
  if(keys.down&&!previous.down){slot=(slot+1)%8;confirm=false;}
  if(keys.enter&&!previous.enter&&pending==None){
   if(saving&&occupied[slot]&&!confirm)confirm=true;
   else {pending=saving?Save:Load;confirm=false;}
  }
  previous=keys;
 }
 template<class Canvas>void draw(Canvas& lcd,uint16_t accent,uint16_t text,uint16_t background,uint16_t surface)const{
  if(!open)return;
  lcd.fillRect(0,15,240,120,background);lcd.setTextColor(accent,background);lcd.setCursor(6,18);
  lcd.print(saving?"SAVE PRESET / SD":"LOAD PRESET / SD");
  for(unsigned i=0;i<8;i++){
   unsigned row=i%4,col=i/4;int x=6+col*117,y=37+row*17;
   if(i==slot)lcd.fillRect(x-2,y-2,113,15,surface);
   lcd.setTextColor(i==slot?accent:text,i==slot?surface:background);lcd.setCursor(x,y);
   lcd.printf("%c %u %s",i==slot?'>':' ',i+1,occupied[i]?"Saved":"Empty");
  }
  lcd.setTextColor(accent,background);lcd.setCursor(6,110);
  lcd.print(confirm?"Replace? Enter yes / Esc back":"1-8 / arrows select");
  lcd.setCursor(6,123);lcd.print(confirm?"Previous version kept as backup":"Enter confirm / Esc cancel");
 }
};
}
