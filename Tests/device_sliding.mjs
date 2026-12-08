import assert from 'node:assert/strict';
import {crossedRegions,SlidingContacts} from '../device-contact-path.mjs';
const regions=Array.from({length:16},(_,id)=>({id,x:id%4*12,y:Math.floor(id/4)*12,width:10,height:10}));
assert.deepEqual(crossedRegions({x:5,y:5},{x:41,y:5},regions),[0,null,1,null,2,null,3]);
assert.deepEqual(crossedRegions({x:41,y:5},{x:5,y:5},regions),[3,null,2,null,1,null,0]);
assert.deepEqual(crossedRegions({x:5,y:5},{x:41,y:41},regions),[0,null,5,null,10,null,15]);
assert.deepEqual(crossedRegions({x:5,y:5},{x:-5,y:5},regions),[0,null]);
assert.deepEqual(crossedRegions({x:5,y:11},{x:41,y:11},regions),[null]);
for(let anchor=0;anchor<16;anchor++)for(let pad=0;pad<16;pad++){
 const held=new Set(),edges=[];const contacts=new SlidingContacts((id,down)=>{edges.push([id,down]);if(down){assert.ok(!held.has(id));held.add(id);}else assert.ok(held.delete(id));});
 contacts.move('anchor',anchor);
 for(let strike=0;strike<100;strike++){contacts.move('sliding',pad);contacts.move('sliding',null);assert.deepEqual([...held],[anchor]);}
 contacts.move('sliding',pad);contacts.cancel();contacts.cancel();assert.equal(held.size,0);assert.equal(contacts.routes.size,0);assert.equal(contacts.owners.size,0);
}
const events=[],touches=new SlidingContacts((id,down)=>events.push([id,down]));
touches.move(1,0);touches.move(2,1);touches.move(1,1);touches.move(2,0);touches.move(1,null);touches.move(2,null);
assert.deepEqual(events,[[0,true],[1,true],[0,false],[0,true],[1,false],[0,false]]);
console.log('PASS: browser fast sweeps, diagonal/reverse paths, gaps/exits, 25,600 anchored strikes, shared-pad ownership and cancellation');
