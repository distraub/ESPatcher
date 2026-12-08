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

Hardware SD uses a 64-slot preset workflow (Ctrl+S/Ctrl+L), eight slots per page,
and v7 208-byte CRC-protected preset files. The portable firmware now uses the
same menu with virtual storage; see the 2026-12-02 update below.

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

## Firmware preset workflow — 2026-12-02

AMSynth app/AU and web now use the physical device's `PresetMenu` and v7
preset codec with a bounded virtual SD store in the portable firmware. Ctrl+L
opens Load, Ctrl+S opens Save, 1–8 selects a slot in the current page, arrows
browse slots/pages, Enter confirms, and Esc cancels. Saving an occupied slot
requires a second Enter. All 64 slots are available; slot 1 starts with the
verified Liquid Motion hardware backup, slots 2–8 retain Sector Afterhours, and
Velvet Sub is in slot 9. The device-order bank lives in `Presets/AMSynth/Factory`.
Factory loading changes the sound and Analog/FM engine inside the running
module. It retains firmware, theme and both MIDI-learn maps and stops transport.
The ordinary L shortcut still opens Dirty FX. Touch Ctrl latches: tap it again
after invoking the menu to use the number shortcuts normally.

Modified slots and the most recent overwritten-slot backup are included in
portable state v10 (13,920 bytes), below the existing 16 KiB host limit. Unmodified
banks retain the v9 state layout; v3–v9 states still load. Save state/AU host state
retains the virtual slots. The standalone app and web do not yet automatically
persist the virtual card across closing/relaunching; save a state before leaving.
The virtual store retains the most recent overwrite backup, while hardware keeps
per-slot backup files. Direct `.es1p` import/export, naming and backup-recovery
utilities remain hardware/serial workflows. This pass does not claim complete
storage emulation or full GlitchDrums hardware editor parity.

Firmware selection highlights for Global Scale/Root use the shared drawing code.
Fn+Z/X changes pad base in shared native/portable controls; plain Z/X changes
keyboard octave. Native app and browser use optional firmware palette metadata,
including preview changes and light themes; native knobs have no selection border.

Checks cover every factory patch, empty slots, all eight pages, save/overwrite,
cancellation, bank CRC/flag/length rejection, theme/MIDI retention, held-pad
releases, native/runtime and AudioWorklet bank restoration, and exact native/WASM
frame hashes for preset browsing, FM loading and save screens at both display
profiles. Real hardware was not reflashed by this change.

Controller-layout work is deferred at the user's request until firmware parity
is finished: mirror the finalized external buttons, offer optional piano-style
MIDI keys, and configurable pad-grid sizes including 16 and 64. Keep host input
configurable and generic; firmware owns sound, mappings and UI behavior.

## iOS independent pad contacts — 2026-12-02

The iOS `DeviceKey` surface now uses independent native UIKit touch identities
rather than a SwiftUI drag-recognizer session. A released pad rearms immediately
while other pads remain held; multiple fingers on one pad emit one down and a
last-finger up. Touch cancellation, removal from its window, and representable
teardown release owned contacts. The same shared control covers every pad and
on-screen key. The macOS gesture path and musical firmware remain unchanged.

`Tests/device_contacts.swift` exercises 24,000 repeat strikes across every
ordered pair of pads, multi-contact ownership, duplicate/late releases and
cancellation/rearming. `Device/ADV/tests/pad_retrigger.cpp` independently routes
24,000 retriggers through firmware ownership into the actual arp input/pool while
an anchor pad stays held. Both iOS app/AU and macOS app/AU build. Real-device
multi-finger interaction still needs confirmation; these automated checks do not
synthesize physical iPad touch events.

## Sliding performance contacts — 2026-12-02

Pads now share an input group: iOS routes each physical finger into the pad under
it, macOS routes a held mouse drag, and web routes captured pointers. Leaving a
pad releases that finger's ownership; entering a new pad presses it. Other held
fingers keep their ownership, including when fingers converge on one pad. Gaps,
leaving/re-entering the grid, cancellation, view removal and application
inactivation release owned contacts. Segment traversal visits intermediate pads
even when a fast movement skips across them between input samples. Shared path
and ownership code can be used by the deferred MIDI piano without enabling slides
across Cardputer command/modifier keys.

