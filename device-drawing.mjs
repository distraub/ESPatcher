// Bounded, allocation-free per-command validation for the AudioWorklet snapshot.
export function validateDrawing(buffer,width,height){
 if(!buffer?.byteLength)return;
 const v=new DataView(buffer);if(v.byteLength<16||v.byteLength>32768)throw Error('Invalid vector display length');
 const n=v.getUint32(12,true);if(v.getUint32(0,true)!==0x31564445||v.getUint32(4,true)!==width||v.getUint32(8,true)!==height||n>1024)throw Error('Invalid vector display header');
 let at=16;
 for(let i=0;i<n;i++){
  if(at+32>v.byteLength)throw Error('Truncated vector command');
  const op=v.getUint32(at,true),color=v.getUint32(at+4,true),length=v.getUint32(at+28,true);
  if(op<1||op>4||color>65535||length>159||at+32+length>v.byteLength||(op!==4&&length))throw Error('Invalid vector command');
  for(let j=0;j<5;j++){const x=v.getFloat32(at+8+j*4,true);if(!Number.isFinite(x)||Math.abs(x)>4096||(op!==2&&j>=2&&x<0))throw Error('Invalid vector geometry');}
  at+=32;for(let j=0;j<length;j++){const x=v.getUint8(at+j);if(x<32||x>126)throw Error('Invalid vector text');}at+=length;
 }
 if(at!==v.byteLength)throw Error('Trailing vector bytes');
}
// Optional EDV1 display stream. No instrument semantics; legacy guests use RGB565.
export function decodeDrawing(buffer,width,height){
 if(!buffer?.byteLength)return null;
 const v=new DataView(buffer),u=new Uint8Array(buffer);if(v.byteLength<16||v.byteLength>32768)throw Error('Invalid vector display length');
 const n=v.getUint32(12,true);if(v.getUint32(0,true)!==0x31564445||v.getUint32(4,true)!==width||v.getUint32(8,true)!==height||n>1024)throw Error('Invalid vector display header');
 let at=16;const commands=[];
 for(let i=0;i<n;i++){
  if(at+32>u.length)throw Error('Truncated vector command');
  const op=v.getUint32(at,true),color=v.getUint32(at+4,true),values=Array.from({length:5},(_,j)=>v.getFloat32(at+8+j*4,true)),length=v.getUint32(at+28,true);at+=32;
  if(op<1||op>4||color>65535||length>159||at+length>u.length||(op!==4&&length)||values.some(x=>!Number.isFinite(x)||Math.abs(x)>4096)||(op!==2&&values.slice(2).some(x=>x<0)))throw Error('Invalid vector command');
  const text=u.subarray(at,at+length);if(text.some(x=>x<32||x>126))throw Error('Invalid vector text');
  commands.push({op,color,x:values[0],y:values[1],w:values[2],h:values[3],radius:values[4],text:String.fromCharCode(...text)});at+=length;
 }
 if(at!==u.length)throw Error('Trailing vector bytes');return commands;
}
export function paintDrawing(canvas,commands,width,height,ratio=globalThis.devicePixelRatio||1){
 const cssWidth=canvas.getBoundingClientRect().width||width;
 const scale=Math.max(1,Math.min(3,ratio)),w=Math.max(1,Math.round(cssWidth*scale)),h=Math.max(1,Math.round(w*height/width));
 if(canvas.width!==w)canvas.width=w;if(canvas.height!==h)canvas.height=h;
 canvas.style.imageRendering='auto';canvas.style.aspectRatio=`${width}/${height}`;
 const c=canvas.getContext('2d');c.setTransform(w/width,0,0,h/height,0,0);c.clearRect(0,0,width,height);
 for(const p of commands){
  c.fillStyle=c.strokeStyle=`rgb(${Math.round((p.color>>11)*255/31)} ${Math.round(((p.color>>5)&63)*255/63)} ${Math.round((p.color&31)*255/31)})`;
  if(p.op===1)c.fillRect(p.x,p.y,p.w,p.h);
  else if(p.op===2){c.beginPath();c.moveTo(p.x,p.y);c.lineTo(p.w,p.h);c.lineWidth=1;c.stroke();}
  else if(p.op===3){c.beginPath();c.roundRect(p.x,p.y,p.w,p.h,Math.min(p.radius,p.w/2,p.h/2));c.fill();}
  else if(p.text&&p.w>0&&p.h>0){c.font=`${p.h*.875}px system-ui, sans-serif`;c.textBaseline='top';const measured=c.measureText(p.text).width;if(measured){c.save();c.translate(p.x,p.y);c.scale(p.w/measured,1);c.fillText(p.text,0,0);c.restore();}}
 }
}
