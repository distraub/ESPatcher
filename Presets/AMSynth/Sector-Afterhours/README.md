# Sector Afterhours — eight AMSynth starting patches

| Slot | Patch | Play it |
| --- | --- | --- |
| 1 | Velvet Sub | Low, rounded triangle/square bass; short single notes |
| 2 | Neon Fifth | Detuned fifth lead with dotted-eighth delay |
| 3 | Midnight Glass | Slow PWM pad; hold a three-note chord |
| 4 | Copper Bell | FM bell with a quiet octave overtone; sparse high notes |
| 5 | Folded Paper | Folded triangle pluck with gently moving harmonics |
| 6 | Sidewalk Swing | Two-octave up/down arp, 110 BPM, sixteenths, 22% swing |
| 7 | Rust Circuit | Driven pulse bass through grimy, wobbling delay |
| 8 | Satellite Dust | Filtered noise and faint pitched triangle; taps or long holds |

These are editable starting points, designed from the current shared parameter contract. They were rendered offline, not auditioned by a human or tested on the physical synth. Output was finite/bounded, each patch produced audio, and panic silenced each one. The SD files passed the actual firmware codec's CRC/decode/encode round-trip under sanitizers. No DSP, firmware schema or host controls were changed to add this bank.

## Cardputer SD

**Back up existing slots 1–8 before copying: these files use the same names and will replace those presets.**

Copy the contents of `SD/` to the card root, including both sound files and matching `.name` sidecars, producing:

`/ESPatcher/Presets/AMSynth/slot-01.es1p` through `slot-08.es1p`.

Reinsert the card and use **Ctrl+L**, select a slot, then Enter. There is no mounted SD volume available on the Mac during generation, so this bank has not been installed on your card. Saving from the instrument later uses the normal backup workflow; manually replacing files on a computer does not create that backup automatically.

All patches load with transport stopped, chord mode off and MIDI-learn bindings unchanged by the SD preset. Slot 6: press **minus** to start the arp, then hold notes/chords; latch is off. Press minus again to stop. Notes release normally; Space is panic.

## App / AU editor / web

In current firmware, use **Ctrl+L**, choose a factory slot (**1: Liquid Motion**, **2–8: bank patches**, **9: Velvet Sub**), then **Enter**. The same firmware menu supports Ctrl+S to save to 64 virtual slots. Use app **Save state** to retain your virtual card across sessions.

For older app versions, use **Restore state** and select the named `.epstate` file in `App-Web/`. The files include the current shared AMSynth module, so they select Analog or FM as appropriate. State files restore their saved module/UI settings and clear learned MIDI assignments; save your current state first if needed. These older state files embed their saved firmware; load current firmware to use the new in-firmware preset browser.

## Rebuild and verify

`node Tools/build_amsynth_bank.mjs`

`sh Tools/check_amsynth_bank.sh`

`bank.json` is the human-editable patch source. Parameter defaults come from the initialized bundled module; modified parameters are validated by its real state loader. Every render test uses 48kHz host output / shared 32kHz engine for six seconds including release/delay tail, with a three-note input for the pad and arp. Feedback/resonance in this bank avoid intentional free-running self-oscillation.

The current firmware supports 64 named slots, eight per page. This downloadable bank uses slots1–8; the user’s connected device instead retains their own **Liquid Motion** in slot1, with **Velvet Sub** relocated to slot9. Other bank patches remain in slots2–8. The downloadable bank remains the original eight-patch bank.
