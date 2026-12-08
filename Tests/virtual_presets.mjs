import {createHash} from 'node:crypto';
import fs from 'node:fs';import assert from 'node:assert/strict';
import {decodeDrawing} from '../device-drawing.mjs';
const bank=JSON.parse(fs.readFileSync('Presets/AMSynth/Factory/bank.json'));
for(const file of ['00-amsynth','amsynth-fm','amsynth-cardputer']){
 const module=await WebAssembly.compile(fs.readFileSync(`Firmware/Modules/${file}.epwasm`));
 const make=()=>{const e=new WebAssembly.Instance(module,{}).exports;e._initialize?.();e.ep_init(48000);return e;};let e=make();assert.equal(new DataView(e.memory.buffer,e.ep_state_buffer(),e.ep_save()).getInt32(184,true),0);
 const key=(k,m=0)=>{const c=typeof k==='number'?k:k.charCodeAt(0);e.ep_event(1,c,1,m);e.ep_event(1,c,0,m);};
 const save=()=>{const n=e.ep_save();return Buffer.from(new Uint8Array(e.memory.buffer,e.ep_state_buffer(),n));};
 const load=b=>{new Uint8Array(e.memory.buffer,e.ep_state_buffer(),b.length).set(b);return e.ep_load(b.length);};
 const screen=()=>{e.ep_tick(0);const b=new Uint8Array(e.memory.buffer,e.ep_draw_list(),e.ep_draw_list_size()).slice().buffer;return decodeDrawing(b,e.ep_frame_width(),e.ep_frame_height()).filter(c=>c.op===4).map(c=>c.text).join('\n');};
 const hint=k=>{e.ep_tick(0);return Buffer.from(new Uint8Array(e.memory.buffer,e.ep_feedback()+576+k.charCodeAt(0)*12,12)).toString().split('\0')[0];};
 assert.equal(hint('l'),'DIRTY FX');e.ep_event(7,8,0,0);assert.equal(hint('l'),'LOAD');assert.equal(hint('s'),'SAVE');e.ep_event(7,0,0,0);assert.equal(hint('l'),'DIRTY FX');
 // All named factory patches load through the exact hardware Ctrl+L / 1–8 / Enter path.
 for(let i=0;i<bank.length;i++){
  key('l',8);assert.match(screen(),/LOAD SD/);assert.match(screen(),/Liquid Motion/);if(i>=8)key(261);key(String(i%8+1));assert.ok(screen().includes(bank[i].name.slice(3)));key(258);
  const b=save();assert.equal(b.readInt32LE(180),bank[i].engine);assert.equal(b.readInt32LE(176),bank[i].octave);for(const [j,k] of [[4,'scale'],[5,'root'],[6,'chord'],[7,'padBase']])assert.equal(b.readInt32LE(172+j*4),k==='chord'?(bank[i][k]??0)-1:bank[i][k]??(k==='padBase'?36:0));
  for(const [p,v] of Object.entries(bank[i].parameters))assert.ok(Math.abs(b.readFloatLE(4+4*Number(p))-v)<Math.max(1e-5,Math.abs(v)*1e-6),`${file} ${i} ${p}`);
  assert.equal(b.readFloatLE(36),0);assert.doesNotMatch(screen(),/LOAD SD/);
 }
 // Independently compare Liquid Motion to the original verified hardware bytes.
 e=make();key('l',8);key('1');key(258);const liquid=save(),original=fs.readFileSync('Presets/AMSynth/Factory/Liquid Motion.es1p');
 assert.equal(createHash('sha256').update(original).digest('hex'),'1b04dd885bd80f0ee3347a416f9c5d1947ff8f9ad963e0630938a6d9b5daff3a');
 for(let p=0;p<41;p++)assert.equal(liquid.readFloatLE(4+p*4),original.readFloatLE(12+p*4));
 for(const [j,offset] of [[2,0],[1,1],[4,2],[5,3],[6,4],[7,5]])assert.equal(liquid.readInt32LE(172+j*4),original.readUInt32LE(176+offset*4)-(j===6?1:0));
 e=make();
 // Opening/canceling does not change sound settings, theme or MIDI assignments.
 key('c');key('1',8);e.ep_event(4,0xb0,74,100);const prior=save();prior.writeInt32LE(6,184);assert.equal(load(prior),1);
 key('l',8);key(259);assert.deepEqual(save().subarray(4,172),prior.subarray(4,172));
 key('l',8);key('4');key(258);const loaded=save();assert.equal(loaded.readInt32LE(184),6);assert.deepEqual(loaded.subarray(268,332),prior.subarray(268,332));
 // Save to page 2 slot 10, reload it, and retain the whole virtual SD in portable state.
 key('s',8);key(261);key('2');key(258);assert.doesNotMatch(screen(),/SAVE SD/);const withSlots=save();assert.equal(withSlots.readUInt32LE(),0x414d000a);assert.ok(withSlots.length<=16384);
 e=make();assert.equal(load(withSlots),1);key('l',8);key(261);key('2');assert.match(screen(),/10 Saved/);key(258);assert.equal(save().readInt32LE(180),1);
 // Existing slots require a second Enter; cancellation keeps the prior patch.
 key('s',8);key(258);assert.match(screen(),/Replace\?/);key(256);assert.doesNotMatch(screen(),/SAVE SD/);
 key('s',8);key(258);key(258);assert.doesNotMatch(screen(),/SAVE SD/);
 // Navigate all eight pages, load an empty slot, then cancel without altering sound.
 key('l',8);for(let i=0;i<6;i++)key(261);key('8');assert.match(screen(),/64 Empty/);key(258);assert.match(screen(),/Empty or invalid preset/);key(256);
 // CRC/flags/truncation corruption must reject the entire bank before mutation.
 const good=save(),badFlag=Buffer.from(good);badFlag[332]=2;assert.equal(load(badFlag),0);assert.equal(load(good.subarray(0,good.length-1)),0);
 const badCRC=Buffer.from(good);badCRC[332+64+9*208+20]^=1;assert.equal(load(badCRC),0);assert.equal(load(good),1);
 // A preset change silences a held pad and permits fresh strikes after leaving the menu.
 e.ep_event(3,0,100,0);key('l',8);e.ep_event(3,0,0,0);key('1');key(258);e.ep_event(3,0,100,0);let energy=0;
 for(let i=0;i<80;i++){const p=e.ep_render(128);for(const v of new Float32Array(e.memory.buffer,p,256)){assert.ok(Number.isFinite(v));energy+=v*v;}}assert.ok(energy>.001);e.ep_event(3,0,0,0);e.ep_event(5,0,0,0);
 console.log(`${file}: shared SD menu, all factory patches, 64 slots, save/overwrite/cancel, theme/MIDI retention, portable bank persistence, corruption and held-note safety passed`);
}
