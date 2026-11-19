#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d /private/tmp/ep-state-files.XXXXXX)
trap 'rm -rf "$work"' EXIT
swiftc -parse-as-library Apple/Shared/DeviceStateFile.swift Tests/device_state_file.swift -o "$work/test"
"$work/test" "$work/apple.epstate"
node --input-type=module - "$work/apple.epstate" <<'JS'
import fs from 'node:fs';import assert from 'node:assert/strict';
const file=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));assert.equal(file.format,'ep-state-2');
const e=(await WebAssembly.instantiate(Uint8Array.from(file.module),{})).instance.exports;e._initialize?.();e.ep_init(48000);
e.ep_event(1,109,1,0);e.ep_event(1,109,0,0);e.ep_event(6,6,39321,0);e.ep_tick(0);
const n=e.ep_save(),state=new Uint8Array(e.memory.buffer,e.ep_state_buffer(),n).slice();
const browser={format:'ep-state-2',module:file.module,state:Array.from(state)};
fs.writeFileSync(process.argv[2],JSON.stringify(browser));
assert.equal(e.ep_load(n),1);console.log('State file: Apple JSON loads as browser WASM; browser state restores the real guest');
JS
# Decode the real browser state using the same Apple codec.
cat > "$work/restore.swift" <<'SWIFT'
import Foundation
@main struct Restore {static func main() throws {let file=try DeviceStateFile.decode(Data(contentsOf:URL(fileURLWithPath:CommandLine.arguments[1])));precondition(file.state.count==332);print("State file: browser JSON decoded by Apple codec")}}
SWIFT
swiftc -parse-as-library Apple/Shared/DeviceStateFile.swift "$work/restore.swift" -o "$work/restore"
"$work/restore" "$work/apple.epstate"
