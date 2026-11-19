import fs from 'node:fs';import assert from 'node:assert/strict';import{decodeFeedback}from '../device-runtime.mjs';
const e=(await WebAssembly.instantiate(fs.readFileSync('Firmware/Modules/00-amsynth.epwasm'),{})).instance.exports;e._initialize?.();e.ep_init(48000);
const key=(code,mod=0)=>{if(typeof code==='string')code=code.charCodeAt(0);e.ep_event(1,code,1,mod);e.ep_event(1,code,0,mod);};
const snap=()=>{e.ep_tick(0);return decodeFeedback(new Uint8Array(e.memory.buffer,e.ep_feedback(),2144).slice().buffer);};
key('l');assert.deepEqual(snap().controls.map(c=>c.label),['TIME','FEEDBACK','FX MIX','FX CUTOFF','FX RES','DRIVE','GRIME','WOW']);assert.equal(snap().controls[2].value,'OFF');
key('r');assert.deepEqual(snap().controls.slice(0,4).map(c=>c.label),['ATTACK','DECAY','SUSTAIN','RELEASE']);assert.equal(snap().controls[2].value,'100 %');assert.equal(snap().controls[1].value,'200ms');assert.ok(snap().controls.slice(4).every(c=>!c.enabled));
e.ep_event(6,1,30000,0);e.ep_event(6,2,20000,0);key('l');e.ep_event(6,0,30000,0);e.ep_event(6,2,40000,0);e.ep_event(6,4,65535,0);e.ep_event(6,6,40000,0);
const n=e.ep_save();assert.equal(n,332);assert.equal(e.ep_load(n),1);assert.ok(snap().controls[2].position>.6);
// FX/ADSR parameter IDs above 31 must survive MIDI learn packing and saved state.
key('r');key('3',8);e.ep_event(4,0xb0,74,64);e.ep_event(4,0xb0,74,32);assert.ok(snap().controls[2].position>.24&&snap().controls[2].position<.26);assert.equal(e.ep_load(e.ep_save()),1);
key('l');e.ep_event(6,2,65535,0);e.ep_event(6,4,65535,0);let energy=0;
for(let block=0;block<1400;block++){const p=e.ep_render(128);for(const x of new Float32Array(e.memory.buffer,p,256)){assert.ok(Number.isFinite(x)&&Math.abs(x)<=.901);if(block>1100)energy+=x*x;}}
assert.ok(energy>1e-5);e.ep_event(5,0,0,0);
for(let block=0;block<6;block++){const p=e.ep_render(128);assert.ok(new Float32Array(e.memory.buffer,p,256).every(x=>x===0));}
// L/Fn6 and R/Fn5 access the same instrument-owned pages.
key('c');key('6',1);assert.equal(snap().controls[0].label,'TIME');key('5',1);assert.equal(snap().controls[0].label,'ATTACK');key('7',1);key('c');
key('n');assert.equal(snap().controls[4].label,'TARGET');e.ep_event(6,4,65535,0);assert.equal(snap().controls[4].value,'LEVEL');
key('v');for(let i=0;i<4;i++)key(257);key(258);key('l');assert.equal(snap().controls[0].label,'DIVISION');assert.equal(snap().controls[7].enabled,false);
console.log('Dirty FX/ADSR: page routes, controls/state, extended MIDI learn, autonomous filter tone, bounded output and panic silence passed');

// Each old portable layout supplies bypassed FX/full sustain and preserves its fields.
const modern=new Uint8Array(e.memory.buffer,e.ep_state_buffer(),e.ep_save()).slice();
for(const [magic,count] of [[0x414d0003,19],[0x414d0004,25],[0x414d0005,28],[0x414d0006,36],[0x414d0007,38],[0x414d0008,41]]){
 const old=new Uint8Array(4+count*4+160);new DataView(old.buffer).setUint32(0,magic,true);old.set(modern.slice(4,4+count*4),4);old.set(modern.slice(172),4+count*4);
 new Uint8Array(e.memory.buffer,e.ep_state_buffer(),old.length).set(old);assert.equal(e.ep_load(old.length),1);key('r');if(count<38)assert.equal(snap().controls[2].value,'100 %');
 if(count<36){key('l');assert.equal(snap().controls[2].value,'OFF');}
}
console.log('Portable state v3-v8 upgrades: full-sustain ADSR defaults and bypassed new FX passed');

key('m');assert.equal(snap().controls[6].label,'SWING');assert.equal(snap().controls[6].value,'0 %');e.ep_event(6,6,65535,0);assert.equal(snap().controls[6].value,'50 %');assert.equal(e.ep_load(e.ep_save()),1);assert.equal(snap().controls[6].value,'50 %');
