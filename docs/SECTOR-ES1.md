# Sector ES-1 and ESPatcher

Sector ES-1 names the complete hardware instrument. ESPatcher names the generic
runtime, emulator, tools, and instrument-development platform. AMSynth and
GlitchDrums are instruments, not host modes.

## Generic device contract

| Profile | Primary RGB565 | Optional companion | Inputs |
| --- | --- | --- | --- |
| `sector-es1` | 320×240 | 240×135 | Cardputer contacts/modifiers, 8 encoders, 16 pads, raw MIDI |
| `cardputer-adv` | 240×135 | none | Same raw input contract |

A module declares its target. Hosts validate its shape exports, choose the
correct display aspect ratio and buffer size, and reject mismatches. No module
names or instrument behaviors are used by host dispatch. The companion display
is optional module-provided pixels behind a Device guide toggle.

## Current parity evidence

AMSynth's native and portable builds share:

- `Device/ADV/src/ControlState.hpp`, `Core/Navigation.hpp`: keys, selection,
  menus, repeat, Global instrument/theme/tempo navigation and parameter edits.
- `Firmware/AMSynthScales.hpp`: all nine scale/root mappings.
- `IncomingPerformance.hpp` and `Core/MIDIMap.hpp`: snapshot releases, shared
  keyboard/MIDI ownership, chord generation and controller-learning behavior.
- `analog.c` / `bell.c` including `Firmware/instrument.c`: the same four-voice
  engines, arp and LFO at the hardware's 32kHz engine rate. Portable audio
  resamples this output to the host rate.
- `Firmware/AMSynth/DeviceUI.hpp`, `GuideUI.hpp`, `Runtime/SoftwareCanvas.hpp`:
  the actual screen drawing and native fonts on hardware and in emulators.
  The only framebuffer adaptation is byte swapping for hardware SPI output.

`Tools/test_amsynth_shared.sh` compares exact native C++ and browser WASM pixel
hashes for Home, Global, scale selection, instrument browser, LFO, Osc and Arp,
including the companion guide. It runs for both profiles and validates the
hardware byte-order path. This is source-execution evidence, not a camera/readback
test of the flashed LCD. The shared renderer has been installed and physically used on Sector ES-1;
see the dated hardware logs under `docs/validation`. This test itself is still
source-execution evidence rather than an LCD camera/readback test.

`Tools/test_devices.sh` also exercises interpreter fuel/pointer/nonfinite faults,
opaque state, audio, generic switching/publication, AUv3 startup/fullState, and
the actual AudioWorklet snapshots/audio/profile-mismatch rejection. Apple Mac
and iOS Simulator builds are required. Physical iPad/AUM must still be checked
when installing this revision; simulator success does not prove device-host UI.

## Explicit limits

GlitchDrums keeps its experimental portable editor and prepared native DSP
sources. Its physical UI/control adapter is not yet fully shared with that
editor. Do not present it as a verified Sector ES-1 emulator or rewrite the
generic host to conceal these differences.

The emulator does not model ESP32 instruction timing, memory available to a
native firmware image, SPI electrical reliability, actual USB-host/hub/USB-C role
handling, power delivery, MIDI-controller power demands, speaker acoustics,
SD-card timing/storage, touch hardware, or I2S/DMA scheduling. Preview UI and
musical behavior in the emulator; validate CPU/audio deadlines and peripherals
on hardware. Hardware currently updates near 19fps; hosts may update up to 30Hz.

The physical SD instrument-loader architecture has not been migrated by this
work. WebAssembly desktop artifacts cannot simply be flashed to ESP32. Authors
should compile common instrument sources into the correct native and portable
adapters, measure each physical target, and record the evidence.


AMSynth's [second oscillator](AMSYNTH-OSCILLATOR2.md) now shares the native and
portable OSC controls, DSP, and backward-compatible preset/state decoding.
Measured four-voice physical timing and remaining effect-buffer headroom are
recorded there; delay and reverb remain future work.

The current cross-platform check-in audit, feature coverage and explicit limits
are in [PLATFORM-PARITY.md](PLATFORM-PARITY.md). Run `sh Tools/test_platform_parity.sh`
for the combined software check-in gate.

### Read-only USB preset backup

The native firmware accepts `ESPATCHER PRESET EXPORT N` followed by newline, for
slots 1–64, while playback is stopped and the preset menu is closed. It returns
validated original SD bytes as hex, including whether the existing `.bak` file
was the source. Export only opens files for reading; it does not save, verify by
writing, rename, load the sound, or change SD slots. The display SPI bus is
released/restored through the normal SD service path.

