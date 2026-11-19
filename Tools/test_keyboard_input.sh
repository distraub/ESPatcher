#!/bin/sh
set -eu
mkdir -p build/tests
swiftc -parse-as-library Apple/Shared/PerformanceKeyboardInput.swift Tests/keyboard_input.swift -o build/tests/keyboard_input
build/tests/keyboard_input
