import fs from 'node:fs';
import assert from 'node:assert/strict';
import {inspectDevice} from '../device-runtime.mjs';
const entries=JSON.parse(fs.readFileSync('Firmware/Modules/devices.json','utf8'));
assert.ok(entries.length);
const paths=new Set(),identities=new Set();
for(const entry of entries){
 assert.match(entry.path,/^Firmware\/Modules\/[a-z0-9-]+\.epwasm$/);
 assert.ok(!paths.has(entry.path),'Duplicate module path');paths.add(entry.path);
 const descriptor=inspectDevice(fs.readFileSync(entry.path));
 assert.equal(entry.name,descriptor.name);assert.ok(!identities.has(descriptor.id),'Duplicate instrument identity');identities.add(descriptor.id);
 console.log(`${entry.name}: ${descriptor.target}, ${descriptor.width}x${descriptor.height}, ABI ${descriptor.abi ?? 2}`);
}
const actual=fs.readdirSync('Firmware/Modules').filter(f=>f.endsWith('.epwasm')).map(f=>'Firmware/Modules/'+f);
assert.deepEqual([...paths].sort(),actual.sort(),'Module manifest must cover every bundled device');
console.log(`Inventory: all ${paths.size} bundled device modules declared and valid`);
