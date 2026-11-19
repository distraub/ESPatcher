# Third-party notices

ESPatcher's original code is MIT licensed (see LICENSE). Dependency code retains
its own copyright and license; the root license does not replace these notices.

- **GlitchDrums full-firmware instrument**: GPL-3.0-only, in
  [Instruments/GlitchDrums](Instruments/GlitchDrums/README.md), pinned to the
  revision in UPSTREAM.json. Its bridge, browser front end, dedicated tests and
  experimental device target retain GPL licensing. The source and full license
  accompany the module. Its Terminus font notice is retained under upstream/platform/gen.
  This separate instrument is not covered by the host's MIT license.
  Its GPL device-only 0.17.20 optimization overlay is recorded in
  Instruments/GlitchDrums/cardputer-upstream/UPSTREAM.json; the experimental
  native ADV target, tests and platform adapters retain GPL-3.0-only.
- **wasm3 v0.5.0**: MIT. Vendored runtime and local sandbox changes are described
  in [Vendor/wasm3/README.md](Vendor/wasm3/README.md); full upstream notice:
  [Vendor/wasm3/LICENSE](Vendor/wasm3/LICENSE).
- **M5Cardputer, M5Unified and M5GFX**: device dependencies pinned in
  [Device/ADV/platformio.ini](Device/ADV/platformio.ini). PlatformIO obtains their
  upstream sources and license notices; they are not vendored in this repository.
- **ESP-IDF USB enumeration-filter overlay**: Apache-2.0, pinned to
  `87912cd291`. Unmodified host/enumerator sources and private headers are
  vendored in [Device/ADV/ThirdParty/esp-idf-usb-filter](Device/ADV/ThirdParty/esp-idf-usb-filter/README.md);
  its LICENSE and SHA256 manifest accompany the experimental hub target.
- **Arduino-ESP32, ESP-IDF and toolchains**: obtained by PlatformIO for the device
  build; retain their applicable notices when redistributing dependency artifacts.
- **GlitchDrums control/filter designs and shared Glitch theme palettes**:
  Alex Matheu's related projects; adapted into this reference implementation.

RemoteFM1 informed platform and management-interface discussions. No RemoteFM1
source is included or relicensed by this project's MIT license.

## ABI 2 GlitchDrums module

`Firmware/Modules/glitchdrums.epwasm` is a separate GPL-3.0-only loadable module.
Its adapter is `Instruments/GlitchDrums/device.c`; corresponding engine/platform
sources and pinned provenance are under `Instruments/GlitchDrums` and
`Device/ADV/GlitchDrums`. Rebuild it with `Tools/build_devices.py` and a WASI SDK.
The generic MIT host neither links that C implementation nor branches on its ID.

The portable native-resolution canvas uses `Runtime/Fonts/Font16.h` from the
pinned M5GFX revision 28d47949bdc84f30881623476f555398e2194313, matching the
hardware Font2 glyphs. Its upstream license is retained in
`Runtime/Fonts/M5GFX-LICENSE.txt`.

The portable small-screen Font0 uses `Runtime/Fonts/glcdfont.h`, retaining its
Adafruit BSD license and copyright in that file.
