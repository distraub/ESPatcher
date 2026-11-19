# AMSynth Cardputer ADV — 0.10.1 hardware candidate

By Alex Matheu. Target: **M5Stack Cardputer Adv Version (ESP32-S3), K132-Adv**.
This image is compiled and packaged, but has not been booted on physical hardware.
No microSD, PSRAM, Wi-Fi, Bluetooth, external controls, or computer is needed to play.

## What it contains

- Pocket Analog and FM Bell, compiled natively from `Firmware/instrument.c`, the
  same portable C source used by the Mac's `.gsm5` modules.
- Four voices with independent envelopes, four-pole ladder filter state and release tails.
- Idle slot, quiet release tail, then oldest-held-note allocation. Stealing uses
  a 32-sample transition; output has fixed 6 dB headroom and a soft peak bound.
- 32 kHz audio, 256-frame blocks, ES8311 codec through M5Unified's speaker driver.
- Built-in 240 × 135 display and ADV TCA8418 keyboard through official drivers.
- Audio producer/playback run on core 1; keyboard/display run on core 0.
- Fixed input queue and three static PCM buffers.
  Playback release callbacks control buffer reuse; UI/serial work stays outside DSP.
- Instrument changes have a 128-sample transition. Panic and octave changes drop
  held notes until their keys are released, preventing accidental stuck/retriggered notes.

This build does **not** interpret `.gsm5` files on-device, persist sound edits, sample
audio, or provide MIDI. Both examples are built into the flash image. Loading
custom native instruments currently means rebuilding this target. An ADV adapter
and native instrument execution are provided here; a hardware WASM runtime is
still an experiment for later.

## Controls

| Key | Action |
|---|---|
| A W S E D F T G Y H U J K | Chromatic C–C notes |
| Fn + 1 / 2 / 3 / 4 | Home / Global / OSC / LFO |
| Hold 1–8 + arrows | Turn that page's virtual knob |
| Shift + adjustment | Fine edit |
| Tab / Shift+Tab | Enter one-handed editing, next / previous knob |
| Left / right in knob-edit mode | Select knob |
| Up / down in knob-edit mode | Edit selected knob |
| Arrows in Global | Browse items and preview themes |
| OK / Enter | Open or confirm; keep theme |
| Esc / Backspace | Cancel preview, leave editing, or return Home |
| Z / X | Octave down / up, range 1–7 |
| Space or side G0 button | Panic; release held keys before playing again |
| Fn + 8 | Toggle diagnostics |

The arrow-marked punctuation keys work without Fn: comma = left, slash = right,
semicolon = up, period = down. Home starts at cutoff. Shape selects sine/saw/square
on Analog and 1:1/2:1/3:1 ratios on Bell. Parameters are retained across instrument
changes, lost on reboot. Theme is saved explicitly from Global and restored on boot.
Resonance ranges from 0–100%; its top end enters self-oscillation while a voice is
active. Cutoff tops out at 14.4 kHz on the 32 kHz ADV build. Edits preserve filter
state. The speaker driver master volume is fixed at 160/255; instrument Level
ranges from 0 to .5 (displayed as 0–100%).
Start with a low Level when testing headphones. Inserting a headphone plug disables
the built-in speaker on the ADV.

## Build and package

Install PlatformIO Core in a Python virtual environment, then run from the repo:

```sh
pio run -d Device/ADV
pio run -d Device/ADV -t package
```

The platform is pinned to `espressif32@6.12.0`, Arduino-ESP32 2.0.17, generic
ESP32-S3 N8 / 8 MB QD flash / no PSRAM. M5Cardputer, M5Unified and M5GFX are
pinned to exact official Git commits in platformio.ini. The driver package
licenses remain with their source dependencies; original project sources are
included in `source.tar.gz`. The app's `project.yml` does not build this target.

Outputs are in `build/cardputer-adv/0.10.1/` at the repo root:

- `amsynth-adv-0.10.1-merged.bin`: first-install image, flash at **0x0**.
- `firmware.bin`: app only, flash at **0x10000**, only with this package's layout.
- `bootloader.bin`, `partitions.bin`, `boot_app0.bin`: component images.
- `manifest.json`, `SHA256SUMS`, `source.tar.gz`: identity and reproducible source.

