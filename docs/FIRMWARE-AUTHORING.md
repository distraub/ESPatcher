# Write an ESPatcher instrument

New instruments use [the generic virtual-device ABI 2](DEVICE-ABI.md). ESPatcher
must remain unaware of their names, musical parameters, pages and key mappings.
AMSynth is a tutorial guest, not a built-in host mode.

Start with `Firmware/Examples/device_monitor.c`. It implements every required
export, draws its own framebuffer, receives raw keys/pads/encoders, returns stereo
audio, and validates a tiny saved state. The small helpers in `Runtime/drawing.h`
are optional guest code. You may implement a completely different renderer.

For a musical example see `Firmware/AMSynth/device_native.cpp`, which wraps the existing
hardware controls/UI and portable DSP in `Firmware/instrument.c`. Page layouts, labels, note generation,
scale mapping, chords, arpeggiator controls, MIDI CC learning and themes all live
inside the guest. `Instruments/GlitchDrums/device.c` is a separately licensed GPL
example using the same public API.

## Build a module

With a local WASI SDK:

```sh
WASI_SDK_PATH=/path/to/wasi-sdk python3 Tools/build_devices.py
```

This builds the bundled examples and a browser catalog. For your own source use
the builder's `--source`, `--output`, `--id` and `--name` arguments. Repeated
`--include`, `--define`, and `--extra-source` arguments support multi-file guests.
For example:

```sh
WASI_SDK_PATH=/path/to/wasi-sdk python3 Tools/build_devices.py --source Firmware/Examples/device_monitor.c --output /tmp/my-device.epwasm --id my-device --name "My Device"
```

No changes to the native editor, browser UI, or runtime should be required.

Use **Firmware… → Load module…** in the Apple host or **Load module…** in the
browser. A module's filename is not its identity; use a stable unique descriptor
ID and a state-version marker you validate before accepting saved bytes.

## Implement the device, not a host plugin

1. Keep all mutable instrument state inside the module instance.
2. Initialize stopped, with no held notes. Handle the real host sample rate.
3. Consume raw contacts and MIDI in `ep_event`; own releases by input source.
4. Advance musical clocks from rendered samples. `ep_tick` is display cadence,
   not a sequencer clock.
5. Return bounded finite stereo blocks from `ep_render`.
6. Draw a profile-sized RGB565 framebuffer and fill the physical-control feedback.
7. Serialize versioned bounded state into RAM and validate before applying it.
8. Measure CPU, memory and audio deadlines on the actual physical target.

Host automation uses eight normalized physical control slots. Document what bank
changes mean for your instrument. Stable musical automation destinations would
require a future optional metadata/automation interface; don't add bespoke host
parameter branches to achieve them.

State files are sessions (module plus opaque state). A preset is a guest-defined
setting snapshot. Multiple engines, presets and complete workflows may live
inside one module; the host doesn't need to distinguish them.

## Current migration limits

AMSynth's active guest shares the hardware control/navigation code, all nine
scale/root mappings, chord note ownership, MIDI Learn, 38 themes, Scope, native
UI/guide, and DSP sources. The engine runs at the hardware's fixed 32kHz rate
and the guest resamples to host audio rate. Existing session files embed their
module, so old guest sessions keep their original behavior; loading new firmware
starts its new state schema rather than guessing how to reinterpret old bytes.
Advanced chord inversion/spread, per-semitone keyboard transposition, and the
generic SD loader are not implemented across these native/portable adapters.
Do not mistake planned controls for current shared functionality.

GlitchDrums project persistence preserves the upstream explicit-save workflow:
use **Fn+S** in the instrument before saving a host session. Its saved project is
then embedded as opaque bytes. The virtual Fn key can be latched. Ordinary UI
edits do not automatically become an upstream saved project.

ABI 1 `.gsm5`/`.espkg` modules and nineteen-parameter AU sessions do not load in the
new generic path. Their sources/tools remain for reference and migration; the
previous browser UI is at `legacy-synth.html`. Do not silently wrap an old synth
profile as a full-device guest.

The physical SD-loader architecture is not changed by this source-sharing work. Compiling
the same engine source is different from executing the same `.epwasm` on the MCU;
that requires its own RAM and real-time validation.

## GlitchDrums sequence surfaces

In the ABI 2 GlitchDrums module, Fn+6 pulses the original firmware SEQ button.
It cycles Steps, Slice/Remix, Patterns A–P and Chain. Pad events route through
the original white-key actions on those screens, rather than triggering drum
lanes. Steps show ON/OFF feedback. Slice pads are roll-rate performance keys;
knob 3 selects the remix mode, and Enter toggles the original SEL latch. Patterns
select A–P; Chain pads select rows, knobs 4–7 edit Row/Pattern/Repeats/Mode, and
Enter marks the chain end. These are guest behaviors; the host remains generic.
The existing physical native image has not been reflashed by this change.

GlitchDrums screen shortcuts also pulse the original Home, Global, Edit, LFO and
FX buttons: C/V/B/N/M and Fn+1–5 share the same handlers. Home cycles its mixer
modes, Global its three pages, LFO both modulators and Orbits, and FX the Punch
and master-FX pages. Edit is contextual, preserving the firmware's Voice Scope/Rows
and Punch/FX Edit behavior. Fn+7 opens Punch or toggles its editor. Preset browsing
on L / Fn+8 remains a separate browser with its type selected by knob 3.

## Device profiles and native-source parity

Use `--target sector-es1` for 320×240; omit it or choose `cardputer-adv` for 240×135.
The builder defines `EP_WIDTH` / `EP_HEIGHT` and exports matching shape functions.
Use those dimensions in your renderer rather than hardcoded host layout values.
Sector guests may export `ep_aux_frame` to supply the 240×135 companion guide.
The optional guide contains module pixels, not host-generated instructions.

C++ instrument entry points are supported. Repeated `--extra-source` arguments
compile C DSP sources as C and C++ sources as C++, then link one WASM module.
The bundled AMSynth builds demonstrate this with the exact `analog.c` / `bell.c`
used by the physical target. Keep hardware-specific ports (SPI, USB, NVS, I2S)
behind adapters; neither the shared renderer nor the host should fake their
performance. See [Sector ES-1 profiles and validation](SECTOR-ES1.md).
