// node third_party.js WINDOWS LINUX : gets the programs of others that the builds need. WINDOWS, LINUX = the two unpacked launcher packages of the release.
// Downloads the rest from the official pages into "downloads" (about 150 MB), lays everything out below Recompiled/third_party and Remastered/third_party, and compares it with the checksums in third_party.json.
// A file that is in "downloads" already is not fetched again. Needs Windows 10 or 11 with Node.js 20 or newer. "node third_party.js check" only compares.
'use strict';
const fs = require('fs'), P = require('path'), cp = require('child_process'), C = require('crypto'), R = __dirname, D = P.join(R, 'downloads'), LIST = P.join(R, 'third_party.json');
const stop = m => { console.error('STOPPED: ' + m); process.exit(1); };
const FILES = { // the folder each one is unpacked to, the file, where from
  zig: ['zig-x86_64-windows-0.17.1.zip', 'https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip'],
  sdl: ['SDL3-devel-3.4.22-mingw.tar.gz', 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-mingw.tar.gz'],
  quickjs: ['quickjs-amalgam.zip', 'https://github.com/quickjs-ng/quickjs/releases/download/v0.19.0/quickjs-amalgam.zip'],
  vulkan: ['vulkan-sdk-1.4.370.0.zip', 'https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/vulkan-sdk-1.4.370.0.zip'],
  vulkan_bridge: ['vulkan-6802bb47.tar.gz', 'https://github.com/KhronosGroup/Vulkan-Headers/archive/6802bb4733b63ed5efd3adb308a6c885ef180ea1.tar.gz'],
  glslang: ['glslang-windows.zip', 'https://github.com/KhronosGroup/glslang/releases/download/main-tot/glslang-main-windows-x86_64-release.zip'],
  stb: ['stb_truetype.h', 'https://raw.githubusercontent.com/nothings/stb/master/stb_truetype.h'],
};
const walk = (d, f, r = '') => { for (const e of fs.readdirSync(d + (r && '/' + r), { withFileTypes: true })) { const q = r ? r + '/' + e.name : e.name; e.isDirectory() ? walk(d, f, q) : f(q); } };
const copy = (a, z) => { if (!fs.existsSync(a)) stop('not there: ' + a); fs.cpSync(a, P.join(R, z), { recursive: true }); };
const tree = d => { const l = []; walk(d, q => q === 'ORIGIN.txt' || l.push(C.createHash('sha256').update(fs.readFileSync(d + '/' + q)).digest('hex') + ' ' + q)); return [l.length, C.createHash('sha256').update(l.sort((a, b) => a.slice(65) < b.slice(65) ? -1 : 1).join('\n')).digest('hex')]; };
const folders = () => ['Recompiled', 'Remastered'].flatMap(p => { const t = P.join(R, p, 'third_party'); return fs.existsSync(t) ? fs.readdirSync(t, { withFileTypes: true }).filter(e => e.isDirectory()).map(e => p + '/third_party/' + e.name) : []; });
function check() { const want = JSON.parse(fs.readFileSync(LIST, 'utf8')); let bad = 0; for (const f in want) { if (!fs.existsSync(P.join(R, f))) { bad++; console.log('MISSING  ' + f); continue; } const [n, h] = tree(P.join(R, f)), ok = h === want[f][1]; if (!ok) bad++; console.log((ok ? 'ok       ' : 'OTHER    ') + f + (ok ? '' : ': ' + n + ' files here, ' + want[f][0] + ' in our build')); }
  console.log(bad ? bad + ' folders are not as in our build. OTHER can still work: the official page may have a newer file.' : 'everything as in our build'); process.exitCode = bad ? 1 : 0; }
async function main() {
  const a = process.argv.slice(2); if (a[0] === 'check') return check(); if (a[0] === 'write') { fs.writeFileSync(LIST, JSON.stringify(Object.fromEntries(folders().map(f => [f, tree(P.join(R, f))])), null, 1) + '\n'); return; }
  if (a.length < 2) stop('node third_party.js "C:/.../USM-Recompiled" "C:/.../USM-Recompiled for Linux"'); const [win, lin] = a.map(x => P.resolve(x));
  if (!fs.existsSync(win + '/usm-launcher.exe')) stop('no launcher for Windows in ' + win); if (!fs.existsSync(lin + '/lib/libSDL3.so.0')) stop('no launcher for Linux in ' + lin); fs.mkdirSync(D, { recursive: true });
  for (const k in FILES) { const [name, url] = FILES[k], f = P.join(D, name), x = P.join(D, k); if (!fs.existsSync(f)) { console.log('getting ' + url); const r = await fetch(url); if (!r.ok) stop(url + ': ' + r.status); fs.writeFileSync(f + '.part', Buffer.from(await r.arrayBuffer())); fs.renameSync(f + '.part', f); }
    if (name.endsWith('.h') || fs.existsSync(x)) continue; fs.mkdirSync(x + '.part', { recursive: true }); const t = cp.spawnSync(P.join(process.env.SystemRoot || 'C:/Windows', 'System32/tar.exe'), ['-xf', f, '-C', x + '.part'], { stdio: 'inherit' }); if (t.status !== 0) stop('could not unpack ' + name); fs.renameSync(x + '.part', x); }
  const A = 'Recompiled/third_party/', B = 'Remastered/third_party/', only = k => { const l = fs.readdirSync(P.join(D, k)); return P.join(D, k, l[0]); };
  for (const z of [A, B]) copy(only('zig'), z + 'zig'); copy(win + '/engine/zig', A + 'zig-package-windows'); copy(lin + '/engine/zig', A + 'zig-package-linux');
  copy(win + '/dxvk/d3d9.dll', A + 'dxvk/d3d9.dll'); copy(lin + '/lib/libdxvk_d3d9.so.0', A + 'dxvk/libdxvk_d3d9.so.0'); copy(win + '/usmfilm.dll', A + 'film/usmfilm.dll'); copy(lin + '/lib/libusmfilm.so', A + 'film/libusmfilm.so');
  copy(win + '/engine/src/include', A + 'engine-include'); copy(lin + '/engine/src/native', A + 'engine-native'); copy(lin + '/engine/src/native', B + 'dxvk-native'); copy(lin + '/fonts', A + 'fonts'); copy(win + '/licences', A + 'licences-windows'); copy(lin + '/licences', A + 'licences-linux');
  copy(P.join(D, 'quickjs'), A + 'quickjs'); copy(win + '/licences/QuickJS-ng.txt', A + 'quickjs/LICENSE'); copy(lin + '/lib/libSDL3.so.0', A + 'sdl3-linux/libSDL3.so.0'); copy(only('sdl') + '/x86_64-w64-mingw32', A + 'sdl3-windows/x86_64-w64-mingw32'); copy(win + '/licences/SDL.txt', A + 'sdl3-windows/LICENSE.txt');
  copy(P.join(D, 'stb_truetype.h'), A + 'stb/stb_truetype.h'); for (const z of [A, B]) copy(only('vulkan') + '/include', z + 'vulkan-headers/include'); copy(only('vulkan_bridge') + '/include', B + 'vulkan-bridge/include'); copy(P.join(D, 'glslang/bin/glslang.exe'), B + 'glslang/bin/glslang.exe'); check(); }
main().catch(e => stop(e.message));
