# Cardputer ADV USB host investigation

Status: diagnostic prototype. No claim of general USB-C hub compatibility.

## Observations on the physical device

| Connection | Observation |
| --- | --- |
| BeatStep directly through working USB-C to USB-A adapter | Enumerates as 1C75:0206; MIDI Learn, scales and chords work. Rare stuck notes remain under soft/fast playing; note-on/off imbalance observed. |
| BeatStep to Mac; Mac serial bridge to Cardputer | User could not reproduce stuck notes with the same playing. This changes both host implementation and power source. |
| UGreen CM478 / P/N 15495, captive USB-C upstream, PD powered | Link 0, Enable 0, Devices 0. No USB device attach reaches the host library. BeatStep lights from hub power. |
| BENFEI 000360grey, USB-C upstream, PD powered | Same Link 0 / Enable 0 / Devices 0. |
| Bus-powered USB-A upstream hub through working adapter | Link 1, Enable 1, Devices 1. BeatStep did not light downstream. Root attachment alone does not prove port power switching or downstream enumeration succeeds. |
| Older generic VA-UC010, USB-C upstream, powered | Link 1, Enable 1, Devices 5. BeatStep descriptor 1C75:0206 received, then interface claim fails with 0x106 / ESP_ERR_NOT_SUPPORTED. This is distinct from the two newer hubs. |

`Power 1` is the HPRT port-power enable bit, **not a measurement of VBUS**.
Zero software packet drops do not prove the controller emitted every note-off.

## USB-C role evidence

The official [Stamp-S3A v0.3.3 schematic](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1150/Sch_StampS3_v0.3.3.pdf)
shows J2 CC1 and CC2 terminated to GND through R1 and R2, each 5.1 kOhm.
These are fixed sink/device Rd terminations. They are not GPIO-controlled and
there is no CC/PD controller shown on those lines. Changing the ESP32 OTG data
controller to host mode does not change the external CC termination.

