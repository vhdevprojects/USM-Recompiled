// node build.js COMMAND        builds Recompiled out of this folder alone. Results: out/. Work files: build/
//   base         the base (32 bit DLL) in a Docker container, with the lists the translator needs          up to an hour the first time (3 processes), then seconds
//   launcher     usm-launcher.exe (Visual Studio) and usm-launcher for Linux (Zig)
//   translator   the small program that runs the scripts of the translator, for both
//   package      out/windows and out/steamdeck, the finished folders
//   sdk          out/sdk: what a mod in C++ (such as Remastered) needs to be built. Nothing else goes from this project to a mod
//   check        looks through the packages and compares them with the player's game (settings.json: game)
//   first        only after changes in engine/src/tr or in the base: works out engine/src/tr/first.json anew, needs the game
//   all          base, launcher, translator, package, sdk, check
'use strict';
const fs = require('fs'), P = require('path'), cp = require('child_process'), C = require('crypto');
const R = __dirname.replace(/\\/g, '/'), B = R + '/build', O = R + '/out', T = R + '/third_party', V = JSON.parse(fs.readFileSync(R + '/version.json', 'utf8'));
const EXE = 'd31ff9ce63b43e17b8c12d125fe901d5cc101f0655253b2e636482a4db664719'; // checksum of the only program of the game that is supported
const S = { docker_image: 'openusm:alpine', processes: 3, ...(fs.existsSync(R + '/settings.json') ? JSON.parse(fs.readFileSync(R + '/settings.json', 'utf8')) : {}) };
const stop = m => { console.error('STOPPED: ' + m); process.exit(1); };
const sum = b => C.createHash('sha256').update(b).digest('hex');
const walk = (d, f, r = '') => { for (const e of fs.readdirSync(d + (r && '/' + r), { withFileTypes: true })) { const q = r ? r + '/' + e.name : e.name; e.isDirectory() ? walk(d, f, q) : f(q); } };
const copy = (a, z, ok = () => true) => { if (!fs.existsSync(a)) stop('missing: ' + a); if (fs.statSync(a).isDirectory()) return walk(a, q => ok(q) && copy(a + '/' + q, z + '/' + q)); fs.mkdirSync(P.dirname(z), { recursive: true }); fs.rmSync(z, { force: true }); fs.copyFileSync(a, z); };
const link = (a, z) => { if (!fs.existsSync(a)) stop('missing: ' + a); if (fs.statSync(a).isDirectory()) return walk(a, q => link(a + '/' + q, z + '/' + q)); fs.mkdirSync(P.dirname(z), { recursive: true }); try { fs.linkSync(a, z); } catch { fs.copyFileSync(a, z); } }; // big files of others: no second copy on the disk
const run = (c, a, o = {}) => { const r = cp.spawnSync(c, a, { encoding: 'utf8', maxBuffer: 1e9, cwd: R, ...o }); if (r.status !== 0) { const t = (r.stdout || '') + (r.stderr || ''); fs.mkdirSync(B, { recursive: true }); fs.writeFileSync(B + '/failed.txt', t); const e = t.split('\n').filter(l => /error|undefined|FAILED/i.test(l)).slice(0, 25).join('\n'); stop(c + (r.error ? ': ' + r.error.message : '') + '\n' + (e || t.slice(-1500)) + '\n(everything: build/failed.txt)'); } return (r.stdout || '') + (r.stderr || ''); };
const zigEnv = () => ({ ...process.env, ZIG_GLOBAL_CACHE_DIR: B + '/zig-cache', ZIG_LOCAL_CACHE_DIR: B + '/zig-cache/local' }), ZIG = T + '/zig/zig' + (process.platform === 'win32' ? '.exe' : ''), LINUX = 'x86_64-linux-gnu.2.31';
const newer = (from, to) => { if (!fs.existsSync(to)) return true; const t = fs.statSync(to).mtimeMs; let n = false; walk(from, q => { if (fs.statSync(from + '/' + q).mtimeMs > t) n = true; }); return n; };

