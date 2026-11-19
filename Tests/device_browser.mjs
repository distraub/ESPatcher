import fs from 'node:fs';import assert from 'node:assert/strict';
import{inspectDevice,decodeFeedback}from '../device-runtime.mjs';
for(const {path} of JSON.parse(fs.readFileSync('Firmware/Modules/devices.json','utf8'))){
 const file=path.split('/').at(-1).replace('.epwasm','');
 const bytes=fs.readFileSync(`Firmware/Modules/${file}.epwasm`),descriptor=inspectDevice(bytes),e=(await WebAssembly.instantiate(bytes,{})).instance.exports;e._initialize?.();assert.equal(e.ep_version(),2);e.ep_init(48000);e.ep_tick(0);
 const range=(p,n)=>new Uint8Array(e.memory.buffer,p,n).slice();const feedback=decodeFeedback(range(e.ep_feedback(),2144).buffer);assert.ok(feedback.title);e.ep_event(3,0,100,0);
 let energy=0;for(let i=0;i<80;i++){const p=e.ep_render(128);const f=new Float32Array(e.memory.buffer,p,256);for(let x of f){assert.ok(Number.isFinite(x));energy+=x*x;}}assert.ok(energy>.001);e.ep_event(5,0,0,0);e.ep_tick(1000);let n=e.ep_save();assert.ok(n>0&&n<=16384);assert.equal(e.ep_load(n),1);
 assert.equal(e.ep_frame_width(),descriptor.width);assert.equal(e.ep_frame_height(),descriptor.height);if(descriptor.id==='sector-monitor')assert.equal(new Uint16Array(e.memory.buffer,e.ep_frame(),descriptor.width*descriptor.height).at(-1),0x1003);assert.equal(e.memory.buffer.byteLength,descriptor.memory);assert.throws(()=>inspectDevice(bytes.subarray(0,bytes.length-1)));console.log(`${descriptor.name}: browser WASM audio/feedback/state passed`);
}
assert.throws(()=>inspectDevice(fs.readFileSync('Firmware/Modules/pocket_analog.gsm5')));

