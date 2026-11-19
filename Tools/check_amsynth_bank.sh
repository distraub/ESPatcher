#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d /private/tmp/ep-bank.XXXXXX)
trap 'rm -rf "$work"' EXIT
cat > "$work/check.cpp" <<'CPP'
#include "Firmware/AMSynth/Preset.hpp"
#include "Firmware/AMSynth/PresetName.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>
#include <cassert>
#include <iostream>
int main(int argc,char**argv){
 for(int i=1;i<argc;i++){
  std::ifstream f(argv[i],std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});
  amsynth::Preset p;assert(amsynth::decodePreset(b.data(),unsigned(b.size()),p));
  uint8_t roundtrip[amsynth::presetBytes];assert(amsynth::encodePreset(p,roundtrip));
  assert(b.size()==sizeof roundtrip&&!memcmp(b.data(),roundtrip,sizeof roundtrip));
  assert(p.parameters[8]==0&&p.chord==0);
  auto label=std::filesystem::path(argv[i]);label.replace_extension(".name");std::ifstream names(label,std::ios::binary);std::vector<uint8_t> name((std::istreambuf_iterator<char>(names)),{});char decoded[33];assert(amsynth::decodePresetName(name.data(),unsigned(name.size()),amsynth::presetGet(b.data()+b.size()-4),decoded));std::cout<<argv[i]<<": codec round-trip passed\n";
 }
}
CPP
clang++ -std=c++17 -fsanitize=address,undefined -I. "$work/check.cpp" -o "$work/check"
"$work/check" Presets/AMSynth/Sector-Afterhours/SD/ESPatcher/Presets/AMSynth/*.es1p
