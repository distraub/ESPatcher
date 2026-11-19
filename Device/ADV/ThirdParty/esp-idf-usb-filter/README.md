# IDF USB enumeration filter overlay

Apache-2.0 source from Espressif ESP-IDF commit `87912cd291`
(the IDF revision shipped with Arduino 3.3.7 / IDF v5.5.2-729).
Upstream: https://github.com/espressif/esp-idf/tree/87912cd291/components/usb

The hub target recompiles `usb_host.c` and `enum.c` with the official
`CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK` option enabled. Both must be
rebuilt together; adding a preprocessor flag alone cannot enable this feature
in a precompiled SDK. Other USB objects remain from the matching SDK archive.
Private headers are from the same revision; SHA256.json records upstream inputs.
PATCHED-SHA256.json records the patched enum.c used by the build.
One local enum_process change schedules the CANCEL stage when the filter
changes state during SELECT_CONFIG, instead of incorrectly advancing CANCEL to
IDLE before cleanup. Upstream enum_cancel closes the device immediately, but
stage_cancel must still notify the hub so enumeration can proceed.
`tests/usb_enum_cancel.py` executes the actual dispatcher with a fake backend;
it fails against the original upstream source and passes with this patch.
No global framework installation is modified. Keep this overlay pinned to the
SDK revision; re-audit private ABI when upgrading the platform.

The application callback excludes observed RTL8153 Ethernet (0bda:8153) and
USB Billboard class 0x11 devices before configuration. It preserves hubs,
audio/MIDI and unknown composite devices. This frees their persistent endpoint
zero channels; ignored USB devices otherwise keep one channel each even when
no interface is claimed. The callback uses IDF's normal cancellation path.

Hardware validation remains required. This does not fix Type-C Link 0 failures.
