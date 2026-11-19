# GlitchDrums on Cardputer ADV — experimental native port

This is a separate flashed instrument prototype, not an SD-loadable module yet.
The MIT ESPatcher host and historical 0.17.16 `.gsm5` browser baseline are unchanged.
The active ABI 2 app/web module uses the same prepared 0.17.20 Cardputer DSP
overlay and two-voice limit as this native target. Its editor and raw-input
adapter still differ from this physical editor; full hardware UI parity is not
yet established. This
firmware and its adapted GlitchDrums sources are GPL-3.0-only.

The device overlay incorporates FM-1 0.17.20 (`277f9b42`) optimizations. See
`Instruments/GlitchDrums/cardputer-upstream/UPSTREAM.json` for exact source hashes.
The preparation script generates device-only changes under `.pio/generated-device`.

## Build

```
pio run -d Device/ADV/GlitchDrums -e glitchdrums_device
sh Device/ADV/GlitchDrums/tests/run.sh
```

Use the same Arduino 3.3.7 / IDF 5.5.2 platform as the working USB-host target.
The older full-framebuffer experiment and voice benchmark remain separate
`glitchdrums_full` / `glitchdrums_cpu` targets. Building never flashes.

## First playing profile

- All eight engines, original sequencer/patterns, presets and all 30 punch effects.
- Original 44.1 kHz output. ECO 1X is selected at boot; BAL/HIGH remain heavy.
- Two overlapping voices per synth lane in this first profile. Four-voice engine
  state remains compiled; `GD_DEVICE_SYNTH_VOICES` selects the device ceiling.
- Delay history 8,192 samples (about 186 ms), glitch history 16,384 samples
  (about 372 ms). Longer delay divisions fold down by octaves. Punch tape retains
  its original 32,768 samples. These are deliberate hardware differences.
- 512-frame output submissions comprise two original 256-frame render calls.
  DSP jobs are 32 frames, preserving the existing 32-frame control boundary.
- Compact landscape UI replaces the original 240x240 framebuffer. It shows
  transport, selected lane, sequence steps, waveform and four active controls.
  It is a first device editor, not a complete replica of every original screen.
- Default master is restored to the original 800/1023 at the user's request.
  No sequence starts automatically. Automated tests use an acknowledged mute
  command. Virtual knob 1 changes the playing level.

## Keys

| Key | Action |
| --- | --- |
| `-` / `=` | Play/stop / record |
| Space | Panic: stop transport, release voices and clear effect histories |
| C / V / B / N / M / L | Home / Global / Voice / LFO / FX / Presets |
| Fn + 1–8 | Home / Global / Voice / LFO / FX / Sequence / Punch / Presets |
| 1–8 | Select virtual knob; selection remains after release |
| `;` or `/` / `.` or `,` | Turn selected knob up / down, with held repeat |
| Tab | Next virtual knob |
| Opt + 1–8 | Select drum/synth lane |
| Z / X | Octave down / up |
| Fn + E | Original ENV action / envelope page |
| Fn + S | Save project while stopped/quiet; preset screen saves a user preset |
| Enter on Presets / Punch | Load selected preset / toggle selected punch effect |
| Ctrl + 4–7 | MIDI Learn one of the four active sound controls |
| X after MIDI learning | Finish Learn (original OCT+ action); Fn+S persists maps |
| Ctrl + 9, then first pad | Learn controller's first pad note |
| Ctrl + 0 | USB-host mode / save-log-and-reboot confirmation |
| Enter / Del in confirmation | Confirm / cancel |

Virtual knobs: **1 Level, 2 Select, 3 Page/Algorithm, 4–7 active controls,
8 Presets**. The four control labels and values are instrument/page dependent.

Piano keys use `A W S E D F T G Y H U J K`. On Sequence, the sixteen step keys
are `Q W E R T Y U I O P A S D F G H`. MIDI channel 1 notes starting at the learned
pad note (default 36) address lanes 1–8, repeated one octave higher on pads 9–16.
Explicit MIDI channels 2–8 preserve upstream lane addressing.

For the already-tested powered hub, Ctrl+0, disconnect Mac, Enter, then attach
the working hub/controller arrangement. MIDI input is transferred through a
bounded mailbox; it never mutates DSP state from the USB task.

## Engineering boundaries

One owner serializes controls, original loop and audio API calls. The second
ESP32 core renders only disjoint voice lanes using upstream's checksum/commit
boundary. It joins before controls, FX or storage can change. A worker timeout
fails closed via reset rather than racing possibly active voice state.

The shared voice loop, audio mixer and selected hot helpers execute from ESP32
instruction RAM. The FM-1's out-of-line clamp workaround is removed only in this
device overlay; its protected-ROM rationale still applies to the FM-1 compiler.
No FM-1 core bootstrap or cache-control code is transplanted onto ESP32.

Project storage uses its own NVS namespace. NVS is shared with existing mappings
and USB diagnostics, so a large project can fail to save when storage is full;
check the on-screen save result. Storage/SD integration and save-failure recovery
still need physical validation. The original AMSynth recovery image is preserved
outside the repository before installation.

Benchmarks distinguish stage peaks, submission time, real-time block throughput
and sampled empty-queue observations. An empty-queue counter of zero alone does
not prove glitch-free playback. Heavy effects, chords, UI edits and USB traffic
still require combined physical testing before calling this production-ready.

## External ILI9341 prototype

Build `pio run -d Device/ADV/GlitchDrums -e glitchdrums_external` for the
DEVMO red 2.8-inch SPI TFT V1.2 (ILI9341, 240x320). This target displays the
instrument snapshot editor in 320x240 landscape, retaining keyboard/MIDI/audio
behavior. The built-in display shows a short key guide. The internal-screen
`glitchdrums_device` target remains available.

Wire with USB unplugged and the power switch OFF. With G0 left / Reset right,
looking into the EXT socket, the row nearest the back sticker is the power row.
Ground was independently confirmed by continuity to the USB shield.

| TFT | Cardputer ADV EXT |
| --- | --- |
| VCC | 5VOUT, near row column 3 |
| GND | GND, near row column 2 |
| CS | G5, far row column 7 |
| RESET | G3, far row column 1 |
| DC | G4, far row column 2 |
| SDI/MOSI | G14, far row column 5 |
| SCK | G40, far row column 4 |
| LED | G6, far row column 3; 3.3V backlight-control signal |

Leave SDO/MISO and touch pins disconnected. This pinout assumes the tested
transistor-controlled V1.2 backlight board, not a bare LCD panel. LED must not be
connected to 5V. The target holds built-in SD CS (G12) inactive; SD access and touch
are not implemented in this prototype. External SPI uses the controller opposite
the built-in LCD, at the proven 10MHz clock. Rendering uses one 320x40 RGB565
strip (25,600 bytes), never a full display framebuffer or an audio callback.
The six strips update individually only when their snapshot content changes. Each
transfer is clipped to eight rows (about 4.1ms of wire time at 10MHz), returning
to audio service between transfers; the serial report includes UImax.

First hardware check: page/values visible; 1-8 selects knob, punctuation turns,
C/V/B/N/M changes pages and Fn6 opens sequence. Playback stays stopped at boot.
After starting audio manually, inspect serial `late` and `underruns` counters
before claiming the larger-screen build meets real-time performance targets.
