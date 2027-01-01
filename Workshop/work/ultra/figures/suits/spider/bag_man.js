// Bombastic Bag-Man (2018 game): darker satin blue, dark flanks, plain black belt, crumpled paper bag with thin pen eyes. Sources: refs/A.json
module.exports={tone:false,web:{kind:'flat'},sign:{raise:0},partScale:2,parts:require('./_bag_parts.js'),
paint:(T,old)=>{const{recol,as}=require('./_a.js')(T),vier=as({fill:['M1.4 43.0L-1.0 43.0L-3.4 38.8L-3.4 37.2L.5 37.2L.5 35.0L2.3 35.0L2.3 37.2L3.4 37.2L3.4 38.9L2.3 38.9L2.3 43.0Z'],cut:['M.5 38.9L.5 41.2L-1.0 38.9Z']});return c=>{recol(c,{'#3f78ea':'#264c92','#2b55b4':'#1d2433','#1d3a86':'#141a28','#8fb2f6':'#4f7cc6','#393d48':'#1b1c21','#8d95a5':'#666d7a','#aab2c0':'#1b1c21','#6c7484':'#8b919c','#3f7ae8':'#264c92'},()=>old.paint(c));
 // round seen from the front
 if(c.zone==='torso'&&c.z>0&&c.y>.30&&c.y<.47){const r=Math.hypot(c.ax,c.y-.390);if(c.ax<.075)c.fill('#264c92');c.shape(r-.0560,'#0b0c10');c.shape(r-.0500,'#e4e7ecs');c.shape(vier(-Math.sign(c.cu)*c.ax,c.y),'#264c92')}

 if((c.zone==='arm'&&c.ax>.52||c.zone==='leg'&&c.y<-.62)&&c.col[0]<60){const q=-.42*c.nx+.45*c.ny+.79*c.nz;if(q>.93)c.mix('#7f8590',.8)}}}};
