#!/bin/sh
# Check-in gate; Apple and ESP32 target builds remain separate explicit commands.
set -eu
cd "$(dirname "$0")/.."
node Tools/check_module_inventory.mjs
sh Tools/test_devices.sh
sh Tools/test_keyboard_input.sh
sh Tools/test_state_files.sh
sh Tools/test_native_controls.sh
python3 Device/ADV/GlitchDrums/prepare_device.py
sh Device/ADV/GlitchDrums/tests/run.sh
sh Tools/test.sh