[TI's USB-C engineering guide](https://www.ti.com/lit/eb/slyy228/slyy228.pdf)
explains Rp/Rd attachment and the distinction between power and data roles.
A powered PD hub can supply power yet require a data-role negotiation which this
board does not implement. An unpowered hub expecting host Rp can fail to attach
against fixed Rd. This is a **leading hypothesis**, not a measured diagnosis of
these two hub models. The old USB-C hub working far enough to expose descriptors
also rules out a blanket statement that all USB-C upstream hubs cannot attach.

A true USB-C host/dual-role front end for a custom case may need hardware CC/PD
handling and a controlled power path, not just a firmware toggle. Do not modify
CC resistors or feed external 5V into 5VOUT as a trial fix. Power sourcing and
backfeed isolation need a defined design first.

## Firmware evidence and remaining tests

The experimental SDK is pinned to Arduino 3.3.7 / IDF 5.5.2 with external hubs
enabled; the older Arduino 2 target cannot host hubs.

The [IDF HCD implementation](https://github.com/espressif/esp-idf/blob/v5.5.2/components/usb/hcd_dwc.c)
returns ESP_ERR_NOT_SUPPORTED for multiple causes, including no free hardware
channels. The VA-UC010 count of five devices makes channel consumption a lead,
not a conclusion. Capture its SDK error and endpoint descriptors to distinguish
resource limits from other unsupported configurations.

Captured traces from UGreen and BENFEI both contain HPRT=0x00001000 with no
NEW_DEV event before the explicit export reboot. The captures span about 58 and
83 seconds of host mode respectively; the exact physical attachment time is not
observable without a bus event. Hardware serial recovery succeeded after the
updated PHY routing. BENFEI's saved NVS blob was independently read from flash,
reassembled from two live chunks and verified against both stored CRC32 values.
The three-key repeat-export shortcut was awkward; Ctrl + P replaces it.

Next steps:

1. Verify host-to-Mac software reboot restores serial; verify explicit flash log
   save and export across a physical power cycle.
2. Capture each newer hub separately, initially with no downstream controller;
   then with BeatStep. Use the same known working host-mode startup sequence.
3. When measurement tools arrive, check the relevant 5V rail under load and
   establish whether external hub power changes it. VBUS measurement alone
   cannot identify CC/data roles; do not probe adjacent live USB-C pins by hand.
4. Inspect the hubs on the Mac for USB topology/speed and chipset IDs. This
   describes enumeration under a proper host, not their Cardputer CC state.
5. Compare direct USB note/release behavior under a verified independent power
   arrangement. Do not hide the problem with a note timeout.

## UGreen CM478 on the Mac — 2026-11-16

With the hub PD-powered, BeatStep attached, and Cardputer separately connected:

| Device | VID:PID | Negotiated speed | Topology |
| --- | --- | --- | --- |
| USB2.0 Hub (Genesys Logic VID) | 05E3:0608 | 480 Mb/s | Mac root -> UGreen hub |
| Arturia BeatStep | 1C75:0206 | 12 Mb/s | UGreen downstream port 3 |
| USB Type-C Digital AV Adapter | 343C:0000 | 1.5 Mb/s | UGreen downstream port 4; device class 0x11 (Billboard) |
| Espressif USB JTAG/serial | 303A:1001 | 12 Mb/s | Separate Mac root port |

Read with macOS `ioreg` and `system_profiler SPUSBHostDataType`. The older
`SPUSBDataType` report was empty on this macOS version. Advertised power
allocation is not measured consumption. The extra AV/Billboard device is not
itself proof of a failure: it coexists with the working BeatStep on the Mac.

This verifies a working USB 2.0 path in the UGreen and a full-speed BeatStep on
the Mac. It does not establish whether the hub falls back correctly on an
ESP32 host, nor measure CC roles. The lack of even a root attach on Cardputer
still points earlier than interface claiming or MIDI decoding.

## BENFEI 000360grey on the Mac — 2026-11-16

With PD power and BeatStep connected, macOS reports:

| Device | VID:PID | Negotiated speed | Topology |
| --- | --- | --- | --- |
| USB Hub | 1A86:8095 | 480 Mb/s | Mac root -> BENFEI hub |
| Arturia BeatStep | 1C75:0206 | 12 Mb/s | BENFEI downstream port 2 |
| Espressif USB JTAG/serial | 303A:1001 | 12 Mb/s | Separate Mac root port |

The BENFEI uses a different hub identity than the UGreen, and no additional AV
USB device was listed in this capture. Both have a working USB 2.0 path and
full-speed BeatStep downstream on the Mac; both return no root attach on the
Cardputer. This reduces the likelihood of a single chipset-specific MIDI driver
issue. It does not yet prove the CC negotiation hypothesis or verify full-speed
upstream operation on the Cardputer. No further enumeration code changes were
made based on these Mac-only captures.

## Host initialization audit — 2026-11-16

Both newer hubs also work on the user's iPad. A USB-C male/female extension
between UGreen and Cardputer did not change Link 0 / Enable 0 / Power 1.

Compared against IDF v5.5.2 `components/usb/usb_host.c` and `usb_phy.c`:

- Our zero-initialized host configuration leaves `skip_phy_setup` false (now
  explicit). IDF creates the internal OTG PHY with `USB_OTG_MODE_HOST`.
- IDF routes IDDIG low, BVALID low, AVALID and VBUSVALID high, and enables the
  internal D+/D- pull-downs. There is no missing application-level ID-pin or
  VBUS-valid override to add. These internal signals do not measure connector
  voltage or negotiate Type-C roles.
- Serial is stopped before installing the host. The library and asynchronous
  client event handlers are serviced every task tick. External hub support is
  required by the build; installation errors are now recorded by name.
- New saved traces log the actual DWC CURMOD host/device state, GUSBCFG,
  GOTGCTL and RTC USB PHY-mux register on the first sample and any mode change.
  These are read-only observations, not speculative register overrides.

Source: https://github.com/espressif/esp-idf/blob/v5.5.2/components/usb/usb_phy.c
and https://github.com/espressif/esp-idf/blob/v5.5.2/components/usb/usb_host.c .

No software CC/PD role-switch fix was identified. Confirming CURMOD=HOST with
Link 0 will narrow the remaining investigation to physical attachment, hub
full-speed compatibility and power/CC behavior. Neither a successful build nor
this source audit establishes that the newer hubs work. A new hardware capture
is still required; do not present this diagnostic build as a hub fix.

### Hardware result: UGreen, no downstream devices or PD charger

The new build was flashed and booted successfully. User tested UGreen directly
on Cardputer in host mode, then saved/rebooted. The serial repeat-export was not
captured; read-only retrieval of NVS at 0x9000 reconstructed the saved 4104-byte
blob from two live chunks with valid CRCs. The roughly 30-second session reports:

```text
install host: SDK=v5.5.2-729-g87912cd291 internal PHY, SDK role setup, hubs=1
controller role=HOST GUSBCFG=20001440 GOTGCTL=00240000 RTC_USB=00180000
root HPRT=00001000 link=0 enable=0 power=1
export reboot: on=0 off=0 drop=0 bad=0 qov=0 DSPmax=966 late=0
```

CURMOD confirms HOST and GUSBCFG bit 29 confirms forced host mode. There was no
root connection event. This rules out the controller remaining in device mode
in this test, and the BeatStep was not involved. It does not establish physical
VBUS voltage, CC role or full-speed hub compatibility. Do not treat the result
as proof of a specific electrical fault, or change controller role registers
already confirmed correct. No firmware hub fix is justified by this capture.

## VA-UC010 confirmed channel exhaustion and filter build — 2026-11-16

The saved hardware trace was recovered from NVS with both chunk CRCs verified.
At BeatStep interface 1 claim, the SDK reports `HCD DWC: No more HCD channels
available`, followed by EP allocation / interface claim 0x106. This identifies
the cause for this capture, rather than inferring it from device count.

Observed non-hub devices before BeatStep:

- 0bda:8153, class 00, configuration 1, vendor interface ff/ff/00, three endpoints
  (Ethernet function). No interface was claimed by ESPatcher.
- 2109:8888, device class 11, interface class 11, zero non-control endpoints
  (Billboard function). No interface was claimed by ESPatcher.
- 1c75:0206 BeatStep, MIDI interface 1, bulk OUT 02 and IN 81, both 64 bytes.

Five enumerated devices include two hubs. Unclaimed devices retain control
endpoint channels; declining interface claims after enumeration is too late.

The experimental hub target now builds the matching SDK's **unmodified**
`usb_host.c` and `enum.c` with the official enumeration-filter option enabled.
The precompiled SDK has it disabled. This is a repo-local overlay, not a mutation
of the installed framework. Sources and required private headers are pinned to
87912cd291 with Apache-2.0 license and SHA256 verification. Upgrade requires a
private-ABI audit; see `Device/ADV/ThirdParty/esp-idf-usb-filter/README.md`.

The callback skips only observed Ethernet identity 0bda:8153 and Billboard class
11. Hubs and all other devices, including composite class-00 MIDI, proceed.
Normal SDK enumeration cancellation releases rejected devices' resources.
Two reclaimed control channels should give BeatStep's two bulk endpoints room;
this remains a prediction until the updated build is tested on the dock.
The filtering policy is covered by native sanitizer regression checks.

This is separate from the newer UGreen/BENFEI root Link-0 issue. Both newer docks
have HDMI per the user; HDMI itself is not evidence of USB channel use, though
associated Billboard / other USB functions can consume resources after attach.

Filter build compiled successfully, native USB/filter regression checks passed
under ASan/UBSan, and the image was flashed with hash verification. Link map
confirms both overlay objects are linked. Standalone boot reports normal audio;
old-hub MIDI behavior on the updated image still awaits the user test.

### First filter test and SDK cancellation fix

The CRC-verified saved trace showed `enumeration allow 2109:2817 class=09`,
then `enumeration skip 0bda:8153 class=00`, and no subsequent devices. The filter
was active, but the SDK enum_process dispatcher advanced a newly requested
CANCEL state directly to IDLE without executing stage_cancel. Its missing
ENUM_EVENT_CANCELED notification prevented the hub from continuing enumeration.

The local enum.c overlay now reschedules CANCEL before advancing. Source is no
longer wholly unmodified: upstream and patched checksums are recorded separately.
The regression executes the actual enum_process function with a mock backend,
checks cancellation cleanup dispatch followed by allowed MIDI enumeration, and
is also run against the upstream source as a negative control. This is a software
state-machine test, not proof of successful USB behavior on the physical dock.

### Cancellation patch hardware capture

CRC-verified saved trace confirms enumeration now continues after rejecting
Ethernet: allows root hub 2109:2817, skips 0bda:8153 on [1:2], allows nested hub
1a40:0101, then skips Billboard 2109:8888 on [1:5]. Port-disabled messages for
these deliberately rejected devices are expected SDK cancellation behavior.

The next device at [2:1] fails `Bad transfer status 1: CHECK_FULL_DEV_DESC` and
its port is disabled. There is no channel-exhaustion error and no BeatStep
identity/interface claim in this capture. The failed device is not positively
identified. This is now an enumeration control-transfer failure behind the
second internal hub, not a repeated interface-claim failure. Test another
physical dock port with the filtering build to look for a direct-root path;
pre-filter port tests could not distinguish this because channels were full.
Power, old-dock reliability and nested-hub/SDK transfer handling remain possible
causes; the log alone cannot select one. Firmware remains the cancellation-fix
build and returns to normal Mac mode after log retrieval.

### Working older-dock port — user verified

With the enumeration filter and cancellation fix installed, moving BeatStep to
another physical port on the powered VA-UC010 worked. User could not reproduce
stuck notes during this test. The exact physical port and its USB topology have
not yet been recorded; do not assume its color or direct-root connection.

This validates this dock/port/build combination, not all dock ports or general
USB-C hub compatibility. It supports independent power as a useful direction
for the original stuck-note investigation, but host topology and code also
changed, so power alone is not proven as the cause. UGreen/BENFEI Link-0 issues
remain unresolved. Preserve this image as a hardware-tested checkpoint.

### Successful run log and diagnostic cleanup

User accidentally saved/rebooted after successful playing; CRC-verified trace
ends with on=235, off=235, drop=0, bad=0, qov=0, DSPmax=3667us, late=0. A device
disconnect/root-reset error appears after playing, consistent with unplugging;
its cause cannot be established from the trace alone. Initial enumeration was
overwritten by noisy HPRT line-state changes, so exact successful port topology
is still unknown. Poll logging now ignores HPRT bits 10/11 (transient line state)
when deciding whether to append a change, while retaining the raw UI value.

Ctrl+0 in host mode now opens a save/reboot confirmation; Enter confirms and
Esc/Del cancels. It no longer immediately reboots on that shortcut. Normal
Mac-mode serial maintenance accepts the exact ASCII line
`ESPATCHER CLEAR USB TRACE` to remove only usb-trace/last and its RTC copy;
MIDI mappings and firmware are untouched. Clearing is refused during capture.
Only one saved snapshot is retained, rather than a growing collection of logs.

### Powered UGreen attached before host startup

User connected charger to UGreen, no BeatStep, attached the dock while the M5
confirmation was open, waited, then entered host mode. CRC-verified saved trace
shows controller HOST, HPRT=00001000 (Link 0 / Enable 0 / Power 1) throughout
roughly 55 seconds before save/reboot. No enumeration callback occurred.
Starting host mode with the powered dock already attached did not change the
failure. No further firmware change was made from this result. Physical Type-C
roles, VBUS and full-speed compatibility remain unmeasured; retain the working
powered VA-UC010 port as the control setup for subsequent electrical tests.

User reports Launchpad X directly connected to Cardputer worked well with no
stuck notes during their test (2026-11-16). This is another successful direct
controller, not a hub compatibility result or proof of a BeatStep power fault.