Packaging verifies each component at its exact offset in the merged image. The
partition layout provides two 3 MiB app slots and reserves the remainder for
storage; this firmware does not implement OTA updates or use that storage yet.

## When the device arrives

First flashing replaces the currently installed firmware. The merged image also
overwrites the NVS area with erased bytes, so back up any settings you want first.
Use a USB-C **data** cable. Choose the Cardputer's serial port explicitly; never
assume a port name in a script. To list ports:

```sh
pio device list
```

M5Stack's ADV download-mode instructions: switch power OFF; hold G0 while
connecting USB-C to the computer, then release G0 after power is applied.
https://docs.m5stack.com/en/core/Cardputer-Adv

From source, this uploads the bootloader, table and app to their correct offsets:

```sh
pio run -d Device/ADV -t upload --upload-port /dev/cu.YOUR_CARDPUTER_PORT
pio device monitor -b 115200 --port /dev/cu.YOUR_CARDPUTER_PORT
```

Or use esptool v4 with the merged image (replace PORT, no connected device has
been flashed as part of preparing this package):

```sh
python -m esptool --chip esp32s3 --port PORT --baud 460800 write_flash 0x0 amsynth-adv-0.10.1-merged.bin
```

Reset or power-cycle after flashing. The screen should show Pocket Analog.
If it reports “ADV not detected” or audio startup failure, keep the serial log;
do not force an original Cardputer pin map. To return to factory firmware,
use M5Stack's official M5Burner and select the Cardputer-ADV factory image:
https://docs.m5stack.com/en/uiflow/m5burner/intro

## First-device checks

1. Confirm the screen orientation, all note presses/releases, equal-count key
   swaps, octave changes, panic and both instruments.
2. Check speaker and headphone output separately at low volume; note whether
   unplugging headphones returns sound to the speaker.
3. Hold a note while changing parameters and switching instruments; check for
   stuck notes, unexpected full-volume output, clicks and dropouts.
4. Fn+8 opens diagnostics. `DSP max` should stay below the 8000 µs block budget.
   Press **8** for the repeating four-note chord, including note-on costs.
   `Voices` counts sounding voices including release tails. `Late` counts
   synthesis/conversion times over that budget. `Q gap` counts an
   empty software playback queue (includes startup); it is **not** a measured
   audible-underrun count. Free heap includes runtime allocations, unlike the
   static RAM figure printed by the linker. Serial prints these every two seconds.
5. Play and edit for several minutes, check heap stability and queue overflow.
   Send the serial output if anything fails. CPU capacity, actual codec rate,
   note latency, battery behavior and buffer continuity require the device.

Control logic can be checked on the Mac without the board:

```sh
clang++ -std=c++17 -O2 Device/ADV/tests/controls.cpp -o /tmp/gs-adv-controls
/tmp/gs-adv-controls
```


## Polyphony and CPU limits

Four voices is the initial engineering target, not a measured maximum for ADV.
Only active voices run DSP. Sine/FM use a 1024-entry interpolated sine table
initialized once at boot; saw/square use float PolyBLEP. Sample-loop phase math
is float, suited to ESP32-S3's single-precision FPU. Block coefficients are shared.
Voices and tables use fixed storage, with no heap allocation during rendering.

The shared source supports `GS_VOICE_COUNT` from 1 to 8 for native experiments;
this package is fixed to four. Do not infer eight-voice reliability from the switch.
CPU time, codec output and keyboard rollover still require the physical board.
FM Bell remains a simple FM example and can alias at high pitches/ratios.


## Ladder filter and themes

The ladder follows GlitchDrums' GDLadderFilter: four TPT stages with a linear
zero-delay feedback solve and stage saturation, feedback up to 4.2. The ESP32
adaptation uses a 257-point lookup for a bounded tanh approximation and shared
smoothed coefficients. It is close in character, not a bit-identical copy of the
full app filter. Four voices remain enabled; actual DSP time needs hardware.

`Assets/themes.json` contains the original FM1 RGB565 palette values and stable
38-theme order. Regenerate C/Swift palettes with `python3 Tools/generate_themes.py`.
The default is Desert Dusk, index 24. Theme changes do not generate audio commands.

## LFO controls

