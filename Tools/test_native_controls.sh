#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d /private/tmp/ep-native-controls.XXXXXX)
trap 'rm -rf "$work"' EXIT
for test in controls midi performance pad_retrigger encoder neotrellis usb_midi physical_keys page_midi; do
 clang++ -std=c++17 -O2 -fsanitize=address,undefined "Device/ADV/tests/$test.cpp" -o "$work/$test"
 "$work/$test"
done
clang -std=gnu11 -O2 -fsanitize=address,undefined -c Firmware/instrument.c -o "$work/instrument.o"
clang++ -std=c++17 -O2 -fsanitize=address,undefined Device/ADV/tests/usb_chord_bursts.cpp "$work/instrument.o" -o "$work/chords"
"$work/chords"

clang++ -std=c++17 -O2 -fsanitize=address,undefined Tests/preset_transfer.cpp -o "$work/preset-transfer"
"$work/preset-transfer"
