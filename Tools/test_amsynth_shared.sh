#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d /private/tmp/ep-amsynth-shared.XXXXXX)
trap 'rm -rf "$work"' EXIT
for source in analog bell; do
 clang -std=gnu11 -O2 -ffp-contract=off -fsanitize=address,undefined -c "Device/ADV/src/$source.c" -o "$work/$source.o"
done
for profile in sector cardputer fm; do
 instrument=0
 if [ "$profile" = fm ]; then width=320; height=240; module=amsynth-fm; instrument=1;
 elif [ "$profile" = sector ]; then width=320; height=240; module=00-amsynth; else width=240; height=135; module=amsynth-cardputer; fi
 clang++ -std=gnu++17 -O2 -ffp-contract=off -fsanitize=address,undefined -DINSTRUMENT=$instrument -DEP_WIDTH=$width -DEP_HEIGHT=$height Firmware/AMSynth/device_native.cpp Tests/amsynth_shared.cpp "$work/analog.o" "$work/bell.o" -o "$work/shared"
"$work/shared" > "$work/native.txt"
node Tests/amsynth_shared.mjs "$work/native.txt" "Firmware/Modules/$module.epwasm"
done
