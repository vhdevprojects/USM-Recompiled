// The frame of the kit: folder of the game, mods, pages, saving. Everything stays on this computer, nothing is sent anywhere.
(function (K) {
'use strict';
const $ = (s, p = document) => p.querySelector(s), german = () => K.lang === 'de';
K.lang = (() => { try { return localStorage.modkitLang || (navigator.language || 'en').slice(0, 2); } catch { return (navigator.language || 'en').slice(0, 2); } })();
const T = (en, de) => german() ? de : en;
// el('button.big', {onclick}, child...) : small helper for elements
const el = (tag, at = {}, ...kids) => { const [t, ...cls] = tag.split('.'), e = document.createElement(t || 'div'); if (cls.length) e.className = cls.join(' '); for (const k in at) { const v = at[k]; if (k.startsWith('on')) e[k] = v; else if (k === 'html') e.innerHTML = v; else if (k in e && k !== 'list') e[k] = v; else e.setAttribute(k, v); } for (const c of kids.flat()) if (c != null && c !== false) e.append(c); return e; };
const field = (label, input, note) => el('label.field', {}, el('span', {}, label), input, note ? el('small', {}, note) : null);
const say = (msg, bad) => { const s = $('#say'); s.textContent = msg; s.className = bad ? 'bad' : ''; s.hidden = !msg; clearTimeout(say.t); if (!bad) say.t = setTimeout(() => s.hidden = true, 6000); };
const tidyId = s => s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^a-z0-9]+/g, '_').replace(/^_+|_+$/g, '').slice(0, 24);
const ini = s => { const o = {}; let sec = ''; for (const l of s.split(/\r?\n/)) { const h = l.match(/^\s*\[(.+?)\]/); if (h) { sec = h[1]; o[sec] = o[sec] || {}; continue; } const m = l.match(/^\s*([^;=\s][^=]*?)\s*=\s*(.*?)\s*$/); if (m) (o[sec] = o[sec] || {})[m[1]] = m[2]; } return o; };
const bytes = s => { const o = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) o[i] = s.charCodeAt(i) < 256 ? s.charCodeAt(i) : 63; return o; }; // the game reads one byte for each letter
const str = b => { let s = ''; for (let i = 0; i < b.length; i += 8192) s += String.fromCharCode(...b.subarray(i, i + 8192)); return s; };

// ---- where files come from and go to
class Handles { // Edge, Chrome: reads and writes the folder itself
  constructor(root) { this.root = root; this.writes = true; }
  async dir(path, create) { let d = this.root; for (const p of path.split('/').filter(Boolean)) d = await d.getDirectoryHandle(p, { create }); return d; }
  async read(path) { try { const i = path.lastIndexOf('/'), d = await this.dir(path.slice(0, i + 1)), f = await (await d.getFileHandle(path.slice(i + 1))).getFile(); return new Uint8Array(await f.arrayBuffer()); } catch (e) { if (e.name === 'NotFoundError' || e.name === 'TypeMismatchError') return null; throw e; } }
  async list(path) { const o = []; try { for await (const [name, h] of (await this.dir(path)).entries()) o.push({ name, dir: h.kind === 'directory' }); } catch (e) { if (e.name !== 'NotFoundError') throw e; } return o; }
  async write(path, data) { const i = path.lastIndexOf('/'), d = await this.dir(path.slice(0, i + 1), true), w = await (await d.getFileHandle(path.slice(i + 1), { create: true })).createWritable(); await w.write(data); await w.close(); }
  async remove(path) { const i = path.lastIndexOf('/'); await (await this.dir(path.slice(0, i + 1))).removeEntry(path.slice(i + 1)); }
}
class Files { // other browsers: reads the chosen folder, what is made is collected for a ZIP
  constructor(list) { this.map = new Map(); this.made = new Map(); this.writes = false; for (const f of list) { const p = (f.webkitRelativePath || f.name).split('/').slice(1).join('/'); this.map.set(p.toLowerCase(), f); } }
  async read(path) { const k = path.toLowerCase(); if (this.made.has(path)) return this.made.get(path); const f = this.map.get(k); return f ? new Uint8Array(await f.arrayBuffer()) : null; }
  async list(path) { const o = new Map(), p = path.toLowerCase().replace(/\/?$/, '/'); const add = (k, name) => { if (!k.startsWith(p)) return; const r = name.slice(p.length).split('/'); o.set(r[0].toLowerCase(), { name: r[0], dir: r.length > 1 }); }; for (const [k, f] of this.map) add(k, (f.webkitRelativePath || f.name).split('/').slice(1).join('/')); for (const k of this.made.keys()) add(k.toLowerCase(), k); return [...o.values()]; }
  async write(path, data) { this.made.set(path, data); zipButton(); }
  async remove(path) { this.made.delete(path); zipButton(); }
}
K.Handles = Handles; K.Files = Files; K.backend = null; K.mod = null; // K.mod = {id, name, version, author}
const OWN = 'mods/remastered/';
// Only the folder of the chosen mod is ever written
const modPath = p => { if (!K.mod || !/^[a-z0-9_]{1,24}$/.test(K.mod.id) || K.mod.id === 'remastered') throw Error(T('First choose or create a mod.', 'Wähle zuerst eine Mod oder lege eine an.')); if (/(^|\/)\.\.?(\/|$)|\\/.test(p)) throw Error('path'); return 'mods/' + K.mod.id + '/' + p; };
const save = (p, data) => K.backend.write(modPath(p), typeof data === 'string' ? bytes(data) : data);
const saveInfo = async () => { const path = 'mod.json', old = await K.backend.read(modPath(path)); let j = {}; if (old) try { j = JSON.parse(new TextDecoder().decode(old)); } catch { } Object.assign(j, { id: K.mod.id, name: K.mod.name, version: K.mod.version || '1.0.0' }); if (K.mod.author) j.author = K.mod.author; if (!j.base) j.base = '1.0'; if (j.priority === undefined) j.priority = 100; await K.backend.write(modPath(path), new TextEncoder().encode(JSON.stringify(j, null, 2) + '\n')); };

