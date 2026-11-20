> ABI 2 desktop/browser update: the active host forwards raw MIDI to the module. MIDI learn and musical mappings now belong to the guest; old nineteen-address host-map instructions below describe the legacy editor. Physical Cardputer connection and USB troubleshooting instructions remain applicable to the existing native ports. See [DEVICE-ABI.md](DEVICE-ABI.md).

# MIDI and MIDI Learn

## First implementation

The standalone Mac/iOS app connects CoreMIDI sources automatically and exposes an
ESPatcher virtual MIDI destination. AUv3 receives routed MIDI from its host; it
does not open the same external sources again. Browser users open Firmware… and
choose **Enable MIDI input**. This requests Web MIDI access without SysEx. If the
browser does not expose Web MIDI, the normal computer keys and pads still work.

Notes and velocity are accepted on all channels. Note-on with velocity zero is
note-off. CC120/123 panic; Start/Continue start the arp and Stop stops it. External
24-PPQN clock following, pitch bend, sustain, program change, MIDI output and
a standard ADV USB MIDI device interface is not implemented in this pass.
A selectable direct USB MIDI host prototype is described below. Native incoming MIDI
notes go directly to the engine; the Apple editor's chord mode currently applies
to its note keys/pads. Browser incoming notes also use its chord mode.

## Learn a parameter

1. Open **Firmware… → MIDI & Learn**.
2. Select a parameter, then **Learn next CC**.
3. Move the controller. The first allowed CC binds its exact channel/number
   without changing the sound. Later messages control the parameter.
4. Cancel ends learning; Forget removes that parameter's assignment.

Mappings target stable parameter addresses, not whichever screen or knob happens
to be active. Switching screens does not retarget them. The current reference
engines share a profile and addresses. Arbitrary engine-owned schemas will need
an engine/profile namespace before third-party instrument support broadens.

Sixteen mappings are supported. A channel/CC has one destination and a parameter
has one source; relearning replaces conflicts without evicting unrelated maps.
CC 0, 6, 32, 38, 64, 96–101 and 120–127 are reserved. Other ordinary 7-bit absolute
CCs map across the actual parameter range, logarithmically where appropriate;
discrete parameters are rounded. Relative encoders, 14-bit CC/NRPN and pickup
are future work. After learning, an absolute controller can jump to its current
position on the next message. No incoming MIDI is echoed out.

Standalone mappings persist in application preferences. AU mappings are per
instance and included in `fullState` under `espatcher.midi.v1`. Older sessions
without that field restore empty maps. Browser maps persist in localStorage on
that browser/origin; they are not shared with the native app or other computers.

## Timing and ownership

Standalone CoreMIDI callbacks enqueue bounded MIDI events. Input producers use a
control-side lock; the render callback reads a fixed ring without locking or
allocating. Overflow drops the pending MIDI queue and requests panic. Standalone
MIDI is adopted at the next audio block; timestamp conversion is not implemented.
AU host render events preserve their event offsets, as existing parameter events
do. Learn capture and routing use fixed atomic map cells; UI polling reads small
snapshots and never clocks sound. Browser events enter the AudioWorklet through
messages and take effect on an audio block boundary.

A physical controller, third-party AU host and browser device permission/routing
check are still required on the user's setup. Automated coverage exercises the
actual AU render path and the browser router, not a claim of hardware validation.

## References

