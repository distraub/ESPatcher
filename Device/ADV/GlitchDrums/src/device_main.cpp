// SPDX-License-Identifier: GPL-3.0-only
// Firmware, editor and renderer have one owner. USB task only writes a mailbox.
#include <M5Cardputer.h>
#include <Preferences.h>
#include <algorithm>
#include <atomic>
#include <soc/rtc_cntl_reg.h>
#include <esp_memory_utils.h>
#include <esp_timer.h>
extern "C" uint32_t gdp_clock_us(void){return uint32_t(esp_timer_get_time());}
#include "device_api.h"
#include "device_controls.h"
#include "../../src/USBMIDIHost.hpp"
#include "../../src/USBMIDIMailbox.hpp"
#include "../../src/SerialMIDI.hpp"
#include "../../../../Instruments/GlitchDrums/upstream/src/themes.h"
static Preferences settings;
static adv::USBMIDIHost usb;static adv::USBMIDIMailbox midi;
static adv::SerialMIDI serialMIDI;
static constexpr unsigned rate=44100,frames=512;
static int16_t pcm[3][frames*2];static std::atomic<uint32_t> busy[3]{};
static unsigned nextBuffer=0,selectedKnob=3,volume=800,page=0,padBase=36;
static uint32_t lastDraw=0,lastReport=0,lastTurn=0,heldTurns=0,lastInput=0;
static unsigned drawPart=0;static uint32_t uiMax=0,dspMax=0,late=0,blocks=0,underruns=0;
static bool forceRedraw=true,failed=false,host=false,hostConfirm=false,previousHost=false,previousPanic=false;
static bool previousEnter=false,previousTab=false,previousPadLearn=false,learnPad=false;
static uint32_t previousNumbers=0,previousPages=0,lastHeartbeat=0;
static M5Canvas strip;
#if GD_EXTERNAL_ILI9341
#include "../../src/ExternalILI9341.hpp"
static adv::ExternalILI9341 externalDisplay;
static constexpr int uiWidth=320,stripHeight=40;
#else
static constexpr int uiWidth=240,stripHeight=24;
#endif
static lgfx::LGFX_Device& screen(){
#if GD_EXTERNAL_ILI9341
 return externalDisplay;
#else
 return M5Cardputer.Display;
#endif
}
// ESP32 publish/join for upstream's disjoint-lane job. Firmware state and FX
// stay on the owner core; worker never touches controls, storage or the LCD.
static TaskHandle_t renderWorker=nullptr;
static std::atomic<uint32_t> jobRequested{0},jobCompleted{0},workerStatus{0};
static void (*jobFunction)(uint32_t)=nullptr;static uint32_t jobArgument=0;
static void renderTask(void*){
 for(;;){
  ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
  uint32_t sequence=jobRequested.load(std::memory_order_acquire);
  if(jobFunction)jobFunction(jobArgument);
  jobCompleted.store(sequence,std::memory_order_release);
 }
}
extern "C" unsigned gd_parallel_status(void){return workerStatus.load(std::memory_order_acquire);}
extern "C" int gd_parallel_begin(void (*fn)(uint32_t),uint32_t arg){
 if(workerStatus.load()!=1||!renderWorker)return 0;
 uint32_t previous=jobRequested.load(std::memory_order_relaxed);
 if(jobCompleted.load(std::memory_order_acquire)!=previous)return 0;
 jobFunction=fn;jobArgument=arg;
 jobRequested.store(previous+1,std::memory_order_release);xTaskNotifyGive(renderWorker);return 1;
}
extern "C" int gd_parallel_join(void){
 uint32_t sequence=jobRequested.load(std::memory_order_relaxed),started=micros();
 while(jobCompleted.load(std::memory_order_acquire)!=sequence){
  // Fail closed: never return to mutate a lane that a timed-out worker might
  // still own. Reset stops both CPUs; playback is stopped after the reboot.
  if(uint32_t(micros()-started)>5000){workerStatus.store(4);ESP.restart();for(;;){}}
 }
 return 0;
}
extern "C" void gd_parallel_reject(void){workerStatus.store(5,std::memory_order_release);}

