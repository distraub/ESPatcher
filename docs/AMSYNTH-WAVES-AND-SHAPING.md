# AMSynth waves and OSC shaping

The active hardware, desktop, and web modules share this DSP and OSC layout.
The original wave IDs stay fixed: 0 sine, 1 saw, 2 square. New waves are 3
triangle (`TRI`), 4 25% pulse (`PULSE25`), 5 12.5% pulse (`PULSE12`), and 6 noise.
Analog exposes all seven on both oscillators. FM Bell's first control remains
its three ratios; its second oscillator exposes all seven waves.

Press **B** for OSC. Slots 1–5 remain wave 1/ratio, wave 2, semitone tuning, fine
detune, and mix. Slots **6–8** now control **pulse-width offset**, **PWM depth**,
and **fold amount**. Attack, release, and cutoff remain on Home.

Pulse-width offset (`PW OFF`, meaning offset, not bypass) shifts square/25%/12.5%
pulse duty by up to ±45 percentage points. The resulting duty is clamped to
3–97%. The same offset applies to both pulse oscillators. Non-pulse shapes ignore
it. PWM uses the existing LFO rate/shape with a separate depth; maximum depth adds
up to ±45 percentage points before the duty clamp. The existing Home DEPTH still
controls LFO-to-filter modulation independently. Pulse generators remove their
DC offset and normalize their peak; perceived loudness can vary across waves.

Folding processes each voice's oscillator blend before its existing filter and
envelope. It uses a periodic triangle fold and first-order antiderivative
anti-aliasing, with per-voice history, a smoothed drive/mix, and no allocation.
The old waves use their original generation path when shaping is bypassed.
PWM, width offset, and folding default to zero, including when upgrading older
presets. Noise has independent, deterministic per-voice/per-oscillator seeds.
Triangle uses a PolyBLAMP corner correction; pulse/square use PolyBLEP. These
reduce aliasing, rather than promise alias-free output at every pitch.

The new OSC controls are parameter IDs 25–27. SD preset version 3 is 152 bytes;
versions 1 (116 bytes) and 2 (140 bytes) still load with missing controls disabled.
Portable state version 5 is 276 bytes and accepts earlier versions 3 and 4.
The generic host still treats these as opaque instrument-owned state.

## Validation

The full device/runtime/AU/worklet/browser suite passes. Native and WASM pixel
hashes match, including new waves and signed controls. Sanitized tests cover all
49 Analog wave pairs, extreme pitches, full resonance, PWM and folding, finite
output, voice releases, seed independence, static-width DC/bounds, folder bounds,
old/new state and presets, and FM ratio clamping when switching from Analog.
One tested folded triangle harmonic was reduced by 9.8 dB compared with the
naive triangle; this is a targeted spectral check, not a full audio-quality review.
The original three waveforms, four-note filter/LFO and releases remain
bit-identical to the pre-oscillator-2 source when oscillator 2 and shaping are off.

## Cardputer timing — November 17, 2026

[Final physical trace](validation/waves-shaping-cardputer-2026-11-17.log).
The silent `ESPATCHER OSC BENCH\n` maintenance test renders real DSP with four
held voices while forcing speaker PCM to zero. Display drawing continues. Each
case warms for 16 blocks and measures 64 blocks at 32 kHz / 256 samples. It tests
all seven waves with one/two oscillators at normal notes (48, 60, 67, 76) and
extreme high notes (108, 115, 120, 127), plus FM and full PWM/folding cases.
Resonance and filter-LFO depth are full, with a 20 Hz free LFO. Speaker silence
skips the normal signal-dependent finite/clamp path, and no simultaneous USB-host
traffic or SD write is included. This is measured coverage, not a universal
worst-case proof or a listening test.

An initial build missed deadlines at extreme high pitches with full shaping.
The final build inlines bounded helpers, avoids unnecessary bypass calculations,
and removes repeated software divisions in the new oscillator/folder paths.
Cached step reciprocals and two Newton reciprocal refinements are used only for
bounded nonzero values. Tests constrain reciprocal relative error below 1e-5;
legacy waveform math remains unchanged in bypass.

Final results: **6993 µs** highest observed block (including warm-up/transitions),
**8000 µs** deadline, **0 late blocks**, **0 queue overflows**, **0 audio errors**.
The startup queue-gap counter stayed at **2**, with no additional underruns.
Display refresh returned to **18 fps**. Free heap was **89,824 bytes**, largest
contiguous 8-bit-capable block **49,140 bytes**.

| Two-oscillator case | Average µs | Measured steady-state max µs |
| --- | ---: | ---: |
| Analog, two triangles, normal pitches, full shaping | 5394 | 6230 |
| Analog, two triangles, extreme pitches, full shaping | 5433 | 6170 |
| FM + triangle, normal pitches, full shaping | 5475 | 6197 |
| FM + triangle, extreme pitches, full shaping | 5564 | 6338 |

The next effect direction is a gritty delay and self-oscillating filter, not
reverb. It requires its own buffer allocation and timing tests; this measurement
does not reserve CPU for an unimplemented effect.

Final-image SD validation passed in 686 ms: existing v1/v2 files in slots 8/7
were read without modification; the v3 round-trip/replacement check used empty
slot 6 and left a copy of the current sound there. No late blocks, new underruns,
or audio errors occurred; display returned to 18 fps. Heap after the SD operation
was 89,608 bytes. [Trace](validation/waves-shaping-sd-2026-11-17.log).
