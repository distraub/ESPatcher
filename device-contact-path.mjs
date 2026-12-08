// Shared pointer ownership and segment traversal for playable pad/key surfaces.
export function crossedRegions(start,end,regions){
 const dx=end.x-start.x,dy=end.y-start.y,contains=r=>end.x>=r.x&&end.x<r.x+r.width&&end.y>=r.y&&end.y<r.y+r.height;
 if(!dx&&!dy)return [regions.find(contains)?.id??null];
 const hits=[];
 for(const r of regions){let enter=0,leave=1,valid=true;
  for(const [origin,delta,low,high]of [[start.x,dx,r.x,r.x+r.width],[start.y,dy,r.y,r.y+r.height]]){
   if(!delta){if(origin<low||origin>=high){valid=false;break;}}
   else{const a=(low-origin)/delta,b=(high-origin)/delta;enter=Math.max(enter,Math.min(a,b));leave=Math.min(leave,Math.max(a,b));if(leave<=enter){valid=false;break;}}
  }
  if(valid&&leave>enter)hits.push({id:r.id,enter,leave});
 }
 hits.sort((a,b)=>a.enter-b.enter);const result=[];let previous=0;
 for(const h of hits){if(h.enter>previous)result.push(null);result.push(h.id);previous=h.leave;}
 const destination=regions.find(contains)?.id??null;if(!result.length||result.at(-1)!==destination)result.push(destination);return result;
}
export class SlidingContacts {
 constructor(contact){this.contact=contact;this.routes=new Map();this.owners=new Map();}
 move(pointer,target){const old=this.routes.get(pointer)??null;if(old===target)return;
  if(old!==null){const owners=this.owners.get(old);owners.delete(pointer);if(!owners.size){this.owners.delete(old);this.contact(old,false);}}
  this.routes.delete(pointer);
  if(target!==null){let owners=this.owners.get(target);if(!owners){owners=new Set();this.owners.set(target,owners);}const first=!owners.size;owners.add(pointer);this.routes.set(pointer,target);if(first)this.contact(target,true);}
 }
 cancel(){for(const id of [...this.routes.keys()])this.move(id,null);}
}
