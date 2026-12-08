# NeoTrellis input on Cardputer ADV

Optional Adafruit NeoTrellis at I2C 0x2E: SDA=G13, SCL=G15, VIN=5VOUT, shared GND. Existing display wiring is unchanged. On the breadboard use A–E groups: row 1 power, row 3 ground, row 5 SDA, row 7 SCL. Do not use 5VIN as an output or the internal G8/G9 bus. Power off and unplug USB before changing wiring.

With PCB silk pad 1 at top-left, pitches ascend left-to-right, then upward: silk pads 13–16 form the lowest row and pads 1–4 the highest row. Lowest pad follows the keyboard octave (default C4/MIDI60); Z/X change octave for new presses. Global scale/root and chord modes apply. Held notes release their original pitches after settings change. Keyboard, USB MIDI, and NeoTrellis share note ownership. LEDs are dim blue idle and green while physically held; panic blocks retrigger until release. Pad input uses fixed velocity100. The synth retains its four-voice limit.

I2C work runs on the UI core; the DSP callback performs no peripheral access. Short per-pixel writes use the successfully bench-tested transport. Missing hardware is optional. Any runtime bus error releases only pad-owned notes and leaves this peripheral offline until reboot. LEDs may retain their last state if communications fail. Existing keyboard and MIDI inputs continue.

Validation: all16 hardware diagnostic press/releases and LED feedback passed with zero errors before integration. Native sanitizer tests cover every octave/scale/root/chord combination, keyboard overlap, duplicate events, disconnect release, and panic gating. Run `sh Tools/test_native_controls.sh`; build `pio run -d Device/ADV -e cardputer_adv_external`. Integrated audible playback requires a user pad press; no automatic sound test.
