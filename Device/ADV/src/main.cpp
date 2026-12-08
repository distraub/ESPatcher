#include "../../../Core/PageMIDIMap.hpp"
#include "PhysicalKeyNumbers.hpp"
#include "../../../Firmware/AMSynth/PresetTransfer.hpp"
#include <Arduino.h>
#include <Preferences.h>
#include "SDStartupCheck.hpp"
#include "SDPresets.hpp"
#include "../../../Firmware/AMSynth/PresetMenu.hpp"
#include <M5Cardputer.h>
#include <atomic>
#if defined(GS_REQUIRE_USB_HUBS)
#include <soc/rtc_cntl_reg.h>
#endif
#if defined(GS_INTERNAL_RAM_ATOMICS)
#include <esp_memory_utils.h>
#endif
#include <cmath>
#include "ControlState.hpp"
#include "../../../Runtime/SoftwareCanvas.hpp"
#include "../../../Firmware/AMSynth/DeviceUI.hpp"
#include "../../../Firmware/AMSynth/GuideUI.hpp"
#include "../../../Firmware/AMSynth/DirtyDelay.hpp"
#ifndef GS_EXTERNAL_ILI9341
#define GS_EXTERNAL_ILI9341 0
#endif
#if GS_EXTERNAL_ILI9341
#include "ExternalILI9341.hpp"
static adv::ExternalILI9341 externalDisplay;
#include "DisplayTiles.hpp"
static adv::DisplayTiles displayTiles;
static uint16_t externalTile[adv::DisplayTiles::tileWidth*adv::DisplayTiles::tileHeight];

static int externalLine=-1;
static uint32_t displayMaxUs=0,displayFrames=0;
#endif
#include "SerialMIDI.hpp"
#include "IncomingPerformance.hpp"
#include "NeoTrellis.hpp"
#include "NeoTrellisPerformance.hpp"
#include "GroveEncoder.hpp"
#include "EncoderControls.hpp"
#include "USBMIDIHost.hpp"
#include "USBMIDIMailbox.hpp"
#include "../../../Core/MIDIMap.hpp"
#include "../../../Core/Scope.hpp"
#include "../../../Firmware/lfo.h"

extern "C" {
uint32_t analog_lfo_status(void);uint32_t analog_arp_status(void);uint32_t analog_voice_limit(void);uint32_t analog_active_voices(void);void analog_init(uint32_t);void analog_note(uint32_t,uint32_t);void analog_parameter(uint32_t,float);void analog_panic(void);float *analog_render(uint32_t);
uint32_t bell_lfo_status(void);uint32_t bell_arp_status(void);uint32_t bell_voice_limit(void);uint32_t bell_active_voices(void);void bell_init(uint32_t);void bell_note(uint32_t,uint32_t);void bell_parameter(uint32_t,float);void bell_panic(void);float *bell_render(uint32_t);
}
struct Instrument {
    void (*init)(uint32_t);void (*note)(uint32_t,uint32_t);void (*parameter)(uint32_t,float);void (*panic)();float *(*render)(uint32_t);uint32_t (*activeVoices)();uint32_t (*arpStatus)();uint32_t (*lfoStatus)();
};
static const Instrument instruments[]={
    {analog_init,analog_note,analog_parameter,analog_panic,analog_render,analog_active_voices,analog_arp_status,analog_lfo_status},
    {bell_init,bell_note,bell_parameter,bell_panic,bell_render,bell_active_voices,bell_arp_status,bell_lfo_status}
};
static_assert(ARDUINO_RUNNING_CORE==0,"UI must run on core 0");
#if defined(GS_INTERNAL_RAM_ATOMICS) && CONFIG_STDATOMIC_S32C1I_SPIRAM_WORKAROUND
static_assert(sizeof(std::atomic<uint32_t>)==4,"Internal RAM atomic path requires 32-bit cells");
#else
static_assert(std::atomic<uint32_t>::is_always_lock_free,"Control indices must be lock free");
#endif
static constexpr unsigned queueSize=64,bufferCount=3;
static adv::Event events[queueSize];
static std::atomic<uint32_t> written{0},readIndex{0},overflows{0},forcePanic{0},resync{0};
static std::atomic<uint32_t> renderMaxUs{0},lateBlocks{0},starvations{0},audioError{0},voiceCount{0},arpStatus{0},lfoStatus{0};
// Explicit maintenance benchmark. DSP renders real voices; speaker gets silence.
static std::atomic<uint32_t> oscillatorBenchmark{0}; // 1 requested, 2 running, 3 ready
static constexpr unsigned oscillatorBenchmarkCases=48;
static unsigned benchmarkEngine(unsigned i){return i>=40?((i-40)%4>=2):i>=36?(i>=38):i>=28?1:0;}
static unsigned benchmarkShape(unsigned i){return i>=40?((i-40)%4>=2?2:3):i>=36?(i>=38?2:3):i>=28?2:(i%14)/2;}
static unsigned benchmarkShape2(unsigned i){return i>=36?3:i>=28?((i-28)%4<2?3:5):benchmarkShape(i);}
static bool benchmarkHigh(unsigned i){return i>=36?(i&1):(i>=14&&i<28)||i>=32;}
struct OscillatorTimings {uint32_t maximum[oscillatorBenchmarkCases]{},sum[oscillatorBenchmarkCases]{},blocks[oscillatorBenchmarkCases]{},voices[oscillatorBenchmarkCases]{};} oscillatorTimings;
static int16_t pcm[bufferCount][adv::blockFrames];
static std::atomic<uint32_t> bufferBusy[bufferCount]{};
static adv::Controls controls;
static Preferences preferences;
static amsynth::DirtyDelay dirtyDelay;
static void enqueue(adv::Event e);
static gs::MIDIMap midiMap;static gs::PageMIDIMap pageMIDIMap;
static adv::SerialMIDI serialMIDI;
static uint32_t midiLastPacket=0;
static bool midiConnected=false,midiSavePending=false,performanceSavePending=false;
static adv::IncomingPerformance incomingPerformance;
static adv::NeoTrellis neoTrellis;
static adv::GroveEncoder groveEncoder;
static adv::NeoTrellisPerformance neoPerformance;
static int midiLastLearn=-1;
static bool learningPadBase=false;
static adv::USBMIDIHost usbMIDIHost;
static adv::USBMIDIMailbox usbMIDIMailbox;
static bool usbHostSelected=false,usbHostConfirm=false;
static void midiPanic(){
    enqueue({adv::Kind::Panic,0,0});incomingPerformance.clear();
    controls.midi.fill(-1);for(auto& notes:controls.chordMidi)notes.fill(-1);controls.noteOwners.fill(0);
}
static bool themeSavePending=false;
static gs::Scope scope;
// Do not capture the display reference during cross-unit static initialization.
static M5Canvas screen;
static bool failed=false,dirty=true;
static amsynth::PresetMenu presetMenu;
static bool presetWasOpen=false;
static char presetMessage[48]{};static uint32_t presetMessageUntil=0;
static bool brightnessSavePending=false;static uint32_t brightnessChangedAt=0;
static void presetSerialByte(uint8_t byte);
static void servicePresets();
static uint32_t lastFrame=0,lastReport=0;