With pyserial installed:

```
python3 Tools/export_amsynth_preset.py /dev/cu.usbmodemXXXX /path/to/new-backup.es1p --slot 1
```

The utility validates the CRC, refuses to overwrite its output, and writes
metadata alongside the binary. Stop the Mac MIDI bridge first so it does not
hold the serial port. An SD version-6 slot-one file was exported twice from the
physical Cardputer on 2026-11-19; both reads were identical, 204 bytes, CRC-valid.
Preset codec/menu sanitizer tests and the external-display firmware build passed.

### USB preset bank installation

`Tools/install_amsynth_bank.py PORT BANK_DIRECTORY NEW_BACKUP_DIRECTORY --install`
first exports every occupied slot (or confirms it is empty) before issuing any
write command. Import accepts only an exact 208-byte v7 CRC-valid, semantically
valid payload and a slot from 1–64, while notes/arp/menu are inactive. It uses the
normal temp-file/read-validation/rename/previous-backup SD save workflow, then
loads and compares the result. The Mac independently exports and compares each
file byte-for-byte. Without `--install` the tool only backs up; it refuses to
reuse a backup directory. Import is sent once, never blindly retried on timeout.
The bank is installed per slot, not as an atomic eight-file transaction; a
failure stops installation and all pre-install files remain in the Mac backup.

`Tests/preset_transfer.cpp` covers all slots, CRC corruption, malformed hex,
truncated payload, invalid slot, overlong input, CRLF and parser recovery under
ASan/UBSan. Transfer is a native maintenance feature, independent of app/web
state restore, with no change to musical DSP or the shared preset schema.

### Named SD library: 64 slots

Ctrl+L / Ctrl+S opens a library of 64 slots, eight visible per page. Left/right
(or comma/slash) changes page; 1–8 selects a row on that page. Up/down advances
one slot across page boundaries. Enter loads/saves, with a second confirmation
before replacing an occupied slot; Escape cancels. The header shows the absolute
slot range, and each row shows the absolute slot number and its name.

Names are up to 32 printable ASCII characters, stored in optional `slot-NN.name`
sidecars: four-byte little-endian fingerprint (the sound file's stored CRC), then
33 bytes containing a zero-terminated name. Sound formats v1–v7 are unchanged.
Missing/stale/invalid names fall back to Saved. Saving an edit to a named slot
rebinds its name to the new fingerprint; a name-write failure reports separately
from successful sound saving. Copy both `.es1p` and `.name` files when installing
named banks manually. Sidecars use temp/read-verify/backup/rename writes.

To name slots over USB without modifying their sounds:

```
python3 Tools/name_amsynth_presets.py PORT '1=Liquid Motion' '9=Velvet Sub'
```

New empty slots remain available; no empty slots are prepopulated. The physical
device accepted a read of slot64, and installed names were read back from SD and
verified. The actual 320x240 software-canvas menu was rendered and visually
checked. These SD browsing/storage features remain hardware-specific; app/web
continue to use named `.epstate` files for portable states.

### Fast preset browsing

The SD list is cached in RAM by eight-slot page. First opening or visiting an
uncached page probes only its eight slots and validates only those names, rather
than scanning all64. Reopening a cached page does no SD mount/read work. Save,
USB import/naming and failed loads update/invalidate the affected cached page.
Tab refreshes the current page; after changing a card or editing files on a Mac,
refresh any cached pages you revisit (or restart to clear all cached pages).
Cached lists do not replace sound validation: load still reads/validates its
file, and save checks actual on-card occupancy so stale Empty entries require
confirmation before replacement. No sound files/schema or DSP were changed.

Menu-cache tests cover cold/cache-hit opening, paging, refresh, invalidation,
and the card-swapped/stale-empty overwrite guard. Native controls/key/MIDI/USB
regressions passed, and the external firmware built and flashed with verified
hash. End-to-end physical key-to-visible-menu latency has not been timed.

### Optional page-following MIDI knobs

In Global, select the final **MIDI LEARN** row and press Enter to toggle from
Parameter to Page Knobs. Ctrl+1–8 then learns eight control positions, reusable
across all musical pages. The fixed parameter map is retained in its own bank.
See `docs/MIDI.md` for sync routing, inactive controls and persistence. Default
mode stays Parameter; no sound preset or current fixed mapping is migrated.
