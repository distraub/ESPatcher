#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
output=${1:-/private/tmp/ep-native-handoff.dylib}
xcrun --sdk iphonesimulator swiftc -sdk "$(xcrun --sdk iphonesimulator --show-sdk-path)" -target arm64-apple-ios26.0-simulator -emit-library -module-name ESPatcherTouchRegression Apple/Shared/DeviceContactState.swift Apple/Shared/DeviceContactRegion.swift Apple/Shared/DeviceContactPath.swift Apple/Shared/DeviceTouchControl.swift Tests/native_touch_handoffs.swift -o "$output"
printf '%s\n' "$output"
