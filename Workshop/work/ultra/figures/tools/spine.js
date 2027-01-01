'use strict';
// the bend between chest and belly of the Spider-Man figures: today the whole bend lies in 6 cm under the chest, so emblem and web are pressed into one fold there.
// Here it is spread over the belly (weights only, the shape at rest stays the same). Used by export.js for every reworked costume; the same weights belong into the game's new meshes.
const ss=x=>x<=0?0:x>=1?1:x*x*(3-2*x),B=[[.285,.24],[.22,.20],[.13,.16]];
// the knee: today thigh hands over to shin within 12 cm in uneven steps, which crumples in a deep crouch. Here one even run over KW metres around the joint (y -.50). KW=0 switches it off.
const KNEE=[[62,63],[58,59]],KW=process.env.KW?+process.env.KW:.16,KY=+process.env.KY||-.50,KZ=+process.env.KZ||0;
const knee=v=>{const y=v.p[1];if(!KW||y>-.30||y<-.72)return v;for(const[a,b]of KNEE){const m=new Map(v.w),s=(m.get(a)||0)+(m.get(b)||0);if(s<.6)continue;const t=ss((KY-y+KZ*(v.p[2]-.015))/KW+.5);m.set(a,s*(1-t));m.set(b,s*t);return{...v,w:[...m].filter(q=>q[1]>1e-3)}}return v};
// rigid back arms (section with arm:true) keep their weights, else the part beside the belly tears off
const rigid=g=>{const r=new Set();for(const t of g.T)if(g.secs[t[3]]&&g.secs[t[3]].arm)for(let k=0;k<3;k++)r.add(t[k]);return r};
module.exports=(g,R=rigid(g))=>({...g,V:g.V.map((v,i)=>{if(R.has(i))return v;const y=v.p[1];if(y<.05)return knee(v);if(y>.41)return v;let s=0;for(const[b,w]of v.w)if(b<4)s+=w;const e=ss((s-.6)/.3)*ss((y-.05)/.03)*ss((.41-y)/.02);if(e<=0)return v;const c=B.map(([m,w])=>ss((y-m)/w+.5)),n=[(1-c[0])*(1-c[1])*(1-c[2]),(1-c[0])*(1-c[1])*c[2],(1-c[0])*c[1],c[0]],o=new Map(v.w.map(([b,w])=>[b,b<4?w*(1-e):w]));n.forEach((x,b)=>o.set(b,(o.get(b)||0)+x*s*e));return{...v,w:[...o].filter(q=>q[1]>1e-3)}})});
