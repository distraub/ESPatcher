// MIT. Portable preset-slot interaction; storage is supplied by the platform.
#pragma once
#include <array>
#include <algorithm>
#include "Preset.hpp"
namespace amsynth {
struct PresetKeys {unsigned numbers=0;bool up=false,down=false,left=false,right=false,refresh=false,enter=false,cancel=false;};
struct PresetMenu {
 enum Action {None,Scan,Save,Load,Verify,Export,Import,Name};
 bool open=false,saving=false,confirm=false;unsigned slot=0,cachedPages=0;
 std::array<bool,presetSlotCount> occupied{};std::array<std::array<char,33>,presetSlotCount> names{};PresetKeys previous{};Action pending=None;
 bool pageCached()const{return cachedPages&(1u<<(slot/8));}
 void scanned(){cachedPages|=1u<<(slot/8);}
 void invalidate(unsigned changedSlot){if(changedSlot<presetSlotCount)cachedPages&=~(1u<<(changedSlot/8));}
 bool confirmDiskOccupancy(bool exists){
  if(exists&&!occupied[slot]){occupied[slot]=true;confirm=true;return false;}return true;
 }
 void begin(bool save){open=true;saving=save;confirm=false;previous={};pending=pageCached()?None:Scan;}
 void input(PresetKeys keys){
  if(!open)return;
  if(keys.cancel&&!previous.cancel){open=false;pending=None;previous=keys;return;}
  unsigned beforePage=slot/8;
  unsigned edges=keys.numbers&~previous.numbers;
  for(unsigned i=0;i<8;i++)if(edges&(1u<<i)){slot=(slot/8)*8+i;confirm=false;break;}
  if(keys.up&&!previous.up){slot=(slot+presetSlotCount-1)%presetSlotCount;confirm=false;}
  if(keys.down&&!previous.down){slot=(slot+1)%presetSlotCount;confirm=false;}
  if(keys.left&&!previous.left){slot=(slot+presetSlotCount-8)%presetSlotCount;confirm=false;}
  if(keys.right&&!previous.right){slot=(slot+8)%presetSlotCount;confirm=false;}
  if(slot/8!=beforePage)pending=pageCached()?None:Scan;
  if(keys.refresh&&!previous.refresh){invalidate(slot);pending=Scan;confirm=false;}
  if(keys.enter&&!previous.enter&&pending==None){
   if(saving&&occupied[slot]&&!confirm)confirm=true;
   else {pending=saving?Save:Load;confirm=false;}
  }
  previous=keys;
 }
 template<class Canvas>void draw(Canvas& lcd,uint16_t accent,uint16_t text,uint16_t background,uint16_t surface)const{
  if(!open)return;
  lcd.setTextSize(1);
  lcd.fillRect(0,15,240,120,background);lcd.setTextColor(accent,background);lcd.setCursor(6,18);
  unsigned first=(slot/8)*8;
  lcd.printf("%s SD %02u-%02u / %u",saving?"SAVE":"LOAD",first+1,first+8,presetSlotCount);
  for(unsigned row=0;row<8;row++){
   unsigned i=first+row;int y=32+row*9;
   if(i==slot)lcd.fillRect(4,y-1,232,9,surface);
   lcd.setTextColor(i==slot?accent:text,i==slot?surface:background);lcd.setCursor(6,y);
   lcd.printf("%c%02u %.32s",i==slot?'>':' ',i+1,!pageCached()?"Reading...":occupied[i]?(names[i][0]?names[i].data():"Saved"):"Empty");
  }
  lcd.setTextColor(accent,background);lcd.setCursor(6,110);
  lcd.print(confirm?"Replace? Enter yes / Esc back":"1-8 / </> page / Tab refresh");
  lcd.setCursor(6,123);lcd.print(confirm?"Previous version kept as backup":"Enter confirm / Esc cancel");
 }
};
}
