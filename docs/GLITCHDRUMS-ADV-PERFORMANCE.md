# GlitchDrums ADV first hardware prototype — 2026-11-16

Hardware: Cardputer ADV / ESP32-S3 at measured 240 MHz, no PSRAM.
SDK: Arduino 3.3.7 / IDF v5.5.2-729-g87912cd291.
Original desktop/browser baseline remains pinned to FM-1 0.17.16. Device-only
optimization overlay is FM-1 0.17.20, source `277f9b42` (see UPSTREAM.json).
The linked FM-1 chat was reviewed; its ECO, hat, balanced-lane and signature
optimizations are carried forward without modifying that active checkout.

## Hardware observations

The full original voice/sequence/FX port with compact UI linked. Initial physical
playback peaked at 12,462 us per 256 frames, exceeding the 5,805 us deadline.
These are elapsed render/submission timings, not pure CPU instruction counts.

| Trial | Largest observed render time | Notes |
| --- | --- | --- |
| 0.17.16, single owner | 12,462 us / 256 | Clearly over budget |
| 0.17.20 ECO plus compiler optimization | 8,690 us / 256 | Still over budget |
| Balanced ESP32 worker | 7,802 us / 256 | Worker healthy; insufficient alone |
| Voice loop in instruction RAM | 6,535 us / 256 | Exact C sound model retained |
| Mixer/filter also in instruction RAM | 6,341 us / 256 | Still occasionally late |
| Larger submissions, clipping/helper adaptation | 11,969 us / 512 | 11,610 us budget; UI still needed work |
| Changed-section UI, ESP32 weights, bounded priority-6 worker | 11,325 us / 512 | 24-second silent stock run: late=0, sampled empty queues=0 |

Independent stage maxima must not be added. The final profile reports about
59 KiB free heap and over 5 KiB unused worker stack. Worker completion/validation
errors were not observed in these runs. GUI and speaker task activity are part
of these elapsed measurements. A sampled empty-queue counter of zero does not
prove no I2S glitch; output cadence and audibility need physical confirmation.
The margin is narrow. Heavy effect stacks, USB traffic, held chords, saves and
long runs are not certified by this short stock-sequence test.

The first profile caps Glitch/Analog at two concurrent voices per lane. All eight
engines remain and four-voice state is retained for later profiles. The stock
fixture's PCM hash was unchanged by this ceiling; it does not exercise every
possible overlapping chord. Delay/glitch histories are shorter; ECO changes
filter/resampling character as documented upstream. See device README for exact
limits. No claim of reference full-feature PCM parity is made for those changes.

The first audible test was too loud. Playback was stopped with an acknowledged
command. Default master changed from 800 to 200 (squared gain: about -24 dB).
Subsequent timing tests first required a mute acknowledgement; stop was also
acknowledged before restoring the quiet level. Firmware boots stopped.

## Verification

- Native AddressSanitizer fixture renders 460,800 frames, visits all eight device
  pages, checks bounded strings and nonzero audio, verifies explicit 12,268-byte
  save serialization, and toggles all sixteen mapped step keys.
- The 16- and 32-frame implementations produced the same fixture PCM hash:
  `d6b76c1a5e40ab93` before device-only polyphony-setting metadata changed.
  This is fixture parity, not proof for every project. Meter/scope sampling
  cadence differs and must be reviewed independently.
- Simultaneous host partitions preserve exact PCM and complete engine state
  across qualities, chords, solo/mutes, LFOs, tempo and sends under ASan/UBSan.
- All thirty punch effects ran through randomized legal controls and release
  transitions with shortened histories under ASan.
- Flashed images are verified by esptool hashes. AMSynth recovery images remain
  in HardwareBackups/pre-glitchdrums-2026-11-16 outside the repository.
- Actual keyboard feel, editor readability and controller input on this new
  GlitchDrums image require user testing. USB host code/filter is reused from
  the working AMSynth build; that is not a new GlitchDrums USB stress result.
- NVS capacity can prevent saving a large project beside diagnostics/mappings.
  Save failure now clears its pending request, avoiding repeated automatic
  flash-write retries. SD storage is not integrated in this prototype.

## Candidates to review upstream / in the app

1. **32-frame render batching:** preserves the fixture PCM and existing control
   boundary; review scope/meter cadence and expand exact project tests before
   backporting. Changes worker scheduling granularity, not the synthesis.
2. **Platform-calibrated lane weights:** ESP32 measurements differ from FM-1.
   Reuse the measurement method, not these integer weights blindly.
3. **Changed-only screen updates and bounded input polling:** saves foreground
   time without changing DSP. The app equivalent is leaf-scoped UI invalidation.
4. **Failed-save retry prevention:** portable behavior improvement; needs error
   injection and platform persistence checks in the FM-1/app implementation.
5. **ESP32-only:** instruction RAM placement, FreeRTOS task startup/priority and
   removal of the FM-1 out-of-line clamp workaround. Do NOT copy these directly
   to FM-1; its ROM-window protection remains necessary for its compiler.

The native Apple app has a different DSP implementation. Transfer techniques
through its engine/automation boundary and verify offline/live parity rather
than replacing it with firmware code without a separate design.

The user subsequently clarified that the original volume was suitable, but
automated playback beside the workstation was distracting. Default master is
restored to 800/1023 on request; boot remains stopped and automated tests remain
muted. Knob 1 controls volume. Historical muted timing results above are not a
new measurement of full-level limiter cost.
