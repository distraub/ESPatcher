# ESPatcher device ABI 2 — Sector ES-1 and Cardputer ADV

Status: experimental, implemented in the active Apple app/AUv3 and browser host.
This replaces the synth-specific ABI 1 contract for new development. The canonical
C declarations are in `Runtime/device.h`; the host implementations are
`Core/DeviceRuntime.hpp`, `Core/DeviceHost.hpp` and `device-worklet.js`.

## Ownership

The host supplies a profile-sized RGB565 display, 56 physical keyboard contacts, eight
relative encoders, sixteen velocity-capable pad contacts, stereo audio output,
raw MIDI input, and storage of opaque instrument state. It owns resource loading,
audio-device setup, input release on focus loss, and bounded runtime management.

The module owns its entire experience: synthesis, effects, clocks, transport,
MIDI interpretation/learn, pages, themes, scales, chords, pad pitches and labels,
encoder meanings, preset/project workflows and display drawing. Neither module
identity nor musical parameter semantics participate in host dispatch.

Host chrome can offer Panic, firmware selection, MIDI connections, keyboard
visibility and file operations. It must not invent instrument screens or convert
pads/keys into notes. The guest supplies control feedback to label physical
controls; the host does not draw the instrument display from interpreted fields.

## File container

A `.epwasm` file is WebAssembly v1, at most 4 MiB, with exactly one custom section
named `epd`. The section body following the name is exactly 152 bytes:

| Offset | Bytes | Meaning |
|---|---:|---|
| 0 | 4 | ABI, little-endian uint32, exactly 2 |
| 4 | 4 | Guest memory bytes, 128 KiB–4 MiB, multiple of 64 KiB |
| 8 | 48 | NUL-terminated ASCII identity, `[a-z0-9_-]+` |
| 56 | 64 | NUL-terminated printable ASCII display name |
| 120 | 16 | NUL-terminated printable ASCII version |
| 136 | 16 | Target, `cardputer-adv` (240×135) or `sector-es1` (320×240) |

Every text field must be nonempty and terminate within its field. Exactly one
fixed memory must have initial=max=the declared budget. Imports and WASM start
sections are forbidden. `_initialize()` is optional. The interpreter supports a
restricted WASM feature set; compile without bulk memory, reference types or
multivalue. Loader limits include 2048 entries per counted section and one
function table with at most 256 entries. This is not a hostile-input security
certification.

## Exports

All arguments/results are wasm32 i32, except samples stored in linear memory.
Pointers are byte offsets. Stereo samples are little-endian float32.

| Export | Signature | Behavior |
|---|---|---|
| `ep_version` | `() -> i32` | Exactly 2 |
| `ep_init` | `(sampleRate) -> ()` | Initialize at actual host rate, 8–192 kHz |
| `ep_event` | `(type,a,b,c) -> ()` | Raw device input; no musical translation |
| `ep_render` | `(frames) -> pointer` | 1–128 frames, contiguous left then right |
| `ep_tick` | `(milliseconds) -> ()` | Control/display update, same serialized owner |
| `ep_frame` | `() -> pointer` | Profile-sized little-endian RGB565, row-major |
| `ep_frame_width`, `ep_frame_height` | `() -> i32` | Must match target profile; required for Sector ES-1, optional for older Cardputer modules |
| `ep_aux_frame` | `() -> pointer` | Optional Sector ES-1 companion display, 240×135 RGB565 |
| `ep_feedback` | `() -> pointer` | Fixed 2144-byte `EPFeedback` |
| `ep_state_buffer` | `() -> pointer` | At least 16384 writable bytes |
| `ep_save` | `() -> bytes` | Refresh opaque RAM state buffer, 0–16384 bytes |
| `ep_load` | `(bytes) -> i32` | Validate and apply buffer; exactly 1 accepts |

No export may allocate, block, access files, or assume UI-thread access. Drawing
and save serialization must be bounded. A host calls display/state updates at up
to 30 Hz, driven by rendered samples; the guest must put finer musical scheduling
inside its render clock. `ep_save` stores RAM only. Persistence to disk belongs to
the host. `ep_load` runs only on an unpublished candidate. Restores must remain
stopped and must not restore held notes or input contacts.