GlitchDrums-FM1's [MIDI behavior guide](https://github.com/distraub/glitchdrums-fm1/blob/main/docs/MIDI.md)
and [RemoteFM1's MIDI workflow](https://github.com/Quixotic7/RemoteFM1IOS#midi-controllers-midi-learn-and-the-omx-27)
informed the interaction. This is an independent ESPatcher implementation; no
GPL/MPL MIDI mapping source was copied into the MIT code.

## Cardputer ADV: Mac bridge prototype

The ADV can receive BeatStep/controller MIDI through a Mac over its existing
USB serial link. This is a development bridge, not a USB MIDI device or standalone
USB host implementation. Connect the controller and Cardputer separately to the
Mac. Close any serial monitor before starting the bridge.

```sh
clang++ -std=c++17 -Wno-deprecated-declarations Tools/cardputer_midi_bridge.cpp \
  -framework CoreMIDI -framework CoreFoundation -o /tmp/espatcher-midi-bridge
/tmp/espatcher-midi-bridge --list
/tmp/espatcher-midi-bridge /dev/cu.YOUR_CARDPUTER_PORT 'Arturia BeatStep'
```

Only MIDI sources matching the supplied name are routed. Notes/velocity, ordinary
7-bit absolute CCs, Start/Continue/Stop, and CC120/123 are supported. Configure
BeatStep knobs as absolute CCs for this first version. Relative encoders, MIDI
clock, sustain, pitch bend, aftertouch and SysEx are not implemented. Incoming
notes now pass through the ADV AMSynth scale/root and chord performance layer;
Chromatic with chords Off preserves MIDI pitches. The Apple AU MIDI path is unchanged.

On the Cardputer, hold **Ctrl + 1–8** to arm Learn for that screen's knob, release,
then turn the controller encoder. The screen shows `LEARN CUTOFF`, for example.
The first permitted CC captures its channel/number without moving the parameter;
later messages adjust it. Esc/Delete cancels. **Ctrl + Shift + 1–8** forgets the
assignment. Fn screen navigation and Opt chord selection keep their meanings.
Mappings target parameter addresses and persist in NVS, written while synthesis
is idle. Relearning replaces conflicting bindings. The mapping table is shared
by the two current reference engines; engine-specific profiles are future work.

The bridge sends keepalives. Loss of the bridge for two seconds requests panic;
Ctrl-C also sends panic before closing. Do not run a second serial reader while
the bridge is active. Mappings are separate from Mac/iPad app mappings.

Tests: `clang++ -std=c++17 Device/ADV/tests/midi.cpp -o /tmp/adv-midi-tests && /tmp/adv-midi-tests`.

### ADV AMSynth MIDI chords and scales

Opt + 1–4 selects Major, Minor, 7 or m7 on the Cardputer; selecting the same mode
again turns chords off. Incoming MIDI note-ons now expand through that chord mode,
with velocity preserved. Each input channel/note retains its generated pitches
until release, so changing scale/root does not strand notes. Overlapping input
notes and physical keys share pitch ownership. Four synth voices remain the limit.

Global knobs 7 and 8 select Scale and Root: press V (or Fn + 2), tap 7 or 8,
release, then use Up/Down. Scale choices are Chromatic, Major, Minor, Dorian,
Mixolydian, Major Pentatonic, Minor Pentatonic, Blues and Harmonic Minor.
Scale/root are stored on the device. Ctrl + 7/8 learns an absolute CC for them.

Non-chromatic scales map consecutive incoming note numbers to consecutive scale
degrees, anchored at pad 1. Adjacent chromatic controller pads therefore play
successive scale notes without doubled roots. Press **Ctrl + 9**, release, and hit
the first pad to teach its incoming MIDI note. The capture is silent, stored on
the device, and cancelled with Esc. Default pad-1 input is MIDI 36. Relearn after
changing the controller's pad range. The output starts on the selected root in
the octave containing the learned pad-1 note. Notes outside MIDI 0–127 are omitted
rather than clamped to duplicate pitches.

The selected fixed chord quality expands from each mapped root. Chord tones are
not quantized again: a Minor chord stays Minor even in Major scale. Chromatic
passes incoming pitches through; Root and the pad-1 anchor have no pitch effect
in Chromatic. The physical note keyboard keeps its piano mapping. These are
AMSynth performance controls, not loader-wide tuning.

Regression: `Device/ADV/tests/performance.cpp` exercises all scale/root/pitch bounds,
per-channel ownership, velocity, overlap, captured releases and Global edits.

### ADV direct USB MIDI host prototype

The ADV build now includes a selectable USB MIDI 1.0 host driver. Normal startup
still uses the Mac serial bridge. **Ctrl + 0** opens the host-mode confirmation.
Turn the Cardputer power switch ON, unplug the Mac, attach one controller through
a USB-C-to-USB-A female adapter and its normal USB data cable, then press Enter.
Esc cancels the confirmation. The top of the screen reports waiting, connected
(with vendor/product IDs), unsupported-device, or transfer errors.

Controller power and enumeration must be verified with the actual adapter. If
the controller does not light, stop and resolve the power arrangement; firmware
cannot supply missing USB bus power. The original `cardputer_adv` target uses ESP-IDF 4.4 and supports only a direct
controller. The experimental `cardputer_adv_hub` target below enables hubs.

Only class-compliant MIDI 1.0, alternate setting 0, bulk IN is supported in this
prototype. MIDI 2.0, vendor-specific interfaces, controller LED output and multiple
controllers are not implemented. USB input uses the same AMSynth performance and
MIDI Learn path as the Mac bridge. Host/client events and transfer callbacks
run in a dedicated USB task on core 0 at priority 2. A fixed 256-message SPSC
mailbox feeds the UI, which remains the only DSP-event-queue producer. This keeps
USB reads active during screen redraws. UI drain applies chord-aware backpressure;
mailbox overflow requests panic rather than silently dropping note-offs.
Transfer allocation occurs on connection, outside rendering. Disconnect requests
panic and releases the claimed interface after outstanding transfers complete.

USB host mode cannot stream serial over the same USB PHY. A retained USB trace
(described below) can be exported after a software reboot. Reboot restores
Mac-bridge mode; if a running host build cannot be reached for upload, switch OFF,
hold G0 while reconnecting to the Mac, then release G0 to enter ROM download mode.
USB descriptor and MIDI packet regression coverage is in
`Device/ADV/tests/usb_midi.cpp`. A successful build is not a claim that the direct
BeatStep or Launchpad connection has been validated on hardware.

Direct-host three-pad regression: compile `Firmware/instrument.c` as C and link
`Device/ADV/tests/usb_chord_bursts.cpp` against it. This checks all 1,620 combinations
of chord modes, scales, and three-pad press/release permutations through the USB
packet decoder, mailbox, ownership layer and four-voice DSP, including pressure
traffic and both note-off forms. It also tests 100,000 concurrent mailbox messages
and overflow panic. Fn + 8 diagnostics show USB note-on/off and mailbox-drop
counts alongside DSP timing and audio queue overflow. Passing these tests does
not establish that a reported hardware note-sticking issue is resolved; retest
the direct BeatStep connection after flashing.

### Experimental powered-hub build

`pio run -d Device/ADV -e cardputer_adv_hub` uses pinned pioarduino 55.03.37,
Arduino 3.3.7 and its ESP-IDF 5.5.2 SDK. The selected SDK is verified to contain
`CONFIG_USB_HOST_HUBS_SUPPORTED=1` and `CONFIG_USB_HOST_HUB_MULTI_LEVEL=1`;
a compile-time check refuses the hub build if support is absent. The SDK handles
hub enumeration, and a fixed pending-address set retains device announcements
from a hub connection burst. One MIDI input controller is selected; unrelated
interfaces are skipped. The working Arduino 2 target remains available separately.

Flash with `pio run -d Device/ADV -e cardputer_adv_hub -t upload --upload-port PORT`.
After checking normal sound/display operation, use Ctrl + 0. The confirmation
screen must say **USB MIDI / HUB SUPPORT**. With the Cardputer switch ON, unplug
the Mac, power the hub from its supply, attach its upstream/computer lead to the
Cardputer USB-C adapter, and attach BeatStep to a downstream data port. Press
Enter and check for `USB MIDI` followed by the controller's vendor/product IDs.
Power lights alone do not confirm data enumeration. Retest three-pad chords and
soft/fast strikes before concluding whether controller power affected note sticking.

The SDK PSRAM atomic workaround is retained. Its linked 32-bit atomic helpers
route internal-RAM cells to S32C1I instructions; only external memory uses locks.
Before audio starts, the ADV verifies every DSP control atomic and the entire
scope object's address range are in internal RAM. A failure stops startup rather
than letting the audio thread use external-RAM locking. The old target and native
builds retain their original `is_always_lock_free` compile-time checks.

Builds and portable regression tests do not establish powered-hub hardware
compatibility. Boot, audio timing, hub enumeration and note releases must be
confirmed on the actual Cardputer/BeatStep/hub combination.

Hub diagnostics (Fn + 8 while in USB host mode) show Link/Enable/Power from the
controller root-port status, Devices from the host library, Seen/Try from client
discovery, and the last VID/PID/class/error. Power is a controller enable bit, not
a voltage measurement. These separate physical attachment from enumeration and
MIDI interface selection. The diagnostic probe reads registers only.

After G0 flashing, the S3 USB-JTAG hard-reset sequence can leave ROM download mode
latched with a black display. The hub environment uses `board_upload.after_reset
= watchdog-reset`, verified to return this unit to the running app. If recovering
an older upload, esptool's `--before no-reset --after watchdog-reset read-mac`
resets out of the loader without rewriting flash. This is distinct from the fixed
display static-initialization crash; the canvas now gets its display destination
explicitly at draw time, after board initialization.

### Retained USB diagnostics

USB host startup starts a fresh 4096-byte circular trace in RTC memory. It records
root-port HPRT changes, host device counts, client attach/detach events, device
VID/PID and speed, configuration/interface/endpoint descriptors, interface claim
results with SDK error names, transfer errors, and SDK log messages. The prebuilt
SDK includes error-level messages only; runtime debug levels cannot restore
messages compiled out of that SDK. Successful MIDI transfers are not logged.
The trace is diagnostic evidence, not a USB bus analyzer or voltage meter.

1. Enter host mode with Ctrl + 0 and Enter, and connect the hub/controller.
2. Reproduce the failure, then press **Ctrl + 0 again while in host mode**,
   followed by **Enter** to confirm saving and rebooting. Esc or Del cancels.
   The screen shows **Saving USB log...**, followed by **Saved. Rebooting...**
   when a complete NVS snapshot was written. This explicit transition writes
   flash once; ordinary host polling never writes the trace to flash.
3. Connect the Mac normally, without holding BTN/0. Startup explicitly restores
   the internal PHY routing from USB OTG to hardware Serial/JTAG. If the port
   still does not appear, a physical power cycle can be used after **Saved**;
   the NVS snapshot survives it. **Save FAILED: RTC only** means a power cycle
   may lose the latest log.
4. Open the serial port at 115200 with the bridge stopped. Text is exported once
   per boot between `USB TRACE BEGIN` and `USB TRACE END`. To export it again
   while a reader is connected, press **Ctrl + P in normal Mac mode**.
   A trace longer than 4096 bytes reports the overwritten prefix in its header.

A new host session replaces the live RTC capture; the last successfully saved
NVS snapshot remains as a fallback until another explicit save succeeds.
Logging uses fixed buffers and a short capture lock outside the DSP render path.
Native checks cover ring wrapping, power-loss restore with a storage mock,
truncated snapshots, repeated exports and output backpressure. Actual host-to-Mac
recovery and NVS retention still require validation on the physical Cardputer.

See [USB host investigation](USB-HOST.md) for hardware-role limitations and the
observed hub test matrix.

## AMSynth page-following knob learn

Global has **MIDI LEARN / PARAMETER** (default) or **MIDI LEARN / PAGE KNOBS**.
Select that row and press Enter to toggle. The instrument owns this mode and its
routing in firmware and the shared app/AU/web modules; hosts need no
instrument-specific MIDI dispatch.

In Page Knobs mode, Ctrl+1–8 arms one physical position, then the next allowed CC
captures its channel/number without changing the sound. Later messages control
that position on the current page: for example knob1 is Home Cutoff, OSC Wave,
Envelope Attack, or FX Time/Division. LFO Rate switches between free rate and
synced division. FM primary ratio uses its actual three-choice range. Inactive
positions are ignored, including FX Wow while tempo-sync is enabled. Global
menu rows are not parameters; only positions7/8 route its visible Scale/Root.
Ctrl+Shift+1–8 clears a position; Escape cancels learning.

Page positions have a separate eight-entry map; switching back to Parameter
mode restores the existing fixed sixteen-entry map unchanged. Both use exact
MIDI channel matching and the same reserved-CC exclusions. Changing modes
cancels pending learns without silencing held notes or changing parameters.
Knob movement after a page change uses its absolute CC value; this change does
not add soft pickup/takeover.

Hardware stores mode and page positions separately in NVS (`midi-page`,
`midi-knobs`); fixed mappings remain in `midi-map`. Persistence runs only through
the existing idle save path. SD sound presets do not alter either learn bank.
The same portable v9 332-byte state uses previously reserved settings18 (mode)
and19–22 (two 16-bit assignments per word) for full-state preservation; settings23
remains zero. Assignment bit15 marks present, bits7–10 contain channel, bits0–6
contain CC; other bits are rejected. Older v9 states contain zero in these fields
and retain Parameter mode; v3–v8 imports clear the optional fields. Preset sound
formats, parameter IDs and device ABI version are unchanged.

Tests cover all three AMSynth modules, native routing, map independence,
learn-without-movement, channels, sync/disabled routing, saved-state rejection
and upgrades. Shared native/WASM pixel tests include the mode row, page-knob
learn overlay and mapped page. Physical controller learning still needs an
actual controller/connection; Bluetooth MIDI support is not added by this mode.

### Bank-select controller numbers are learnable

AMSynth does not implement bank selection, so CC0 and CC32 are now available for
explicit MIDI Learn in both Parameter and Page Knobs modes. They do nothing
unless mapped; existing assignments and state formats are unchanged. This
supports controllers such as the JP-1 whose knobs send CC32. Other exclusions
are unchanged. Tests cover capture without an initial parameter change, routing,
channel isolation, and saved-map restoration for CC0/32 in Analog, FM and
Cardputer modules, plus native routing and legacy MIDI regression checks.
