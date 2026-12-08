#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include "../Firmware/AMSynthParameters.h"
#include "../Device/ADV/src/Themes.h"
namespace gs {
enum class Page {Home,Global,OSC,LFO,Arp,FX,Envelope};
struct NavInput { int pageKey=-1;unsigned numbers=0;bool fn=false,left=false,right=false,up=false,down=false,tab=false,reverse=false,enter=false,escape=false,fine=false; };
struct Navigation {
    Page page=Page::Home;
    std::array<int,5> selection{};
    bool editing=false,dualOscillator=false,delaySynced=false,delaySyncToggle=false,midiKnobToggle=false;
    int envelopeSelection=0,fxSelection=0,section=0,menu=0,browser=0,theme=GS_DEFAULT_THEME,savedTheme=GS_DEFAULT_THEME,themeBefore=GS_DEFAULT_THEME,instrument=0;
    int editAddress=-1,loadInstrument=-1;float delta=0;bool saveTheme=false;
    unsigned blockedNumbers=0;uint32_t repeatAt=0,heldSince=0;
    NavInput previous{};
    static int binding(Page page,int slot){
        static const int home[8]={3,5,0,1,2,4,17,7},osc[8]={0,1,2,3,5,4,-1,-1},lfo[8]={18,17,7,16,-1,-1,-1,-1},arp[8]={9,15,11,12,13,8,41,-1};
        if(slot<0||slot>7)return -1;
        static const int envelope[8]={1,36,37,2,-1,-1,-1,-1};
        return page==Page::Envelope?envelope[slot]:page==Page::FX?28+slot:page==Page::Arp?arp[slot]:page==Page::OSC?osc[slot]:page==Page::LFO?lfo[slot]:home[slot];
    }
    int activeBinding(Page p,int slot)const{
        if(dualOscillator&&p==Page::LFO&&slot==4)return 38;
        if(dualOscillator&&p==Page::FX&&slot==0&&delaySynced)return 40;
        static const int oscillator[8]={0,21,22,23,24,25,26,27};
        return dualOscillator&&p==Page::OSC&&slot>=0&&slot<8?oscillator[slot]:binding(p,slot);
    }
    int selected()const{return page==Page::Envelope?envelopeSelection:page==Page::FX?fxSelection:selection[int(page)];}
    int& selectedRef(){return page==Page::Envelope?envelopeSelection:page==Page::FX?fxSelection:selection[int(page)];}
    int address()const{return activeBinding(page,selected());}
    void cancelTheme(){if(section==2)theme=themeBefore;}
    void go(Page next){cancelTheme();page=next;section=0;editing=false;}
    void scan(NavInput input,uint32_t ms){
        editAddress=loadInstrument=-1;delta=0;saveTheme=false;delaySyncToggle=midiKnobToggle=false;
        blockedNumbers&=input.numbers;
        if(input.pageKey>=0&&input.pageKey<(dualOscillator?7:5)&&input.pageKey!=previous.pageKey)go(Page(input.pageKey));
        unsigned edges=input.numbers&~previous.numbers;
        if(input.fn){blockedNumbers|=input.numbers;for(int i=0;i<(dualOscillator?7:5);i++)if(edges&(1u<<i)){static const Page order[]={Page::Home,Page::OSC,Page::LFO,Page::Arp,Page::Envelope,Page::FX,Page::Global};go(dualOscillator?order[i]:Page(i));}}
        unsigned held=input.fn?0:input.numbers&~blockedNumbers;
        for(int i=0;i<8;i++)if(held&(1u<<i)){selectedRef()=i;break;}
        if(input.escape&&!previous.escape){
            if(page==Page::Global&&section){cancelTheme();section=0;}
            else if(editing)editing=false;
            else go(Page::Home);
        }
        if(input.tab&&!previous.tab&&page==Page::Global){
            int move=input.reverse?-1:1;
            if(section==0)menu=(menu+move+(dualOscillator?6:4))%(dualOscillator?6:4);
            else if(section==1)browser=(browser+move+2)%2;
            else if(section==2)theme=(theme+move+38)%38;
        }
        else if(input.tab&&!previous.tab){editing=true;int &slot=selectedRef();int d=input.reverse?-1:1;do{slot=(slot+d+8)%8;}while(activeBinding(page,slot)<0);}
        if(input.enter&&!previous.enter&&page==Page::Global&&!held){
            if(section==0&&dualOscillator&&menu==4){delaySyncToggle=true;}
            else if(section==0&&dualOscillator&&menu==5){midiKnobToggle=true;}
            else if(section==0){section=menu+1;if(section==1)browser=instrument;else themeBefore=theme;}
            else if(section==1){loadInstrument=browser;instrument=browser;go(Page::Home);}
            else if(section==2){savedTheme=theme;saveTheme=true;section=0;}
            else section=0;
        }
        bool arrow=input.left||input.right||input.up||input.down;
        bool arrowEdge=(input.left&&!previous.left)||(input.right&&!previous.right)||(input.up&&!previous.up)||(input.down&&!previous.down);
        if(arrowEdge){heldSince=ms;repeatAt=ms+400;}
        bool repeat=arrow&&!arrowEdge&&int32_t(ms-repeatAt)>=0;
        if(arrowEdge||repeat){
            int direction=(input.right||input.up)?1:-1;
            if(page==Page::Global&&!held&&!editing){
                // Down/right advances browser entries; up/left goes back.
                int move=(input.right||input.down)?1:-1;
                if(section==0)menu=(menu+move+(dualOscillator?6:4))%(dualOscillator?6:4);
                else if(section==1)browser=(browser+move+2)%2;
                else if(section==2)theme=(theme+move+38)%38;
                else{editAddress=14;delta=direction*(input.fine?.1f:1.f)/260.f;}
            }else if(held||(editing&&(input.up||input.down))){
                editAddress=address();delta=direction*(input.fine?.002f:((ms-heldSince)>2000?.05f:.02f));
            }else if(editing){
                int &slot=selectedRef();do{slot=(slot+direction+8)%8;}while(activeBinding(page,slot)<0);
            }
            repeatAt=ms+(repeat?80:400);
        }
        previous=input;
    }
};
inline float editParameter(unsigned address,float value,float delta,float maxCutoff=16000){
    const float* lo=amsynth_parameter_low;const float* hi=amsynth_parameter_high;
    if(address>=AMSYNTH_PARAMETER_COUNT)return value;
    if(amsynth_parameter_discrete(address))return std::clamp(value+(delta>0?1.f:-1.f),lo[address],hi[address]);
    float high=address==3?maxCutoff:hi[address];
    bool logarithmic=amsynth_parameter_logarithmic(address);
    float fraction=logarithmic?(std::log(value)-std::log(lo[address]))/(std::log(high)-std::log(lo[address])):(value-lo[address])/(high-lo[address]);
    fraction=std::clamp(fraction+delta,0.f,1.f);
    return logarithmic?std::exp(std::log(lo[address])+fraction*(std::log(high)-std::log(lo[address]))):lo[address]+fraction*(high-lo[address]);
}
}