Native and web regression checks cover fast forward/reverse/diagonal paths,
gaps/exits, independent anchors and shared-pad ownership. The native AppKit
control is also tested with mouse events in an unshown window. iOS app/AU and
macOS app/AU build; actual iPad finger sliding remains a manual device check.
AMSynth L's unmodified hint is DIRTY FX; Ctrl changes it to LOAD and S to SAVE,
then releasing/unlatching Ctrl restores the page hint. Actual guest tests check
that feedback on all three AMSynth modules.

## iOS scroll arbitration and quick taps — 2026-12-02

The raw-touch surface needed an explicit gesture owner inside SwiftUI's outer
scroll view. Every pad and Cardputer key now has an immediate native recognizer:
it begins at touch-down, permits other performance recognizers simultaneously,
and prevents the ancestor scroll-pan recognizer from taking over a performance
drag. Ancestor scroll views have `delaysContentTouches = false`. Recognizer reset
releases only contacts originating on that control, preserving fingers which
have slid in from another control. The later fixed-layout update below removes the outer scroll view entirely;
performance recognizers still protect controls inside scrolling AU host containers.

Live verification on the iPad Pro 13-inch (M5), iOS 26.5 Simulator:
- Six alternating 20 ms Home/OSC key contacts changed the actual guest page and
  corresponding control labels on every attempt.
- A 20 ms C2 pad contact reached `DeviceModel.pad` twice (press and release).
- A 300 ms, 20-step upward sweep from C2 through the first pad column added eight
  bridge calls (four complete press/release pairs).
- The live scroll offset remained `{0, -32}` before and after the sweep, and
  the actual scroll view reported `delaysContentTouches = NO`.
- Debugger was detached after verification; the corrected app remains running.

The independent-contact and path regression harnesses still pass. Physical iPad
multi-finger interaction is not simulated by these single-pointer runtime checks.

## Fixed performance layout — 2026-12-02

Removed `DeviceView`'s outer ScrollView. The instrument screen, pads, knob strip,
and Cardputer keyboard now occupy a stationary VStack. Display sizing reserves
height for the toolbar/controls/keyboard and optional companion guide, avoiding
the small overflow that previously allowed the whole instrument to bounce.

Verified on the running iPad Pro 13-inch (M5) Simulator: accessibility reports no
scroll areas with the guide off or on, the entire keyboard remains visible in
both layouts, and 20 ms Home/OSC taps still switch guest pages. The guide was
returned to off after checking. iOS app/AU and macOS app/AU builds passed.

## First-finger handoff — 2026-12-02

Removed the per-control UIGestureRecognizer layer and the ancestor SwiftUI tap
recognizer. With the outer scroll container already removed, direct UIControl
began/moved/ended/cancelled events can own each finger without waiting for a
recognizer to finish or reset while another finger stays down. Keyboard focus is
restored by performance contact-down rather than an ancestor tap gesture. Pad
sliding, first-down/last-up ownership and application/removal cancellation remain.

The pure contact harness now checks all 3,600 ordered A/B/C handoffs (including
returning to A), 10,000 rolling anchor changes and the prior 24,000 retriggers.
`Tests/native_touch_handoffs.swift` additionally drives the production UIControl
implementation with scripted UITouch subclasses in an offscreen simulator view:
3,600 handoffs plus 240 slide-into-held-pad cases passed (3,840 total). It does not
synthesize physical HID touches or claim to reproduce the intermittent OS-level
case. Build its standalone diagnostic with `sh Tools/build_touch_diagnostic.sh`;
from a paused simulator debugger, load the returned dylib with `dlopen` and call
`(int)ep_verify_native_handoffs()`. Success returns 3840; negative values identify
failed invariants. The diagnostic is outside the shipping app targets, uses its
own test module/controls, emits no audio and removes its offscreen view afterward.
