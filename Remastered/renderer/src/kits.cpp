// Vehicles, made ready beside the pictures: a thread of its own reads a file and works everything out (no card, no shared lists), then step() takes it over in small pieces, for a fixed time in each picture. Without a request before (viewer) the same is done at once.
#include "props.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <stdexcept>
static std::vector<char> whole_(const std::string& f) { std::vector<char> v; FILE* h = fopen(usm_over(f).c_str(), "rb"); if (!h) return v; fseek(h, 0, SEEK_END); long n = ftell(h); if (n > 0) v.resize(n); fseek(h, 0, SEEK_SET); if (!v.empty()) v.resize(fread(v.data(), 1, v.size(), h)); fclose(h); opening.read += v.size(); return v; }
static double clock_() { LARGE_INTEGER a, b; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&b); return a.QuadPart * 1000. / b.QuadPart; }

struct Kit {
    std::string key, name, error; bool special = false, on = false; std::vector<Material> mats; std::vector<std::string> pics; /* of the materials */ std::map<uint32_t, std::vector<uint8_t>> files; std::string packName; std::shared_ptr<Pack> pack;
    std::vector<Vertex> v; std::vector<uint32_t> i; // all meshes one behind the other; id = material of the kit | step << 16
    Props::NewCar car; Props::Special s;
    int phase = 0; size_t at = 0; int mat0 = 0; uint32_t obj0 = 0, v0 = 0, i0 = 0; std::vector<int> tex;
    uint32_t add(const std::vector<Vertex>& a, const std::vector<uint32_t>& b) { for (auto x : b) if (x >= a.size()) throw std::runtime_error("index out of range"); uint32_t f = (uint32_t)i.size(); std::vector<uint32_t> to(a.size(), ~0u); for (auto x : b) { if (to[x] == ~0u) to[x] = (uint32_t)v.size(), v.push_back(a[x]); i.push_back(to[x]); } return f; } /* only the corners that are used: the body does not carry those of its wheels */
};
struct Reader { std::vector<char>& b; size_t o, end; Reader(std::vector<char>& b_, size_t o_) : b(b_), o(o_), end(b_.size()) {} void need(uint64_t n) { if (o > end || n > end - o) throw std::runtime_error("cut off"); }
    uint32_t u() { need(4); uint32_t x; memcpy(&x, &b[o], 4); o += 4; return x; } float f() { need(4); float x; memcpy(&x, &b[o], 4); o += 4; return x; } V3 v() { V3 a; a.x = f(); a.y = f(); a.z = f(); return a; } std::string t(size_t n) { need(n); std::string s(&b[o], strnlen(&b[o], n)); o += n; return s; } };
static uint32_t least_(uint32_t n, uint64_t each, Reader& q) { q.need(n * each); return n; } // a number out of a file, checked before memory is taken for it

