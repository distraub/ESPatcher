#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d /private/tmp/ep-device-tests.XXXXXX)
trap 'rm -rf "$work"' EXIT
for name in bind code compile core emit env exec function info module optimize parse; do
 clang -std=gnu11 -O2 -fsanitize=address -DNASSERTS -UDEBUG -IVendor/wasm3 -c "Vendor/wasm3/m3_$name.c" -o "$work/$name.o"
done
clang -std=gnu11 -O2 -fsanitize=address -DNASSERTS -UDEBUG -IVendor/wasm3 -c Vendor/wasm3/gs_sandbox.c -o "$work/sandbox.o"
clang++ -std=c++20 -O2 -fsanitize=address,undefined Tests/device_runtime.cpp "$work/"*.o -o "$work/test"
"$work/test"
clang++ -std=c++20 -O2 -fobjc-arc -fblocks Tests/device_audio_unit.mm Apple/Shared/DeviceAudioUnit.mm "$work/"*.o -fsanitize=address -framework AudioToolbox -framework AVFoundation -framework Foundation -o "$work/au"
"$work/au"
mkdir -p "$work/DefaultDevice.app/Contents/MacOS" "$work/DefaultDevice.app/Contents/Resources/Modules"
cp Firmware/Modules/*.epwasm "$work/DefaultDevice.app/Contents/Resources/Modules/"
printf '%s' '<?xml version="1.0"?><plist version="1.0"><dict><key>CFBundleExecutable</key><string>DefaultDevice</string><key>CFBundleIdentifier</key><string>net.matheusound.device-au-test</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>' > "$work/DefaultDevice.app/Contents/Info.plist"
clang++ -std=c++20 -O2 -fobjc-arc -fblocks Tests/default_device_auv3.mm Apple/Shared/DeviceAudioUnit.mm "$work/"*.o -fsanitize=address -framework AudioToolbox -framework AVFoundation -framework Foundation -o "$work/DefaultDevice.app/Contents/MacOS/DefaultDevice"
"$work/DefaultDevice.app/Contents/MacOS/DefaultDevice"
python3 Tools/generate_factory_presets.py --check
clang -std=gnu11 -O2 -fsanitize=address,undefined Tests/device_format.c Runtime/format.c -o "$work/format"
"$work/format"
node Tests/virtual_presets.mjs
node Tests/device_sliding.mjs
node Tests/device_browser.mjs
node Tests/device_worklet.mjs
node Tests/device_drawing.mjs
swiftc -parse-as-library Apple/Shared/DeviceContactState.swift Tests/device_contacts.swift -o "$work/contacts"
"$work/contacts"
swiftc -parse-as-library Apple/Shared/DeviceContactState.swift Apple/Shared/DeviceContactRegion.swift Apple/Shared/DeviceContactPath.swift Tests/device_sliding.swift -o "$work/sliding"
"$work/sliding"
swiftc Apple/Shared/DeviceDrawingCommand.swift Tests/device_drawing.swift -o "$work/drawing-swift"
"$work/drawing-swift"
clang++ -std=c++17 -O1 -g -fsanitize=address,undefined Tests/amsynth_presets.cpp -o "$work/presets"
"$work/presets"
clang -std=gnu11 -O2 -ffp-contract=off -fsanitize=address,undefined -c Device/ADV/src/analog.c -o "$work/oscillator2.o"
clang++ -std=c++17 -O2 -ffp-contract=off -fsanitize=address,undefined Tests/oscillator2.cpp "$work/oscillator2.o" -o "$work/oscillator2"
"$work/oscillator2"
clang -std=gnu11 -O2 -ffp-contract=off -fsanitize=address,undefined Tests/waveshapes.c -lm -o "$work/waveshapes"
"$work/waveshapes"
clang++ -std=c++17 -O2 -fsanitize=address,undefined Tests/dirty_delay.cpp -o "$work/dirty_delay"
"$work/dirty_delay"
clang -std=gnu11 -O2 -ffp-contract=off -fsanitize=address,undefined Tests/envelope.c -lm -o "$work/envelope"
"$work/envelope"
clang -std=gnu11 -O2 -fsanitize=address,undefined Tests/arp_swing.c -lm -o "$work/arp_swing"
"$work/arp_swing"
node Tests/oscillator2.mjs
node Tests/dirty_delay.mjs
node Tests/page_midi.mjs
sh Tools/test_amsynth_shared.sh
python3 Tests/device_architecture.py
python3 Tools/generate_themes.py --check
