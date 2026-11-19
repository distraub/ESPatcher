#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/../../../.."
work=$(mktemp -d /private/tmp/espatcher-gd-test.XXXXXX)
trap 'rm -rf "$work"' EXIT
headers=${GD_TEST_HEADERS:-Device/ADV/GlitchDrums/.pio/generated-device}
flags="-std=c11 -O2 -fsanitize=address -DGD_PORT_NATIVE=1 -DGD_DEVICE_SYNTH_VOICES=2 -DFOMA_MVAVE=1 -DFOMA_USB_AUDIO=0 -DFOMA_MIDI_CLOCK=0 -DFOMA_BLUETOOTH=0 -I$headers -IInstruments/GlitchDrums/upstream/platform -IInstruments/GlitchDrums/upstream/platform/gen"
clang $flags -c Device/ADV/GlitchDrums/src/device_firmware.c -o "$work/firmware.o"
clang $flags -c Device/ADV/GlitchDrums/src/device_platform.c -o "$work/platform.o"
clang++ -std=c++17 -O2 -fsanitize=address Device/ADV/GlitchDrums/tests/render.cpp "$work/firmware.o" "$work/platform.o" -o "$work/test"
"$work/test"
clang -std=c11 -O2 -pthread -fsanitize=address,undefined -DFOMA_MVAVE=1 -I"$headers" -IInstruments/GlitchDrums/upstream/platform Device/ADV/GlitchDrums/tests/parallel-render.c -o "$work/parallel"
"$work/parallel"
clang -std=c11 -O2 -fsanitize=address -DFOMA_MVAVE=1 -I"$headers" -IInstruments/GlitchDrums/upstream/platform Device/ADV/GlitchDrums/tests/effects.c -o "$work/effects"
"$work/effects"
