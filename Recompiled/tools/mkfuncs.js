// node mkfuncs.js FOLDER OUT.json : FOLDER/mod.json (made with the DLL with symbols) -> funcs.json for the package of the mod: what modimg.js needs
// in place of that DLL. Addresses are offsets from the start of the image, so the file does not depend on where the mod is put.
const fs=require('fs');const[,,D,O]=process.argv;const J=JSON.parse(fs.readFileSync(D+'/mod.json'));const r=l=>l.map(x=>[x[0]-J.base,x[1]]);
fs.writeFileSync(O,JSON.stringify({text:[J.text[0]-J.base,J.text[1]-J.text[0]],fn:r(J.fn),other:r(J.other),pseudo:J.pseudo}));console.log('functions',J.fn.length);
