import fs from 'node:fs';import assert from 'node:assert/strict';
import {decodeDrawing,paintDrawing,validateDrawing} from '../device-drawing.mjs';
for(const name of ['00-amsynth','amsynth-fm','amsynth-cardputer']){
 const e=(await WebAssembly.instantiate(fs.readFileSync(`Firmware/Modules/${name}.epwasm`),{})).instance.exports;e._initialize?.();e.ep_init(48000);
 const key=k=>{e.ep_event(1,k,1,0);e.ep_event(1,k,0,0);};
 for(const [index,k] of [...'cvbnmlr'].entries()){
  key(k.charCodeAt(0));e.ep_tick(index*33);
  const data=new Uint8Array(e.memory.buffer,e.ep_draw_list(),e.ep_draw_list_size()).slice().buffer;
  const width=e.ep_frame_width(),height=e.ep_frame_height();validateDrawing(data,width,height);const commands=decodeDrawing(data,width,height);
  assert.ok(commands.length>5);assert.ok(commands.some(c=>c.op===4&&c.text.includes('/')));
  for(const mutate of [v=>v.setUint32(0,0,true),v=>v.setUint32(12,1025,true),v=>v.setUint32(16,99,true),v=>v.setFloat32(24,NaN,true),v=>v.setUint32(44,160,true)]){
   const bad=data.slice(0);mutate(new DataView(bad));assert.throws(()=>decodeDrawing(bad,width,height));assert.throws(()=>validateDrawing(bad,width,height));
  }
  assert.throws(()=>decodeDrawing(data.slice(0,-1),width,height));
  const calls=[];const ctx=new Proxy({measureText:()=>({width:30})},{get:(o,k)=>o[k]??((...args)=>calls.push([k,...args]))});
  const canvas={width:0,height:0,style:{},getBoundingClientRect:()=>({width:640}),getContext:()=>ctx};
  paintDrawing(canvas,commands,width,height,2);assert.equal(canvas.width,1280);assert.equal(canvas.height,Math.round(1280*height/width));assert.equal(canvas.style.imageRendering,'auto');assert.ok(calls.some(c=>c[0]==='fillText'));
  if(index===0&&name==='00-amsynth'){fs.writeFileSync('/private/tmp/ep-vector-home.draw',new Uint8Array(data));}
 }
 if(e.ep_aux_draw_list){assert.ok(decodeDrawing(new Uint8Array(e.memory.buffer,e.ep_aux_draw_list(),e.ep_aux_draw_list_size()).slice().buffer,240,135).some(c=>c.op===4));}
 console.log(`${name}: all pages emit valid vector text/shapes; malformed streams rejected; 2x destination sizing passed`);
}
assert.equal(decodeDrawing(new ArrayBuffer(0),320,240),null);
