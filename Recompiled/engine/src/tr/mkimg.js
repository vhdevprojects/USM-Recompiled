// node mkimg.js FOLDER OUT (a file, or a folder: then the name is the one of mkmods.js) : FOLDER/mod.json + mod.img (of modimg.js) -> the image file the host loads.
// 16 words: "MOD1", base, size, entry, start of the code, size of the code, number of imports; then the places of the imports; then the image.
const fs=require('fs');let[,,D,O]=process.argv;const J=JSON.parse(fs.readFileSync(D+'/mod.json')),img=fs.readFileSync(D+'/mod.img');
if(fs.existsSync(O)&&fs.statSync(O).isDirectory())O+='/'+String(J.base>>>24).padStart(2,'0')+'_'+J.dll.replace(/\.dll$/,'')+'.img';
if(J.size>0x1000000)throw new Error('a mod has room for 16 MB');
const h=Buffer.alloc(64+4*J.imp.length);[0x31444F4D,J.base,J.size,J.entry,J.text[0],J.text[1]-J.text[0],J.imp.length].forEach((v,i)=>h.writeUInt32LE(v>>>0,4*i));J.imp.forEach((x,i)=>h.writeUInt32LE(x.iat>>>0,64+4*i));
if(img.length!==J.size)throw'size of the image';fs.writeFileSync(O,Buffer.concat([h,img]));console.log('image',O,h.length+img.length);
