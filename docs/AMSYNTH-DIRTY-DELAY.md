# AMSynth: dirty delay, envelopes and modulation

Sector ES-1 hardware, Mac app/AU and browser use the same instrument-owned DSP and controls. iOS app/AU packages the same module. Refresh the local browser after rebuilding; public hosting has not been updated.

Screen order (Fn+1 through Fn+7): Home, OSC, LFO, Arp, Envelope, Dirty FX, Global. Letter shortcuts stay C, B, N, M, R, L, V respectively. Octave Z/X now changes future keyboard notes without a panic: held pitches release correctly at their original pitch, other notes and FX tails continue.

- **R / Envelope:** Attack, Decay, Sustain, Release. Old patches default to full sustain and preserve their original attack/release behavior.
- **N / LFO:** slot 5 TARGET selects cutoff, oscillator 1 pitch, oscillator 2 pitch, both pitches, oscillator 2 mix, fold, width or level. DEPTH controls the selected target. The dedicated OSC PWM control continues independently.
- **L / Dirty FX:** Time, Feedback, FX Mix, FX Cutoff, FX Resonance, Drive, Grime, Wow. Default Mix OFF preserves the dry signal exactly. Raise Mix to hear it. High FX resonance can self-oscillate without held notes; feedback above 100% regenerates into bounded saturation.
- **V / Global:** select Delay Sync and press Enter to toggle Free/Tempo. Tempo uses global BPM; the FX Time control becomes Division. Divisions: quarter, dotted eighth, eighth, eighth triplet, dotted sixteenth, sixteenth, sixteenth triplet, thirty-second. Wow is disabled in tempo mode.
- **Space / Panic:** stops voices and clears/disarms the FX tail. A new note or FX knob edit rearms it.

The effect is an original low-bandwidth character model inspired by the Monotron Delay, not a circuit clone. A shared saturating 8 kHz two-pole filter feeds a 4 kHz, 16-bit delay ring (16 KB). Free time covers 20–1000 ms; tempo divisions fit the global 40–300 BPM range, including a 1500 ms quarter at 40 BPM. Slewed time changes bend pitch. Grime adds quantization/noise; bounded drive and DC blocking contain regeneration. There is no reverb.

SD presets now write v7 (208 bytes) and read v1–v6. Portable app/web state writes v9 and reads v3–v8. Missing controls take compatible defaults. Transport is stopped on load; delay audio is not stored. Brightness remains a separate device setting. No allocation, filesystem access or locks occur in the DSP render path.

Validation includes actual worklet/AU audio, shared native/WASM framebuffer hashes, sanitizers, old state/preset upgrades, ADSR timing, all LFO targets, delay timing, bounded regeneration, self-oscillation and silent panic. Legacy dry Analog/FM waveforms also compare bit-for-bit with the pre-change engine when the added features are off.

Hardware validation, 2026-11-17: 48 silent stress cases, 16 warm-up plus 64 measured 256-frame blocks per case at 32 kHz. Four normal/high notes, both engines, all waves, full PWM/fold and extreme FX; final cases add both-pitch LFO routing and tempo sync. Worst measured steady-state block 6694 µs; maximum including warm-up 7422 µs against an 8000 µs deadline, zero late blocks, zero event overflows/audio errors. Speaker queue-gap counter rose from startup 2 to 7 during the full test (including case resets); this is not a claim of zero playback gaps under every condition. Display roughly 19–20 fps. Free heap 72832 bytes, largest block 31732; after SD verification 72616 free. Static RAM 116388 bytes; flash 806947 bytes. Throughput optimization (-O2, no fast-math) applies to the external-display target.

Physical SD verification read existing slots 6–8 successfully and round-tripped/overwrote a test copy only in previously empty slot 5; existing files were preserved. The slot-5 file is the current sound, not a special factory preset. See [serial validation log](validation/amsynth-dirty-delay-2026-11-17.txt). Test renders were silent; live musical quality remains for listening on the device.

## Arpeggiator swing

Arp (M or Fn+4), control 7: SWING, 0–50%. Zero is straight. Amount delays the second note of each pair: intervals become base*(1+amount), then base*(1-amount), so a pair always spans two straight intervals. At 25%, the split is 62.5/37.5; at maximum 50%, it is 75/25. Swing follows the selected arp division and global tempo. Gate is a proportion of each actual long/short interval. Tempo and swing edits preserve progress within the current step; transport restart starts on the long step. The render-owned clock uses no allocation, locks, wall-clock timers, or host UI timing.

Swing is saved in SD presets and app/web state, supports MIDI learn, and defaults to zero when loading old files. C timing tests cover exact straight/swing onset and note-off times, fractional-tempo drift, live tempo/amount edits, and transport restart. Existing worklet/AU, preset migration, oscillator, envelope, delay, and native/WASM framebuffer tests pass with the new control.

Display observation reported by user on 2026-11-18: after extended use, brightness at 100% produces no observed dimming/flicker; intermittent dimming had occurred at 70%. This strengthens the backlight-dimming-path hypothesis but does not yet establish a cause. The swing update leaves panel/PWM configuration unchanged.

Swing build hardware regression, 2026-11-18: existing 48-case silent DSP stress suite completed with 7562 µs maximum including warm-up, zero late blocks, zero event overflows/audio errors, free heap 72792 bytes. The speaker queue-gap counter rose from startup 2 to 12 during case transitions. This suite checks existing worst-case DSP load with swing at its default; exact swung onset/gate timing is covered by `Tests/arp_swing.c`. [Serial log](validation/amsynth-swing-2026-11-18.txt).
