# Platform parity audit — 2026-11-19

The software checks and builds pass for the current ESPatcher revision. AMSynth's
shared musical controls and rendering are aligned across native firmware, Apple
app/AU and web. Full **cross-instrument hardware parity is not complete**:
GlitchDrums' native editor/input adapter remains experimental, and the generic
SD-loadable instrument launcher is not implemented on the physical device.

“App” below includes macOS and iOS, standalone and AUv3. Apple resources are
verified against the exact `.epwasm` bytes served to the web host. iOS Simulator
compilation is not a physical iPad/AUM test.

## Instrument inventory

| Module | Physical firmware relationship | App/AU and browser validation |
| --- | --- | --- |
| AMSynth, 320×240 | Shared Analog/FM C DSP, Controls, Navigation, MIDI ownership/map, UI, canvas and companion guide | Native execution/WASM exact frame hashes; AU/runtime/worklet audio, state and input tests |
| AMSynth FM, 320×240 | Same firmware's FM engine, default FM selection | Same shared pixel tests run with FM selected; AU/runtime/worklet audio/state |
| AMSynth – Cardputer ADV, 240×135 | Same shared controls/DSP/UI at the built-in-display profile | Same shared pixel tests at 240×135; AU/runtime/worklet audio/state |
| Device Monitor, 240×135 | Diagnostic ABI example; no standalone native flashed equivalent supplied | AU/runtime/browser/worklet audio, pixels, profile shape, state, input |
| Sector ES-1 Device Monitor, 320×240 | Diagnostic ABI example; no standalone native flashed equivalent supplied | Same checks plus lower-right pixel/profile validation |
| GlitchDrums, 240×135 | Same prepared 0.17.20 Cardputer DSP overlay, two synth voices/lane, 8,192-sample delay and 16,384-sample glitch history | AU/runtime/browser/worklet audio/state; sequence-family pads/navigation checks. Physical UI/input is a separate experimental adapter, **not exact editor parity** |

All six are enumerated automatically by the AU/browser/worklet tests. Native
runtime tests discover every `.epwasm` in the module directory. The inventory
check requires the directory and `devices.json` to match, unique identities,
valid ABI descriptors and matching display names.

## AMSynth features checked

- Four voices, second oscillator, semitone/fine tuning and mix; seven oscillator
  waves, primary FM ratio bounds, PW offset, PWM and wave folding.
- Full ADSR, LFO shape/rate/sync/depth and eight modulation targets.
- Arp patterns, gate, octaves, latch, transport, BPM divisions and swing.
- Dirty delay/filter, feedback, self-oscillation, drive, grime, wow and tempo sync.
- Home → OSC → LFO → Arp → Envelope → FX → Global (Fn+1–7); letter aliases,
  held/selected knob edits, repeat/fine changes, theme preview and brightness UI.
- Scale/root/chords, pad mapping/learn, MIDI learn and extended parameter IDs.
- Press-time note ownership, overlapping sources and velocity-zero releases;
  octave changes preserve held pitches/tails; panic clears/disarms the FX tail.
- Current state round-trip and old portable v3–v8 upgrades; SD preset v1–v6
  upgrades to v7 with compatible defaults. Swing defaults to zero on old saves.
- Native/WASM pixel hashes for both profiles and FM: Home, Global, scales,
  instrument browser, LFO, oscillator tuning/waves, Arp, FX, ADSR, target routing,
  delay sync/division, Global-last order and nonzero swing, including guide pixels.

## State-file gap closed in this audit

Standalone Apple app/AU editors now have **Save state** and **Restore state**,
using the same `.epstate` / `ep-state-2` JSON container as the browser. The
container carries the module bytes and its opaque state. Tests exercise Apple
encoding → actual browser WASM → browser encoding → Apple decoding, plus corrupt
byte arrays, wrong formats and size rejection. Reads/encoding/module compilation
run off the render callback. Capture uses the existing generation-paired snapshot.

Encoded file limit is 18,000,000 bytes so even a maximum 4 MiB module represented
as JSON byte numbers can round-trip. Decoded module/state limits remain 4 MiB
and 16 KiB. AU host fullState remains supported independently of these file buttons.

Hardware SD uses its own eight-slot preset workflow (Ctrl+S/Ctrl+L) and v7
208-byte CRC-protected preset files; these are not the `.epstate` container.
The companion guide labels those shortcuts **SD**. The emulator file buttons
are available without pretending a physical SD card is attached.

