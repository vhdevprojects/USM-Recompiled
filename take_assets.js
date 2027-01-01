// node take_assets.js MOD : copies the finished pictures, figures, films and poses out of the unpacked mod download into Remastered/assets. What the build makes itself stays out.
'use strict';
const fs = require('fs'), P = require('path'), M = P.resolve(process.argv[2] || ''), Z = P.join(__dirname, 'Remastered', 'assets');
if (!process.argv[2] || !fs.existsSync(P.join(M, 'mod.json')) || !fs.existsSync(P.join(M, 'suits/_base'))) { console.error('STOPPED: node take_assets.js "C:/.../remastered" (the unpacked folder with mod.json in it)'); process.exit(1); }
const OUT = /^(docs|tools|built|world\/spv)(\/|$)|^[^\/]+\.(json|dll|so|ini|txt)$/; let n = 0, size = 0;
const walk = r => { for (const e of fs.readdirSync(P.join(M, r), { withFileTypes: true })) { const q = r ? r + '/' + e.name : e.name; if (OUT.test(q)) continue; if (e.isDirectory()) walk(q); else { const z = P.join(Z, q); fs.mkdirSync(P.dirname(z), { recursive: true }); fs.copyFileSync(P.join(M, q), z); n++; size += fs.statSync(z).size; } } };
walk(''); console.log(n + ' files, ' + (size / 1e9).toFixed(1) + ' GB in Remastered/assets');
