"""Prevent instrument semantics from creeping back into active host dispatch."""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]
files=['Core/DeviceRuntime.hpp','Core/DeviceHost.hpp','Apple/Shared/DeviceAudioUnit.mm','Apple/Shared/DeviceView.swift','Apple/Shared/DeviceModel.swift','Apple/App/HostMIDIInput.swift','device-app.mjs','device-worklet.js','device-runtime.mjs']
for name in files:
 text=(r/name).read_text()
 assert not re.search(r'amsynth|glitchdrums|pocket_analog|synth-v[1-9]|gs_parameter|gs_note',text,re.I),name
 assert not re.search(r'#include[^\n]*(?:Firmware/|Instruments/)',text),name
project=(r/'project.yml').read_text()
assert project.count('        removeHeaders: false')==2
assert project.count('          - SynthAudioUnit.mm')==4
assert project.count('          - SynthView.swift')==4
assert 'DeviceView(unit:' in (r/'Apple/App/GlitchSynthApp.swift').read_text()
assert 'DeviceView(unit:' in (r/'Apple/Extension/AudioUnitViewController.swift').read_text()
print('Architecture: active hosts contain no instrument-specific dispatch or UI')