The eight-control order is cutoff, resonance, shape, attack, release, volume, LFO rate, LFO depth. Tab advances in this order on Home; up/down edit. The shared shape-selectable LFO modulates cutoff. Free rate is 0.05–20 Hz; depth 0–100% corresponds to up to ±3 octaves, clamped to the filter range. Depth defaults to zero. No physical timing measurements have been taken.

## Performance screen

The normal 240×135 screen now shows the instrument identity, voice count, octave, output oscilloscope and a numbered 2×4 control map. Selected controls are highlighted; FM Bell calls slot 3 RATIO while Pocket Analog calls it WAVE. Fn+8 toggles diagnostics and the normal view; keyboard controls remain the same. A 240×135 RGB565 sprite is allocated once (64,800 bytes of heap), then pushed at up to 20 fps. Audio publishes to a lock-free scope ring independently of drawing. This framebuffer and timing still require validation on the physical device.

## Screen navigation and virtual knobs (0.10.1)

- Fn+1 Home, Fn+2 Global, Fn+3 OSC, Fn+4 LFO. Fn+8 toggles diagnostics.
- Home: cutoff, resonance, shape, attack, release, level, LFO rate, LFO depth.
- OSC: shape, attack, release, cutoff, resonance, level; slots 7–8 inactive.
- LFO: rate, depth; slots 3–8 inactive. LFO remains triangle → cutoff.
- Global: Instrument and Theme browsers. Arrows move, OK opens/confirms. Instrument browsing does not load until OK.
- Hold 1–8 and use arrow-marked keys to change that page's knob. Shift makes adjustments ten times finer; held arrows repeat after 400 ms and accelerate after two seconds.
- Tab enters one-handed editing and advances slots (Shift+Tab reverses); left/right choose a slot, up/down edit it. Esc leaves editing, then returns Home. In Global, Tab moves browser entries instead.
- Arrow-marked physical keys work without Fn: comma = left, slash = right, semicolon = up, period = down. SDK arrow events are accepted too.
- Esc/backspace cancels theme preview or returns Home. OK saves theme; NVS write waits until keys and audio tails are quiet. Boot restores the saved palette. Navigation positions remain session-local.
- Existing letter note keys, Z/X octave and Space/BtnA panic remain available across screens. Keys 1/2 no longer load instruments directly; 8 is now a virtual knob selector, not the chord test. Test chord remains in the Mac app.
- Global keeps Home knob assignments; browsing and theme changes do not reset audio. Loading a different instrument clears held notes safely.

The Mac preview uses Command+1–4 or the navigation buttons instead of Fn+1–4. All virtual-knob/browser behavior uses the same `Core/Navigation.hpp` state machine through an Objective-C++ bridge. A generic descriptor for arbitrary instrument pages and external-knob pickup are future work; these four pages target the current supported synth profiles.

### Direct screen keys (ADV 0.10.1)

C = Home, V = Global, B = OSC, N = LFO on both Mac and ADV. Command+1–4 (Mac) and Fn+1–4 (ADV) remain alternate shortcuts. Minus is reserved for Play/Stop and equals for Record arm; neither starts transport or recording yet. M/Q/I/O are reserved for future Arp/Sequence/Effects/Info screens. Number keys and arrow-marked punctuation retain virtual-knob editing.

## Arpeggiator (0.10.1)

M opens Arp; minus toggles Play/Stop once per press, regardless of keyboard repeat.
Fn+5 is an alternate Arp shortcut. Equals remains reserved for recording.
The Arp bank is: 1 Pattern, 2 Rate, 3 Gate, 4 Octaves, 5 Latch, 6 Play, 7/8 unused.
Patterns are Up, Down, Up/Down (no repeated endpoints), and deterministic Random.
Rate uses Global tempo and musical divisions, with gate 5–100% and octave range 1–4.
Defaults: stopped, Up, 1/8 at 120 BPM, 50% gate, one octave, latch off.

When stopped, new notes play normally. Play switches the currently held chord into
arp playback; Stop releases generated notes through their normal envelopes and
does not automatically retrigger physically held keys. Release/repress to play
manually. With latch on, release keeps the chord; the next new chord after all keys
are up replaces it. Turning latch off retains only physically held notes. Space
clears all voices and the latched chord immediately, keeping transport/latch settings.
Changing screens does not stop the clock. The screen shows actual audio step/note
status and eight moving step lamps; rate, gate and range edits run in audio.

