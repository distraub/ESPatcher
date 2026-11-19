// AMSynth's companion display content. Instrument-owned, shared with emulators. MIT.
#pragma once
namespace amsynth {
template<class Canvas> void drawGuide(Canvas& guide,uint16_t foreground,uint16_t background){
 guide.fillScreen(background);guide.setTextSize(1);guide.setTextWrap(false);guide.setTextColor(foreground,background);
 static const char* lines[]={"Sector ES-1 / AMSynth","1-8 select / Tab next","Up/down adjust","C Home / B Osc / R Env","N LFO / M Arp / L FX / V Gbl","Space panic / Opt1-4 chord","A/S/D/F play notes","SD Ctrl S save / Ctrl L load"};
 for(unsigned row=0;row<8;row++){guide.setCursor(8,5+row*16);guide.print(lines[row]);}
}
}
