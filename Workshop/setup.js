// node setup.js GAME MOD : GAME = folder of your original game (USM.exe, data), MOD = the unpacked folder "remastered".
// Makes the folder test-game beside this file: links to the two folders, and a copy of USM.exe. The tools only read there.
'use strict';
const fs = require('fs'), P = require('path'), [game, mod] = process.argv.slice(2).map(p => P.resolve(p)), T = P.join(__dirname, 'test-game');
const need = (p, what) => { if (!fs.existsSync(p)) { console.error('STOPPED: ' + what + ' not found: ' + p); process.exit(1); } };
if (!game || !mod) { console.log('node setup.js "C:/Games/Ultimate Spider-Man" "C:/Downloads/remastered"'); process.exit(1); }
need(P.join(game, 'USM.exe'), 'the game'); need(P.join(game, 'data/packs/pc'), 'the data of the game'); need(P.join(mod, 'mod.json'), 'the mod'); need(P.join(mod, 'suits/_base'), 'the costumes of the mod');
fs.mkdirSync(T, { recursive: true });
for (const [name, to] of [['data', P.join(game, 'data')], ['mods', mod]]) { const l = P.join(T, name); if (!fs.existsSync(l)) fs.symlinkSync(to, l, 'junction'); }
fs.copyFileSync(P.join(game, 'USM.exe'), P.join(T, 'USM.exe'));
for (const d of ['work/suits/pose/d', 'work/suits/basemodels', 'work/suits/cardpictures', 'work/suits/mods/suits/_base', 'work/people/pose/d', 'work/ultra/characters/pose/d', 'work/ultra/characters/data/exp', 'work/ultra/characters/data/suits', 'work/ultra/characters/out', 'work/ultra/characters/game', 'work/ultra/figures/data', 'work/ultra/figures/out', 'work/ultra/figures/baked', 'work/ultra/people/data', 'work/ultra/people/out', 'work/ultra/people/pose/d', 'work/ultra/cars/baked', 'work/ultra/cars/out', 'work/ultra/cars/parts', 'work/textures/eyes', 'work/ultra/figures/build', 'work/ultra/cars/special', 'work/ultra/cars/drive', 'work/ultra/menuposes/fig/data', 'work/ultra/menuposes/out', 'work/ultra/menuposes/poses', 'work/suits3/mask/mods/suits/_base', 'tools']) fs.mkdirSync(P.join(__dirname, d), { recursive: true });
// small finished files of the mod that single tools build on
for (const n of ['sizes.json', 'attach.txt', 'unmasked.txt', 'flames.txt', 'carnage_bones.txt']) if (fs.existsSync(P.join(mod, 'characters', n))) fs.copyFileSync(P.join(mod, 'characters', n), P.join(__dirname, 'work/ultra/characters/game', n));
for (const n of ['unmasked.mesh', 'unmasked_original.mesh', 'face.dds', 'preview_face_spider.dds']) if (fs.existsSync(P.join(mod, 'suits/_base', n))) fs.copyFileSync(P.join(mod, 'suits/_base', n), P.join(__dirname, 'work/suits3/mask/mods/suits/_base', n));
for (const [f, what] of [['tools/texconv/texconv.exe', 'texconv'], ['tools/realesrgan/bin/realesrgan-ncnn-vulkan.exe', 'Real-ESRGAN, only for enlarging']]) console.log((fs.existsSync(P.join(__dirname, f)) ? 'ok       ' : 'MISSING  ') + f + ' (' + what + ')');
console.log('test-game is ready');