async function connect(b) {
  const has = await b.read('mods/remastered/mod.json'), list = await b.read('mods/enabled.txt'); if (!has && !await b.read('engine/recipe.txt')) { say(T('This is not the game folder. Choose the folder with the launcher in it, where "mods" and "data" are too.', 'Das ist nicht der Spielordner. Wähle den Ordner, in dem der Launcher liegt und auch „mods“ und „data“.'), true); return false; }
  K.remaster = !has ? '' : list && /^\s*remastered\s*=\s*0/m.test(str(list)) ? 'off' : 'on'; if (!has && !K.page) K.page = 'code';
  K.backend = b; await listMods(); $('#start').hidden = true; $('#work').hidden = false; await show(K.page || 'costume'); if (K.remaster === 'off') say(T('The Remaster is switched off in the launcher. You can work here, but costumes, figures, webs and side jobs only show up in the game when it is on.', 'Der Remaster ist im Launcher ausgeschaltet. Du kannst hier arbeiten, aber Kostüme, Figuren, Netze und Aufgaben erscheinen im Spiel nur, wenn er an ist.'), true); else if (has && !(await b.list('data/packs/pc')).length) say(T('The game data is not prepared yet. Start the game once with the launcher, then the 3D figure works too.', 'Die Spieldaten sind noch nicht vorbereitet. Starte das Spiel einmal mit dem Launcher, dann geht auch die 3D-Figur.'), true); return true;
}
K.connect = connect;
const memory = (go, value) => new Promise(done => { try { const r = indexedDB.open('usm-modkit', 1); r.onupgradeneeded = () => r.result.createObjectStore('k'); r.onerror = () => done(null); r.onsuccess = () => { const s = r.result.transaction('k', go).objectStore('k'), q = value ? s.put(value, 'root') : s.get('root'); q.onsuccess = () => done(q.result); q.onerror = () => done(null); }; } catch { done(null); } });
async function choose() {
  try {
    if (window.showDirectoryPicker) { let h = await memory('readonly'); if (h && await h.requestPermission({ mode: 'readwrite' }).catch(() => '') === 'granted' && await connect(new Handles(h))) return; h = await showDirectoryPicker({ id: 'usm', mode: 'readwrite' }); if (await connect(new Handles(h))) memory('readwrite', h); }
    else $('#folder').click();
  } catch (e) { if (e.name !== 'AbortError') say(e.message, true); }
}
async function other() { try { const h = await showDirectoryPicker({ mode: 'readwrite' }); if (await connect(new Handles(h))) memory('readwrite', h); } catch (e) { if (e.name !== 'AbortError') say(e.message, true); } }
function zipButton() { const z = $('#zip'), n = K.backend && K.backend.made ? K.backend.made.size : 0; z.hidden = !n; z.textContent = T('Download ZIP', 'ZIP laden') + ` (${n})`; }
const download = (name, data, type) => { const a = el('a', { href: URL.createObjectURL(new Blob([data], { type: type || 'application/octet-stream' })), download: name }); a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 60000); };

