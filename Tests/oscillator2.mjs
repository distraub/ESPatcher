import fs from 'node:fs';import assert from 'node:assert/strict';
import{decodeFeedback}from '../device-runtime.mjs';
const e=(await WebAssembly.instantiate(fs.readFileSync('Firmware/Modules/00-amsynth.epwasm'),{})).instance.exports;e._initialize?.();e.ep_init(48000);
const key=k=>{e.ep_event(1,k.charCodeAt(0),1,0);e.ep_event(1,k.charCodeAt(0),0,0);};
const snap=()=>{e.ep_tick(0);return decodeFeedback(new Uint8Array(e.memory.buffer,e.ep_feedback(),2144).slice().buffer);};
key('b');assert.deepEqual(snap().controls.map(c=>c.label),['WAVE','WAVE 2','TUNE 2','FINE 2','MIX 2','PW OFFSET','PWM DEPTH','FOLD']);
assert.equal(snap().controls[4].value,'OFF');
e.ep_event(2,2,(-7)>>>0,0);e.ep_event(6,3,24576,0);e.ep_event(6,4,32768,0);
assert.equal(snap().controls[2].value,'-7 st');assert.ok(snap().controls[3].value.startsWith('-12.5'));assert.ok(snap().controls[4].position>.49);
let n=e.ep_save();const saved=new Uint8Array(e.memory.buffer,e.ep_state_buffer(),n).slice();assert.equal(n,332);
e.ep_event(6,4,0,0);new Uint8Array(e.memory.buffer,e.ep_state_buffer(),n).set(saved);assert.equal(e.ep_load(n),1);assert.ok(snap().controls[4].position>.49);
// The first oscillator-2 state layout (v4) keeps its sound and disables shaping.
const prior=new Uint8Array(264);new DataView(prior.buffer).setUint32(0,0x414d0004,true);prior.set(saved.slice(4,104),4);prior.set(saved.slice(172),104);
new Uint8Array(e.memory.buffer,e.ep_state_buffer(),prior.length).set(prior);assert.equal(e.ep_load(prior.length),1);assert.equal(snap().controls[6].value,'0 %');assert.equal(snap().controls[7].value,'0 %');
// Upgrade the actual prior v3 state layout, keeping scale/root and all old fields.
const old=new Uint8Array(240),dv=new DataView(old.buffer);dv.setUint32(0,0x414d0003,true);old.set(saved.slice(4,80),4);old.set(saved.slice(172),80);
dv.setInt32(80+4*4,3,true);dv.setInt32(80+5*4,7,true);
new Uint8Array(e.memory.buffer,e.ep_state_buffer(),old.length).set(old);assert.equal(e.ep_load(old.length),1);assert.equal(snap().controls[4].value,'OFF');
key('v');assert.equal(snap().controls[6].value,'DORIAN');assert.equal(snap().controls[7].value,'G');
// Oscillator 2 MIDI learn on its own control routes after capture, including fine detune.
key('b');e.ep_event(1,52,1,8);e.ep_event(1,52,0,8);e.ep_event(4,0xb0,74,64);e.ep_event(4,0xb0,74,0);assert.ok(snap().controls[3].value.startsWith('-50.0'));
console.log('Oscillator 2: web control routing, signed tuning, state round-trip/v3 upgrade, scale/root retention and MIDI learn passed');
// Every new wave is selectable on both Analog oscillators and survives opaque state.
e.ep_init(48000);key('b');const waves=['SINE','SAW','SQUARE','TRI','PULSE25','PULSE12','NOISE'];
for(let wave=0;wave<waves.length;wave++){
 const position=Math.round(wave*65535/6);e.ep_event(6,0,position,0);e.ep_event(6,1,position,0);
 assert.equal(snap().controls[0].value,waves[wave]);assert.equal(snap().controls[1].value,waves[wave]);
 e.ep_event(6,4,32768,0);const bytes=e.ep_save();assert.equal(e.ep_load(bytes),1);assert.equal(snap().controls[1].value,waves[wave]);
}
// Switching from Analog noise to FM clamps ratio without invalidating the new wave 2.
key('v');e.ep_event(1,258,1,0);e.ep_event(1,258,0,0);e.ep_event(1,263,1,0);e.ep_event(1,263,0,0);e.ep_event(1,258,1,0);e.ep_event(1,258,0,0);key('b');
assert.ok(snap().title.includes('FM'));assert.equal(snap().controls[0].value,'3:1');assert.equal(snap().controls[1].value,'NOISE');
for(const value of [0,32768,65535]){e.ep_event(6,0,value,0);assert.ok(['1:1','2:1','3:1'].includes(snap().controls[0].value));}
assert.equal(e.ep_load(e.ep_save()),1);
console.log('Waveshapes: all seven waves on both Analog oscillators, state round-trip, and safe FM ratio/wave-2 switching passed');

// OSC's new shaping slots replace duplicated envelope/filter controls.
for(const [slot,value] of [[5,0],[6,65535],[7,65535]])e.ep_event(6,slot,value,0);
assert.ok(snap().controls[5].value.startsWith('-45'));assert.equal(snap().controls[6].value,'100 %');assert.equal(snap().controls[7].value,'100 %');assert.equal(e.ep_load(e.ep_save()),1);
console.log('OSC shaping: pulse-width offset, PWM depth, fold routing/state and previous v4 state upgrade passed');
