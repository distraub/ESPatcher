# ESPatcher

By Alex Matheu.

**Sector ES-1** is the finished hardware instrument being developed. **ESPatcher**
is its instrument development platform and emulator for Mac, iPad/iPhone, AUv3
and the browser, with Sector ES-1 (320×240) and Cardputer ADV (240×135) profiles.
Load an instrument module; that module supplies its audio, screen pixels, keyboard
workflow, encoder assignments, pad labels and saved state. The host does not know
what a cutoff, chord, sequencer, LFO or instrument page means.

This is a compatible device runtime, not ESP32 instruction-set emulation. Desktop
and browser modules are WebAssembly; physical firmware uses a native ESP32 build.
Arbitrary ESP32 flash images cannot be loaded into the computer host.

## Try it

Build and run `ESPatcherMac` from `ESPatcher.xcodeproj`. Choose **Firmware…** to
switch bundled modules or **Load module…** to import an `.epwasm` file. The same
editor and runtime are used by the iOS app and AUv3.

For the browser, serve the repository over localhost or HTTPS, then open
`index.html`. Press **Enable audio** when ready. Browser audio is initially
suspended; screen navigation still works. Web MIDI is optional and depends on
browser support. The public GitHub Pages site changes only after publication;
local changes are not automatically deployed.

```sh
python3 -m http.server 8765 --bind 127.0.0.1
```

Examples loaded through the ordinary module API:

- **AMSynth / AMSynth FM:** tutorial synths; Home, Global, OSC, LFO and Arp.
  C/V/B/N/M select pages; Global controls 7/8 select scale/root. Opt+1–4 selects
  chords. Ctrl+1–8 learns a MIDI CC for the current control. Z/X changes octave;
  Fn+Z/X transposes by semitones. Minus starts/stops the arp.
- **GlitchDrums:** the Cardputer-adapted eight-engine instrument. C/V/B/N/M opens
  Home/Global/Voice/LFO/FX; L opens Presets. Fn+1–8 selects all eight pages,
  including Sequence. Repeating Fn+6 cycles Steps → Slice/Remix → Patterns → Chain.
  Pads edit steps on Steps, control roll rates on Slice, select patterns on Patterns,
  and select rows on Chain. Slice uses knob 3 for mode and Enter for latch; start
  playback with minus to hear the remix. Opt+1–8 selects a lane. Minus plays/stops, equals records.
  Fn+S saves its project before host-state capture; Enter confirms a preset.
  Repeating C / Fn+1 cycles Levels/Track/Delay Sends; V / Fn+2 cycles
  Global/System/MIDI; B / Fn+3 toggles Voice Scope/Rows (Punch/FX Edit in FX);
  N / Fn+4 cycles LFO 1/LFO 2/Orbits; M / Fn+5 cycles Punch/FX 1/FX 2/FX 3.
  Fn+7 opens Punch and toggles its FX editor on repeated presses. The original
  firmware remembers applicable subpages when revisiting a screen.
- **Device Monitor:** deliberately different workflow; displays raw input and
  produces a quiet stereo test tone while Space or a pad is held.

Number keys select virtual encoders; arrow keys or arrow-marked punctuation edit
them. The virtual Cardputer keyboard shows module-provided hints. Fn/Shift/Opt/Ctrl
can be latched on screen. The host offers eight inline encoders and sixteen pads.

## Build and validate

`project.yml` is authoritative; regenerate after target changes:

```sh
xcodegen generate
xcodebuild -project ESPatcher.xcodeproj -scheme ESPatcherMac -destination 'platform=macOS' -derivedDataPath build/DeviceDerived build
xcodebuild -project ESPatcher.xcodeproj -scheme ESPatcherIOS -sdk iphonesimulator -destination 'generic/platform=iOS Simulator' -derivedDataPath build/DeviceDerived CODE_SIGNING_ALLOWED=NO build
sh Tools/test_devices.sh
python3 Tools/check_device_bundles.py build/DeviceDerived/Build/Products/Debug/ESPatcher.app
```

Bundled `.epwasm` files are included, so an ordinary app build needs no WASI SDK.
To rebuild the examples, use an intact WASI SDK installation:

```sh
WASI_SDK_PATH=/path/to/wasi-sdk python3 Tools/build_devices.py
```

The generated `Firmware/Modules/devices.json` catalog is used by the browser;
Apple discovers bundled `.epwasm` resources. Adding an imported instrument does
not require host UI, Swift, Objective-C++, or browser-specific instrument code.

## Architecture and migration status

See [the ABI 2 contract](docs/DEVICE-ABI.md) and
[authoring an instrument](docs/FIRMWARE-AUTHORING.md).

The active Apple targets and browser entry point use ABI 2. Synth-profile-specific
host/editor sources remain in the repository but are excluded from the active
Apple targets. The original browser editor is retained at `legacy-synth.html`.
Legacy `.gsm5` and `.espkg` files and their nineteen-parameter AU sessions require
migration; the generic host does not pretend they implement the new device ABI.
New AU automation uses eight normalized physical control slots, fixed at AU init.

AMSynth's emulator builds now share the physical firmware's controls, navigation,
MIDI ownership/learn, nine scales, DSP, fonts, renderer, and companion guide. Its
Sector ES-1 module draws natively at 320×240. Device guide toggles the optional
240×135 companion display. A separate Cardputer build uses the smaller profile.
Native C++ and browser WASM framebuffer hashes are checked for both profiles.

The physical builds are still native ESP32 firmware. A desktop WASM module's
memory budget, frame rate, or CPU timing does not prove it fits or meets deadlines
on the device. GlitchDrums remains an experimental port: its native adapter and
portable editor still have known UI/control differences, so it is not yet a
validated Sector ES-1 preview. Generic SD-switchable execution also remains work.
See [platform parity and limits](docs/SECTOR-ES1.md).

## License

Original ESPatcher host and AMSynth code: MIT. GlitchDrums modules and adaptations:
GPL-3.0-only, distributed as separate loadable modules with source under
`Instruments/GlitchDrums` and `Device/ADV/GlitchDrums`. See
[third-party notices](THIRD-PARTY-NOTICES.md).

## Cross-platform check-in verification

Run `sh Tools/test_platform_parity.sh`; see [platform parity audit](docs/PLATFORM-PARITY.md)
for app/web state-file interchange, current instrument coverage, build commands,
and the experimental GlitchDrums hardware-editor exception. Save/Restore State
is now available in Apple app/AU editors as well as the browser.

### AMSynth preset bank

[Sector Afterhours](Presets/AMSynth/Sector-Afterhours/README.md) supplies eight editable Analog/FM patches as hardware SD slots and app/web state files. Back up existing SD slots before copying. Rebuild with `node Tools/build_amsynth_bank.mjs`; verify hardware files with `sh Tools/check_amsynth_bank.sh`.

AMSynth also offers optional **Global → MIDI Learn → Page Knobs**, learning eight controller positions once for the active page while retaining fixed parameter mappings separately. See [MIDI](docs/MIDI.md).