## Expected hardware-only behavior

PWM/backlight, physical USB host enumeration/hubs, GPIO/button hardware, SD-card
mounting and filesystem failures, battery/power, SPI tearing, and ESP32 deadlines
are not emulated. Global brightness can be edited in the preview; it does not
reproduce the external LCD backlight. Native timing must be measured on hardware.

Physical AMSynth swing build was previously measured at 7,562 µs maximum including
warm-up against an 8,000 µs block deadline, zero late blocks; queue-gap counter
rose during stress case transitions. That historical log is retained under
`docs/validation`; this audit does not claim a new physical timing measurement.
The user reports 100% brightness stable during extended use; lower-brightness
flicker remains unresolved and panel/PWM code was not changed by this audit.

## GlitchDrums exception and follow-up

The active ABI 2 app/web module uses the prepared Cardputer engine; the separate
historical `.gsm5` baseline stays pinned to 0.17.16. Native tests cover all eight
engine/page snapshots, exact serial/parallel render equivalence, and all 30
processors with the shortened histories. Native external-display firmware builds.

However, the native keyboard adapter uses direct page selection and a narrower
sequence-key path, while the ABI 2 editor has original FM-1 contextual page cycles,
remembered subpages and sequence-family pad actions. The native six-strip editor
also differs visually from the portable framebuffer editor. They must be
consolidated and physically revalidated before claiming GlitchDrums's emulator
fully predicts its hardware editor. This is a known experimental limitation,
not something hidden by host-specific instrument dispatch.

## Repeatable check-in gate

```
# Optional regeneration; bundled modules allow ordinary app builds without WASI.
WASI_SDK_PATH=/path/to/wasi-sdk python3 Tools/build_devices.py
sh Tools/test_platform_parity.sh

# Build and verify packaged bytes after module regeneration.
xcodebuild -project ESPatcher.xcodeproj -scheme ESPatcherMac -configuration Debug -derivedDataPath build/ProfileMac CODE_SIGN_IDENTITY=- build
xcodebuild -project ESPatcher.xcodeproj -scheme ESPatcherIOS -configuration Debug -sdk iphonesimulator -destination 'generic/platform=iOS Simulator' -derivedDataPath build/ProfileIOS CODE_SIGNING_ALLOWED=NO build
python3 Tools/check_device_bundles.py build/ProfileMac/Build/Products/Debug/ESPatcher.app build/ProfileIOS/Build/Products/Debug-iphonesimulator/ESPatcher.app

pio run -d Device/ADV -e cardputer_adv_external
pio run -d Device/ADV/GlitchDrums -e glitchdrums_external
```

The complete `test_platform_parity.sh` aggregate gate passed before check-in. Both Apple
builds and both physical targets compiled. Source/generated-byte hashes and
captured validation logs are in `docs/validation/platform-parity-2026-11-19.json`.
Physical iOS/AUv3 host installation and complete GlitchDrums hardware-editor
parity remain open. Build commands do not flash or publish anything.

## Check-in scope

Include the new shared runtime/host files, instrument adapters, prepared vendor
sources and notices, six `.epwasm` modules plus manifest, generated Apple project,
brand assets, tests/tools and documentation. Many are currently untracked from
the ongoing development session; staging tracked diffs alone would omit required
sources. Local `.pio`, build products, signing-local configuration and the
component-manager `.orig` backup are excluded. CAD work is in the separate
Cardputer-synth workspace and is not an app/runtime dependency.

## Later hardware-library update, 2026-11-19

The SD library now supports 64 named slots in eight pages, retaining the same sound file formats. This supersedes the earlier eight-slot UI limit noted above. USB read/write/name maintenance and sidecars are hardware storage features; no app/web musical DSP, controls or portable-state schema changed. See `docs/validation/amsynth-names-64slots-2026-11-19.json`.

## Page-following MIDI update, 2026-11-19

Optional page-knob learn is shared across native firmware and all three AMSynth modules. Native control, module, AU/browser/worklet, portable state and exact framebuffer tests pass; Mac/iOS app and AU builds retain matching module bytes. Physical firmware was built and installed with flash-hash verification; Liquid Motion in SD slot1 was verified unchanged. Existing fixed mappings and SD presets are retained.
