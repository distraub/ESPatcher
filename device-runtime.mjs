export const deviceProfiles=Object.freeze({"cardputer-adv":Object.freeze({width:240,height:135,name:"Cardputer ADV"}),"sector-es1":Object.freeze({width:320,height:240,name:"Sector ES-1"})});
// ABI 2 container validation, shared by browser and Node regression fixtures.
export function inspectDevice(bytes) {
 const u=new Uint8Array(bytes),view=new DataView(u.buffer,u.byteOffset,u.byteLength);let p=8,descriptor,memoryPages,memories=0;
 if(u.length<8||u.length>4194304||[0,97,115,109,1,0,0,0].some((n,i)=>u[i]!==n))throw Error('Expected an ABI 2 .epwasm module');
 function leb(end){let n=0;for(let i=0;i<5;i++){if(p>=end)throw Error('Truncated WASM');let b=u[p++];if(i===4&&(b&240))throw Error('Invalid WASM integer');n+=(b&127)*2**(i*7);if(!(b&128))return n;}throw Error('Invalid WASM integer');}
 function text(offset,n){const b=u.subarray(offset,offset+n),end=b.indexOf(0);if(end<1||b.subarray(0,end).some(x=>x<32||x>126))throw Error('Invalid device descriptor text');return new TextDecoder().decode(b.subarray(0,end));}
 while(p<u.length){let section=u[p++],n=leb(u.length),end=p+n;if(end>u.length)throw Error('Truncated WASM section');
  if(section===0){const size=leb(end);if(size>end-p)throw Error('Invalid section name');if(size===3&&u[p]===101&&u[p+1]===112&&u[p+2]===100){p+=3;if(descriptor||end-p!==152)throw Error('Invalid device descriptor');descriptor={abi:view.getUint32(p,true),memory:view.getUint32(p+4,true),id:text(p+8,48),name:text(p+56,64),version:text(p+120,16),target:text(p+136,16)};}}
  if(section===2&&leb(end)!==0)throw Error('Device imports are not allowed');
  if(section===8)throw Error('Device start functions are not allowed');
  if(section===5){if(++memories!==1||leb(end)!==1||leb(end)!==1)throw Error('Expected fixed device memory');memoryPages=leb(end);if(leb(end)!==memoryPages||p!==end)throw Error('Expected fixed device memory');}
  if([1,3,6,7,9,11].includes(section)&&leb(end)>2048)throw Error('WASM section exceeds device limits');
  if(section===4){let count=leb(end);if(count>1)throw Error('Too many device tables');if(count){if(u[p++]!==0x70)throw Error('Unsupported table');let flags=leb(end),initial=leb(end),max=flags===1?leb(end):initial;if(flags>1||initial>256||max>256)throw Error('Device table too large');}}
  p=end;
 }
 if(!descriptor||memories!==1||descriptor.abi!==2||!Object.hasOwn(deviceProfiles,descriptor.target)||descriptor.memory<131072||descriptor.memory>4194304||memoryPages<2||memoryPages>64||descriptor.memory!==memoryPages*65536||!/^[a-z0-9_-]+$/.test(descriptor.id))throw Error('Unsupported device ABI, target, identity or memory');
 const profile=deviceProfiles[descriptor.target];return {...descriptor,width:profile.width,height:profile.height,profileName:profile.name};
}
export const feedbackBytes=2144;
export function decodeFeedback(buffer) {
 const u=new Uint8Array(buffer),v=new DataView(buffer);if(u.length!==feedbackBytes)throw Error('Invalid device feedback');
 const text=(p,n)=>new TextDecoder('ascii').decode(u.subarray(p,p+n).subarray(0,Math.max(0,u.subarray(p,p+n).indexOf(0))));
 return {controls:Array.from({length:8},(_,i)=>({label:text(i*48,16),value:text(i*48+16,24),position:v.getFloat32(i*48+40,true),enabled:!!v.getUint32(i*48+44,true)})),pads:Array.from({length:16},(_,i)=>({label:text(384+i*12,8),color:v.getUint32(392+i*12,true)})),hints:Array.from({length:128},(_,i)=>text(576+i*12,12)),title:text(2112,32)};
}