Both native instruments compile the same fixed-size, allocation-free `Firmware/arp.h`
and `instrument.c` as the WASM modules. Playback is sample-clocked; no UI timers
schedule notes. Theme flash writes now also wait for transport to stop. Actual ADV
CPU timing and physical key behavior remain unmeasured.

## Tempo-synced arpeggiator (0.10.1)

Open Global (V), select Tempo, then OK. Arrows change BPM by 1; Shift+arrows by
0.1. Range 40–300 BPM, default 120. Edits apply live; OK or Esc returns to Global.
The Arp rate knob now selects 1/1, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32,
or 1/32T; T means triplet. Default is 1/8 at 120 BPM (4 steps/sec). Tempo changes
preserve fractional position within the current step, including gate timing.
Tempo survives instrument changes but is RAM-only on ADV; AU state saves it on Mac/iOS.
Older arp modules remain free-running and retain the Hz control in the app.
This is the instrument's internal tempo; external host/MIDI clock sync is not implemented.

## LFO shapes and tempo sync (0.10.1)

N opens the LFO page: 1 Shape, 2 Rate, 3 Depth, 4 Sync; slots 5–8 unused.
Shapes are sine, triangle, square, saw and sample-and-hold. The graphic replaces
output scope on this page: grey full-scale shape, accent depth-scaled trace, and
a cursor/dot from the actual audio-phase/value snapshot. Sample-and-hold uses a
scrolling value history. Phase continues through silence and is not simulated in UI.

Sync defaults on, using Global BPM and musical divisions (including triplets).
Default half-note cycle at 120 BPM equals 1 Hz. Free mode restores the 0.05–20 Hz
control. Home knobs 7/8 remain rate/depth; rate follows the same Sync/Free setting.
Shape, rate, mode and tempo edits preserve LFO phase and filter memory. Depth
still defaults to zero; modulation destination remains cutoff. There is one shared
LFO across the four voices. Hardware timing and animation still need physical testing.

## Tested external ILI9341 display wiring

`pio run -d Device/ADV -e cardputer_adv_external` builds AMSynth with the
DEVMO red 2.8-inch SPI TFT V1.2 in 320x240 landscape. Existing internal-screen
builds remain available. All AMSynth controls, pages, menus, diagnostics, chord
and MIDI-learn overlays rasterize at native 320x240 resolution. Logical instrument coordinates reflow
before rasterization; there is no rendered-pixel enlargement. Native Font2 text,
310-point LFO curves, and floating-point trace coordinates replace the initial
scaled-pixel prototype. The built-in display shows a key guide.

Power OFF and unplug USB before changing wires. Looking into EXT with G0 left
and Reset right, near row means nearest the back sticker:

| TFT | ADV EXT |
| --- | --- |
| VCC | 5VOUT: near row column 3 |
| GND | GND: near row column 2 |
| CS | G5: far row column 7 |
| RESET | G3: far row column 1 |
| DC | G4: far row column 2 |
| SDI/MOSI | G14: far row column 5 |
| SCK | G40: far row column 4 |
| LED | G6: far row column 3, 3.3V control |

This assumes the tested V1.2 module's transistor-controlled backlight, not a bare
LCD. Do not connect LED to 5V. Leave SDO and the five touch pins disconnected.
The built-in SD CS (G12) stays inactive; SD/touch support is not implemented here.
The external LCD uses the SPI controller opposite the built-in LCD, at 40MHz (initial color test used 10MHz).

UI drawing and transfers run on core 0; audio remains on core 1. The external target uses one 153,600-byte native RGB565 framebuffer, with no
second framebuffer or scaling buffer.
The UI framebuffer stays unchanged until all eight strips (the final strip is 16 rows) are transferred; controls
and MIDI continue polling between transfers. Refresh targets 20fps, with bounded 32-row transfers (about 4.1ms wire time at
40MHz), rather than blocking on a complete frame. Serial diagnostics add `external=320x240 tx_max_us=...`.
Start at low volume and inspect `late`, `q_gap`, `overflow`, and `audio_error`
after manual playing before claiming real-time hardware validation.

