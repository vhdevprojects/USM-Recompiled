'use strict'; // node faces.js x x tmp out : makes eyes and faces anew with the cleaner comic model
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const L = require('./lib'), W = require('./worker'), I = require('./img'), { classify } = require('./classify');
const tmp = process.argv[4], out = process.argv[5], M = 'realesr-animevideov3';
const man = JSON.parse(fs.readFileSync(path.join(L.ROOT, 'extracted/manifest.json'))).textures;
const bak = path.join(L.ROOT, 'mods-backup-faces');
fs.mkdirSync(bak, { recursive: true });
const mf = path.join(L.ROOT, 'models.json'), models = JSON.parse(fs.readFileSync(mf));
const isV = t => /^VENOM(_S)?_EYE_\d+$/i.test(t.name);
const isChar = t => t.alpha === "none" && t.packs.some(p => /^CH_VWR_/.test(p)) && !/^(I_|II_|U_I_|FX_|MENU)/i.test(t.name);
const isFace = t => isChar(t) || t.alpha === "none" && /EYE|HEAD|^MARY_JANE|^PETER_(HOODED_0|PARKER)|^S02PARKER|RHINOFACE/i.test(t.name)
    && !/HEADL|HEADSET|HEADACHE|DRAGON|I_PM|SURFACE/i.test(t.name);
const js = man.filter(t => (isV(t) || isFace(t)) && fs.existsSync(path.join(out, t.hash + '.dds')));
fs.rmSync(tmp, { recursive: true, force: true });
for (const d of ['in', 'up', 'tc']) fs.mkdirSync(path.join(tmp, d), { recursive: true });
const png = t => L.decodePNG(fs.readFileSync(path.join(L.ROOT, 'extracted/png', t.id + '.png')));
for (const t of js) {
    t.model = M;
    t.factor = classify(t, png(t)).factor;
    const b = path.join(bak, t.hash + '.dds');
    if (!fs.existsSync(b)) fs.copyFileSync(path.join(out, t.hash + '.dds'), b);
    if (isV(t)) {
        const p = I.pad(png(t), false, false);
        for (let i = 0; i < p.data.length; i += 4) if (!p.data[i + 3]) p.data[i] = p.data[i + 1] = p.data[i + 2] = 0;
        fs.writeFileSync(path.join(tmp, 'in', t.id + '.png'), L.encodePNG(p, 3, 1));
    } else W.prep(t);
}
execFileSync(path.join(L.TOOLS, 'realesrgan/bin/realesrgan-ncnn-vulkan.exe'),
    ['-i', tmp + '/in', '-o', tmp + '/up', '-n', M, '-s', '4', '-f', 'png', '-m', path.join(L.TOOLS, 'realesrgan/bin/models')], { stdio: 'ignore' });
for (const t of js) {
    let big;
    if (isV(t)) { // white shape on black: opacity from the brightness, so that the grey rim does not smear
        big = I.crop(L.decodePNG(fs.readFileSync(path.join(tmp, 'up', t.id + '.png'))), I.P * 4, I.P * 4, t.w * 4, t.h * 4);
        const d = big.data;
        for (let i = 0; i < d.length; i += 4) {
            const l = (d[i] + d[i + 1] + d[i + 2]) / 3, a = Math.max(0, Math.min(1, (l - 40) / 80));
            d[i] = d[i + 1] = d[i + 2] = l > 200 ? 255 : l < 8 ? 0 : l;
            d[i + 3] = Math.round(a * 255);
        }
        if (t.factor === 2) big = I.half(big);
    } else {
        big = W.build(t, path.join(tmp, 'up'));
        models[t.hash] = M;
    }
    W.dds(t, big);
}
fs.writeFileSync(mf, JSON.stringify(models));
fs.writeFileSync(path.join(L.ROOT, 'eyes/changed.txt'), js.map(t => t.hash).join('\n') + '\n');
fs.writeFileSync(path.join(L.ROOT, 'eyes/f2.txt'), js.map(t => path.join(out, t.hash + '.dds')).join('\r\n'));
fs.rmSync(tmp, { recursive: true, force: true });
console.log('made anew:', js.length);