// ---- mods
async function listMods(pick) {
  const all = []; for (const e of await K.backend.list('mods')) if (e.dir && e.name !== 'remastered' && /^[a-z0-9_]{1,24}$/.test(e.name)) { const j = await K.backend.read('mods/' + e.name + '/mod.json'); if (j) try { const o = JSON.parse(new TextDecoder().decode(j)); all.push({ id: e.name, name: o.name || e.name, version: o.version, author: o.author, code: !!(o.dll || o.exe || o.code) }); } catch { } }
  K.mods = all; const s = $('#mod'); s.replaceChildren(el('option', { value: '' }, T('- choose a mod -', '- Mod wählen -')), ...all.map(m => el('option', { value: m.id }, m.name)), el('option', { value: '+' }, T('+ New mod ...', '+ Neue Mod ...'))); let last = pick; try { last = last || localStorage.modkitMod; } catch { } K.mod = all.find(m => m.id === last) || (all.length === 1 ? all[0] : null); s.value = K.mod ? K.mod.id : '';
}
function newMod() {
  const name = el('input', { placeholder: T('My first mod', 'Meine erste Mod'), maxLength: 40 }), who = el('input', { maxLength: 40 }), id = el('code', {}, '...'); name.oninput = () => id.textContent = tidyId(name.value) || '...';
  ask(T('New mod', 'Neue Mod'), [field(T('Name', 'Name'), name), field(T('Made by (optional)', 'Von wem (freiwillig)'), who), el('p.small', {}, T('Folder: mods/', 'Ordner: mods/'), id)], T('Create', 'Anlegen'), async () => { const i = tidyId(name.value); if (!i) throw Error(T('Please type a name.', 'Bitte einen Namen eingeben.')); if (i === 'remastered' || (await K.backend.list('mods')).some(e => e.name.toLowerCase() === i)) throw Error(T('A folder with this name is already there.', 'Einen Ordner mit diesem Namen gibt es schon.')); K.mod = { id: i, name: name.value.trim(), version: '1.0.0', author: who.value.trim() }; await saveInfo(); remember(); await listMods(i); show(K.page); say(T('Your mod is created. Now make something for it.', 'Deine Mod ist angelegt. Jetzt füll sie mit etwas.')); });
}
const remember = () => { try { localStorage.modkitMod = K.mod ? K.mod.id : ''; } catch { } };
function ask(title, content, yes, go) {
  const d = el('dialog'), bad = el('p.bad'), f = el('form', { method: 'dialog' }, el('h2', {}, title), ...content, bad, el('div.row', {}, el('button.main', { type: 'submit' }, yes), el('button', { type: 'button', onclick: () => d.close() }, T('Cancel', 'Abbrechen')))); f.onsubmit = async e => { e.preventDefault(); try { await go(); d.close(); } catch (x) { bad.textContent = x.message; } }; d.onclose = () => { d.remove(); if (K.mod == null) $('#mod').value = ''; else $('#mod').value = K.mod.id; }; d.append(f); document.body.append(d); d.showModal(); return d;
}