Native-resolution hardware startup validation (2026-11-17): 92,528 bytes free heap,
18.5-19 completed fps after startup, worst observed strip transfer 4,698us;
late=0, overflow=0, audio_error=0, q_gap=2 stable after startup, voices=0/4.
These are idle measurements, not a loaded audio stress test. Display orientation
uses MADCTL 0x28 (landscape, no mirror), confirmed visually on this module.

### Startup SD check with the external display

The native AMSynth firmware probes the built-in microSD slot at boot, before
starting audio and the external display. It mounts with format-on-failure off,
reads card capacity and opens the root directory read-only, then unmounts
and releases the SPI bus. Serial diagnostics repeat the cached result as
`SD startup: mounted=… root_read=… card_MiB=…`.

This is a detection test, not runtime storage or an instrument loader. The SD
socket shares G40/G14 with the external LCD; the diagnostic deliberately uses
those devices sequentially. No files are created or modified by the probe.

### AMSynth SD presets and brightness

- **Ctrl+S** opens Save preset; **Ctrl+L** opens Load preset.
- Select slot 1–8 with its number or up/down, then **Enter**. An occupied save
  slot requires another Enter press to confirm replacement. **Esc** cancels.
- Opening the preset menu silences held notes and stops the arpeggiator.
- Files are `/ESPatcher/Presets/AMSynth/slot-01.es1p` through `slot-08.es1p`.
  They hold Analog/FM selection, sound parameters including oscillator 2, octave, scale, root,
  chord mode, and pad base. Loaded transport is always stopped. Theme, MIDI
  learn mappings, and brightness stay as device settings.
- Save writes a temporary file and verifies it before replacing a slot. The
  previous generation is retained as `.bak`. Load checks size, version, CRC32,
  and parameter bounds before publishing settings to the audio queue. A missing
  final file can recover from the backup; invalid files are refused. FAT does
  not make this a power-loss-proof filesystem transaction.
- Card access runs only on core 0. The UI waits for the current display frame,
  releases its SPI driver, mounts the SD, completes the file operation, unmounts,
  then restores the display bus. The screen briefly holds its image. DSP and
  playback continue on core 1; file I/O never enters the audio callback.
- In **Global**, select **Brightness** and press Enter (or press **9**), then
  use arrows for 5% steps or
  **Shift+arrows** for 1%. Press 9 again, Esc, or select another control to leave
  brightness editing. Range is 10–100%; both screens dim. The hardware remembers
  the value independently of sound presets. The external screen uses 20 kHz PWM
  on its existing G6 backlight control; it needs no wiring changes.

The explicit serial maintenance command `ESPATCHER PRESET VERIFY\n` first
validates existing slots read-only, then checks save/read/replacement/restore in
the highest-numbered empty slot. It refuses to overwrite occupied slots and
leaves the current sound in the selected slot. The original physical SD check
passed with the external display attached; further oscillator-format validation
is recorded with the oscillator 2 work. Do not remove the card during a save.

The `.es1p` preset format is AMSynth-specific and separate from desktop/browser
`.epstate` sessions. Desktop/browser still use their existing Save state / Restore
state controls; SD hardware access is not emulated.

### Second oscillator

See [AMSynth oscillator 2](../../docs/AMSYNTH-OSCILLATOR2.md) for the new OSC-page
controls, backward-compatible preset/state formats, and physical CPU/memory
measurements. Oscillator 2 starts OFF; select B, then 5 to raise MIX2. Four voices
remain enabled. Delay/reverb are not implemented yet.

### New waves and OSC shaping

[Waveforms, PWM and folding](../../docs/AMSYNTH-WAVES-AND-SHAPING.md) adds triangle,
25% pulse, 12.5% pulse, and noise. OSC slots 6/7/8 are now width offset, PWM depth,
and fold, with envelope/filter controls retained on Home. Presets v1/v2 still
load; new saves use v3. The latest physical 40-case test completed with no late
blocks or new underruns. [Dirty delay/filter](../../docs/AMSYNTH-DIRTY-DELAY-DIRECTION.md)
is the next effects direction; no reverb is planned.

Current AMSynth controls, final screen order, octave continuity and state compatibility: [dirty delay/envelope/modulation guide](../../docs/AMSYNTH-DIRTY-DELAY.md).
