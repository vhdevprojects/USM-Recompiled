// Formats of the game and the Remaster: DDS, packs, figures, atlas, .web, ZIP. Works in the browser and in node, no network, no dependencies.
(function (K) {
'use strict';
const hash = s => { let r = 0; for (let i = 0; i < s.length; i++) { let c = s.charCodeAt(i) & 255; if (c > 64 && c < 91) c += 32; r = (Math.imul(r, 33) + c) >>> 0; } return r; };
const hex = h => (h >>> 0).toString(16).padStart(8, '0');
const view = b => new DataView(b.buffer, b.byteOffset, b.byteLength);
const text = (b, o, n) => { let s = ''; for (let i = o; i < o + n && b[i]; i++) s += String.fromCharCode(b[i]); return s; };

// ---- DDS -> {w, h, data: RGBA}
function readDds(b, level = 0) {
  if (b.length < 128 || text(b, 0, 3) !== 'DDS') throw Error('not a DDS file');
  const v = view(b), u = o => v.getUint32(o, true); let h = u(12), w = u(16), o = 128; const flags = u(80), code = text(b, 84, 4), bits = u(88);
  const kind = flags & 4 ? { DXT1: 1, DXT3: 3, DXT5: 5 }[code] : 0; if (kind === undefined) throw Error('DDS of the kind ' + code + ' is not supported');
  const size = () => kind ? Math.ceil(w / 4) * Math.ceil(h / 4) * (kind === 1 ? 8 : 16) : w * h * bits / 8;
  for (; level > 0 && (w > 1 || h > 1); level--) { if (o + size() >= b.length) break; o += size(); w = Math.max(1, w >> 1); h = Math.max(1, h >> 1); }
  const d = new Uint8ClampedArray(w * h * 4);
  if (!kind) {
    const n = bits / 8, m = [u(92), u(96), u(100), u(104)], sh = m.map(x => x ? 31 - Math.clz32(x & -x) : 0), mx = m.map((x, i) => x ? x >>> sh[i] : 0);
    for (let i = 0; i < w * h; i++) { let x = 0; for (let k = 0; k < n; k++) x |= b[o + i * n + k] << 8 * k; for (let c = 0; c < 4; c++) d[i * 4 + c] = mx[c] ? ((x & m[c]) >>> sh[c]) * 255 / mx[c] : c === 3 ? 255 : d[i * 4]; }
    return { w, h, data: d };
  }
  const c = new Uint8Array(16), a = new Uint8Array(16);
  for (let y = 0; y < h; y += 4) for (let x = 0; x < w; x += 4) {
    if (kind === 5) { alphaBlock(b, o, a); o += 8; } else if (kind === 3) { for (let i = 0; i < 16; i++) a[i] = (b[o + (i >> 1)] >> (i & 1) * 4 & 15) * 17; o += 8; }
    const p = b[o] | b[o + 1] << 8, q = b[o + 2] | b[o + 3] << 8, four = kind !== 1 || p > q;
    c[0] = (p >> 11) * 255 / 31; c[1] = (p >> 5 & 63) * 255 / 63; c[2] = (p & 31) * 255 / 31; c[3] = 255; c[4] = (q >> 11) * 255 / 31; c[5] = (q >> 5 & 63) * 255 / 63; c[6] = (q & 31) * 255 / 31; c[7] = 255;
    for (let i = 0; i < 3; i++) { c[8 + i] = four ? (2 * c[i] + c[4 + i]) / 3 : (c[i] + c[4 + i]) / 2; c[12 + i] = four ? (c[i] + 2 * c[4 + i]) / 3 : 0; } c[11] = 255; c[15] = four ? 255 : 0;
    const t = v.getUint32(o + 4, true); o += 8;
    for (let i = 0; i < 16; i++) { const X = x + (i & 3), Y = y + (i >> 2); if (X >= w || Y >= h) continue; const s = (t >>> i * 2 & 3) * 4, k = (Y * w + X) * 4; d[k] = c[s]; d[k + 1] = c[s + 1]; d[k + 2] = c[s + 2]; d[k + 3] = kind === 1 ? c[s + 3] : a[i]; }
  }
  return { w, h, data: d };
}
function alphaBlock(b, o, a) {
  const p = b[o], q = b[o + 1], s = [p, q]; for (let i = 1; i < 7; i++) s.push(p > q ? ((7 - i) * p + i * q + 3) / 7 | 0 : i < 5 ? ((5 - i) * p + i * q + 2) / 5 | 0 : i === 5 ? 0 : 255);
  let lo = b[o + 2] | b[o + 3] << 8 | b[o + 4] << 16, hi = b[o + 5] | b[o + 6] << 8 | b[o + 7] << 16; for (let i = 0; i < 8; i++) { a[i] = s[lo & 7]; a[i + 8] = s[hi & 7]; lo >>= 3; hi >>= 3; }
}
function half(im) { // half as large, colours weighted with alpha, so that no dark rims come up around cut-outs
  const w = Math.max(1, im.w >> 1), h = Math.max(1, im.h >> 1), d = new Uint8ClampedArray(w * h * 4), s = im.data, dx = im.w > 1 ? 1 : 0, dy = im.h > 1 ? im.w : 0;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = (y * (im.h > 1 ? 2 : 1) * im.w + x * (im.w > 1 ? 2 : 1)); const k = [i, i + dx, i + dy, i + dx + dy], o = (y * w + x) * 4; let r = 0, g = 0, b = 0, a = 0, n = 0; for (const j of k) { const A = s[j * 4 + 3] + .01; r += s[j * 4] * A; g += s[j * 4 + 1] * A; b += s[j * 4 + 2] * A; n += A; a += s[j * 4 + 3]; } d[o] = r / n; d[o + 1] = g / n; d[o + 2] = b / n; d[o + 3] = a / 4; }
  return { w, h, data: d };
}
function writeAlpha(v, o, a) {
  let lo = 255, hi = 0; for (let i = 0; i < 16; i++) { if (a[i] < lo) lo = a[i]; if (a[i] > hi) hi = a[i]; }
  v.setUint8(o, hi); v.setUint8(o + 1, lo); let x = 0, y = 0; if (hi > lo) for (let i = 0; i < 16; i++) { let t = Math.round((hi - a[i]) * 7 / (hi - lo)); t = t === 0 ? 0 : t === 7 ? 1 : t + 1; if (i < 8) x |= t << i * 3; else y |= t << (i - 8) * 3; }
  v.setUint16(o + 2, x & 65535, true); v.setUint8(o + 4, x >> 16 & 255); v.setUint16(o + 5, y & 65535, true); v.setUint8(o + 7, y >> 16 & 255);
}
// im -> DDS file with all levels. alpha: DXT5, otherwise DXT1
function writeDds(im, alpha, all = true) {
  const W = im.w, H = im.h; if (W & W - 1 || H & H - 1) throw Error('width and height must be powers of two (256, 512, 1024, 2048)');
  const levels = [im]; while (all && (levels[levels.length - 1].w > 1 || levels[levels.length - 1].h > 1)) levels.push(half(levels[levels.length - 1]));
  const B = alpha ? 16 : 8, size = l => Math.ceil(l.w / 4) * Math.ceil(l.h / 4) * B; const out = new Uint8Array(128 + levels.reduce((n, l) => n + size(l), 0)), v = view(out), p = (o, x) => v.setUint32(o, x, true);
  out.set([68, 68, 83, 32]); p(4, 124); p(8, all ? 0xA1007 : 0x81007); p(12, H); p(16, W); p(20, size(im)); p(28, levels.length); p(76, 32); p(80, 4); out.set([68, 88, 84, alpha ? 53 : 49], 84); p(108, all ? 0x401008 : 0x1000);
  let o = 128; const c = new Float64Array(48), a = new Uint8Array(16);
  for (const l of levels) for (let y = 0; y < l.h; y += 4) for (let x = 0; x < l.w; x += 4) {
    for (let i = 0; i < 16; i++) { const k = (Math.min(y + (i >> 2), l.h - 1) * l.w + Math.min(x + (i & 3), l.w - 1)) * 4; c[i * 3] = l.data[k]; c[i * 3 + 1] = l.data[k + 1]; c[i * 3 + 2] = l.data[k + 2]; a[i] = l.data[k + 3]; }
    if (alpha) { writeAlpha(v, o, a); o += 8; } writeColour(v, o, c); o += 8;
  }
  return out;
}
const p565 = (r, g, b) => Math.max(0, Math.min(31, Math.round(r * 31 / 255))) << 11 | Math.max(0, Math.min(63, Math.round(g * 63 / 255))) << 5 | Math.max(0, Math.min(31, Math.round(b * 31 / 255)));
function writeColour(v, o, c) {
  let mr = 0, mg = 0, mb = 0; for (let i = 0; i < 48; i += 3) { mr += c[i]; mg += c[i + 1]; mb += c[i + 2]; } mr /= 16; mg /= 16; mb /= 16;
  let xx = 0, xy = 0, xz = 0, yy = 0, yz = 0, zz = 0; for (let i = 0; i < 48; i += 3) { const r = c[i] - mr, g = c[i + 1] - mg, b = c[i + 2] - mb; xx += r * r; xy += r * g; xz += r * b; yy += g * g; yz += g * b; zz += b * b; }
  let ax = 1, ay = 1.1, az = .9; for (let k = 0; k < 5; k++) { const x = xx * ax + xy * ay + xz * az, y = xy * ax + yy * ay + yz * az, z = xz * ax + yz * ay + zz * az, n = Math.max(Math.abs(x), Math.abs(y), Math.abs(z)); if (n < 1e-6) break; ax = x / n; ay = y / n; az = z / n; }
  const L = Math.hypot(ax, ay, az) || 1; ax /= L; ay /= L; az /= L; let lo = 1e9, hi = -1e9; for (let i = 0; i < 48; i += 3) { const t = (c[i] - mr) * ax + (c[i + 1] - mg) * ay + (c[i + 2] - mb) * az; if (t < lo) lo = t; if (t > hi) hi = t; }
  let p = p565(mr + ax * hi, mg + ay * hi, mb + az * hi), q = p565(mr + ax * lo, mg + ay * lo, mb + az * lo), best = null;
  for (let turn = 0; turn < 2; turn++) {
    if (p < q) { const t = p; p = q; q = t; } if (p === q) { if (!best) best = { p, q, t: 0, e: 0 }; break; }
    const P = [(p >> 11) * 255 / 31, (p >> 5 & 63) * 255 / 63, (p & 31) * 255 / 31], Q = [(q >> 11) * 255 / 31, (q >> 5 & 63) * 255 / 63, (q & 31) * 255 / 31]; const pal = [P, Q, P.map((x, i) => (2 * x + Q[i]) / 3), P.map((x, i) => (x + 2 * Q[i]) / 3)];
    let t = 0, e = 0, aa = 0, ab = 0, bb = 0; const ra = [0, 0, 0], rb = [0, 0, 0];
    for (let i = 0; i < 16; i++) { let m = 1e9, w = 0; for (let k = 0; k < 4; k++) { const z = pal[k], r = c[i * 3] - z[0], g = c[i * 3 + 1] - z[1], b = c[i * 3 + 2] - z[2], d = r * r + g * g + b * b; if (d < m) { m = d; w = k; } } t |= w << i * 2; e += m; const f = [1, 0, 2 / 3, 1 / 3][w], g = 1 - f; aa += f * f; ab += f * g; bb += g * g; for (let k = 0; k < 3; k++) { ra[k] += f * c[i * 3 + k]; rb[k] += g * c[i * 3 + k]; } }
    if (!best || e < best.e) best = { p, q, t: t >>> 0, e }; const det = aa * bb - ab * ab; if (e < 40 || Math.abs(det) < 1e-6) break; // least squares, once more with the better ends
    p = p565(...ra.map((x, k) => (x * bb - rb[k] * ab) / det)); q = p565(...rb.map((x, k) => (x * aa - ra[k] * ab) / det));
  }
  v.setUint16(o, best.p, true); v.setUint16(o + 2, best.q, true); v.setUint32(o + 4, best.p === best.q ? 0 : best.t, true);
}

// ---- .web: "WEB1", width, height, levels, then for each level three planes of blocks: brightness, edge, alpha
function readWeb(b) {
  if (text(b, 0, 4) !== 'WEB1') throw Error('not a .web file'); const v = view(b), w = v.getUint32(4, true), h = v.getUint32(8, true), levels = v.getUint32(12, true), n = Math.ceil(w / 4) * Math.ceil(h / 4) * 8, d = new Uint8ClampedArray(w * h * 4), rim = new Uint8Array(w * h), a = new Uint8Array(16); let k = 16;
  for (let y = 0; y < h; y += 4) for (let x = 0; x < w; x += 4, k += 8) for (let p = 0; p < 3; p++) { alphaBlock(b, k + p * n, a); for (let i = 0; i < 16; i++) { const X = x + (i & 3), Y = y + (i >> 2); if (X >= w || Y >= h) continue; const j = Y * w + X; if (p === 0) d[j * 4] = d[j * 4 + 1] = d[j * 4 + 2] = a[i]; else if (p === 1) rim[j] = a[i]; else d[j * 4 + 3] = a[i]; } }
  return { w, h, levels, data: d, rim };
}
// im: grey picture with alpha. The edge, a thin line around everything, is made here
function writeWeb(im, levels) {
  const { w, h } = im; let l = { w, h, data: new Uint8ClampedArray(w * h * 4) }; const A = new Uint8Array(w * h); for (let i = 0; i < w * h; i++) A[i] = im.data[i * 4 + 3]; const R = Math.max(1, Math.round(Math.min(w, h) / 170)); let G = A;
  for (let r = 0; r < R; r++) { const N = new Uint8Array(w * h); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { let m = G[y * w + x]; const X = (x + 1) % w, Z = (x + w - 1) % w, Y = (y + 1) % h, V = (y + h - 1) % h; m = Math.max(m, G[y * w + X], G[y * w + Z], G[Y * w + x], G[V * w + x]); N[y * w + x] = m; } G = N; }
  for (let i = 0; i < w * h; i++) { const s = im.data, g = .3 * s[i * 4] + .55 * s[i * 4 + 1] + .15 * s[i * 4 + 2]; l.data[i * 4] = g * A[i] / Math.max(1, G[i]); l.data[i * 4 + 1] = G[i] - A[i]; l.data[i * 4 + 2] = G[i]; l.data[i * 4 + 3] = 255; }
  const parts = [], a = new Uint8Array(16); const head = new Uint8Array(16), hv = view(head); head.set([87, 69, 66, 49]); hv.setUint32(4, w, true); hv.setUint32(8, h, true); hv.setUint32(12, levels, true); parts.push(head);
  for (let k = 0; k < levels; k++) { const n = Math.ceil(l.w / 4) * Math.ceil(l.h / 4) * 8, o = new Uint8Array(n * 3), v = view(o); let q = 0; for (let y = 0; y < l.h; y += 4) for (let x = 0; x < l.w; x += 4, q += 8) for (let p = 0; p < 3; p++) { for (let i = 0; i < 16; i++) a[i] = l.data[(Math.min(y + (i >> 2), l.h - 1) * l.w + Math.min(x + (i & 3), l.w - 1)) * 4 + p]; writeAlpha(v, q + p * n, a); } parts.push(o); l = half(l); }
  return join(parts);
}
const join = p => { const o = new Uint8Array(p.reduce((n, x) => n + x.length, 0)); let k = 0; for (const x of p) { o.set(x, k); k += x.length; } return o; };

// ---- pack of the game (.PCPACK)
const LISTS = ['parents', 'res', 'tex', 'meshfile', 'mesh', 'morphfile', 'morph', 'matfile', 'mat', 'animfile', 'anim', 'scanim', 'skel'];
function readPack(b) {
  const v = view(b), u = o => v.getUint32(o, true), dir = u(0x18), base = u(0x1c), m = dir + 16, al = (p, k) => { const r = (p - dir) % k; return r ? p + k - r : p; }, N = i => v.getUint16(m + i * 8 + 4, true); let p = al(m + 0x2BC, 8); p = al(p, 4) + 4 * N(0); p = al(p, 4); p = al(p, 8);
  const o = { b, res: [] }; for (let i = 0; i < N(1); i++, p += 16) o.res.push({ h: u(p), t: u(p + 4), off: base + u(p + 8), size: u(p + 12) }); p = al(p, 4);
  for (let k = 2; k < 13; k++) { p = al(p, 8); const a = o[LISTS[k]] = []; for (let i = 0; i < N(k); i++, p += 12) a.push({ h: u(p), t: u(p + 4) & 255, size: u(p + 4) >>> 8, off: base + u(p + 8) }); p = al(p, 4); } return o;
}
const FIGURES = { spider: ['ULTIMATE_SPIDERMAN', 'ULTIMATE_SPIDERMAN'], venom: ['VENOM', 'VENOM'], carnage: ['CH_VWR_CARNAGE', 'CARNAGE'] };
// nearest model of a figure: sections with corners, and the bones
function readFigure(packBytes, name) {
  const q = readPack(packBytes), e = q.meshfile.find(m => m.h === hash(name)), b = q.b.subarray(e.off, e.off + e.size), v = view(b), u = k => v.getUint32(k, true), f = k => v.getFloat32(k, true), str = k => text(b, k + 4, 28);
  const mats = {}; let m = 0; for (let j = 0; j < u(8); j++) { const t = u(0x20 + j * 12) >>> 24; if (t === 1) { const mm = u(0x24 + j * 12); mats[str(u(0x28 + j * 12))] = { tex: str(u(mm + 0x18)), shade: str(u(mm + 0x20)), tint: [f(mm + 0x28), f(mm + 0x2c), f(mm + 0x30)] }; } else if (t === 2 && !m) m = u(0x24 + j * 12); }
  const names = {}, r = q.res.find(r => r.h === hash(name) && r.t === 4); if (r) { const s = view(q.b.subarray(r.off, r.off + r.size)); for (let i = 0; i < r.size - 100; i += 4) if (s.getUint32(i, true) === 0x7ace5bad && s.getUint32(i + 4, true) === 0xc130) for (let k = i + 20; k < i + 80; k += 4) if (s.getUint32(k, true) === 0xffff) { names[s.getUint32(k + 4, true) & 0xffff] = s.getUint32(i + 16, true); break; } }
  const bones = []; for (let i = 0; i < u(m + 16); i++) { const a = u(m + 20) + i * 64; bones.push({ h: names[i] || 0, p: [f(a + 48), f(a + 52), f(a + 56)] }); }
  const secs = []; for (let s = 0; s < u(m + 8); s++) {
    const so = u(u(m + 12) + s * 8 + 4), mat = str(u(so)), st = u(so + 0x48), vc = u(so + 0x38), vo = u(so + 0x3c), ic = u(so + 0x2c), io = u(so + 0x30), pal = []; for (let k = 0; k < u(so + 8); k++) pal.push(v.getUint16(u(so + 12) + k * 2, true));
    const P = new Float32Array(vc * 3), N = new Float32Array(vc * 3), T = new Float32Array(vc * 2), W = []; for (let i = 0; i < vc; i++) { const a = vo + i * st; for (let c = 0; c < 3; c++) { P[i * 3 + c] = f(a + c * 4); N[i * 3 + c] = f(a + 12 + c * 4); } T[i * 2] = f(a + 24); T[i * 2 + 1] = f(a + 28); const w = []; for (let k = 0; k < 4; k++) { const g = f(a + 48 + k * 4); if (g > 0) w.push([pal[Math.round(f(a + 32 + k * 4))], g]); } W.push(w); }
    const I = [], x = k => v.getUint16(io + k * 2, true); if (u(so + 0x28) === 5) for (let k = 0; k + 2 < ic; k++) { const A = x(k), B = x(k + 1), C = x(k + 2); if (A !== B && B !== C && A !== C) k & 1 ? I.push(B, A, C) : I.push(A, B, C); } else for (let k = 0; k < ic; k++) I.push(x(k)); secs.push({ index: s, mat, m: mats[mat] || {}, P, N, T, W, I });
  } return { name, secs, bones };
}
// layout of body.dds: sections of the nearest model with corner of the game -> place in the picture
function readAtlas(b) {
  if (text(b, 0, 4) !== 'USA1') throw Error('not an atlas'); const v = view(b); let o = 16; const out = []; for (let i = 0, n = v.getUint32(4, true); i < n; i++) { const lod = v.getUint16(o, true), sec = v.getUint16(o + 2, true), nv = v.getUint32(o + 16, true), ni = v.getUint32(o + 20, true); o += 24; const from = new Uint16Array(nv), uv = new Float32Array(nv * 2), I = new Uint16Array(ni); for (let k = 0; k < nv; k++, o += 6) { from[k] = v.getUint16(o, true); uv[k * 2] = v.getUint16(o + 2, true) / 65535; uv[k * 2 + 1] = v.getUint16(o + 4, true) / 65535; } for (let k = 0; k < ni; k++, o += 2) I[k] = v.getUint16(o, true); out.push({ lod, sec, from, uv, I }); } return out;
}
// everything the painter needs, arms lowered by "down" degrees. body: triangles in the atlas, rest: eyes and mouth with the layout of the game
function model(fig, atlas, down) {
  const B = fig.bones, id = n => hash('BIP01 ' + n), arm = {}; for (const s of ['L', 'R']) { const o = B.find(b => b.h === id(s + ' UPPERARM')); for (const b of B) { const same = ['UPPERARM', 'FOREARM', 'HAND', 'FORETWIST', 'FORETWIST1', 'UPPERARMTWIST', 'UPARMTWIST', 'UPARMTWIST1'].some(n => b.h === id(s + ' ' + n)) || [0, 1, 2, 3, 4].some(k => ['', '1', '2', '3'].some(j => b.h === id(s + ' FINGER' + k + j))); if (same && o) arm[B.indexOf(b)] = o.p; } if (o) for (let i = 0; i < B.length; i++) if (!arm[i] && Math.sign(B[i].p[0]) === Math.sign(o.p[0]) && Math.abs(B[i].p[0]) > Math.abs(o.p[0]) + .02 && B[i].p[1] > o.p[1] - .35) arm[i] = o.p; }
  const turn = (sec, i, P, N, k) => { const p = [0, 0, 0], n = [0, 0, 0]; for (const [b, w] of sec.W[i]) { const o = arm[b], x = sec.P[i * 3], y = sec.P[i * 3 + 1], nx = sec.N[i * 3], ny = sec.N[i * 3 + 1]; if (!o || !down) { p[0] += w * x; p[1] += w * y; n[0] += w * nx; n[1] += w * ny; continue; } const a = -Math.sign(o[0]) * down * Math.PI / 180, c = Math.cos(a), s = Math.sin(a), X = x - o[0], Y = y - o[1]; p[0] += w * (o[0] + c * X - s * Y); p[1] += w * (o[1] + s * X + c * Y); n[0] += w * (c * nx - s * ny); n[1] += w * (s * nx + c * ny); } P[k * 3] = p[0]; P[k * 3 + 1] = p[1]; P[k * 3 + 2] = sec.P[i * 3 + 2]; N[k * 3] = n[0]; N[k * 3 + 1] = n[1]; N[k * 3 + 2] = sec.N[i * 3 + 2]; };
  const make = (sec, from, uv, I) => { const n = from.length, P = new Float32Array(n * 3), N = new Float32Array(n * 3), rest = new Float32Array(n * 3); for (let k = 0; k < n; k++) { turn(sec, from[k], P, N, k); rest.set(sec.P.subarray(from[k] * 3, from[k] * 3 + 3), k * 3); } return { sec: sec.index, mat: sec.mat, m: sec.m, P, N, rest, uv, I: Uint16Array.from(I) }; };
  const body = [], rest = []; for (const s of fig.secs) { const a = atlas.find(a => a.lod === 0 && a.sec === s.index); if (a) body.push(make(s, a.from, a.uv, a.I)); else rest.push(make(s, [...Array(s.P.length / 3).keys()], s.T, s.I)); }
return { body, rest };
}

// ---- ZIP without compression, for browsers that cannot write into a folder
let table; const crc = b => { if (!table) table = Uint32Array.from({ length: 256 }, (_, i) => { for (let k = 0; k < 8; k++) i = i & 1 ? 0xEDB88320 ^ i >>> 1 : i >>> 1; return i >>> 0; }); let c = -1; for (let i = 0; i < b.length; i++) c = table[(c ^ b[i]) & 255] ^ c >>> 8; return (c ^ -1) >>> 0; };
function zip(files) { const out = [], dir = []; let at = 0; for (const [name, data] of files) { const n = new TextEncoder().encode(name), h = new Uint8Array(30 + n.length), v = view(h), c = crc(data); v.setUint32(0, 0x04034b50, true); v.setUint16(4, 20, true); v.setUint16(6, 0x800, true); v.setUint16(12, 33, true); v.setUint32(14, c, true); v.setUint32(18, data.length, true); v.setUint32(22, data.length, true); v.setUint16(26, n.length, true); h.set(n, 30); const d = new Uint8Array(46 + n.length), w = view(d); w.setUint32(0, 0x02014b50, true); w.setUint16(4, 20, true); d.set(h.subarray(4, 30), 6); w.setUint32(42, at, true); w.setUint16(32, 0, true); d.set(n, 46); dir.push(d); out.push(h, data); at += h.length + data.length; } const D = join(dir), e = new Uint8Array(22), v = view(e); v.setUint32(0, 0x06054b50, true); v.setUint16(8, files.length, true); v.setUint16(10, files.length, true); v.setUint32(12, D.length, true); v.setUint32(16, at, true); return join([...out, D, e]); }
Object.assign(K, { hash, hex, text, view, readDds, writeDds, half, readWeb, writeWeb, readPack, readFigure, readAtlas, model, FIGURES, zip, join });
})(typeof module !== 'undefined' ? module.exports : (window.KIT = window.KIT || {}));
