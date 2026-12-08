import {decodeDrawing} from '../device-drawing.mjs';
import fs from 'node:fs';import assert from 'node:assert/strict';import {inspectDevice} from '../device-runtime.mjs';
let Processor;globalThis.sampleRate=48000;globalThis.AudioWorkletProcessor=class{constructor(){this.port={messages:[],postMessage(m){this.messages.push(m);}};}};globalThis.registerProcessor=(name,type)=>{assert.equal(name,'espatcher-device');Processor=type;};await import('../device-worklet.js');
// AudioWorklet does not expose TextDecoder. The snapshot validator must not require it.
function makeProcessor(options){const decoder=globalThis.TextDecoder;globalThis.TextDecoder=undefined;try{return new Processor(options);}finally{globalThis.TextDecoder=decoder;}}
for(const {path} of JSON.parse(fs.readFileSync('Firmware/Modules/devices.json','utf8'))){
 const file=path.split('/').at(-1).replace('.epwasm','');
 const bytes=fs.readFileSync(`Firmware/Modules/${file}.epwasm`),d=inspectDevice(bytes),module=await WebAssembly.compile(bytes),p=makeProcessor({processorOptions:{module,target:d.target}});assert.equal(p.failed,false);const first=p.port.messages.find(m=>m.type==='snapshot');assert.equal(first.ui?.length??0,d.id.startsWith('amsynth')?8:0);assert.equal(first.width,d.width);assert.equal(first.height,d.height);assert.equal(first.pixels.byteLength,d.width*d.height*2);assert.ok(p.port.messages.some(m=>m.type==='ready'));if(d.id.startsWith('amsynth')){assert.ok(decodeDrawing(first.drawing,d.width,d.height));assert.equal(first.auxiliaryDrawing.byteLength>0,d.target==='sector-es1');}else assert.equal(first.drawing.byteLength,0);assert.equal(first.auxiliary.byteLength,typeof p.e.ep_aux_frame==='function'?64800:0);
 p.port.onmessage({data:{type:'input',event:3,a:0,b:100,c:0}});let energy=0;for(let i=0;i<30;i++){let l=new Float32Array(128),r=new Float32Array(128);assert.equal(p.process([],[[l,r]]),true);for(let value of l){assert.ok(Number.isFinite(value));energy+=value*value;}}assert.ok(energy>.0001);assert.equal(p.failed,false);
 if(d.id.startsWith('amsynth')){
  const key=(a,c=0)=>{for(const b of [1,0])p.port.onmessage({data:{type:'input',event:1,a,b,c}});};
  key(115,8);key(261);key(50);key(258);
  for(let i=0;i<20;i++)p.process([],[[new Float32Array(128),new Float32Array(128)]]);
  assert.equal(p.failed,false);const saved=p.port.messages.filter(m=>m.type==='snapshot').at(-1).state;assert.ok(saved.byteLength>332&&saved.byteLength<=16384);
  const restored=makeProcessor({processorOptions:{module,target:d.target,state:saved}});assert.equal(restored.failed,false);assert.ok(restored.port.messages.some(m=>m.type==='ready'));
 }
 const wrong=makeProcessor({processorOptions:{module,target:d.target==='sector-es1'?'cardputer-adv':'sector-es1'}});assert.equal(wrong.failed,true);assert.ok(wrong.port.messages.some(m=>m.type==='fault'&&m.message.includes('profile')));console.log(`${d.name}: actual worklet snapshots/audio and mismatched-profile rejection passed`);
}