extern "C" int gdd_settings_load(void* data,unsigned bytes){if(settings.getBytesLength("project")!=bytes)return -1;return settings.getBytes("project",data,bytes)==bytes?0:-1;}
extern "C" int gdd_settings_save(const void* data,unsigned bytes){return settings.putBytes("project",data,bytes)==bytes?0:-1;}
static bool key(char c){return M5Cardputer.Keyboard.isKeyPressed(c)||M5Cardputer.Keyboard.isKeyPressed(char(c>='a'&&c<='z'?c-32:c));}
static void released(void*,const void* data,uint8_t){for(unsigned i=0;i<3;i++)if(data==pcm[i])busy[i].store(0,std::memory_order_release);}
static void fatal(const char* message){failed=true;M5Cardputer.Display.fillScreen(TFT_BLACK);M5Cardputer.Display.setCursor(2,2);M5Cardputer.Display.setTextColor(TFT_RED);M5Cardputer.Display.println(message);if(!host)Serial.println(message);}
static void receive(unsigned s,unsigned a,unsigned b){
 if(s==0xf8){lastHeartbeat=millis();return;}
 if(learnPad&&(s&0xf0)==0x90&&b){padBase=a;settings.putUInt("pad-base",a);learnPad=false;return;}
 // BeatStep's consecutive notes address eight lanes on MIDI channel 1.
 // Explicit channels 2..8 retain the original firmware's lane addressing.
 if(((s&0xf0)==0x90||(s&0xf0)==0x80)&&(s&15)==0&&a>=padBase&&a<padBase+16){
  unsigned pad=a-padBase;s=(s&0xf0)|(pad&7);a=60+12*(pad/8);
 }
 gdd_midi(s,a,b);
}
static void hostReceive(unsigned s,unsigned a,unsigned b){midi.push(s,a,b);}
static void hostPanic(){midi.panic.store(true,std::memory_order_release);}
static void hostTask(void*){adv::usbtrace::start();if(!usb.begin(hostReceive,hostPanic)){vTaskDelete(nullptr);return;}for(;;){usb.poll();vTaskDelay(1);}}
static void turn(int delta){
 static const unsigned encoder[]={0,0,1,2,3,4,5,6};
 if(selectedKnob==0){volume=std::clamp(int(volume)+delta*12,0,1023);gdd_master(volume);}
 else gdd_encoder(encoder[selectedKnob],delta);
}
static void inputs(){
 M5Cardputer.update();const auto& k=M5Cardputer.Keyboard.keysState();
 bool cancel=k.backspace||k.esc||key('`');bool hostKey=k.ctrl&&key('0');
 if(hostKey&&!previousHost){hostConfirm=true;screen().fillScreen(TFT_BLACK);screen().setCursor(3,20);screen().setTextColor(TFT_WHITE);screen().println(host?"Save USB log / reboot?":"Unplug Mac before Enter");screen().println("Enter: confirm  Del: cancel");}
 previousHost=hostKey;
 if(hostConfirm){
  gdd_keys(0);gdd_buttons(0);
  if(cancel){hostConfirm=false;drawPart=0;forceRedraw=true;}
  else if(k.enter){
   hostConfirm=false;forceRedraw=true;gdd_panic();
   if(host){adv::usbtrace::log("GlitchDrums exit on=%u off=%u drop=%u DSPmax=%u late=%u underruns=%u\n",unsigned(midi.noteOns.load()),unsigned(midi.noteOffs.load()),unsigned(midi.overflows.load()),dspMax,late,underruns);adv::usbtrace::persist();ESP.restart();}
   Serial.end();host=true;
   if(xTaskCreatePinnedToCore(hostTask,"gd-usb",6144,nullptr,2,nullptr,0)!=pdPASS)fatal("USB task allocation failed");
  }
  return;
 }
 bool panic=k.space||M5Cardputer.BtnA.isPressed();if(panic&&!previousPanic)gdd_panic();previousPanic=panic;
 unsigned numbers=0;for(unsigned i=0;i<8;i++)if(key(char('1'+i)))numbers|=1u<<i;
 unsigned edges=numbers&~previousNumbers;previousNumbers=numbers;
 if(k.fn){for(unsigned i=0;i<8;i++)if(edges&(1u<<i)){page=i;gdd_page(i);}}
 else if(k.opt){for(unsigned i=0;i<8;i++)if(edges&(1u<<i))gdd_lane(i);}
 else if(k.ctrl){for(unsigned i=3;i<7;i++)if(edges&(1u<<i))gdd_learn(i-3);}
 else {for(unsigned i=0;i<8;i++)if(edges&(1u<<i))selectedKnob=i;}
 const char* pageKeys="cvbnml";unsigned pages=0;
 for(unsigned i=0;i<6;i++)if(key(pageKeys[i]))pages|=1u<<i;
 if(!k.fn&&!k.ctrl)for(unsigned i=0;i<6;i++)if((pages&~previousPages)&(1u<<i)){page=i==5?7:i;gdd_page(page);}
 previousPages=pages;
 if(k.enter&&!previousEnter)gdd_confirm();previousEnter=k.enter;
 if(k.tab&&!previousTab)selectedKnob=(selectedKnob+1)%8;previousTab=k.tab;
 unsigned turns=(key(',')||k.left||key('.')||k.down?1:0)|(key('/')||k.right||key(';')||k.up?2:0);
 uint32_t now=millis();if(turns&&((turns!=heldTurns)||int32_t(now-lastTurn)>=0)){turn(turns&2?1:-1);lastTurn=now+(turns==heldTurns?80:350);}heldTurns=turns;
 bool padLearn=k.ctrl&&key('9');if(padLearn&&!previousPadLearn)learnPad=true;previousPadLearn=padLearn;
 if(learnPad&&cancel)learnPad=false;
 // Same piano mapping as AMSynth, starting at C4 (key 7 in the FM1 layout).
 static const char noteKeys[]="awsedftgyhujk";
 uint32_t notes=0;
 if(gdd_view()==1&&!k.fn&&!k.ctrl&&!k.opt){
  for(unsigned i=0;i<16;i++)if(key(gdd_sequence_keys[i]))notes|=1u<<gdd_step_keys[i];
 }else if(!k.fn&&!k.ctrl&&!k.opt&&!panic)for(unsigned i=0;i<13;i++)if(key(noteKeys[i]))notes|=1u<<(i+7);
 uint32_t buttons=(key('-')?1u<<12:0)|(key('=')?1u<<13:0)|(key('z')?1u<<0:0)|(key('x')?1u<<1:0);
 // Fn+S queues project save; Fn+E cycles envelope page as on the original panel.
 if(k.fn&&key('s'))buttons|=1u<<9;
 if(k.fn&&key('e'))buttons|=1u<<4;
 gdd_keys(notes);gdd_buttons(buttons);
}
static void pollMIDI(){
 if(host){
  if(midi.consumePanic())gdd_panic();uint32_t message;
  for(unsigned n=0;n<32&&midi.pop(message);n++)receive(message&255,(message>>8)&127,(message>>16)&127);
 }else{
  for(unsigned n=0;n<160&&Serial.available();n++){uint8_t byte=Serial.read();adv::usbtrace::maintenanceByte(byte);serialMIDI.feed(byte,millis(),receive);
   static char command[32];static unsigned length=0;
   if(byte=='\n'){
    command[length]=0;
    if(!strcmp(command,"GD PLAY")){gdd_transport(1);Serial.println("GD playing");}
    if(!strcmp(command,"GD MUTE")){gdd_master(0);Serial.println("GD muted");}
    if(!strcmp(command,"GD LEVEL")){volume=800;gdd_master(volume);Serial.println("GD original level");}
    if(!strcmp(command,"GD QUIET")){volume=200;gdd_master(volume);Serial.println("GD quiet");}
    if(!strcmp(command,"GD STOP")){gdd_transport(0);Serial.println("GD stopped");}
    length=0;
   }else if(byte>=32&&byte<127&&length<sizeof(command)-1)command[length++]=byte;
   else length=0;}
  if(lastHeartbeat&&millis()-lastHeartbeat>2500){lastHeartbeat=0;gdd_panic();}
 }
}
static void draw(){
 if(hostConfirm)return;
#if GD_EXTERNAL_ILI9341
 // At 10MHz a whole 40-row strip blocks for >20ms. Transfer only eight rows
 // per service slot, then return to the audio owner before sending more.
 static int flushLine=-1;
 if(flushLine>=0){
  screen().setClipRect(0,drawPart*stripHeight+flushLine,uiWidth,8);
  strip.pushSprite(&screen(),0,drawPart*stripHeight);screen().waitDMA();
  screen().clearClipRect();flushLine+=8;
  if(flushLine>=stripHeight){flushLine=-1;drawPart=(drawPart+1)%6;}
  return;
 }
#endif
 GDDState s;gdd_state(&s);
 if(!strcmp(s.labels[3],"CPU %"))snprintf(s.values[3],24,"%lu%% peak",(unsigned long)(dspMax*100/11610));
 static GDDState previous[6]{};static unsigned previousKnob=99;static bool painted[6]{};
 static unsigned lastTheme=999;static bool lastLearn=false,lastHost=false;
 if(forceRedraw||lastTheme!=s.theme){memset(painted,0,sizeof painted);forceRedraw=false;lastTheme=s.theme;}
 const auto& old=previous[drawPart];bool changed=!painted[drawPart];
 if(drawPart==0)changed|=s.playing!=old.playing||s.recording!=old.recording||s.lane!=old.lane||s.bpm!=old.bpm||s.page!=old.page||s.theme!=old.theme||strcmp(s.context,old.context);
 if(drawPart==1)changed|=s.step!=old.step||s.playing!=old.playing||s.lane!=old.lane||memcmp(s.steps,old.steps,16);
 if(drawPart==2)changed|=memcmp(s.scope,old.scope,sizeof s.scope)!=0;
 if(drawPart==3||drawPart==4){unsigned n=(drawPart-3)*2;changed|=memcmp(s.labels+n,old.labels+n,2*sizeof s.labels[0])||memcmp(s.values+n,old.values+n,2*sizeof s.values[0])||s.theme!=old.theme;}
 if(drawPart==5)changed|=previousKnob!=selectedKnob||strcmp(s.notice,old.notice)||lastLearn!=learnPad||lastHost!=host;
 if(!changed){drawPart=(drawPart+1)%6;return;}
 painted[drawPart]=true;previous[drawPart]=s;if(drawPart==5){previousKnob=selectedKnob;lastLearn=learnPad;lastHost=host;}
 auto& t=gd_themes[s.theme%GD_THEME_COUNT];
 auto color=[](uint16_t c){return c;};
 auto bg=color(t.bg),fg=color(t.text),accent=color(t.accent);
 strip.fillSprite(bg);strip.setTextSize(1);strip.setTextColor(fg,bg);strip.setCursor(3,2);
 static const char* names[]={"VOICE","SEQ","LFO","FX","GLOBAL","MIX","HOME","PUNCH","FX EDIT","PRESETS","PATTERNS","CHAIN","REMIX","PROFILE"};
 static const char* lanes[]={"KICK","SNARE","C HAT","O HAT","CLAP","PERC","GLITCH","ANALOG"};
 switch(drawPart){
 case 0:strip.setTextColor(accent,bg);strip.printf("GLITCHDRUMS / %s",names[s.page%14]);strip.setCursor(3,stripHeight==40?22:13);if(s.page==9||s.page==7||s.page==8)strip.printf("%.38s",s.context);else strip.printf("%s  %u BPM  %s%s",lanes[s.lane%8],s.bpm,s.playing?"PLAY":"STOP",s.recording?" REC":"");break;
 case 1:for(unsigned i=0;i<16;i++){uint16_t c=s.steps[i]?accent:color(t.surface);strip.fillRect(i*(uiWidth/16)+1,3,uiWidth/16-3,stripHeight==40?18:12,c);if(s.playing&&s.step==i)strip.drawRect(i*(uiWidth/16),2,uiWidth/16-1,stripHeight==40?20:14,fg);}strip.setCursor(3,stripHeight==40?29:18);strip.printf("Lane %u   Opt+1-8 selects lane",s.lane+1);break;
 case 2:for(unsigned i=1;i<64;i++){int a=std::clamp(stripHeight/2-int(s.scope[i-1])*(stripHeight/2-2)/32768,0,stripHeight-1),b=std::clamp(stripHeight/2-int(s.scope[i])*(stripHeight/2-2)/32768,0,stripHeight-1);strip.drawLine((i-1)*(uiWidth-1)/63,a,i*(uiWidth-1)/63,b,accent);}break;
 case 3:case 4:{unsigned start=(drawPart-3)*2;for(unsigned k=0;k<2;k++){unsigned n=start+k;strip.setCursor(3+k*(uiWidth/2),1);strip.printf("%u %.16s",n+4,s.labels[n]);strip.setCursor(3+k*(uiWidth/2),12);strip.setTextColor(accent,bg);strip.setTextSize(stripHeight==40?2:1);strip.printf(stripHeight==40?"%.12s":"%.18s",s.values[n]);strip.setTextSize(1);strip.setTextColor(fg,bg);}break;}
 case 5:strip.setCursor(3,0);if(learnPad)strip.print("LEARN: hit pad 1");
  else if(s.notice[0])strip.printf("%.39s",s.notice);
  else{static const char* knobNames[]={"LEVEL","SELECT","PAGE","CONTROL 1","CONTROL 2","CONTROL 3","CONTROL 4","PRESET"};strip.printf("K%u %s  %s",selectedKnob+1,knobNames[selectedKnob],host?"USB":"MAC");}break;
 }
 #if GD_EXTERNAL_ILI9341
 flushLine=0;
#else
 strip.pushSprite(&screen(),0,drawPart*stripHeight);drawPart=(drawPart+1)%6;
#endif
}
void setup(){
 REG_CLR_BIT(RTC_CNTL_USB_CONF_REG,RTC_CNTL_SW_HW_USB_PHY_SEL|RTC_CNTL_SW_USB_PHY_SEL|RTC_CNTL_USB_PAD_ENABLE);
 Serial.begin(115200);adv::usbtrace::restore();
 auto cfg=M5.config();cfg.internal_mic=false;cfg.internal_spk=true;cfg.fallback_board=m5::board_t::board_M5CardputerADV;
 M5Cardputer.begin(cfg,true);M5Cardputer.Display.setRotation(0);M5Cardputer.Display.setBrightness(100);
 if(M5.getBoard()!=m5::board_t::board_M5CardputerADV){fatal("Cardputer ADV required");return;}

#if GD_EXTERNAL_ILI9341
 if(!externalDisplay.begin(M5Cardputer.Display)){fatal("External screen init failed");return;}
 M5Cardputer.Display.fillScreen(TFT_BLACK);M5Cardputer.Display.setTextColor(TFT_WHITE);
 M5Cardputer.Display.setCursor(3,8);M5Cardputer.Display.println("ESPatcher / GlitchDrums");
 M5Cardputer.Display.println("External display 320 x 240");
 M5Cardputer.Display.println("1-8: knob   Tab: next");
 M5Cardputer.Display.println("C/V/B/N/M: screens");
 M5Cardputer.Display.println("Fn6: sequence   -: play");
#endif
 M5Cardputer.Mic.end();M5Cardputer.Speaker.end();
 settings.begin("glitchdrums",false);padBase=std::min<uint32_t>(settings.getUInt("pad-base",36),127);
 if(xTaskCreatePinnedToCore(renderTask,"gd-worker",6144,nullptr,6,&renderWorker,1)!=pdPASS){fatal("DSP worker startup failed");return;}
 workerStatus.store(1,std::memory_order_release);
 gdd_boot();gdd_master(volume);
 strip.setColorDepth(16);if(!strip.createSprite(uiWidth,stripHeight)){fatal("Display allocation failed");return;}
 auto speaker=M5Cardputer.Speaker.config();speaker.sample_rate=rate;speaker.task_pinned_core=1;speaker.task_priority=5;speaker.dma_buf_len=128;speaker.dma_buf_count=4;
 M5Cardputer.Speaker.config(speaker);M5Cardputer.Speaker.setBufferReleaseCallback(nullptr,released);
 if(!M5Cardputer.Speaker.begin()){fatal("Audio startup failed");return;}M5Cardputer.Speaker.setVolume(255);
 for(auto& cell:busy)if(!esp_ptr_internal(&cell)){fatal("Audio cells outside internal RAM");return;}
 Serial.printf("Display %dx%d, strip %d bytes\n",uiWidth,stripHeight*6,uiWidth*stripHeight*2);
 Serial.printf("GlitchDrums ADV prototype: 8 engines / 2 voices per synth / 44100 Hz; heap=%u\n",ESP.getFreeHeap());
}
void loop(){
 if(failed){delay(100);return;}
 if(workerStatus.load()>1){fatal("DSP worker validation failed");return;}
 // Prioritize filling DMA before bounded input/USB/UI service. One firmware owner.
 bool rendered=false;auto queued=M5Cardputer.Speaker.isPlaying(0);
 if(!busy[nextBuffer].load(std::memory_order_acquire)&&queued<2){
  if(blocks&&queued==0)underruns++;
  auto started=micros();
  for(unsigned offset=0;offset<frames;offset+=256)gdd_render(pcm[nextBuffer]+offset*2,256);unsigned elapsed=micros()-started;
  dspMax=std::max<uint32_t>(dspMax,elapsed);if(elapsed>11610)late++;blocks++;
  busy[nextBuffer].store(1,std::memory_order_release);
  if(!M5Cardputer.Speaker.playRaw(pcm[nextBuffer],frames*2,rate,true,1,0,false)){busy[nextBuffer].store(0);fatal("Audio queue failed");return;}
  nextBuffer=(nextBuffer+1)%3;rendered=true;
 }
 if(millis()-lastInput>=20){lastInput=millis();inputs();}
 pollMIDI();gdd_tick(millis());
 if(millis()-lastDraw>=10&&M5Cardputer.Speaker.isPlaying(0)>=1){lastDraw=millis();auto startUI=micros();draw();uiMax=std::max<uint32_t>(uiMax,micros()-startUI);}
 if(!host){adv::usbtrace::exportToMac();if(millis()-lastReport>=2000){lastReport=millis();Serial.printf("GD blocks=%u DSPmax=%uus late=%u underruns=%u heap=%u UImax=%uus worker=%u stack=%u\n",blocks,dspMax,late,underruns,ESP.getFreeHeap(),uiMax,unsigned(workerStatus.load()),unsigned(uxTaskGetStackHighWaterMark(renderWorker)));
#if GD_PORT_PROFILE
   Serial.printf("CPU=%u MHz PEAK_US",unsigned(getCpuFrequencyMhz()));
   for(unsigned i=0;i<13;i++)Serial.printf(" %lu",(unsigned long)gdd_profile(i));Serial.println();
#endif
 }}
 delay(rendered?0:1);
}