// ---- pages
K.pages = K.pages || {}; const PAGES = [['costume', 'Costume', 'Kostüm'], ['figures', 'Figures', 'Figuren'], ['people', 'Passers-by', 'Passanten'], ['webs', 'Webs', 'Netze'], ['textures', 'Textures', 'Texturen'], ['jobs', 'Side jobs', 'Aufgaben'], ['code', 'Code', 'Code'], ['check', 'Check and share', 'Prüfen und teilen']];
async function show(name) {
  K.page = name; const m = $('#page'); if (K.leave) { K.leave(); K.leave = null; } for (const b of document.querySelectorAll('nav button')) b.classList.toggle('on', b.dataset.p === name); m.replaceChildren(el('p', {}, T('Loading ...', 'Lade ...')));
  if (K.remaster === '' && !['code', 'check'].includes(name)) { m.replaceChildren(el('div.card', {}, el('h2', {}, T('This page needs the Remaster', 'Diese Seite braucht den Remaster')), el('p', {}, T('Costumes, webs and side jobs are things of the mod "Ultimate Spider-Man Remastered", and the pages for figures and textures show its pictures. The mod is not in this game folder. Launcher, "Mods", "Add a mod", then choose this folder again.', 'Kostüme, Netze und Aufgaben gehören zur Mod „Ultimate Spider-Man Remastered“, und die Seiten für Figuren und Texturen zeigen deren Bilder. Die Mod liegt nicht in diesem Spielordner. Launcher, „Mods“, „Mod hinzufügen“, dann hier den Ordner noch einmal wählen.')), el('p', {}, T('Mods with code work without it: page "Code".', 'Mods mit Code gehen auch ohne: Seite „Code“.')))); return; }
  try { const p = await K.pages[name](); if (K.page === name) m.replaceChildren(...[p].flat()); } catch (e) { console.error(e); m.replaceChildren(el('p.bad', {}, e.message)); }
}
function frame() {
  document.documentElement.lang = K.lang; $('#title').textContent = T('Mod kit', 'Mod-Baukasten'); $('#open').textContent = T('Choose the game folder', 'Spielordner wählen'); $('#other').textContent = T('Another folder', 'Anderer Ordner'); $('#other').hidden = !window.showDirectoryPicker;
  $('#hello').innerHTML = T('<b>Make your own costumes, figures, webs, textures and side jobs.</b> Choose the folder of the game: the one with the launcher in it. "mods" and "data" are there too. The kit reads its templates there and only ever writes into the folder of your own mod. Nothing leaves this computer.', '<b>Mach eigene Kostüme, Figuren, Netze, Texturen und Aufgaben.</b> Wähle den Spielordner: den mit dem Launcher. Dort liegen auch „mods“ und „data“. Der Baukasten liest dort seine Vorlagen und schreibt nur in den Ordner deiner eigenen Mod. Nichts verlässt diesen Computer.');
  $('#browser').textContent = window.showDirectoryPicker ? '' : T('This browser cannot write into folders. You get a ZIP at the end and unpack it into "mods". With Edge or Chrome the kit saves directly.', 'Dieser Browser kann nicht in Ordner schreiben. Du bekommst am Ende ein ZIP und entpackst es in „mods“. Mit Edge oder Chrome speichert der Baukasten direkt.');
  $('nav').replaceChildren(...PAGES.filter(p => K.pages[p[0]]).map(p => el('button', { 'data-p': p[0], onclick: () => show(p[0]) }, T(p[1], p[2])))); $('#guide').textContent = T('Guide', 'Anleitung'); $('#language').textContent = german() ? 'English' : 'Deutsch'; zipButton();
}
K.start = () => {
  $('#open').onclick = choose; $('#other').onclick = other; $('#folder').onchange = e => connect(new Files([...e.target.files])); $('#zip').onclick = () => download((K.mod ? K.mod.id : 'mod') + '.zip', K.zip([...K.backend.made].map(([p, d]) => [p.replace(/^mods\//, ''), d]).sort()), 'application/zip');
  $('#mod').onchange = e => { if (e.target.value === '+') return newMod(); K.mod = K.mods.find(m => m.id === e.target.value) || null; remember(); show(K.page); };
  $('#language').onclick = async () => { K.lang = german() ? 'en' : 'de'; try { localStorage.modkitLang = K.lang; } catch { } frame(); if (K.backend) { await listMods(K.mod && K.mod.id); show(K.page); } }; frame();
  window.addEventListener('beforeunload', e => { if (K.dirty && K.dirty()) e.preventDefault(); });
};
// ---- pictures
const canvasOf = im => { const c = el('canvas', { width: im.w, height: im.h }); c.getContext('2d').putImageData(new ImageData(im.data, im.w, im.h), 0, 0); return c; };
const pictureOf = async (file, w, h) => { const b = await createImageBitmap(file, { premultiplyAlpha: 'none' }), c = el('canvas', { width: w || b.width, height: h || b.height }), g = c.getContext('2d', { willReadFrequently: true }); g.imageSmoothingQuality = 'high'; g.drawImage(b, 0, 0, c.width, c.height); const d = g.getImageData(0, 0, c.width, c.height); return { w: c.width, h: c.height, data: d.data, was: [b.width, b.height] }; };
const pngOf = im => new Promise(r => canvasOf(im).toBlob(async b => r(new Uint8Array(await b.arrayBuffer())), 'image/png'));
const pick = accept => new Promise(r => { const i = el('input', { type: 'file', accept: accept || 'image/*' }); i.onchange = () => r(i.files[0] || null); i.click(); });
Object.assign(K, { $, T, el, field, say, tidyId, ini, bytes, str, OWN, save, saveInfo, modPath, ask, show, download, canvasOf, pictureOf, pngOf, pick, listMods });
})(window.KIT = window.KIT || {});
