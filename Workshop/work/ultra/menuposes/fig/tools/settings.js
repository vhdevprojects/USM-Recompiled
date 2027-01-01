'use strict';
// settings of one costume: suits/<figure>/<id>.js over these defaults. See HOWTO.md
const fs=require('fs'),P=require('path').resolve(__dirname,'../suits')+'/';
const DEF={material:'cloth',part:'cloth',partTone:{on:true,value:1,saturation:1},tone:true,belt:'straight',web:{kind:'slight',loose:1.35},sign:{raise:1},sheen:0,lens:{scale:[.84,.76],move:[.004,-.002],inset:.004,frameTop:.004,rim:.0010,depth:.0008,curve:.3,kind:'curved',glow:0,shutter:0}};
const merge=(a,b)=>{const o={...a};for(const k in b||{})o[k]=b[k]&&typeof b[k]==='object'&&!Array.isArray(b[k])&&a[k]&&typeof a[k]==='object'?merge(a[k],b[k]):b[k];return o};
function get(fig,id){const f=P+fig+'/'+(id||'standard')+'.js';const d=fig==='spider'?DEF:merge(DEF,{material:'symbiote'});return fs.existsSync(f)?merge(d,require(f)):d}
module.exports={get,DEF};