const DO = {
  base() {
    const D = B + '/base', Z = O + '/base'; fs.mkdirSync(D, { recursive: true });
    const sh = `[ -f /b/build.ninja ] || cmake -G Ninja -S /s -B /b -DCMAKE_TOOLCHAIN_FILE=/s/cmake/i686-pc-mingw32.cmake -DUSM_OPTIMIZE_MODERN=ON > /b/configure.log 2>&1 || { tail -20 /b/configure.log; exit 1; }; cmake --build /b -j ${S.processes} --target binkw32 template_mod > /b/build.log 2>&1 || { grep -E 'error|undefined' /b/build.log | head -30; exit 1; }; i686-w64-mingw32-strip --strip-debug -o /b/stripped.dll /b/binkw32.dll`;
    run('docker', ['run', '--rm', '--name', 'usm-recompiled-base', '--cpus', String(S.processes), '-v', R + '/base:/s:ro', '-v', D + ':/b', S.docker_image, 'sh', '-c', sh]);
    // lists for the translator: made once with the names of the functions, and a test that the list alone gives the same image
    const N = R + '/engine/src/tr/', M = D + '/image', K = D + '/again'; for (const d of [M, K]) fs.rmSync(d, { recursive: true, force: true }); fs.rmSync(Z, { recursive: true, force: true }); fs.mkdirSync(Z, { recursive: true });
    run('node', [N + 'modimg.js', D + '/stripped.dll', D + '/binkw32.dll', '01000000', M, 'binkw32.dll']); run('node', [R + '/tools/mkfuncs.js', M, Z + '/funcs.json']); run('node', [N + 'modimg.js', D + '/stripped.dll', Z + '/funcs.json', '01000000', K, 'binkw32.dll']);
    for (const f of ['mod.img', 'mod.json']) if (!fs.readFileSync(M + '/' + f).equals(fs.readFileSync(K + '/' + f))) stop('the list of functions gives another image: ' + f);
    copy(D + '/stripped.dll', Z + '/binkw32.dll'); copy(R + '/engine/base/live.json', Z + '/live.json'); fs.writeFileSync(Z + '/mod.json', JSON.stringify({ id: 'base', name: 'Base', version: V.version, build: V.build, exe: EXE, dll: 'binkw32.dll', code: 'live.json', funcs: 'funcs.json' }, null, 1) + '\n');
    const abi = fs.readFileSync(D + '/base_abi.txt', 'utf8').trim(); if (!fs.readFileSync(Z + '/binkw32.dll', 'latin1').includes('|' + abi + '|')) stop('the mark of the base is not in the DLL'); console.log('base: ok, mark', abi);
  },
  launcher(which) {
    if (which !== 'linux') {
      const L = B + '/launcher'; fs.mkdirSync(L, { recursive: true }); if (!S.vcvars) stop('settings.json: vcvars');
      run('cmd.exe', ['/d', '/c', P.win32.normalize(R + '/launcher/build.cmd')], { env: { ...process.env, VCVARS: P.win32.normalize(S.vcvars), OUT: P.win32.normalize(L), SDL: P.win32.normalize(T + '/sdl3-windows'), VULKAN: P.win32.normalize(T + '/vulkan-headers') } }); copy(L + '/usm-launcher.exe', O + '/programs/usm-launcher.exe'); console.log('launcher for Windows: ok');
    }
    if (which !== 'windows') {
      const L = B + '/launcher-linux', X = R + '/launcher/src', F = ['-target', LINUX, '-std=c++20', '-O2', '-Wall', '-Wextra', '-Wno-unused-function', '-fno-sanitize=all', '-I', T + '/engine-include', '-I', T + '/stb', '-I', X, '-I', T + '/vulkan-headers/include']; fs.mkdirSync(L, { recursive: true });
      const obj = []; for (const f of [...fs.readdirSync(X).filter(f => /\.cpp$/.test(f) && !/_win\.cpp$/.test(f)), ...fs.readdirSync(X + '/linux').map(f => 'linux/' + f)]) { const o = L + '/' + P.basename(f, '.cpp') + '.o'; obj.push(o); if (newer(X, o)) run(ZIG, ['c++', ...F, '-c', X + '/' + f, '-o', o], { env: zigEnv() }); }
      fs.mkdirSync(O + '/programs', { recursive: true }); run(ZIG, ['c++', '-target', LINUX, '-s', '-o', O + '/programs/usm-launcher', ...obj, T + '/sdl3-linux/libSDL3.so.0', '-Wl,-rpath,$ORIGIN/lib', '-Wl,--allow-shlib-undefined', '-lpthread'], { env: zigEnv() }); console.log('launcher for Linux: ok');
    }
  },
  translator() {
    const Q = T + '/quickjs', L = B + '/translator', F = ['-O3', '-w', '-std=gnu23', '-fno-sanitize=all', '-DNDEBUG', '-D_GNU_SOURCE', '-I', Q]; fs.mkdirSync(L, { recursive: true }); fs.mkdirSync(O + '/programs', { recursive: true });
    for (const [t, o, z, x] of [['x86_64-windows-gnu', 'w.o', 'usm-translator.exe', ['-municode']], [LINUX, 'l.o', 'usm-translator', ['-lm', '-lpthread', '-ldl']]]) { if (!fs.existsSync(L + '/' + o)) run(ZIG, ['cc', '-target', t, ...F, '-c', Q + '/quickjs-amalgam.c', '-o', L + '/' + o], { env: zigEnv() }); run(ZIG, ['cc', '-target', t, ...F, '-s', R + '/translator-program/host.c', L + '/' + o, '-o', O + '/programs/' + z, ...x], { env: zigEnv() }); } console.log('translator program: ok');
  },
  key() { return sum(Buffer.concat(['engine/base/live.json', 'engine/src/tr/gen.js', 'engine/src/tr/gen2.js', 'engine/src/tr/func.js', 'engine/src/tr/discover.js', 'engine/src/rt/modrt.c', 'engine/src/rt/native.c'].map(f => fs.readFileSync(R + '/' + f)))).slice(0, 16); },
  first() { if (!S.game) stop('settings.json: game'); fs.rmSync(R + '/tools/t', { recursive: true, force: true }); console.log(run('node', [R + '/tools/first.js', R + '/engine/src', S.game + '/USM.exe', R + '/engine/base/live.json']).trim()); fs.rmSync(R + '/tools/t', { recursive: true, force: true }); fs.writeFileSync(R + '/engine/first.key', DO.key() + '\n'); },
  package(which) {
    if (fs.readFileSync(R + '/engine/first.key', 'utf8').trim() !== DO.key()) stop('the scripts of the translator or the list of places changed: node build.js first');
    for (const os of which ? [which] : ['windows', 'steamdeck']) {
      const win = os === 'windows', Z = O + '/' + os, x = win ? '.exe' : '', E = Z + '/engine'; fs.rmSync(Z, { recursive: true, force: true });
      copy(O + '/programs/usm-launcher' + x, Z + '/usm-launcher' + x); copy(O + '/programs/usm-translator' + x, E + '/usm-translator' + x); copy(O + '/base', E + '/base');
      copy(R + '/engine/src', E + '/src', q => win ? !/^host\/|\.png$/.test(q) : !/^rt\/host64\.c$|\.res$/.test(q)); link(T + '/engine-include/SDL3', E + '/src/include/SDL3'); link(T + '/zig-package-' + (win ? 'windows' : 'linux'), E + '/zig');
      if (win) { for (const d of ['vulkan', 'vk_video']) link(T + '/engine-include/' + d, E + '/src/include/' + d); link(T + '/sdl3-windows/x86_64-w64-mingw32/bin/SDL3.dll', Z + '/SDL3.dll'); link(T + '/film/usmfilm.dll', Z + '/usmfilm.dll'); link(T + '/dxvk/d3d9.dll', Z + '/dxvk/d3d9.dll'); copy(R + '/docs/host64.ini', Z + '/host64.ini'); }
      else { link(T + '/engine-native', E + '/src/native'); link(T + '/sdl3-linux/libSDL3.so.0', Z + '/lib/libSDL3.so.0'); link(T + '/dxvk/libdxvk_d3d9.so.0', Z + '/lib/libdxvk_d3d9.so.0'); link(T + '/film/libusmfilm.so', Z + '/lib/libusmfilm.so'); link(T + '/fonts', Z + '/fonts'); }
      link(T + '/licences-' + (win ? 'windows' : 'linux'), Z + '/licences'); copy(R + '/docs/CONTENTS.' + (win ? 'windows' : 'linux') + '.txt', Z + '/CONTENTS.txt'); copy(R + '/docs/' + (win ? 'START.md' : 'START.steamdeck.md'), Z + '/START.md'); copy(R + '/docs/mods-README.txt', Z + '/mods/README.txt'); copy(R + '/modkit', Z + '/modkit', q => !/\.tmp\.js$/.test(q));
      const h = C.createHash('sha256'), l = []; walk(E, q => /^(src\/(rt|sys|tr|host)|base)\//.test(q) && l.push(q)); for (const q of l.sort()) h.update(q + '\n').update(fs.readFileSync(E + '/' + q)); fs.writeFileSync(E + '/recipe.txt', fs.readFileSync(R + '/engine/recipe.' + (win ? 'windows' : 'linux') + '.txt', 'utf8').replace('@name', 'v' + V.build + ' ' + h.digest('hex').slice(0, 8)));
      if (!win) for (const f of ['usm-launcher', 'engine/usm-translator', 'engine/zig/zig']) if (fs.existsSync(Z + '/' + f)) try { fs.chmodSync(Z + '/' + f, 0o755); } catch {}
      let n = 0, b = 0; walk(Z, q => { n++; b += fs.statSync(Z + '/' + q).size; }); console.log('package ' + os + ':', n, 'files,', Math.round(b / 1e6), 'MB');
    }
  },
  sdk() {
    const Z = O + '/sdk', D = B + '/base'; fs.rmSync(Z, { recursive: true, force: true }); copy(R + '/base/include', Z + '/base/include'); copy(R + '/base/src', Z + '/base/src', q => /\.(h|hpp|inc)$/.test(q)); for (const f of ['game_crt_heap.cpp', 'game_crt_heap.def', 'exports.def', 'LICENSE', 'cmake/i686-pc-mingw32.cmake']) copy(R + '/base/' + f, Z + '/base/' + f);
    copy(D + '/libbinkw32.dll.a', Z + '/lib/libbinkw32.dll.a'); copy(O + '/base', Z + '/engine-base'); for (const f of ['modimg.js', 'x86.js']) copy(R + '/engine/src/tr/' + f, Z + '/tools/' + f); copy(R + '/tools/mkfuncs.js', Z + '/tools/mkfuncs.js'); for (const f of ['usm_native.h', 'usm_replace.h']) copy(R + '/engine/src/rt/' + f, Z + '/native/' + f);
    fs.writeFileSync(Z + '/sdk.json', JSON.stringify({ version: V.version, build: V.build, base_abi: fs.readFileSync(D + '/base_abi.txt', 'utf8').trim(), exe: EXE, known_setup: Object.fromEntries(['windows', 'linux'].map(o => [o, (/^setup\.known=(.*)$/m.exec(fs.readFileSync(R + '/engine/recipe.' + o + '.txt', 'utf8')) || [])[1] || ''])) }, null, 1) + '\n'); let n = 0; walk(Z, () => n++); console.log('sdk:', n, 'files');
  },
  check() {
    let bad = 0; const F = (...a) => { bad++; console.log('FAULT', ...a); }, PRIV = ['C:\\Users\\', 'C:/Users/', 'AppData\\Local', R, R.replace(/\//g, '\\'), P.dirname(P.dirname(R)).replace(/\\/g, '/')], by = new Map();
    if (S.game) for (const d of ['data', 'USM.exe', 'binkw32_.dll']) { const p = S.game + '/' + d; if (!fs.existsSync(p)) continue; const add = f => { const n = fs.statSync(f).size; if (n > 64) by.set(n, [...(by.get(n) || []), f]); }; fs.statSync(p).isDirectory() ? walk(p, q => add(p + '/' + q)) : add(p); } else console.log('LOOK  no game in settings.json, not compared with it');
    for (const os of ['windows', 'steamdeck']) {
      const Z = O + '/' + os, x = os === 'windows' ? '.exe' : ''; for (const f of ['usm-launcher' + x, 'START.md', 'CONTENTS.txt', 'mods/README.txt', 'engine/recipe.txt', 'engine/usm-translator' + x, 'engine/zig/zig' + x, 'engine/base/binkw32.dll', 'engine/base/funcs.json', 'engine/base/live.json', 'engine/base/mod.json', 'engine/src/tr/first.json', 'modkit/index.html', 'modkit/guide.html', 'modkit/examples/example_mod/mod.json', 'modkit/examples/safe_start/safe_start.dll']) if (!fs.existsSync(Z + '/' + f)) F(os, 'missing', f);
      const r = fs.readFileSync(Z + '/engine/recipe.txt', 'utf8'), named = new Set((r.match(/@src\/\w+\/[\w.]+\.c/g) || []).map(q => q.slice(5))); for (const q of named) if (!fs.existsSync(Z + '/engine/src/' + q)) F(os, 'the recipe names', q); walk(Z + '/engine/src', q => { if (/^(rt|sys|host)\/[^/]*\.c$/.test(q) && !named.has(q)) F(os, 'not compiled:', q); }); if (/^name=@/m.test(r)) F(os, 'recipe without a name');
      walk(Z, q => { const p = Z + '/' + q, s = fs.statSync(p).size; for (const o of by.get(s) || []) if (sum(fs.readFileSync(o)) === sum(fs.readFileSync(p))) F(os, 'is a file of the original game:', q); if (/^mods\/(?!README\.txt$)/.test(q) || (/\.(fig|uspc|ucar|umc|web)$/.test(q) && !q.startsWith('modkit/examples/'))) F(os, 'belongs to a mod:', q); if (/\.(log|pdb|obj|orig|rej|bak|old|tmp)$/i.test(q)) F(os, 'does not belong into a package:', q);
        if (/^(engine\/zig|licences|dxvk|lib|fonts)\//.test(q)) return; const b = fs.readFileSync(p); for (const w of PRIV) if (b.includes(Buffer.from(w)) || b.includes(Buffer.from(w, 'utf16le'))) { F(os, q, 'holds a folder of this computer:', w); break; } });
      if (S.game) { const t = require('./tools/runs.js')(Z, S.game), known = os === 'windows' ? ['engine/base/binkw32.dll', 'engine/src/rt/imports.inc'] : ['engine/base/binkw32.dll', 'engine/src/rt/imports.inc']; if (t.found.length > t.text.length) F(os, 'pieces of the original that are not text:', t.found.join(' ; ')); for (const f of t.text) if (!known.includes(f)) F(os, 'short texts of the original in', f, '(CONTENTS.txt does not name it)'); }
    }
    console.log('check: faults', bad); if (bad) process.exit(1);
  },
  all() { for (const c of ['base', 'launcher', 'translator', 'package', 'sdk', 'check']) DO[c](); },
};
const [cmd, arg] = process.argv.slice(2); if (!cmd || cmd === 'key' || !DO[cmd]) { console.log(fs.readFileSync(__filename, 'utf8').split('\n').filter(l => l.startsWith('//')).map(l => l.slice(3)).join('\n')); process.exit(cmd ? 1 : 0); }
DO[cmd](arg);
