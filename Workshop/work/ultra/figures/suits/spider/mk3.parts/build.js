'use strict';
// Spider Armor MK III (The Amazing Spider-Man #682, 2012): big domed shoulder plates with red border and rivets, flared gauntlets, ear pods.
// Reference: refs/pics/B/mk3_comic.jpg (cover of #682). The back is not shown: the plates close evenly.
const S=require('../_solid.js'),{add,sub,norm,cross}=S,g=S.P.garment('spider');
for(const s of[-1,1]){const J=[s*.177,.402,-.015],d=norm([s*.42,1,0]),t=norm([s,-.42,0]),w=S.skinW(g,add(J,d,.10),.03),N=36,dir=(r,k)=>{const p=k/N*2*Math.PI;return norm(add(add(d.map(x=>x*Math.cos(r)),t,Math.sin(r)*Math.cos(p)),[0,0,1],Math.sin(r)*Math.sin(p)))};
 // ring: [angle from the middle, radius, texture v]
 const ring=([r,R,v])=>[...Array(N)].map((_,k)=>{const c=Math.cos(k/N*2*Math.PI),e=r*(c<0?1-.10*c*c:1+.06*c);return{p:add(J,dir(e,k),R),uv:[.25,v]}});
 S.solid(g,{name:'shoulder',layer:'plate',w,crease:32,polys:S.loft([[.02,.1335,.02],[.22,.1330,.10],[.42,.1315,.20],[.60,.1295,.28],[.74,.1275,.36],[.80,.1262,.42],[.815,.1225,.47],[.83,.1255,.52],[.86,.1290,.58],[.98,.1295,.66],[1.10,.1305,.74],[1.13,.1290,.82],[1.12,.1210,.90],[.6,.1190,.98]].map(ring))});
 for(const k of[3,9,15,21,27,33]){const q=dir(.985,k),z=q,x=norm(cross([0,1,.01],z)),y=cross(z,x),c=add(J,q,.1300);S.solid(g,{name:'rivet',layer:'rivet',w,crease:30,polys:S.loft([[-.003,.0068],[.0030,.0062],[.0046,.0036]].map(([h,r])=>[...Array(8)].map((_,i)=>{const a=i/8*2*Math.PI;return add(add(add(c,z,h),x,Math.cos(a)*r),y,Math.sin(a)*r)})))})}
 // flared upper end of the gauntlet
 const M=28,ax=x=>[s*x,.445-(x-.18)*.118,-.012-(x-.18)*.04],R0=x=>{const c=ax(x);return k=>{const p=k/M*2*Math.PI,q=[0,Math.cos(p),Math.sin(p)];return g.ray(c,q,v=>v.p[0]*s>.30&&v.p[0]*s<.68)}},wf=S.skinW(g,ax(.53),.05);
 S.solid(g,{name:'cuff',layer:'cuff',w:wf,crease:32,polys:S.loft([[.548,.002,.1],[.545,.0085,.25],[.500,.0150,.45],[.462,.0245,.62],[.455,.0240,.75],[.458,.0180,.85],[.500,.0060,.97]].map(([x,o,v])=>{const c=ax(x),h=R0(x);return[...Array(M)].map((_,k)=>{const p=k/M*2*Math.PI,out=.5+.5*Math.cos(p);return{p:add([c[0]-s*.026*out*Math.max(0,(.50-x)/.045),c[1],c[2]],[0,Math.cos(p),Math.sin(p)],h(k)+o),uv:[.25,v]}})}))})}
S.ear(g,'pod',[0,.618,.040],.002,[[-.008,.0265,.1],[.0060,.0265,.3],[.0085,.0240,.45],[.0085,.0165,.55],[.0055,.0155,.65],[.0055,.0100,.75],[.0090,.0085,.9]]);
g.scaleOf={plate:1,rivet:.6,cuff:1,pod:1};
S.write(g,__dirname,c=>{const v=S.place(g,c)[1];if(c.layer==='rivet')return[204,212,222,190];if(c.layer==='pod')return v>.58&&v<.72?[74,82,96,190]:[158,168,184,190];if(c.layer==='cuff')return v>.56&&v<.80?[222,60,64,190]:v>=.80?[92,18,24,190]:[196,36,44,190];return v<.44?[112,122,138,190]:v<.50?[40,14,18,120]:v<.80?[200,36,44,190]:[86,18,24,190]});