The framebuffer belongs to the guest. It can replace every pixel and change its
workflow without host changes. The target descriptor selects the display profile. The host checks shape exports
against that profile before publication and uses its actual pixel byte count.
Old Cardputer modules without shape exports remain supported; Sector modules
require them. The build tool supplies shape exports from `Runtime/profile.c`.
Sector guests may additionally export `ep_aux_frame` for the Cardputer companion
screen; it is validated as a bounded 240×135 buffer and can be shown with the
Device guide toggle. Primary and companion drawing remain entirely guest-owned.

## Optional sharp display commands

Guests may additionally export `ep_draw_list` and `ep_draw_list_size` (each zero arguments, i32 result), plus `ep_aux_draw_list` / `ep_aux_draw_list_size` for an existing companion display. Both members of each pair are required. A zero byte count requests the original RGB565 fallback. Older guests and hosts remain compatible; the framebuffer is still generated.

EDV1 is a little-endian stream bounded to 32768 bytes and 1024 commands. Its four-u32 header is magic `0x31564445`, profile width, profile height, command count. Each 32-byte command contains u32 operation and RGB565 color, five float32 values (x,y,width,height,radius), and u32 text length, followed immediately by up to159 printable ASCII text bytes. Operations are1filled rectangle,2line (width/height fields hold endpoint coordinates),3filled rounded rectangle,4text (width/height give the guest's text footprint). Coordinates are profile pixels. Hosts reject unknown operations, invalid colors, malformed lengths, nonfinite/out-of-range coordinates and trailing bytes. Geometry magnitude is capped at4096.

`Runtime/DrawList.hpp` records into fixed guest storage; overflow falls back to the framebuffer. AMSynth's shared UI emits both representations without changing hardware output, control behavior or DSP. Apple draws the stream through SwiftUI Canvas at Retina resolution; the browser uses destination-size/device-pixel-ratio canvas storage and antialiased paths/fonts. The guide uses the same path. No instrument-specific display dispatch is added to hosts. Old `.epstate` files embed their old module and retain its original framebuffer behavior until that module is replaced; no silent state/module migration occurs.

## Inputs

| Type | a | b | c |
|---|---|---|---|
| 1 KEY | physical key code | 1 down / 0 up | modifier bit mask |
| 2 ENCODER | encoder 0–7 | signed two's-complement ticks | 0 |
| 3 PAD | pad 0–15 | velocity 1–127 / 0 release | 0 |
| 4 MIDI | original MIDI status | data byte 1 | data byte 2 |
| 5 PANIC | 0 | 0 | 0 |
| 6 CONTROL | physical control slot 0–7 | absolute normalized 0–65535 | 0 |

Pad indices start at **0 in the bottom-left**, increase left to right, then
continue on the row above (top row 12–15). Visual layout never changes the index
sent on contact/release; the module still owns its pitch or action.

Keyboard letters are lowercase ASCII physical positions, independent of Shift;
number and punctuation contacts use their unshifted character. Specials:
Escape 256, Tab 257, Enter 258, Backspace 259, Left 260, Right 261, Up 262, Down 263.
Modifier bits: Fn=1, Shift=2, Opt=4, Ctrl=8, Alt=16. Type 7 MODIFIERS
supplies the full mask in `a` when a modifier changes without another key event;
legacy guests may ignore it, while shared-source guests rescan held contacts. Platform-reserved OS shortcuts
may not reach the app; virtual modifiers provide an alternative. Hosts aggregate
multiple contacts for the same key and release tracked contacts on cancellation,
focus loss and module changes. Instruments must snapshot note ownership at
press-time so changing page, scale or modifier before release cannot stick notes.

A control slot is a piece of hardware, not a fixed cutoff/tempo address. Eight
normalized AU parameters exist before an editor is made; the module determines
what the currently selected bank does with each slot. Bank changes therefore
change the interpretation of subsequent automation. MIDI learn belongs to the
guest, not to those AU parameter identifiers. Parameter ramp events currently
adopt the target at the event offset, rather than interpolate the entire ramp.

## Feedback layout

`EPControl` is 48 bytes: `label[16]`, `value[24]`, float32 `position` at offset 40,
and uint32 `enabled` at 44. Eight controls occupy offsets 0–383. `EPPad` is 12
bytes: `label[8]` and uint32 `color` (`0xRRGGBB`); sixteen occupy 384–575. ASCII
keyboard hints are `char hints[128][12]` at 576–2111. A title `char[32]` occupies
2112–2143. Strings must terminate within their fields; position must be finite
and normally between 0 and 1. Hosts bound strings and clamp display positions.
Special/modifier keys currently have host-provided physical names, no guest hint.
Pad color is available in the ABI; the initial Apple/browser surfaces use neutral
pad styling and guest-provided text.

## Loading, concurrency and faults

Apple validates, instantiates, compiles and warms candidates away from rendering.
Two slots publish a validated candidate at an audio block boundary; only the
control thread reclaims the old runtime after acknowledgment. A 128-frame stereo
fade smooths the switch, and stale queued contacts are discarded. Failed loads
leave the prior module playable. Producer-side mutexes serialize input callbacks;
the render callback never takes them. Audio/display snapshots use a three-buffer
exchange; readers never inspect memory while the guest writes it. Opaque state
is paired with its module generation during capture.

Apple wasm3 calls have execution fuel: 2 million dispatches for ordinary calls,
5 million for render/tick, and 8 million for initialization/restore. Pointer bounds,
alignment and finite audio are checked. A fault silences the module until reload.
Fuel is an upper bound on interpreter work, **not** a wall-clock audio guarantee.
Guest display drawing still executes in the serialized render owner and contributes
to its CPU budget. More complex guests may need a worker-buffer execution mode.

The browser uses built-in WebAssembly in AudioWorklet with matching container and
buffer checks. It does not have wasm3's instruction-fuel enforcement: a runaway
guest can stall its audio context. Use trusted development modules. Worklet
construction/message/snapshot allocation follows browser APIs; it is not the
allocation-free native render implementation. Browser candidate initialization
can contend with an existing context. Deadline/adversarial testing remains work.

AU fullState includes module bytes and opaque saved state. Apple app/AU editors
and Browser Save State export the same pair in an `ep-state-2` JSON container
(`.epstate`). Apple Restore State and browser Restore State validate and load
that same format. Encoded files are limited to 18,000,000 bytes; decoded module
and state retain their 4 MiB / 16 KiB bounds. These are host snapshots, separate
from hardware SD preset slot files. No filesystem, network,
OS clock or hardware service is exposed as a guest import. MIDI output, SysEx,
streaming samples, touch input, general host-tempo transport, capability negotiation
and a generic SD library format remain future contract work.

## Physical device boundary

The native ADV builds remain distinct ESP32 artifacts, not WASM binaries.
AMSynth now shares its actual control/navigation classes, IncomingPerformance,
MIDIMap, Scope, DSP C sources, DeviceUI/GuideUI, fonts, and software rasterizer
with its desktop/browser guest. See SECTOR-ES1.md for validation and limits. The desktop GlitchDrums module shares its prepared Cardputer DSP sources
and control conventions, but runs serially and resamples its fixed 44.1 kHz engine
to the host rate. Its physical port uses two cores for CPU headroom. Neither that
source sharing nor desktop timing proves a WASM module fits/runs on the ADV.
A generic board adapter and measured SD-loadable execution are still needed.

### Optional native UI metadata

`ep_ui_metadata() -> i32` points to eight aligned little-endian uint32 words.
Words 0–6 are RGB565 accent, alternate, surface, text, inverse, background and
chrome colors; word 7 is the selected control mask (bits 0–7). The native host
validates and snapshots these on the existing tick owner. Omitted exports use
neutral host colors and no selection. The fixed ABI 2 feedback layout is unchanged.

AMSynth app shortcuts: Z/X changes keyboard octave; Fn+Z/X changes pad base
by 12 semitones, clamped to MIDI 0–127. On the touch keyboard Fn latches; tap
it again to return to ordinary Z/X. Global 7 and 8 select Scale and Root.

### AMSynth virtual preset state

The shared hardware preset menu runs inside the portable AMSynth guest, with
64 virtual SD slots and a nine-patch factory bank. Modified banks use opaque
state magic `0x414d000a`: the existing 332-byte core followed by 64 one-byte
occupied-override flags, 64 CRC-protected 208-byte v7 sound files, a 208-byte
last-overwrite backup and its uint32 slot index (64 means absent). Total 13,920
bytes. All extension fields and occupied preset files are validated before any
state is applied. Unmodified factory banks use v9's 332-byte layout. Hosts remain
instrument-independent and do not interpret this storage. Save state or AU host
state retains the bank; automatic standalone/browser card persistence is pending.
