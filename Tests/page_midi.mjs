import fs from 'node:fs';import assert from 'node:assert/strict';
for(const file of ['00-amsynth','amsynth-fm','amsynth-cardputer']){
 const e=(await WebAssembly.instantiate(fs.readFileSync(`Firmware/Modules/${file}.epwasm`),{})).instance.exports;e._initialize?.();e.ep_init(48000);
 const key=(k,m=0)=>{if(typeof k==='string')k=k.charCodeAt(0);e.ep_event(1,k,1,m);e.ep_event(1,k,0,m);};
 const cc=(n,v,ch=0)=>e.ep_event(4,0xb0+ch,n,v),save=()=>{let n=e.ep_save();assert.equal(n,332);return Buffer.from(new Uint8Array(e.memory.buffer,e.ep_state_buffer(),n));};
 const p=a=>save().readFloatLE(4+a*4),setting=i=>save().readInt32LE(172+i*4);
 const load=b=>{new Uint8Array(e.memory.buffer,e.ep_state_buffer(),b.length).set(b);return e.ep_load(b.length);};
 const set=(a,v)=>{const b=save();b.writeFloatLE(v,4+a*4);assert.equal(load(b),1);};
 const toggle=()=>{key('v');for(let guard=0;setting(9)!==5;guard++){assert.ok(guard<6);key(257);}key(258);};
 key('1',8);cc(74,100);assert.equal(p(3),5000);cc(74,0);assert.equal(p(3),80);const fixed=save().subarray(268,332);
 toggle();assert.equal(setting(18),1);key('c');key('1',8);cc(74,100);assert.equal(p(3),80);assert.deepEqual(save().subarray(268,332),fixed);
 cc(74,127,1);assert.equal(p(3),80);cc(74,127);assert.equal(p(3),14400);key('b');cc(74,64);assert.equal(p(0),file==='amsynth-fm'?1:3);cc(74,127);assert.equal(p(0),file==='amsynth-fm'?2:6);
 key('r');key('5',8);cc(75,40);let before=save().subarray(4,172);cc(75,127);assert.deepEqual(save().subarray(4,172),before);key('b');cc(75,127);assert.equal(p(24),1);
 key('n');key('2',8);cc(77,1);set(16,0);cc(77,127);assert.equal(p(6),20);set(16,1);cc(77,0);assert.equal(p(17),0);
 key('l');key('8',8);cc(78,1);set(39,1);const wow=p(35);cc(78,127);assert.equal(p(35),wow);
 key('v');key('7',8);cc(79,20);cc(79,127);assert.equal(setting(4),8);
 const snapshot=save();assert.equal(load(snapshot),1);key('b');cc(74,0);assert.equal(p(0),0);assert.deepEqual(save().subarray(268,332),fixed);
 toggle();assert.equal(setting(18),0);key('b');cc(74,0);assert.equal(p(3),80);assert.deepEqual(save().subarray(268,332),fixed);
 const corrupt=Buffer.from(snapshot);corrupt.writeInt32LE(2,172+18*4);assert.equal(load(corrupt),0);corrupt.writeInt32LE(1,172+18*4);corrupt.writeUInt32LE(0xffff,172+19*4);assert.equal(load(corrupt),0);
 // Older state versions ignore optional reserved settings and start with no page map.
 const old=Buffer.alloc(4+41*4+160);old.writeUInt32LE(0x414d0008);snapshot.copy(old,4,4,168);snapshot.copy(old,168,172,332);assert.equal(load(old),1);assert.equal(setting(18),0);for(let i=19;i<23;i++)assert.equal(setting(i),0);
 // JP-1's bank-select-numbered knobs are explicit user mappings, not bank commands.
 for(const number of [0,32]){
  e.ep_init(48000);key('1',8);cc(number,41);assert.equal(p(3),5000);cc(number,0);assert.equal(p(3),80);
  let fixedSaved=save();assert.equal(load(fixedSaved),1);cc(number,127);assert.equal(p(3),14400);
  toggle();key('c');key('1',8);cc(number,41);assert.equal(p(3),14400);key('b');cc(number,64);assert.equal(p(0),file==='amsynth-fm'?1:3);
  let pageSaved=save();assert.equal(load(pageSaved),1);cc(number,0);assert.equal(p(0),0);cc(number,127,1);assert.equal(p(0),0);
  toggle();key('b');cc(number,0);assert.equal(p(3),80);
 }
 console.log(`${file}: page MIDI learn, no initial jump, exact channels, inactive/sync/scale routing, separate maps, persistence and legacy/corrupt state checks passed`);
}
