#include "../Firmware/AMSynth/Preset.hpp"
#include "../Firmware/AMSynth/PresetMenu.hpp"
#include "../Device/ADV/src/ControlState.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
int main(){
 adv::Controls controls;amsynth::Preset p;p.parameters=controls.parameters;p.parameters[8]=1;p.engine=1;p.octave=6;p.scale=3;p.root=7;p.chord=4;p.padBase=48;
 p.parameters[21]=2;p.parameters[22]=-7;p.parameters[23]=-12.5f;p.parameters[24]=.45f;p.parameters[25]=-.2f;p.parameters[26]=.7f;p.parameters[27]=.6f;
 p.parameters[36]=.4f;p.parameters[37]=.6f;p.parameters[38]=3;p.parameters[39]=1;p.parameters[40]=5;p.parameters[41]=.3f;
 uint8_t bytes[amsynth::presetBytes];assert(amsynth::encodePreset(p,bytes));
 amsynth::Preset restored;assert(amsynth::decodePreset(bytes,sizeof bytes,restored));assert(restored.engine==1&&restored.parameters[8]==0&&restored.octave==6&&restored.scale==3&&restored.root==7&&restored.chord==4&&restored.padBase==48);
 for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++)if(i!=8)assert(restored.parameters[i]==p.parameters[i]);
 auto unchanged=restored;
 assert(!amsynth::decodePreset(bytes,sizeof bytes-1,restored));
 for(unsigned i=0;i<sizeof bytes;i++){bytes[i]^=1;assert(!amsynth::decodePreset(bytes,sizeof bytes,restored));bytes[i]^=1;}
 // A valid CRC cannot bypass semantic bounds, including NaN and unsupported engines.
 amsynth::presetPut(bytes+180,2);amsynth::presetPut(bytes+204,amsynth::presetCRC(bytes,204));assert(!amsynth::decodePreset(bytes,sizeof bytes,restored));
 assert(restored.engine==unchanged.engine&&restored.parameters==unchanged.parameters);
 assert(amsynth::encodePreset(p,bytes));amsynth::presetPut(bytes+12,0x7fc00000);amsynth::presetPut(bytes+204,amsynth::presetCRC(bytes,204));assert(!amsynth::decodePreset(bytes,sizeof bytes,restored));
 p.parameters[3]=std::numeric_limits<float>::infinity();assert(!amsynth::encodePreset(p,bytes));
 // Version 1 files load with oscillator 2 off, preserving all original fields.
 uint8_t old[amsynth::legacyPresetBytes]{};memcpy(old,"ES1AMPR1",8);amsynth::presetPut(old+8,1);
 for(unsigned i=0;i<19;i++){uint32_t bits;float v=controls.parameters[i];memcpy(&bits,&v,4);amsynth::presetPut(old+12+i*4,bits);}
 uint32_t values[]={0,4,0,0,0,36};for(unsigned i=0;i<6;i++)amsynth::presetPut(old+88+i*4,values[i]);amsynth::presetPut(old+112,amsynth::presetCRC(old,112));
 assert(amsynth::decodePreset(old,sizeof old,restored));assert(restored.parameters[24]==0&&restored.parameters[22]==0&&restored.parameters[23]==0);
 // Version 2 files retain the second oscillator and disable new shaping controls.
 p.parameters=controls.parameters;p.parameters[21]=1;p.parameters[22]=7;p.parameters[23]=-12.5f;p.parameters[24]=.5f;assert(amsynth::encodePreset(p,bytes));
 uint8_t previous[amsynth::previousPresetBytes]{};memcpy(previous,"ES1AMPR2",8);amsynth::presetPut(previous+8,2);memcpy(previous+12,bytes+12,25*4);memcpy(previous+112,bytes+180,24);amsynth::presetPut(previous+136,amsynth::presetCRC(previous,136));
 assert(amsynth::decodePreset(previous,sizeof previous,restored));assert(restored.parameters[24]==.5f&&restored.parameters[23]==-12.5f&&restored.parameters[25]==0&&restored.parameters[26]==0&&restored.parameters[27]==0);
 // Versions 3-5 preserve their existing fields and default new routing/sync.
 for(unsigned version=3;version<=6;version++){
  unsigned count=version==3?28:version==4?36:version==5?38:41,total=12+count*4+28;
  uint8_t legacy[204]{};char magic[9];snprintf(magic,sizeof magic,"ES1AMPR%u",version);memcpy(legacy,magic,8);amsynth::presetPut(legacy+8,version);
  memcpy(legacy+12,bytes+12,count*4);memcpy(legacy+12+count*4,bytes+180,24);amsynth::presetPut(legacy+total-4,amsynth::presetCRC(legacy,total-4));
  assert(amsynth::decodePreset(legacy,total,restored));assert(restored.parameters[41]==0&&(version>=6||(restored.parameters[38]==0&&restored.parameters[39]==0&&restored.parameters[40]==2)));
 }
 // Occupied slots require a second Enter edge; holding Enter cannot overwrite.
 amsynth::PresetMenu menu;menu.begin(true);menu.pending=amsynth::PresetMenu::None;menu.occupied[0]=true;
 amsynth::PresetKeys keys;keys.enter=true;menu.input(keys);assert(menu.confirm&&menu.pending==amsynth::PresetMenu::None);
 menu.input(keys);assert(menu.pending==amsynth::PresetMenu::None);
 menu.input({});menu.input(keys);assert(menu.pending==amsynth::PresetMenu::Save);
 menu.begin(false);menu.pending=amsynth::PresetMenu::None;keys={};keys.numbers=128;menu.input(keys);assert(menu.slot==7);menu.input({});keys={};keys.enter=true;menu.input(keys);assert(menu.pending==amsynth::PresetMenu::Load);
 menu.begin(true);keys={};keys.cancel=true;menu.input(keys);assert(!menu.open&&menu.pending==amsynth::PresetMenu::None);
 // Page navigation, local number keys, slot64 wrap and page-change confirmation.
 menu.begin(false);menu.pending=amsynth::PresetMenu::None;menu.slot=0;keys={};keys.left=true;menu.input(keys);assert(menu.slot==56);
 menu.input({});keys={};keys.numbers=128;menu.input(keys);assert(menu.slot==63);
 menu.input({});keys={};keys.down=true;menu.input(keys);assert(menu.slot==0);
 menu.input({});keys={};keys.up=true;menu.input(keys);assert(menu.slot==63);
 menu.input({});keys={};keys.right=true;menu.input(keys);assert(menu.slot==7);
 menu.input({});menu.confirm=true;keys={};keys.right=true;menu.input(keys);assert(menu.slot==15&&!menu.confirm);
 menu.input({});keys={};keys.cancel=keys.enter=true;menu.input(keys);assert(!menu.open&&menu.pending==amsynth::PresetMenu::None);
 // Cached pages reopen without SD; unseen pages scan once; refresh and writes invalidate.
 amsynth::PresetMenu cached;cached.begin(false);assert(cached.pending==amsynth::PresetMenu::Scan);
 cached.occupied[0]=true;snprintf(cached.names[0].data(),33,"Liquid Motion");cached.scanned();cached.pending=amsynth::PresetMenu::None;
 cached.open=false;cached.begin(true);assert(cached.pending==amsynth::PresetMenu::None&&cached.occupied[0]&&!strcmp(cached.names[0].data(),"Liquid Motion"));
 keys={};keys.right=true;cached.input(keys);assert(cached.slot==8&&cached.pending==amsynth::PresetMenu::Scan);cached.scanned();cached.pending=amsynth::PresetMenu::None;
 cached.input({});keys={};keys.left=true;cached.input(keys);assert(cached.slot==0&&cached.pending==amsynth::PresetMenu::None);
 cached.input({});keys={};keys.refresh=true;cached.input(keys);assert(!cached.pageCached()&&cached.pending==amsynth::PresetMenu::Scan);cached.scanned();cached.pending=amsynth::PresetMenu::None;
 cached.invalidate(10);assert(cached.pageCached());cached.invalidate(0);assert(!cached.pageCached());
 // A page awaiting scanning cannot load or overwrite an apparent empty row.
 cached.begin(false);assert(cached.pending==amsynth::PresetMenu::Scan);keys={};keys.enter=true;cached.input(keys);assert(cached.pending==amsynth::PresetMenu::Scan);
 // Cache says empty but a swapped card contains a preset: first save must not write.
 amsynth::PresetMenu changed;changed.begin(true);changed.scanned();changed.pending=amsynth::PresetMenu::None;
 assert(!changed.confirmDiskOccupancy(true)&&changed.confirm&&changed.occupied[0]);
 keys={};keys.enter=true;changed.input(keys);assert(changed.pending==amsynth::PresetMenu::Save&&changed.confirmDiskOccupancy(true));
 // Global's fourth menu item opens brightness and Enter returns to the menu.
 adv::Controls viaMenu;adv::Input menuInput;viaMenu.nav.go(gs::Page::Global);viaMenu.nav.menu=3;
 menuInput.navigation.enter=true;viaMenu.scan(menuInput,0,[](adv::Event){});assert(viaMenu.nav.section==4&&viaMenu.brightnessEditing);
 menuInput.navigation.enter=false;viaMenu.scan(menuInput,1,[](adv::Event){});menuInput.navigation.enter=true;viaMenu.scan(menuInput,2,[](adv::Event){});assert(viaMenu.nav.section==0&&!viaMenu.brightnessEditing);
 // Global brightness is independent of all sound parameters, with repeat/fine/bounds.
 auto emit=[](adv::Event){};adv::Input in;auto sound=controls.parameters;
 in.brightness=true;controls.scan(in,0,emit);assert(!controls.brightnessEditing);
 controls.nav.go(gs::Page::Global);in.brightness=false;controls.scan(in,1,emit);in.brightness=true;controls.scan(in,2,emit);assert(controls.brightnessEditing);in.brightness=false;in.navigation.down=true;controls.scan(in,10,emit);assert(controls.brightness==55&&controls.parameters==sound);
 controls.scan(in,100,emit);assert(controls.brightness==55);controls.scan(in,411,emit);assert(controls.brightness==50);
 in.navigation.down=false;controls.scan(in,420,emit);in.navigation.up=true;in.navigation.fine=true;controls.scan(in,430,emit);assert(controls.brightness==51&&controls.parameters==sound);
 controls.brightness=100;in.navigation.up=false;controls.scan(in,440,emit);in.navigation.up=true;controls.scan(in,450,emit);assert(controls.brightness==100);
 in.navigation.pageKey=0;controls.scan(in,460,emit);assert(!controls.brightnessEditing);
 puts("AMSynth presets: round-trip, corruption/semantic rejection, overwrite confirmation, and brightness isolation passed");
}