// Verify pad labels against the lane actually selected, plus keyboard-only selection.
{
 const bytes=fs.readFileSync('Firmware/Modules/glitchdrums.epwasm');
 const e=(await WebAssembly.instantiate(bytes,{})).instance.exports;e._initialize?.();e.ep_init(48000);
 const snapshot=()=>{e.ep_tick(0);return decodeFeedback(new Uint8Array(e.memory.buffer,e.ep_feedback(),2144).slice().buffer);};
 const names=['KICK','SNARE','CLOSED HAT','OPEN HAT','CLAP','PRC','GLITCH','ANALOG'];
 const labels=['KIK','SNR','CH','OH','CLP','PRC','GLI','ANA'];
 for(let i=0;i<16;i++){
  e.ep_event(3,i,100,0);let s=snapshot();assert.equal(s.pads[i].label,`${i+1} ${labels[i%8]}`);assert.equal(s.controls[1].value,names[i%8]);e.ep_event(3,i,0,0);
 }
 for(let i=0;i<8;i++){e.ep_event(1,49+i,1,4);e.ep_event(1,49+i,0,4);assert.equal(snapshot().controls[1].value,names[i]);}
 e.ep_event(3,0,100,0);e.ep_event(3,1,100,0);e.ep_event(3,0,0,0);assert.equal(snapshot().controls[1].value,'SNARE');e.ep_event(3,1,0,0);
 e.ep_event(1,108,1,0);e.ep_event(1,108,0,0);assert.equal(snapshot().controls[2].value,'VOICE');
 e.ep_event(1,98,1,0);e.ep_event(1,98,0,0);assert.notEqual(snapshot().controls[3].label,'KICK');
 console.log('GlitchDrums: all 16 pad labels match selected lanes; Option+1–8 voice selection passed');
}
// Sequencer-family pads follow the active page and retain press-time ownership.
{
 const bytes=fs.readFileSync('Firmware/Modules/glitchdrums.epwasm');const e=(await WebAssembly.instantiate(bytes,{})).instance.exports;e._initialize?.();e.ep_init(48000);
 const snap=()=>{e.ep_tick(0);return decodeFeedback(new Uint8Array(e.memory.buffer,e.ep_feedback(),2144).slice().buffer);};
 const key=(k,mods=0)=>{e.ep_event(1,k,1,mods);e.ep_event(1,k,0,mods);};
 key(54,1);assert.ok(snap().title.endsWith('/ SEQ'));
 for(let pad=0;pad<16;pad++){
  const before=snap().pads[pad].label;e.ep_event(3,pad,100,0);e.ep_event(3,pad,0,0);const after=snap();
  assert.notEqual(after.pads[pad].label,before);assert.equal(after.controls[1].value,'KICK');
  e.ep_event(3,pad,100,0);e.ep_event(3,pad,0,0);assert.equal(snap().pads[pad].label,before);
 }
 const original=snap().pads[0].label;e.ep_event(1,113,1,0);const toggled=snap().pads[0].label;assert.notEqual(toggled,original);
 e.ep_event(3,0,100,0);e.ep_event(1,113,0,0);assert.equal(snap().pads[0].label,toggled);e.ep_event(3,0,0,0);
 e.ep_event(3,0,100,0);e.ep_event(3,0,0,0);assert.equal(snap().pads[0].label,original);
 // A held pad keeps its original release route after changing pages.
 key(54,1);assert.ok(snap().title.endsWith('/ SLICE'));assert.equal(snap().pads[0].label,'ROLL 1');assert.equal(snap().controls[2].label,'SLICE MODE');
 e.ep_event(3,0,100,0);key(54,1);assert.ok(snap().title.endsWith('/ PATTERNS'));e.ep_event(3,0,0,0);
 e.ep_event(3,5,100,0);e.ep_event(3,5,0,0);assert.equal(snap().controls[3].value,'F');
 key(54,1);assert.ok(snap().title.endsWith('/ CHAIN'));e.ep_event(3,15,100,0);e.ep_event(3,15,0,0);assert.equal(snap().pads[15].label,'ROW 16');assert.equal(snap().controls[3].value,'16');
 key(54,1);assert.ok(snap().title.endsWith('/ SEQ'));assert.equal(e.ep_save()>0,true);
 console.log('GlitchDrums: 16 step toggles, sequence-family navigation and pad ownership passed');
}
// Letter keys and Fn-number aliases must pulse the same FM-1 screen buttons.
for(const fn of [false,true]){
 const bytes=fs.readFileSync('Firmware/Modules/glitchdrums.epwasm');const e=(await WebAssembly.instantiate(bytes,{})).instance.exports;e._initialize?.();e.ep_init(48000);
 const snap=()=>{e.ep_tick(0);return decodeFeedback(new Uint8Array(e.memory.buffer,e.ep_feedback(),2144).slice().buffer);};
 const key=(k,mods=0)=>{e.ep_event(1,k,1,mods);e.ep_event(1,k,0,mods);};
 const screen=slot=>key(fn?49+slot:'cvbnm'.charCodeAt(slot),fn?1:0);
 const title=()=>snap().title.replace('GLITCHDRUMS / ','');
 screen(3);screen(0);assert.equal(title(),'HOME LEVELS');screen(0);assert.equal(title(),'HOME TRACK');screen(0);assert.equal(title(),'HOME SENDS');screen(0);assert.equal(title(),'HOME LEVELS');
 screen(1);assert.equal(title(),'GLOBAL');screen(1);assert.equal(title(),'GLOBAL SYSTEM');screen(1);assert.equal(title(),'GLOBAL MIDI');assert.equal(snap().controls[3].label,'LEARN');assert.equal(snap().controls[4].label,'MAP');screen(1);assert.equal(title(),'GLOBAL');
 screen(1);screen(2);screen(1);assert.equal(title(),'GLOBAL SYSTEM'); // Remember subpage across visits.
 screen(3);assert.equal(title(),'LFO 1');screen(3);assert.equal(title(),'LFO 2');screen(3);assert.equal(title(),'LFO ORBITS');assert.equal(snap().controls[3].enabled,false);screen(3);assert.equal(title(),'LFO 1');
 screen(2);const initial=title();assert.ok(['VOICE SCOPE','VOICE ROWS'].includes(initial));screen(2);assert.notEqual(title(),initial);screen(2);assert.equal(title(),initial);
 screen(4);assert.equal(title(),'PUNCH');screen(4);assert.equal(title(),'FX 1');screen(4);assert.equal(title(),'FX 2');screen(4);assert.equal(title(),'FX 3');screen(4);assert.equal(title(),'PUNCH');
 screen(2);assert.equal(title(),'FX EDIT');screen(2);assert.equal(title(),'PUNCH');
 key(49+6,1);assert.equal(title(),'FX EDIT');key(49+6,1);assert.equal(title(),'PUNCH');
 console.log(`GlitchDrums: ${fn?'Fn aliases':'letter shortcuts'} match Home/Global/Voice/LFO/FX cycles and remembered pages`);
}