// cars\baked\<kind>.ucar, made by tools\bake.js. One mesh for all cars of a kind, whatever their paint: see dress()
static void read_car(Props& P, Kit& k) {
    auto b = whole_(side_file(P.root, "cars/baked/" + k.name + ".ucar")); if (b.size() < 24) throw std::runtime_error("no file, or it is empty"); Reader q(b, 8); auto& c = k.car;
    uint32_t nm = q.u(), nl = q.u(); if (nl > 3) throw std::runtime_error("damaged"); c.ground = q.f(); uint32_t np = least_(q.u(), 16, q); std::vector<int> isw(np, -1); { int w = 0; for (auto& x : isw) if (q.t(16).compare(0, 5, "wheel") == 0) x = w++; } std::vector<int> kd; std::vector<std::string> mn; least_(nm, 36, q);
    for (uint32_t i = 0; i < nm; i++) { auto n = q.t(16); Material m; m.cls = C_CAR; m.r = q.f(); m.g = q.f(); m.b = q.f(); uint32_t w = q.u(); float e = q.f(); m.emit = e * (k.on || w >= 7 ? 1.f : 0.f); m.flags = 1024 | w << 11; if (n == "paint") m.flags |= 2097152, c.paint = (int)i; kd.push_back(w & 7); mn.push_back(n); k.mats.push_back(m); }
    for (uint32_t l = 0; l < nl; l++) { uint32_t nd = q.u(), nv = q.u(), ni = q.u(); q.need(nd * 16ull + nv * 28ull + ni * 4ull); std::vector<std::array<uint32_t, 4>> ds(nd); for (auto& d : ds) { for (auto& x : d) x = q.u(); if (d[0] >= nm || d[3] >= np || d[1] + (uint64_t)d[2] > ni) throw std::runtime_error("damaged"); }
        std::vector<Vertex> v(nv); std::vector<uint32_t> vm(nv, 0), ix(ni); size_t vo = q.o; q.o += nv * 28ull; for (auto& x : ix) { x = q.u(); if (x >= nv) throw std::runtime_error("damaged"); } size_t e = q.o; for (auto& d : ds) for (uint32_t i = 0; i < d[2]; i++) vm[ix[d[1] + i]] = d[0]; q.o = vo;
        for (uint32_t i = 0; i < nv; i++) { v[i].p = q.v(); c.half.x = std::max(c.half.x, fabsf(v[i].p.x)); c.half.z = std::max(c.half.z, fabsf(v[i].p.z)); V3 n = q.v(); float a = q.f(); v[i].nrm = oct(n); v[i].u = v[i].v = 0; if (int kk = nm ? kd[vm[i]] : 0; kk == 3 || kk == 4 || kk == 6) P.lamp_role(k.name, mn[vm[i]].c_str(), l, v[i].p, v[i].u, v[i].v); uint32_t g = (uint32_t)(std::clamp(a, 0.f, 1.f) * 255); v[i].col = 0xff000000 | g << 16 | g << 8 | g; v[i].id = vm[i] | l << 16; } q.o = e;
        std::vector<uint32_t> solid, glass; std::vector<std::vector<uint32_t>> wh(np); for (auto& d : ds) { auto& t = isw[d[3]] >= 0 ? wh[isw[d[3]]] : kd[d[0]] == 2 ? glass : solid; t.insert(t.end(), ix.begin() + d[1], ix.begin() + d[1] + d[2]); }
        for (uint32_t w = 0; w < np; w++) if (!wh[w].empty()) { if (c.w.size() <= w) c.w.resize(w + 1); auto& W = c.w[w]; V3 a{1e9f, 1e9f, 1e9f}, z = a * -1.f; for (auto i : wh[w]) { V3 p = v[i].p; a = {std::min(a.x, p.x), std::min(a.y, p.y), std::min(a.z, p.z)}; z = {std::max(z.x, p.x), std::max(z.y, p.y), std::max(z.z, p.z)}; } if (!l) W.piv = (a + z) * .5f, W.r = (z.y - a.y) * .5f; std::vector<Vertex> t; std::vector<uint32_t> id(nv, ~0u), out; for (auto i : wh[w]) { if (id[i] == ~0u) { id[i] = (uint32_t)t.size(); t.push_back(v[i]); t.back().p = v[i].p - W.piv; } out.push_back(id[i]); } W.l[l].push_back({k.add(t, out), (uint32_t)out.size(), {}, 1, 0}); }
        std::vector<uint32_t> all = solid; all.insert(all.end(), glass.begin(), glass.end()); uint32_t f0 = k.add(v, all); c.l[l].push_back({f0, (uint32_t)solid.size(), {}, 1, 0}); if (!glass.empty()) c.l[l].push_back({f0 + (uint32_t)solid.size(), (uint32_t)glass.size(), {}, 1, 5}); }
    if (c.l[0].empty()) throw std::runtime_error("no mesh in it");
}
// special\<name>.uspc, made by tools\assemble.js: refined game meshes with their textures and own parts
static void read_special(Props& P, Kit& k) {
    const bool isle = k.name.rfind("liberty/", 0) == 0; /* pieces of the statue island */ auto b = whole_(side_file(P.root, (isle ? "liberty/out/" + k.name.substr(8) : "cars/special/" + k.name) + ".uspc")); if (b.size() < 60 || memcmp(b.data(), "USP2", 4)) throw std::runtime_error("no file, or not one of ours"); Reader q(b, 4); auto& S = k.s;
    k.packName = q.t(48); S.ground = q.f(); std::vector<int> kd; std::vector<std::string> mn; uint32_t nm = least_(q.u(), 164, q);
    for (uint32_t i = 0; i < nm; i++) { mn.push_back(q.t(48)); q.t(48); std::string t = q.t(48); Material m; m.cls = C_CAR; m.r = q.f(); m.g = q.f(); m.b = q.f(); uint32_t w = q.u(); float e = q.f(); m.emit = k.on || (w & 7) == 7 ? e : 0; m.flags = 1024 | w << 11 | (w == 11 || w == 19 ? 2 : 0) | (isle ? 262144 : 0); kd.push_back(w); k.pics.push_back(t); k.mats.push_back(m); }
    S.turns.resize(least_(q.u(), 20, q)); for (auto& t : S.turns) { t.piv = q.v(); t.axis = q.u(); t.speed = q.f(); } auto& tv = S.turns; S.parts.resize(tv.size()); float far_ = 0;
    for (int l = 0; l < 3; l++) { uint32_t nd = q.u(), nv = q.u(), ni = q.u(); q.need(nd * 16ull + nv * 32ull + ni * 4ull); std::vector<std::array<uint32_t, 4>> ds(nd); for (auto& d : ds) { for (auto& x : d) x = q.u(); if (d[0] >= nm || d[3] > tv.size() || d[1] + (uint64_t)d[2] > ni) throw std::runtime_error("damaged"); }
        std::vector<Vertex> v(nv); size_t vo = q.o; q.o += nv * 32ull; std::vector<uint32_t> ix(ni); for (auto& x : ix) { x = q.u(); if (x >= nv) throw std::runtime_error("damaged"); } size_t e = q.o; q.o = vo;
        for (auto& x : v) { x.p = q.v(); far_ = std::max(far_, len(x.p)); x.nrm = oct(norm(q.v())); x.u = q.f(); x.v = q.f(); x.col = ~0u; x.id = (uint32_t)l << 16; } q.o = e; for (auto& d : ds) for (uint32_t i = 0; i < d[2]; i++) { auto& x = v[ix[d[1] + i]]; x.id = d[0] | (uint32_t)l << 16; float a, z; if ((kd[d[0]] & 7) == 6 && k.name == "motorcycle" && P.lamp_role(k.name, mn[d[0]].c_str(), l, x.p, a, z)) x.col = 0xffffff | (uint32_t)a << 24; }
        std::vector<uint32_t> a, z; for (size_t t = 0; t < tv.size(); t++) { std::vector<uint32_t> id(nv, ~0u), ti; std::vector<Vertex> n; for (auto& d : ds) if (d[3] == t + 1) for (uint32_t i = 0; i < d[2]; i++) { uint32_t w = ix[d[1] + i]; if (id[w] == ~0u) { id[w] = (uint32_t)n.size(); n.push_back(v[w]); n.back().p = v[w].p - tv[t].piv; } ti.push_back(id[w]); } if (ti.empty()) continue; auto& M = S.parts[t]; (l == 0 ? M.draws : l == 1 ? M.lod1 : M.lod2).push_back({k.add(n, ti), (uint32_t)ti.size(), {}, 1, 0}); }
        for (auto& d : ds) { if (d[3]) continue; auto& t = kd[d[0]] == 2 || kd[d[0]] == 11 || kd[d[0]] == 19 ? z : a; t.insert(t.end(), ix.begin() + d[1], ix.begin() + d[1] + d[2]); } uint32_t na = (uint32_t)a.size(), nz = (uint32_t)z.size(); a.insert(a.end(), z.begin(), z.end()); uint32_t f0 = k.add(v, a); auto& out = l == 0 ? S.body.draws : l == 1 ? S.body.lod1 : S.body.lod2; if (na) out.push_back({f0, na, {}, 1, 0}); if (nz) out.push_back({f0 + na, nz, {}, 1, 5}); }
    S.body.big = std::max(1.f, far_ / 3.f); if (k.on && q.o + 8 <= b.size() && !memcmp(&b[q.o], "LITE", 4)) { q.o += 4; uint32_t n = least_(q.u(), 28, q); while (n--) { std::array<float, 7> x; for (auto& y : x) y = q.f(); S.lights.push_back(x); } }
}
static void read_kit(Props& P, Kit& k, bool ahead) { // ahead: pictures and pack as well, so that nothing is left to read
    try { if (k.special) read_special(P, k); else read_car(P, k);
        if (ahead) { if (!k.packName.empty()) k.pack = pack_open(P.s.packs, k.packName); for (auto& n : k.pics) if (!n.empty()) { uint32_t h = name_hash(n); if (k.files.count(h)) continue; char f[32]; snprintf(f, 32, "%08x.dds", h); std::vector<std::string> places; if (auto o = P.s.theirs.find(h); o != P.s.theirs.end()) places.push_back(o->second); for (auto& d : P.s.mods) places.push_back(d + f); for (auto& place : places) { auto b = whole_(place); if (b.size() >= 128) { k.files[h].assign(b.begin(), b.end()); break; } } } } }
    catch (const std::exception& e) { k.error = e.what(); }
}
// one piece on the way to the card; true when it is all there. most: corners and indices in one piece
static bool advance(Props& P, Kit& k, size_t most) {
    auto& s = P.s; auto& r = P.r; if (k.phase == 0) { if (!r.room(k.v.size(), k.i.size()) || s.mats.size() + k.mats.size() + 16 > Scene::MATS) { k.error = "no room for it"; return true; } if (!k.packName.empty() && !P.packs.count(k.packName)) { auto q = k.pack ? k.pack : pack_open(s.packs, k.packName); if (q) s.note_textures(q); else printf("no pack %s\n", k.packName.c_str()); P.packs[k.packName] = q; } k.phase = 1; return false; }
    if (k.phase == 1) { while (k.at < k.pics.size()) { size_t n = k.at++; if (k.pics[n].empty()) { k.tex.push_back(-1); continue; } uint32_t h = name_hash(k.pics[n]); const bool is = s.tex.count(h) != 0; if (auto f = k.files.find(h); f != k.files.end()) { if (!is) s.ahead[h] = std::move(f->second); k.files.erase(f); } int id = s.texture(h).id; if (id < 0) printf("no texture %s\n", k.pics[n].c_str()); k.tex.push_back(id); if (!is) return false; }
        k.mat0 = (int)s.mats.size(); for (size_t n = 0; n < k.mats.size(); n++) { auto m = k.mats[n]; if (n < k.pics.size() && !k.pics[n].empty()) { m.tex = m.night = k.tex[n]; if (m.tex < 0) m.r = m.g = m.b = .3f; } s.add_material(m); } k.obj0 = s.nobj; s.nobj += 3; k.v0 = r.vused; k.i0 = r.iused; r.vused += (uint32_t)k.v.size(); r.iused += (uint32_t)k.i.size(); k.at = 0; k.phase = 2; return false; }
    auto send = [&](auto& part, VkBuffer to, uint64_t at) { if (part.empty()) return; const uint64_t n = part.size() * sizeof part[0]; Buf b = r.g.buffer(n, true, part.data()); r.g.copy(b, [from = b.b, to, at, n](VkCommandBuffer c) { VkBufferCopy q{0, at, n}; vkCmdCopyBuffer(c, from, to, 1, &q); }); };
    if (k.phase == 2) { size_t n = std::min(most, k.v.size() - k.at); std::vector<Vertex> t(k.v.begin() + k.at, k.v.begin() + k.at + n); for (auto& x : t) x.id = (uint32_t)(k.mat0 + (x.id & 0xffff)) | ((k.obj0 + (x.id >> 16)) & 0xffff) << 16; send(t, r.vb.b, (k.v0 + (uint64_t)k.at) * sizeof(Vertex)); k.at += n; if (k.at == k.v.size()) k.phase = 3, k.at = 0; return false; }
    size_t n = std::min(most * 8, k.i.size() - k.at); std::vector<uint32_t> t(k.i.begin() + k.at, k.i.begin() + k.at + n); for (auto& x : t) x += k.v0; send(t, r.ib.b, (k.i0 + (uint64_t)k.at) * 4); k.at += n; return k.at == k.i.size();
}
void Props::install(Kit& k) {
    auto up = [&](std::vector<Draw>& d) { for (auto& x : d) x.first += k.i0; }; if (k.special) { auto& S = specials[k.key]; if (!k.error.empty()) { S.bad = true; return; } S = std::move(k.s); for (auto* m : {&S.body.draws, &S.body.lod1, &S.body.lod2}) up(*m); for (auto& p : S.parts) up(p.draws), up(p.lod1), up(p.lod2); return; }
    auto& c = ncars[k.key]; if (!k.error.empty()) return; /* an empty one: never tried again */ c = std::move(k.car); if (c.paint >= 0) c.paint += k.mat0; for (auto& d : c.l) up(d); for (auto& w : c.w) for (auto& d : w.l) up(d);
}
static std::string key_(const std::string& name, bool special, bool on) { return (special ? "special " : "") + name + (on ? "_1" : "_0"); }
int Props::have(const std::string& key, bool special) { if (special) { auto i = specials.find(key); return i == specials.end() ? 0 : i->second.bad ? -1 : 1; } auto i = ncars.find(key); return i == ncars.end() ? 0 : i->second.l[0].empty() ? -1 : 1; }
bool Props::now_(const std::string& name, bool special, bool on) { // at once, whatever is under way
    const std::string key = key_(name, special, on); if (int h = have(key, special)) return h > 0; std::shared_ptr<Kit> k; if (taking && taking->key == key) k = std::move(taking), taking = nullptr; else { k = std::make_shared<Kit>(); k->key = key; k->name = name; k->special = special; k->on = on; read_kit(*this, *k, false); }
    while (k->error.empty() && !advance(*this, *k, 1u << 30)) {} if (!k->error.empty()) tell(*k); install(*k); return have(key, special) > 0;
}
void Props::tell(const Kit& k) { std::string t = (k.special ? "special vehicle " : "car ") + k.name + " is left to the game: " + k.error; printf("%s\n", t.c_str()); said.push_back(t); }
Props::NewCar* Props::new_car(const std::string& kind, bool on) { return now_(kind, false, on) ? &ncars[key_(kind, false, on)] : nullptr; }
Props::Special* Props::special(const std::string& name, bool on) { return now_(name, true, on) ? &specials[key_(name, true, on)] : nullptr; }
std::string Props::car_kind(const std::string& kind, int variant) { char k[40]; snprintf(k, 40, "mod%d%d", variant % 3, variant / 3 % 3); return kind == "mod" ? std::string(k) + (variant >= 9 ? "_d" + std::to_string(variant / 9) : "") : kind + (variant ? "_d" + std::to_string(variant) : ""); }
int Props::ask(const std::string& name, bool special, bool on, bool first) {
    const std::string key = key_(name, special, on); if (int h = have(key, special)) return h; if (!first && asked.count(key)) return 0; if (first && hurried.count(key)) return 0; asked.insert(key); if (first) hurried.insert(key); if (taking && taking->key == key) return 0;
    if (!maker.joinable()) { float a, b; lamp_role("", "", 0, {}, a, b); /* reads its table here, the thread only looks into it */ maker = std::thread([this] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); work(); }); }
    { std::lock_guard<std::mutex> l(gate); auto i = std::find_if(todo.begin(), todo.end(), [&](auto& t) { return t->key == key; }); std::shared_ptr<Kit> k; if (i != todo.end()) k = *i, todo.erase(i); else { if (first && asked.count(key)) for (auto& d : done) if (d->key == key) return 0; if (reading == key) return 0; k = std::make_shared<Kit>(); k->key = key; k->name = name; k->special = special; k->on = on; } if (first) todo.push_front(k); else todo.push_back(k); } bell.notify_one(); return 0;
}
void Props::work() { for (;;) { std::shared_ptr<Kit> k; { std::unique_lock<std::mutex> l(gate); bell.wait(l, [&] { return stop_ || (!todo.empty() && done.size() < 2); }); if (stop_) return; k = todo.front(); todo.pop_front(); reading = k->key; } read_kit(*this, *k, true); std::lock_guard<std::mutex> l(gate); reading.clear(); done.push_back(k); } }
void Props::step(double ms) {
    double t0 = clock_(); do { if (!taking) { { std::lock_guard<std::mutex> l(gate); if (done.empty()) return; taking = done.front(); done.pop_front(); } bell.notify_one(); if (have(taking->key, taking->special)) { taking = nullptr; continue; } /* was needed at once meanwhile */ }
        double u0 = clock_(); int ph = taking->phase; bool all = !taking->error.empty() || advance(*this, *taking, 6000); static const bool loud = getenv("LOUD") != nullptr; if (loud && clock_() - u0 > .8) printf("%s: step %d took %.1f ms\n", taking->key.c_str(), ph, clock_() - u0); if (all) { if (!taking->error.empty()) tell(*taking); install(*taking); taking = nullptr; } } while (clock_() - t0 < ms);
}
void Props::prepare() { // all cars that are not damaged, the frequent ones first
    std::vector<std::string> n; for (auto d : {root + "cars/baked/", root + "../../cars/baked/"}) { std::error_code e; for (auto& f : std::filesystem::directory_iterator(d, e)) { auto s_ = f.path().stem().string(); if (f.path().extension() == ".ucar" && !(s_.size() > 3 && s_.compare(s_.size() - 3, 2, "_d") == 0)) n.push_back(s_); } if (!n.empty()) break; }
    auto rank = [](const std::string& a) { return !a.compare(0, 3, "mod") ? 0 : a == "taxi" ? 1 : !a.compare(0, 3, "suv") ? 2 : a == "police" ? 3 : 4; }; std::sort(n.begin(), n.end(), [&](auto& a, auto& b) { return rank(a) != rank(b) ? rank(a) < rank(b) : a < b; }); for (auto& k : n) if (Renderer::ROOMY || rank(k) < 4) ask(k, false, false, false); /* less room on Low and Medium: the rare ones only when they are asked for */
}
Props::~Props() { { std::lock_guard<std::mutex> l(gate); stop_ = true; } bell.notify_all(); if (maker.joinable()) maker.join(); }