// UI thread is the only producer; DSP task is the only consumer.
static void enqueue(adv::Event e){
    if(e.kind==adv::Kind::Panic){incomingPerformance.clear();neoPerformance.clear();}
    auto w=written.load(std::memory_order_relaxed);
    if(w-readIndex.load(std::memory_order_acquire)>=queueSize){overflows.fetch_add(1);forcePanic.store(1);return;}
    events[w%queueSize]=e;written.store(w+1,std::memory_order_release);
}
// Called by M5Unified's playback task when a buffer is no longer referenced.
static void releaseBuffer(void*,const void* data,uint8_t){
    for(unsigned i=0;i<bufferCount;i++)if(data==pcm[i]){bufferBusy[i].store(0,std::memory_order_release);break;}
}
static void audioTask(void*){
    int active=0;unsigned fadeRemaining=0,buffer=0;
    float fadeFrom=0,lastSample=0;
    float scopeBlock[adv::blockFrames]{};
    std::array<float,AMSYNTH_PARAMETER_COUNT> params{};
    std::copy(amsynth_parameter_default,amsynth_parameter_default+AMSYNTH_PARAMETER_COUNT,params.begin());
    dirtyDelay.reset(adv::sampleRate);
    for(auto& synth:instruments){synth.init(adv::sampleRate);for(unsigned p=0;p<AMSYNTH_PARAMETER_COUNT;p++)synth.parameter(p,params[p]);}
    unsigned benchmarkCase=0,benchmarkBlock=0;
    std::array<float,AMSYNTH_PARAMETER_COUNT> benchmarkParams{};
    for(;;){
        // Backpressure: never overwrite memory still owned by the playback task.
        if(bufferBusy[buffer].load(std::memory_order_acquire)||M5Cardputer.Speaker.isPlaying(0)>=2){vTaskDelay(1);continue;}
        auto start=micros();
        if(forcePanic.exchange(0)){
            dirtyDelay.panic();for(auto& synth:instruments)synth.panic();readIndex.store(written.load(std::memory_order_acquire),std::memory_order_release);resync.store(1);
        }
        auto r=readIndex.load(std::memory_order_relaxed),w=written.load(std::memory_order_acquire);
        unsigned consumed=0;
        while(r!=w&&consumed++<queueSize){
            auto e=events[r++%queueSize];
            switch(e.kind){
                case adv::Kind::Note:if(e.value>0)dirtyDelay.wake();instruments[active].note(e.index,unsigned(e.value));break;
                case adv::Kind::Parameter:if(e.index<AMSYNTH_PARAMETER_COUNT){if(e.index>=28&&e.index<=35&&e.value!=params[e.index])dirtyDelay.wake();params[e.index]=e.value;instruments[active].parameter(e.index,e.value);}break;
                case adv::Kind::Panic:dirtyDelay.panic();instruments[active].panic();break;
                case adv::Kind::Instrument:
                    if(e.index<2){instruments[active].panic();active=e.index;dirtyDelay.reset(adv::sampleRate);instruments[active].init(adv::sampleRate);for(unsigned p=0;p<AMSYNTH_PARAMETER_COUNT;p++)instruments[active].parameter(p,params[p]);fadeRemaining=128;fadeFrom=lastSample;}
                    break;
            }
        }
        readIndex.store(r,std::memory_order_release);
        if(oscillatorBenchmark.load(std::memory_order_acquire)==1){
            oscillatorTimings={};benchmarkCase=benchmarkBlock=0;oscillatorBenchmark.store(2,std::memory_order_release);
        }
        bool benchmarking=oscillatorBenchmark.load(std::memory_order_relaxed)==2;
        unsigned rendered=active;
        if(benchmarking){
            rendered=benchmarkEngine(benchmarkCase);
            if(benchmarkBlock==0){
                std::array<float,AMSYNTH_PARAMETER_COUNT> test{{1,.005f,3,12500,.4f,1,20,1,0,0,4,.5f,4,0,300,7,0,1,1}};
                test[36]=.2f;test[37]=1;
                test[0]=benchmarkShape(benchmarkCase);test[21]=benchmarkShape2(benchmarkCase);test[22]=7;test[23]=50;test[24]=(benchmarkCase>=36||(benchmarkCase&1))?.5f:0;
                if(benchmarkCase>=36){test[25]=.1f;test[26]=1;test[27]=1;}
                if(benchmarkCase>=40){test[28]=.2f;test[29]=1.08f;test[30]=1;test[31]=1;test[32]=1;test[33]=1;test[34]=1;test[35]=1;}
                if(benchmarkCase>=44){test[38]=3;test[39]=1;test[40]=2;}
                benchmarkParams=test;dirtyDelay.reset(adv::sampleRate);
                instruments[rendered].init(adv::sampleRate);
                for(unsigned p=0;p<test.size();p++)instruments[rendered].parameter(p,test[p]);
                for(unsigned note:benchmarkHigh(benchmarkCase)?std::array<unsigned,4>{108,115,120,127}:std::array<unsigned,4>{48,60,67,76})instruments[rendered].note(note,100);
            }
            start=micros(); // omit one-time setup from steady-state block timing
        }
        float *samples=instruments[rendered].render(adv::blockFrames);
        dirtyDelay.process(samples,adv::blockFrames,benchmarking?benchmarkParams.data():params.data());
        voiceCount.store(instruments[active].activeVoices());arpStatus.store(instruments[active].arpStatus());lfoStatus.store(instruments[active].lfoStatus());
        for(unsigned i=0;i<adv::blockFrames;i++){
            float sample=!benchmarking&&samples&&std::isfinite(samples[i])?std::clamp(samples[i],-.9f,.9f):0;
            if(fadeRemaining){float old=fadeRemaining/128.f;sample=sample*(1-old)+fadeFrom*old;--fadeRemaining;}
            pcm[buffer][i]=int16_t(sample*32767.f);lastSample=sample;scopeBlock[i]=sample;
        }
        scope.push(scopeBlock,adv::blockFrames);
        uint32_t elapsed=micros()-start;
        if(benchmarking){
            if(benchmarkBlock>=16){auto& timings=oscillatorTimings;timings.maximum[benchmarkCase]=std::max(timings.maximum[benchmarkCase],elapsed);timings.sum[benchmarkCase]+=elapsed;timings.blocks[benchmarkCase]++;timings.voices[benchmarkCase]=instruments[rendered].activeVoices();}
            if(++benchmarkBlock==80){benchmarkBlock=0;if(++benchmarkCase==oscillatorBenchmarkCases){
                for(auto& synth:instruments){synth.init(adv::sampleRate);for(unsigned p=0;p<params.size();p++)synth.parameter(p,params[p]);}
                dirtyDelay.reset(adv::sampleRate);oscillatorBenchmark.store(3,std::memory_order_release);
            }}
        }
        if(elapsed>renderMaxUs.load())renderMaxUs.store(elapsed);
        if(elapsed>adv::blockFrames*1000000u/adv::sampleRate)lateBlocks.fetch_add(1);
        if(!M5Cardputer.Speaker.isPlaying(0))starvations.fetch_add(1);
        bufferBusy[buffer].store(1,std::memory_order_release);
        if(!M5Cardputer.Speaker.playRaw(pcm[buffer],adv::blockFrames,adv::sampleRate,false,1,0,false)){
            bufferBusy[buffer].store(0,std::memory_order_release);audioError.store(1);
            for(auto& synth:instruments)synth.panic();vTaskDelay(pdMS_TO_TICKS(5));
        }
        buffer=(buffer+1)%bufferCount;
    }
}
static void receiveMIDI(unsigned status,unsigned a,unsigned b){
    if(oscillatorBenchmark.load()||presetMenu.open||presetMenu.pending!=amsynth::PresetMenu::None)return;
    midiLastPacket=millis();midiConnected=true;
    unsigned type=status&0xf0;
    if(type==0x90||type==0x80){
        if(learningPadBase&&type==0x90&&b>0){
            controls.padBase=int(a);learningPadBase=false;performanceSavePending=true;dirty=true;
            if(!usbHostSelected)Serial.printf("Pad start learned: MIDI %u\n",a);return;
        }
        incomingPerformance.receive(status&15,a,b,type==0x90&&b>0,controls,enqueue);
    }else if(type==0xb0){
        if(a==120||a==123){midiPanic();return;}
        unsigned address=0;float value=0;auto revision=midiMap.revision.load(),pageRevision=pageMIDIMap.revision.load();
        bool routed=false;
        if(controls.midiKnobMode){unsigned slot=0;if(pageMIDIMap.receive(status&15,a,b,slot)){int target=controls.pageMIDIAddress(slot);if(target>=0){address=unsigned(target);value=gs::PageMIDIMap::scale(address,b,controls.instrument);routed=true;}}}
        else routed=midiMap.receive(status&15,a,b,address,value);
        if(routed){
            if(address==3)value=std::min(value,adv::sampleRate*.45f);
            if(address==0)value=std::min(value,amsynth_parameter_max(0,controls.instrument));
            if(address==19){controls.scale=int(value);performanceSavePending=true;}
            else if(address==20){controls.root=int(value);performanceSavePending=true;}
            else{controls.parameters[address]=value;enqueue({adv::Kind::Parameter,uint8_t(address),value});}
            dirty=true;
        }
        if(midiMap.revision.load()!=revision||pageMIDIMap.revision.load()!=pageRevision){
            midiSavePending=true;dirty=true;
            if(!usbHostSelected)Serial.printf("MIDI learned: parameter %d, channel %u, CC %u\n",midiLastLearn,(status&15)+1,a);
        }
    }else if(status==0xfa||status==0xfb||status==0xfc){
        controls.parameters[8]=status==0xfc?0:1;
        enqueue({adv::Kind::Parameter,8,controls.parameters[8]});dirty=true;
    }
}
static void hostMIDIReceived(unsigned status,unsigned a,unsigned b){usbMIDIMailbox.push(status,a,b);}
static void hostMIDIPanic(){usbMIDIMailbox.panic.store(true,std::memory_order_release);}
static void usbHostTask(void*){
    adv::usbtrace::start();
    if(!usbMIDIHost.begin(hostMIDIReceived,hostMIDIPanic)){vTaskDelete(nullptr);return;}
    for(;;){usbMIDIHost.poll();vTaskDelay(1);}
}
static void pollMIDI(){
    if(usbHostSelected){
        if(usbMIDIMailbox.consumePanic())midiPanic();
        uint32_t message;
        for(unsigned n=0;n<32;n++){
            // A MIDI event may expand into four chord events. Leave room for
            // physical controls instead of overflowing the audio queue in bursts.
            if(written.load(std::memory_order_relaxed)-readIndex.load(std::memory_order_acquire)>=queueSize-24)break;
            if(!usbMIDIMailbox.pop(message))break;
            receiveMIDI(message&255,(message>>8)&127,(message>>16)&127);
        }
        return;
    }
    // Bounded work on the UI core; audio receives the existing fixed event queue.
    for(unsigned n=0;n<160&&Serial.available();n++){
        uint8_t byte=Serial.read();
        adv::usbtrace::maintenanceByte(byte);
        presetSerialByte(byte);
        serialMIDI.feed(byte,millis(),receiveMIDI);
    }
    if(midiConnected&&uint32_t(millis()-midiLastPacket)>2000){midiConnected=false;midiPanic();Serial.println("MIDI bridge disconnected: panic");}
}
static bool key(char c){return M5Cardputer.Keyboard.isKeyPressed(c)||M5Cardputer.Keyboard.isKeyPressed(char(c>='a'&&c<='z'?c-'a'+'A':c));}
static adv::Input input(){
    adv::Input state;
    for(unsigned i=0;i<13;i++)state.notes[i]=key(adv::noteKeys[i]);
    auto& keys=M5Cardputer.Keyboard.keysState();
    if(oscillatorBenchmark.load()){state.notes.fill(false);return state;}
    static bool previousSave=false,previousLoad=false;
    bool save=keys.ctrl&&!keys.fn&&key('s'),load=keys.ctrl&&!keys.fn&&key('l');
    if(!usbHostConfirm&&((save&&!previousSave)||(load&&!previousLoad))){
        controls.silence(state,enqueue);incomingPerformance.clear();controls.parameters[8]=0;enqueue({adv::Kind::Parameter,8,0});
        midiMap.learning.store(-1);pageMIDIMap.learning.store(-1);learningPadBase=false;controls.brightnessEditing=false;
        presetMenu.begin(save);dirty=true;
    }
    previousSave=save;previousLoad=load;
    if(presetMenu.open){
        presetWasOpen=true;amsynth::PresetKeys k;
        if(!keys.ctrl)for(unsigned i=0;i<8;i++)if(key(char('1'+i)))k.numbers|=1u<<i;
        k.up=keys.up||key(';');k.down=keys.down||key('.');k.left=keys.left||key(',');k.right=keys.right||key('/');k.enter=keys.enter;
        k.refresh=keys.tab;k.cancel=keys.esc||keys.backspace||key('`');presetMenu.input(k);dirty=true;
        state.notes.fill(false);return state;
    }
    if(presetWasOpen){controls.blocked=state.notes;presetWasOpen=false;return state;}
    static bool previousHostKey=false,previousExportKey=false,waitForEnterRelease=false;
    bool exportKey=keys.ctrl&&!keys.fn&&!usbHostSelected&&key('p');
    if(exportKey&&!previousExportKey)adv::usbtrace::requestExport();
    previousExportKey=exportKey;
    bool cancel=keys.esc||keys.backspace||key('`')||key('~');
    bool hostKey=keys.ctrl&&!keys.fn&&(key('0')||key(')'));
    if(hostKey&&!previousHostKey){usbHostConfirm=true;dirty=true;}
    previousHostKey=hostKey;
    if(usbHostConfirm){
        state.notes.fill(false);
        if(cancel){usbHostConfirm=false;dirty=true;}
        else if(keys.enter){
            if(usbHostSelected){
                adv::usbtrace::log("export reboot: on=%u off=%u drop=%u bad=%u qov=%u DSPmax=%u late=%u\n",
                    unsigned(usbMIDIMailbox.noteOns.load()),unsigned(usbMIDIMailbox.noteOffs.load()),unsigned(usbMIDIMailbox.overflows.load()),unsigned(usbMIDIHost.badPackets.load()),unsigned(overflows.load()),unsigned(renderMaxUs.load()),unsigned(lateBlocks.load()));
                midiPanic();
                M5Cardputer.Display.fillScreen(TFT_BLACK);M5Cardputer.Display.setTextColor(TFT_WHITE);
                M5Cardputer.Display.setCursor(4,20);M5Cardputer.Display.println("Saving USB log...");
                bool saved=adv::usbtrace::persist();
                M5Cardputer.Display.println(saved?"Saved. Rebooting...":"Save FAILED: RTC only");
                delay(500);ESP.restart();
                return state;
            }
            usbHostConfirm=false;usbHostSelected=true;waitForEnterRelease=true;midiPanic();
            Serial.end();
            if(xTaskCreatePinnedToCore(usbHostTask,"usb-midi",6144,nullptr,2,nullptr,0)!=pdPASS)usbMIDIHost.setStatus("USB task failed: reboot");
            dirty=true;
        }
        return state;
    }
    if(waitForEnterRelease){state.notes.fill(false);if(!keys.enter)waitForEnterRelease=false;return state;}
    state.brightness=key('9')&&!keys.ctrl&&!keys.fn&&!keys.opt;
    state.octaveDown=key('z');state.octaveUp=key('x');
    auto &nav=state.navigation;
    const char pageKeys[]={'c','v','b','n','m','l','r'};
    for(int page=0;page<7;page++)if(key(pageKeys[page]))nav.pageKey=page;
    std::array<bool,8> functions={keys.f1,keys.f2,keys.f3,keys.f4,keys.f5,keys.f6,keys.f7,keys.f8};
    nav.numbers=adv::physicalKeyNumbers(functions,[](char c){return key(c);});
    if(keys.opt&&!keys.fn){
        for(int slot=0;slot<4;slot++)if(nav.numbers&(1u<<slot)){state.chordSelect=slot;break;}
        nav.numbers=0;
    }
    static bool previousPadLearn=false;
    bool padLearn=keys.ctrl&&!keys.fn&&!keys.opt&&(key('9')||key('('));
    if(padLearn&&!previousPadLearn){learningPadBase=true;midiMap.learning.store(-1);pageMIDIMap.learning.store(-1);dirty=true;}
    previousPadLearn=padLearn;
    static unsigned previousLearnNumbers=0;
    unsigned learnNumbers=keys.ctrl&&!keys.fn&&!keys.opt?nav.numbers:0;
    unsigned learnEdges=learnNumbers&~previousLearnNumbers;previousLearnNumbers=learnNumbers;
    if(learnNumbers){
        for(int slot=0;slot<8;slot++)if(learnEdges&(1u<<slot)){
            int address=adv::Controls::binding(controls.nav.page,slot,controls.parameters[39]>=.5f);
            if(address==17&&controls.parameters[16]<.5f)address=6;
            if((controls.midiKnobMode||address>=0)&&keys.shift){
                if(controls.midiKnobMode)pageMIDIMap.clear(slot);else midiMap.clear(address);
                midiSavePending=true;midiMap.learning.store(-1);pageMIDIMap.learning.store(-1);dirty=true;
            }else if(controls.midiKnobMode||address>=0){
                learningPadBase=false;midiLastLearn=address;
                if(controls.midiKnobMode)pageMIDIMap.learning.store(slot);else midiMap.learning.store(address);dirty=true;
            }
            break;
        }
        nav.numbers=0;
    }
    if(cancel){midiMap.learning.store(-1);pageMIDIMap.learning.store(-1);learningPadBase=false;}
    nav.fn=keys.fn;nav.fine=keys.shift;nav.reverse=keys.shift;
    nav.tab=keys.tab;nav.enter=keys.enter;nav.escape=keys.esc||keys.backspace||key('`');
    nav.left=keys.left||key(',')||key('<');nav.right=keys.right||key('/')||key('?');
    nav.up=keys.up||key(';')||key(':');nav.down=keys.down||key('.')||key('>');
    state.play=key('-')||key('_');
    state.panic=keys.space||M5Cardputer.BtnA.isPressed();state.diagnostics=keys.fn&&keys.f8;
    return state;
}
#if GS_EXTERNAL_ILI9341
static void drawHardwareGuide(){
    static int paintedTheme=-1;
    if(paintedTheme==controls.theme)return;
    paintedTheme=controls.theme;
    const auto& theme=gs_themes[controls.theme];
    auto& guide=M5Cardputer.Display;
    guide.setFont(&fonts::Font2);
    amsynth::drawGuide(guide,theme.accent,theme.background);
}
#endif
static void draw(){
#if GS_EXTERNAL_ILI9341
    drawHardwareGuide();
#endif
    static amsynth::UIFrame frame{controls};frame.external=GS_EXTERNAL_ILI9341;
    frame.voiceCount=voiceCount.load();frame.arpStatus=arpStatus.load();frame.lfoStatus=lfoStatus.load();
    frame.renderMaxUs=renderMaxUs.load();frame.lateBlocks=lateBlocks.load();frame.starvations=starvations.load();
    frame.overflows=overflows.load();frame.audioError=audioError.load();frame.ESP.heap=ESP.getFreeHeap();
    frame.usbHostSelected=usbHostSelected;frame.usbHostConfirm=usbHostConfirm;frame.learningPadBase=learningPadBase;
    frame.midiMap.learning=controls.midiKnobMode?pageMIDIMap.learning.load():midiMap.learning.load();frame.scope.samples=scope.snapshot();
    frame.usbMIDIMailbox.noteOns=usbMIDIMailbox.noteOns.load();frame.usbMIDIMailbox.noteOffs=usbMIDIMailbox.noteOffs.load();frame.usbMIDIMailbox.overflows=usbMIDIMailbox.overflows.load();
    frame.usbMIDIHost.rootState=usbMIDIHost.rootState.load();frame.usbMIDIHost.lastDevice=usbMIDIHost.lastDevice.load();
    frame.usbMIDIHost.libraryDevices=usbMIDIHost.libraryDevices.load();frame.usbMIDIHost.seenDevices=usbMIDIHost.seenDevices.load();frame.usbMIDIHost.openAttempts=usbMIDIHost.openAttempts.load();
    frame.usbMIDIHost.lastClass=usbMIDIHost.lastClass.load();frame.usbMIDIHost.lastError=usbMIDIHost.lastError.load();frame.usbMIDIHost.badPackets=usbMIDIHost.badPackets.load();usbMIDIHost.copyStatus(frame.usbMIDIHost.status);
    epcanvas::Canvas lcd(static_cast<uint16_t*>(screen.getBuffer()),GS_EXTERNAL_ILI9341?320:240,GS_EXTERNAL_ILI9341?240:135,true);frame.draw(lcd);
    const auto& presetTheme=gs_themes[controls.theme];
    presetMenu.draw(lcd,presetTheme.accent,presetTheme.text,presetTheme.background,presetTheme.surface);
    if(presetMessage[0]&&int32_t(presetMessageUntil-millis())>0){
        lcd.fillRect(0,110,240,24,presetTheme.surface);lcd.setTextColor(presetTheme.accent,presetTheme.surface);lcd.setCursor(6,115);lcd.print(presetMessage);
    }
#if GS_EXTERNAL_ILI9341
    displayTiles.prepare(static_cast<const uint16_t*>(screen.getBuffer()));
    externalLine=0;
#else
    screen.pushSprite(&M5Cardputer.Display,0,0);
#endif
}
#if GS_EXTERNAL_ILI9341
// Send changed tiles only, yielding between bounded UI-core transfer batches.
// No new frame is drawn while this immutable source is being transmitted.
static void serviceExternalDisplay(){
    if(externalLine<0)return;
    const auto started=micros();
    auto* source=static_cast<const uint16_t*>(screen.getBuffer());
    do {
        const int tile=displayTiles.next();
        if(tile<0){externalLine=-1;displayFrames++;break;}
        adv::DisplayTiles::copy(source,tile,externalTile);
        externalDisplay.pushImage((tile%adv::DisplayTiles::columns)*adv::DisplayTiles::tileWidth,
            (tile/adv::DisplayTiles::columns)*adv::DisplayTiles::tileHeight,
            adv::DisplayTiles::tileWidth,adv::DisplayTiles::tileHeight,
            reinterpret_cast<const lgfx::swap565_t*>(externalTile));
        externalDisplay.waitDMA();displayTiles.copied(tile);
    } while(uint32_t(micros()-started)<4000);
    displayMaxUs=std::max(displayMaxUs,uint32_t(micros()-started));
}
#endif
static void fatal(const char* message){
    failed=true;M5Cardputer.Display.fillScreen(TFT_BLACK);M5Cardputer.Display.setTextColor(TFT_RED);M5Cardputer.Display.setCursor(4,4);M5Cardputer.Display.println(message);if(Serial)Serial.println(message);
}
static amsynth::Preset currentPreset(){
    amsynth::Preset p;p.parameters=controls.parameters;p.parameters[8]=0;
    p.engine=controls.instrument;p.octave=controls.octave;p.scale=controls.scale;p.root=controls.root;p.chord=controls.chordMode+1;p.padBase=controls.padBase;return p;
}
static bool samePreset(const amsynth::Preset& a,const amsynth::Preset& b){
    uint8_t aa[amsynth::presetBytes],bb[amsynth::presetBytes];
    return amsynth::encodePreset(a,aa)&&amsynth::encodePreset(b,bb)&&!memcmp(aa,bb,sizeof aa);
}
static void presetStatus(const char* text){
    snprintf(presetMessage,sizeof presetMessage,"%s",text);presetMessageUntil=millis()+3500;dirty=true;
    if(!usbHostSelected&&Serial)Serial.printf("Preset: %s\n",text);
}
static unsigned exportSlot=0,importSlot=0;
static amsynth::Preset importPreset;static char importName[33]{};
static void presetSerialByte(uint8_t byte){
    static amsynth::PresetTransfer transfer;
    auto transferCommand=transfer.feed(byte);
    if(transferCommand==amsynth::PresetTransfer::Export||transferCommand==amsynth::PresetTransfer::Import||transferCommand==amsynth::PresetTransfer::Name){
        if(!presetMenu.open&&presetMenu.pending==amsynth::PresetMenu::None&&!voiceCount.load()&&controls.parameters[8]<.5f){
            if(transferCommand==amsynth::PresetTransfer::Export){exportSlot=transfer.slot;presetMenu.pending=amsynth::PresetMenu::Export;}
            else if(transferCommand==amsynth::PresetTransfer::Import){importSlot=transfer.slot;importPreset=transfer.preset;presetMenu.pending=amsynth::PresetMenu::Import;}
            else{importSlot=transfer.slot;memcpy(importName,transfer.name,sizeof importName);presetMenu.pending=amsynth::PresetMenu::Name;}
        }else presetStatus("Stop playback before transfer");
    }

    static const char benchmarkCommand[]="ESPATCHER OSC BENCH\n";static unsigned benchMatched=0;
    if(byte==uint8_t(benchmarkCommand[benchMatched]))benchMatched++;else benchMatched=byte==uint8_t(benchmarkCommand[0])?1:0;
    if(benchMatched==sizeof(benchmarkCommand)-1){benchMatched=0;
        if(!oscillatorBenchmark.load()&&!presetMenu.open&&!voiceCount.load()&&controls.parameters[8]<.5f&&controls.parameters[30]==0){oscillatorBenchmark.store(1,std::memory_order_release);presetStatus("Silent oscillator CPU test...");}
        else presetStatus("Stop playback before CPU test");
    }
    // Explicit maintenance command for a silent card read/write round-trip.
    // Uses only an empty slot; never overwrites a user's preset for a test.
    static const char command[]="ESPATCHER PRESET VERIFY\n";static unsigned matched=0;
    if(byte==uint8_t(command[matched]))matched++;else matched=byte==uint8_t(command[0])?1:0;
    if(matched==sizeof(command)-1){matched=0;if(!presetMenu.open&&!voiceCount.load()&&controls.parameters[8]<.5f)presetMenu.pending=amsynth::PresetMenu::Verify;else presetStatus("Stop playback before SD check");}
}
static void servicePresets(){
    auto action=presetMenu.pending;if(action==amsynth::PresetMenu::None)return;
    presetMenu.pending=amsynth::PresetMenu::None;
#if GS_EXTERNAL_ILI9341
    externalDisplay.suspendForSD();
#endif
    uint8_t exported[amsynth::presetBytes]{};unsigned exportCount=0;bool exportBackup=false,exportPresent=false;
    bool ok=false,mounted=false,nameFailed=false,changedOccupancy=false;amsynth::Preset loaded;bool testOccupied=false;int verificationSlot=-1;
    const auto started=millis();
    {
        adv::SDPresets store(M5Cardputer.Display);mounted=store.mounted();
        if(mounted){
            if(action==amsynth::PresetMenu::Scan){unsigned first=(presetMenu.slot/8)*8;for(unsigned i=first;i<first+8;i++){presetMenu.occupied[i]=store.exists(i);presetMenu.names[i].fill(0);if(presetMenu.occupied[i])store.getName(i,presetMenu.names[i].data());}presetMenu.scanned();ok=true;}
            else if(action==amsynth::PresetMenu::Save){
                // Cached Empty must never bypass confirmation after a card change.
                if(!presetMenu.confirmDiskOccupancy(store.exists(presetMenu.slot))){changedOccupancy=true;presetMenu.names[presetMenu.slot].fill(0);store.getName(presetMenu.slot,presetMenu.names[presetMenu.slot].data());}
                else{ok=store.save(presetMenu.slot,currentPreset());if(ok&&presetMenu.names[presetMenu.slot][0])nameFailed=!store.setName(presetMenu.slot,presetMenu.names[presetMenu.slot].data());}
            }
            else if(action==amsynth::PresetMenu::Load)ok=store.load(presetMenu.slot,loaded);
            else if(action==amsynth::PresetMenu::Export){exportPresent=store.exists(exportSlot);ok=store.exportBytes(exportSlot,exported,exportCount,exportBackup);}
            else if(action==amsynth::PresetMenu::Name){char verified[33];ok=store.setName(importSlot,importName)&&store.getName(importSlot,verified)&&!strcmp(verified,importName);}
            else if(action==amsynth::PresetMenu::Import){
                amsynth::Preset verified;ok=store.save(importSlot,importPreset)&&store.load(importSlot,verified)&&samePreset(importPreset,verified);
            }
            else if(action==amsynth::PresetMenu::Verify){
                for(int slot=int(amsynth::presetSlotCount)-1;slot>=0;slot--)if(!store.exists(slot)){verificationSlot=slot;break;}
                testOccupied=verificationSlot<0;
                if(!testOccupied){
                    // Validate existing files read-only before using an empty slot.
                    bool existingValid=true;amsynth::Preset read;
                    for(unsigned slot=0;slot<amsynth::presetSlotCount;slot++)if(store.exists(slot)){
                        bool valid=store.load(slot,read);existingValid=existingValid&&valid;
                        if(!usbHostSelected&&Serial)Serial.printf("Preset existing slot=%u readable=%u osc2_mix=%.3f\n",slot+1,unsigned(valid),valid?read.parameters[24]:0);
                    }
                    auto original=currentPreset(),changed=original;changed.engine=1-original.engine;changed.parameters[3]=1234;
                    changed.parameters[21]=2;changed.parameters[22]=-7;changed.parameters[23]=-12.5f;changed.parameters[24]=.5f;
                    unsigned slot=unsigned(verificationSlot);
                    ok=existingValid&&store.save(slot,original)&&store.load(slot,read)&&samePreset(original,read)
                        &&store.save(slot,changed)&&store.load(slot,read)&&samePreset(changed,read)
                        &&store.save(slot,original)&&store.load(slot,read)&&samePreset(original,read);
                }
            }
        }
    } // close files, unmount, and release Arduino SPI before the LCD resumes
#if GS_EXTERNAL_ILI9341
    if(!externalDisplay.resumeAfterSD()){fatal("Display bus restore failed");return;}
#endif
    if(!usbHostSelected&&Serial)Serial.printf("Preset SD action=%d ok=%u elapsed_ms=%lu heap=%u\n",int(action),unsigned(ok),(unsigned long)(millis()-started),ESP.getFreeHeap());
    if(action==amsynth::PresetMenu::Export){
        if(ok&&!usbHostSelected&&Serial){
            Serial.printf("ESPATCHER PRESET DATA slot=%u backup=%u bytes=%u hex=",exportSlot+1,unsigned(exportBackup),exportCount);
            for(unsigned i=0;i<exportCount;i++)Serial.printf("%02x",exported[i]);
            Serial.println();presetStatus("Preset exported / SD unchanged");
        }else if(mounted&&!exportPresent&&!usbHostSelected&&Serial)Serial.printf("ESPATCHER PRESET EMPTY slot=%u\n",exportSlot+1);
        else presetStatus("Preset export failed / SD unchanged");
        return;
    }
    if(action==amsynth::PresetMenu::Name){
        presetMenu.invalidate(importSlot);
        if(!usbHostSelected&&Serial)Serial.printf("ESPATCHER PRESET NAME slot=%u ok=%u name=%s\n",importSlot+1,unsigned(ok),ok?importName:"");
        presetStatus(ok?"Preset named":"Preset naming failed");return;
    }
    if(action==amsynth::PresetMenu::Import){
        presetMenu.invalidate(importSlot);
        if(!usbHostSelected&&Serial)Serial.printf("ESPATCHER PRESET IMPORT slot=%u ok=%u\n",importSlot+1,unsigned(ok));
        presetStatus(ok?"Preset imported / verified":"Preset import failed / check SD");return;
    }
    if(changedOccupancy){presetStatus("Slot saved / Enter to replace");return;}
    if(action==amsynth::PresetMenu::Save&&ok){presetMenu.occupied[presetMenu.slot]=true;if(nameFailed)presetMenu.invalidate(presetMenu.slot);}
    if(action==amsynth::PresetMenu::Verify&&verificationSlot>=0)presetMenu.invalidate(unsigned(verificationSlot));
    if(action==amsynth::PresetMenu::Load&&!ok)presetMenu.invalidate(presetMenu.slot);
    if(action==amsynth::PresetMenu::Scan){if(!ok){presetMenu.open=false;presetStatus("SD unavailable / check card");}dirty=true;return;}
    if(!ok){presetStatus(!mounted?"SD unavailable / check card":testOccupied?"SD check skipped: all slots occupied":action==amsynth::PresetMenu::Load?"Empty or invalid preset":"SD save failed / old preset kept");return;}
    if(action==amsynth::PresetMenu::Load){
        // Validate the whole file first, then publish one bounded batch to DSP.
        auto wait=millis();while(written.load()!=readIndex.load()&&millis()-wait<100)delay(1);
        if(written.load()!=readIndex.load()){presetStatus("Audio busy / try load again");return;}
        adv::Input held;for(unsigned i=0;i<13;i++)held.notes[i]=key(adv::noteKeys[i]);
        controls.silence(held,enqueue);incomingPerformance.clear();
        controls.instrument=controls.nav.instrument=loaded.engine;controls.parameters=loaded.parameters;controls.parameters[8]=0;
        controls.octave=loaded.octave;controls.scale=loaded.scale;controls.root=loaded.root;controls.chordMode=int(loaded.chord)-1;controls.padBase=loaded.padBase;
        controls.nav.go(gs::Page::Home);controls.brightnessEditing=false;
        enqueue({adv::Kind::Instrument,uint8_t(controls.instrument),0});
        for(unsigned i=0;i<AMSYNTH_PARAMETER_COUNT;i++)enqueue({adv::Kind::Parameter,uint8_t(i),controls.parameters[i]});
        performanceSavePending=true;
    }
    presetMenu.open=false;char message[48];
    if(nameFailed)snprintf(message,sizeof message,"Preset saved / name failed");
    else if(action==amsynth::PresetMenu::Verify)snprintf(message,sizeof message,"SD verified / current sound in slot %d",verificationSlot+1);
    else snprintf(message,sizeof message,"Preset %u %s",presetMenu.slot+1,action==amsynth::PresetMenu::Save?"saved":"loaded");
    presetStatus(message);
}
void setup(){
#if defined(GS_REQUIRE_USB_HUBS)
    // USB host takes the shared internal PHY through RTC mux bits. These can
    // survive a CPU/software reset. Restore the ROM/Arduino Serial-JTAG route
    // before Serial.begin(), matching Arduino's hardware-CDC recovery path.
    REG_CLR_BIT(RTC_CNTL_USB_CONF_REG,RTC_CNTL_SW_HW_USB_PHY_SEL|RTC_CNTL_SW_USB_PHY_SEL|RTC_CNTL_USB_PAD_ENABLE);
#endif
    Serial.begin(115200);
    adv::usbtrace::restore();
    auto cfg=M5.config();cfg.internal_mic=false;cfg.internal_spk=true;cfg.clear_display=true;cfg.fallback_board=m5::board_t::board_M5CardputerADV;
    // The pinned ADV driver defines rotation 0 as 240 x 135 landscape.
    M5Cardputer.begin(cfg,true);M5Cardputer.Display.setRotation(0);M5Cardputer.Display.setBrightness(100);
    if(Serial)Serial.printf("ADV display: %d x %d, rotation %d\n",M5Cardputer.Display.width(),M5Cardputer.Display.height(),M5Cardputer.Display.getRotation());
    if(M5.getBoard()!=m5::board_t::board_M5CardputerADV){fatal("ADV not detected.\nDo not use original Cardputer.");return;}
#if defined(GS_INTERNAL_RAM_ATOMICS)
    const void* audioCells[]={&oscillatorBenchmark,&written,&readIndex,&overflows,&forcePanic,&resync,&renderMaxUs,&lateBlocks,&starvations,&audioError,&voiceCount,&arpStatus,&lfoStatus,&bufferBusy[0],&bufferBusy[1],&bufferBusy[2],&scope,reinterpret_cast<const uint8_t*>(&scope)+sizeof(scope)-1};
    for(const void* cell:audioCells)if(!esp_ptr_internal(cell)){fatal("Audio atomic outside internal RAM");return;}
    if(Serial)Serial.println("Audio atomics: internal RAM verified");
#endif
    const bool neoReady=neoTrellis.begin();
    const bool encoderReady=groveEncoder.begin();
    if(Serial)Serial.printf("Grove 8Encoder %s SDA2/SCL1; presses 1-7 select pages; toggle=fine\n",encoderReady?"ready":"offline (optional)");
    if(Serial)Serial.printf("NeoTrellis %s / SDA13 SCL15 / bottom-left starts at keyboard octave\n",neoReady?"ready":"offline (optional)");
    // Probe before either the external SPI display or audio task starts.
    adv::checkSDAtStartup(M5Cardputer.Display);
    M5Cardputer.Mic.end();M5Cardputer.Speaker.end();
    auto speaker=M5Cardputer.Speaker.config();speaker.sample_rate=adv::sampleRate;speaker.dma_buf_len=128;speaker.dma_buf_count=4;speaker.task_priority=5;speaker.task_pinned_core=1;
    M5Cardputer.Speaker.config(speaker);M5Cardputer.Speaker.setBufferReleaseCallback(nullptr,releaseBuffer);
    if(!M5Cardputer.Speaker.begin()){fatal("Audio startup failed.");return;}
    preferences.begin("gs-loader",false);
    if(preferences.getBytesLength("midi-map")==gs::MIDIMap::count*sizeof(uint32_t)){
        uint32_t saved[gs::MIDIMap::count]{};preferences.getBytes("midi-map",saved,sizeof(saved));
        for(unsigned i=0;i<gs::MIDIMap::count;i++)if(gs::MIDIMap::valid(saved[i]))midiMap.entries[i].store(saved[i]);
    }
    if(preferences.getBytesLength("midi-knobs")==gs::PageMIDIMap::count*sizeof(uint32_t)){
        uint32_t saved[gs::PageMIDIMap::count]{};preferences.getBytes("midi-knobs",saved,sizeof saved);
        for(unsigned i=0;i<gs::PageMIDIMap::count;i++)if(gs::PageMIDIMap::valid(saved[i]))pageMIDIMap.entries[i]=saved[i];
    }
    controls.midiKnobMode=preferences.getBool("midi-page",false);
    controls.padBase=std::min<uint32_t>(preferences.getUInt("pad-base",36),127);
    controls.scale=std::min(int(preferences.getUInt("scale",0)),amsynth::Scale::count-1);
    controls.root=std::min(int(preferences.getUInt("root",0)),11);
    controls.brightness=std::clamp(int(preferences.getUInt("brightness",60)),10,100);
    unsigned savedTheme=preferences.getUInt("theme",GS_DEFAULT_THEME);
    controls.theme=savedTheme<GS_THEME_COUNT?int(savedTheme):GS_DEFAULT_THEME;
    controls.nav.theme=controls.nav.savedTheme=controls.nav.themeBefore=controls.theme;
#if GS_EXTERNAL_ILI9341
    if(!externalDisplay.begin(M5Cardputer.Display)){fatal("External display init failed");return;}
    externalDisplay.brightness(controls.brightness);
    drawHardwareGuide();
#endif
    M5Cardputer.Display.setBrightness(controls.brightness*255/100);
    screen.setColorDepth(16);
    if(!screen.createSprite(GS_EXTERNAL_ILI9341?320:240,GS_EXTERNAL_ILI9341?240:135)){fatal("Display allocation failed");return;}
    // Hardware output gain is separate from the instrument Level parameter.
    // M5Unified squares this value; 160 was unnecessarily quiet on the ADV.
    M5Cardputer.Speaker.setVolume(255);
    BaseType_t created=xTaskCreatePinnedToCore(audioTask,"gs-audio",8192,nullptr,4,nullptr,1);
    if(created!=pdPASS){M5Cardputer.Speaker.end();fatal("Audio task allocation failed.");return;}
#if CONFIG_USB_HOST_HUBS_SUPPORTED
    if(Serial)Serial.printf("USB external hubs enabled; SDK %s\n",ESP.getSdkVersion());
#endif
    if(Serial)Serial.println("AMSynth ADV 0.10.1 native / 4 voices / 32000 Hz / 256 frames / UI core 0, audio core 1");draw();
}
void loop(){
    if(failed){delay(100);return;}
    if(oscillatorBenchmark.load(std::memory_order_acquire)==3){
        if(!usbHostSelected&&Serial)for(unsigned i=0;i<oscillatorBenchmarkCases;i++)Serial.printf("OSC BENCH engine=%s shape=%u shape2=%u high=%u shaping=%u fx=%u osc=%u voices=%u avg_us=%lu max_us=%lu deadline_us=8000\n",benchmarkEngine(i)?"FM":"ANALOG",benchmarkShape(i),benchmarkShape2(i),unsigned(benchmarkHigh(i)),unsigned(i>=36),unsigned(i>=40),i>=36?2:1+(i&1),oscillatorTimings.voices[i],(unsigned long)(oscillatorTimings.sum[i]/std::max<uint32_t>(1,oscillatorTimings.blocks[i])),(unsigned long)oscillatorTimings.maximum[i]);
        if(!usbHostSelected&&Serial)Serial.printf("OSC BENCH heap=%u largest_free=%u\n",ESP.getFreeHeap(),heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        oscillatorBenchmark.store(0,std::memory_order_release);presetStatus("Oscillator CPU test complete");
    }
    if(!usbHostSelected)adv::usbtrace::exportToMac();
    M5Cardputer.update();pollMIDI();
    auto before=controls;auto physical=input();controls.scan(physical,millis(),enqueue);
    neoTrellis.poll(millis(),[](unsigned pad,bool down){neoPerformance.receive(pad,down,controls,enqueue);},[]{
        neoPerformance.releaseAll(controls,enqueue);
        if(!usbHostSelected&&Serial)Serial.println("NeoTrellis offline: released pad notes; reboot after checking wiring with power off");
    });
    groveEncoder.poll(millis(),[](unsigned slot,int steps,bool fine){
        if(adv::EncoderControls::turn(controls,slot,steps,fine,enqueue)){dirty=true;if(controls.nav.page==gs::Page::Global&&slot>=6)performanceSavePending=true;}
    },[](unsigned slot){if(adv::EncoderControls::pagePress(controls,slot))dirty=true;});
    if(before.brightness!=controls.brightness){
#if GS_EXTERNAL_ILI9341
        externalDisplay.brightness(controls.brightness);
#endif
        M5Cardputer.Display.setBrightness(controls.brightness*255/100);
        brightnessSavePending=true;brightnessChangedAt=millis();dirty=true;
    }
    if(brightnessSavePending&&millis()-brightnessChangedAt>1000&&!voiceCount.load()&&controls.parameters[8]<.5f){preferences.putUInt("brightness",controls.brightness);brightnessSavePending=false;}
    if(physical.panic&&!before.previous.panic)incomingPerformance.clear();
    if(controls.nav.saveTheme)themeSavePending=true;
    if(before.midiKnobMode!=controls.midiKnobMode){midiSavePending=true;midiMap.learning.store(-1);pageMIDIMap.learning.store(-1);dirty=true;}
    if(before.scale!=controls.scale||before.root!=controls.root||before.padBase!=controls.padBase)performanceSavePending=true;
    if(performanceSavePending&&!voiceCount.load()&&controls.parameters[8]<.5f){
        preferences.putUInt("pad-base",controls.padBase);preferences.putUInt("scale",controls.scale);preferences.putUInt("root",controls.root);performanceSavePending=false;
    }
    if(midiSavePending&&!voiceCount.load()&&controls.parameters[8]<.5f){
        uint32_t saved[gs::MIDIMap::count];for(unsigned i=0;i<gs::MIDIMap::count;i++)saved[i]=midiMap.entries[i].load();
        preferences.putBytes("midi-map",saved,sizeof(saved));
        uint32_t knobs[gs::PageMIDIMap::count];for(unsigned i=0;i<gs::PageMIDIMap::count;i++)knobs[i]=pageMIDIMap.entries[i].load();
        preferences.putBytes("midi-knobs",knobs,sizeof knobs);preferences.putBool("midi-page",controls.midiKnobMode);midiSavePending=false;
    }
    if(themeSavePending&&!voiceCount.load()&&!controls.testChord&&controls.parameters[8]<.5f){
        bool held=false;for(int note:controls.midi)held=held||note>=0;
        if(!held){preferences.putUInt("theme",controls.nav.savedTheme);themeSavePending=false;}
    }
    dirty=dirty||before.brightnessEditing!=controls.brightnessEditing||before.scale!=controls.scale||before.root!=controls.root||before.parameters!=controls.parameters||before.selected!=controls.selected||before.instrument!=controls.instrument||before.octave!=controls.octave||before.diagnostics!=controls.diagnostics||before.chordMode!=controls.chordMode||before.testChord!=controls.testChord||before.theme!=controls.theme||audioError.load();
    if(resync.exchange(0)){
        controls.silence(physical,enqueue);
        if(written.load()-readIndex.load()<queueSize-AMSYNTH_PARAMETER_COUNT-2){
            enqueue({adv::Kind::Instrument,uint8_t(controls.instrument),0});
            for(unsigned p=0;p<AMSYNTH_PARAMETER_COUNT;p++)enqueue({adv::Kind::Parameter,uint8_t(p),controls.parameters[p]});
        }else resync.store(1);
    }
#if GS_EXTERNAL_ILI9341
    serviceExternalDisplay();
    const bool displayReady=externalLine<0;
#else
    const bool displayReady=true;
#endif
    if(displayReady)servicePresets();
    if(displayReady&&((!controls.diagnostics&&millis()-lastFrame>=50)||(dirty&&millis()-lastFrame>=50)||(controls.diagnostics&&millis()-lastFrame>=500))){lastFrame=millis();draw();dirty=false;}
    if(!usbHostSelected&&Serial&&millis()-lastReport>=2000){lastReport=millis();adv::reportSDStartup();Serial.printf("heap=%u dsp_max_us=%lu late=%lu q_gap=%lu overflow=%lu audio_error=%lu voices=%lu/4\n",ESP.getFreeHeap(),(unsigned long)renderMaxUs.load(),(unsigned long)lateBlocks.load(),(unsigned long)starvations.load(),(unsigned long)overflows.load(),(unsigned long)audioError.load(),(unsigned long)voiceCount.load());}
#if GS_EXTERNAL_ILI9341
    static uint32_t displayReport=0,reportedFrames=0;
    if(!usbHostSelected&&Serial&&millis()-displayReport>=2000){auto now=millis();Serial.printf("external=320x240 tx_max_us=%lu fps=%.1f neo=%s held=%04X retries=%lu enc=%s enc_err=%lu enc_poll_us=%lu fine=%u\n",(unsigned long)displayMaxUs,(displayFrames-reportedFrames)*1000.f/(now-displayReport),neoTrellis.online()?"ready":"offline",unsigned(neoTrellis.heldMask()),(unsigned long)neoTrellis.retryCount(),groveEncoder.online()?"ready":"offline",(unsigned long)groveEncoder.errorCount(),(unsigned long)groveEncoder.maxPollUs(),unsigned(groveEncoder.fine()));reportedFrames=displayFrames;displayReport=now;}
#endif
    delay(2);
}
