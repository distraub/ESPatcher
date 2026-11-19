// Generate hardware v7 SD presets and app/web state from the same patch definitions.
import fs from 'node:fs';import path from 'node:path';import assert from 'node:assert/strict';
const root=path.resolve(import.meta.dirname,'..');process.chdir(root);
const dir='Presets/AMSynth/Sector-Afterhours',bank=JSON.parse(fs.readFileSync(`${dir}/bank.json`));
const module=fs.readFileSync('Firmware/Modules/00-amsynth.epwasm');
const crc=b=>{let c=0xffffffff;for(const x of b){c^=x;for(let j=0;j<8;j++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (c^0xffffffff)>>>0;};
fs.mkdirSync(`${dir}/SD/ESPatcher/Presets/AMSynth`,{recursive:true});fs.mkdirSync(`${dir}/App-Web`,{recursive:true});
const report=[];
for(const [i,patch] of bank.entries()){
 const e=(await WebAssembly.instantiate(module,{})).instance.exports;e._initialize?.();e.ep_init(48000);
 const size=e.ep_save();assert.equal(size,332);const state=Buffer.from(new Uint8Array(e.memory.buffer,e.ep_state_buffer(),size));
 for(const [address,value] of Object.entries(patch.parameters))state.writeFloatLE(value,4+Number(address)*4);
 state.writeFloatLE(0,4+8*4);const off=172;state.writeInt32LE(patch.octave,off+4);state.writeInt32LE(patch.engine,off+8);state.writeInt32LE(-1,off+24);
 new Uint8Array(e.memory.buffer,e.ep_state_buffer(),size).set(state);assert.equal(e.ep_load(size),1,patch.name);
 // Let the module canonicalize its state before serializing portable output.
 e.ep_save();const canonical=Buffer.from(new Uint8Array(e.memory.buffer,e.ep_state_buffer(),size));
 fs.writeFileSync(`${dir}/App-Web/${patch.name}.epstate`,JSON.stringify({format:'ep-state-2',module:[...module],state:[...canonical]}));
 const sd=Buffer.alloc(208);sd.write('ES1AMPR7');sd.writeUInt32LE(7,8);canonical.copy(sd,12,4,172);
 [patch.engine,patch.octave,0,0,0,36].forEach((v,j)=>sd.writeUInt32LE(v,180+j*4));sd.writeUInt32LE(crc(sd.subarray(0,204)),204);
 fs.writeFileSync(`${dir}/SD/ESPatcher/Presets/AMSynth/slot-${String(i+1).padStart(2,'0')}.es1p`,sd);
 const label=Buffer.alloc(37);label.writeUInt32LE(sd.readUInt32LE(204));label.write(patch.name.slice(3),4,'ascii');
 fs.writeFileSync(`${dir}/SD/ESPatcher/Presets/AMSynth/slot-${String(i+1).padStart(2,'0')}.name`,label);
 // Render offline at a real host rate; include attack, release and delay tails.
 if(patch.arp)e.ep_event(4,0xfa,0,0);
 let peak=0,sum=0,count=0,energy=0;
 for(let b=0;b<2250;b++){
  if(b===0)for(const note of patch.notes.slice(0,patch.name.includes('Glass')?3:patch.arp?3:1))e.ep_event(4,0x90,note,90);
  if(b===1125)for(const note of patch.notes)e.ep_event(4,0x80,note,0);
  const ptr=e.ep_render(128),samples=new Float32Array(e.memory.buffer,ptr,256);
  for(const v of samples){assert.ok(Number.isFinite(v)&&Math.abs(v)<=.901,patch.name);peak=Math.max(peak,Math.abs(v));sum+=v*v;count++;if(b<1125)energy+=v*v;}
 }
 assert.ok(energy>1e-4,`${patch.name} silent`);e.ep_event(5,0,0,0);
 for(let b=0;b<8;b++){const p=e.ep_render(128);assert.ok(new Float32Array(e.memory.buffer,p,256).every(v=>v===0));}
 report.push({name:patch.name,engine:patch.engine?'FM':'Analog',peak,rms:Math.sqrt(sum/count),finite:true,panicSilence:true});
}
fs.writeFileSync(`${dir}/validation.json`,JSON.stringify({hostSampleRate:48000,secondsPerPatch:6,hardwareCodecVerification:'Run Tools/check_amsynth_bank.sh',patches:report},null,2)+'\n');
console.log(JSON.stringify(report,null,2));
