# AMSynth oscillator 2

The active native firmware and ABI 2 app/web modules use the same oscillator
DSP, parameter ranges, keyboard controls, and pixel renderer. Four voices remain
enabled. Oscillator 2 shares each voice's filter and amplitude envelope. Analog
adds a second selectable oscillator; FM Bell can blend the same additional
oscillator with its existing FM signal and strike envelope. The latest [waves and shaping pass](AMSYNTH-WAVES-AND-SHAPING.md) replaces the
OSC envelope/filter duplicates with width/PWM/fold controls. No delay is included;
reverb has been dropped from the plan.

Press **B** for OSC. Select a control by number and adjust with arrows, or use the
emulator's matching knob:

| Slot | Control | Range |
| --- | --- | --- |
| 1 | Wave / FM ratio | Original oscillator control |
| 2 | Wave 2 | Sine, saw, square, triangle, two pulse widths, noise |
| 3 | Tune 2 | −24 to +24 semitones |
| 4 | Fine 2 | −50 to +50 cents; Shift for finer editing |
| 5 | Mix 2 | OFF / 0–100%; 50% equal blend, 100% oscillator 2 only |
| 6 | Pulse-width offset | −45 to +45 percentage points |
| 7 | PWM depth | Existing LFO, independent depth |
| 8 | Fold | 0–100%; attack/release/cutoff remain on Home |

Mix defaults to zero. The normalized mix and pitch ratio are smoothed, so live
adjustment does not reload voices or filters. Pitch ratio is calculated once per
block, not with an exponential for every sample. Oscillator 2's waveform is only
evaluated while its smoothed mix is active. All voice storage is fixed-size.

## Compatibility and tests

Current shaping state is version 5 (276 bytes), with v3/v4 upgrade support.
Original sound parameter IDs 0–18 and scale/root routing IDs 19/20 are unchanged.
New IDs are 21 waveform, 22 semitones, 23 cents, and 24 mix. MIDI learn supports
the new controls within the existing 16-mapping capacity. Home's controls and
Global brightness remain unchanged; legacy navigation does not opt into the new
OSC layout.

The initial oscillator-2 SD `.es1p` version 2 files are 140 bytes with an explicit little-endian layout and
CRC32. The decoder still accepts 116-byte version 1 files, supplying oscillator
2's disabled defaults. The latest shaping pass writes version 3 (152 bytes), while reading versions
1 and 2. Older firmware cannot read new version 3 files. Existing files are not rewritten merely by loading them.
The initial portable module state version 4 is 264 bytes; version 3's 240-byte state also
loads with oscillator 2 off. Transport always restores stopped. Desktop/browser
`.epstate` sessions retain their opaque module/state behavior.

Validation includes:

- A native comparison against the pre-change engine body: bit-identical float
  PCM with oscillator 2 off across Analog/FM, original waveforms, four notes,
  modulated resonant filtering, and release tails.
- Sanitized pitch checks at 440, 880, and 220 Hz, combined semitone/fine tuning,
  all nine waveform combinations, extreme pitches, four voices, resonance/LFO,
  bounded finite output, and complete note release.
- New and legacy SD preset codecs, corruption/NaN/range rejection; new and old
  portable states; retained scale/root; and new-control MIDI learn/routing.
- Native/WASM framebuffer equality including negative oscillator 2 tuning and
  its mix values, plus the existing worklet/audio/runtime/AU checks.

## Initial oscillator-2 timing baseline — November 17, 2026

The newer [waves/shaping measurements](AMSYNTH-WAVES-AND-SHAPING.md) supersede
this initial baseline.

[Raw Cardputer trace](validation/oscillator2-cardputer-2026-11-17.log).
The explicit serial maintenance command `ESPATCHER OSC BENCH\n` runs only while
idle, with no active preset menu or transport. Audio DSP renders real four-note
voices, while speaker PCM is forced to silence. The display and normal UI loop
continue running. It restores the current engine parameters afterward.

Four held notes: MIDI 48, 60, 67, 76. Cutoff 12.5 kHz, full resonance, full-depth
20 Hz free LFO. Oscillator 2 uses square, +7 semitones/+50 cents, at 50% mix.
Each case warms for 16 blocks, then measures 128 blocks at 32 kHz / 256 samples.
Measured block work includes DSP, output conversion, and scope publication;
setup is excluded from the per-case steady-state statistics. The test's silent
output skips the normal signal-dependent output finite/clamp path. This is a
bounded test, not a proof under arbitrary USB/MIDI traffic or SD activity.

| Engine / oscillator 1 | Oscillators | Average block µs | Max measured steady-state µs |
| --- | ---: | ---: | ---: |
| Analog sine | 1 | 3147 | 3706 |
| Analog sine | 2 | 4467 | 5083 |
| Analog saw | 1 | 3277 | 3931 |
| Analog saw | 2 | 4564 | 5219 |
| Analog square | 1 | 3621 | 4134 |
| Analog square | 2 | 4834 | 5520 |
| FM Bell, ratio 3:1 | 1 | 3747 | 4255 |
| FM Bell, ratio 3:1 | 2 | 4937 | 5661 |

Overall observed maximum including warm-up/transitions: **6311 µs**, below the
**8000 µs** block deadline. Late blocks, queue overflow, and audio errors remained
zero. Startup queue-gap count stayed at 2. Display refresh recovered to 18 fps.
Free heap: **90,608 bytes**; largest free 8-bit-capable block: **49,140 bytes**.
These are snapshots, not reserved memory for effects. A 1-second mono int16 delay
would need 64,000 contiguous bytes and would not fit that largest block as-is.
A shorter delay is a plausible next experiment. The planned dirty delay/filter still needs
its own buffer budget, listening checks, and worst-case hardware measurements.

Final-image SD check also passed on the Cardputer: the existing version 1 preset
in slot 8 decoded read-only with oscillator 2 off. An unused slot 7 completed
version 2 save/read, replacement/read with −7 semitones/−12.5 cents/50% mix, and
original-sound restore/read, in 656 ms. The current sound remains in slot 7; slot
8 was not modified. Display refresh returned to 18 fps, and late/overflow/audio
error counters stayed zero. Free heap after mounting SD was 90,392 bytes.
[SD validation trace](validation/oscillator2-sd-2026-11-17.log).
