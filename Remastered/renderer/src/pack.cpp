#include "usm_replace.h"
#include "pack.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

static std::unordered_map<uint32_t, std::string> g_dict;
static std::string lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
uint32_t mat_tint(const Pack& p, uint32_t m, const std::string& sh) {
    if (sh != "smsimple" || m + 48 > p.b.size()) return 0xffffff; uint32_t r = 0;
    for (int i = 0; i < 3; i++) { float f = p.f(m + 28 + 4 * i); if (!(f >= 0 && f <= 1.001f)) return 0xffffff; r = r << 8 | (uint32_t)(std::min(f, 1.f) * 255 + .5f); } return r; }
uint32_t name_hash(const std::string& s) { uint32_t r = 0; for (char c : s) r = (uint8_t)tolower((unsigned char)c) + 33 * r; return r; }

static std::vector<uint8_t> slurp(const std::string& f) {
    std::vector<uint8_t> v; FILE* h = fopen(usm_over(f).c_str(), "rb"); if (!h) return v;
    fseek(h, 0, SEEK_END); v.resize(ftell(h)); fseek(h, 0, SEEK_SET); fread(v.data(), 1, v.size(), h); fclose(h); return v;
}
void dict_load(const std::string& packs) {
    auto v = slurp(packs + "string_hash_dictionary.txt"); size_t i = 0;
    while (i < v.size()) {
        size_t e = i; while (e < v.size() && v[e] != '\n') e++;
        std::string l((char*)&v[i], e - i); while (!l.empty() && (l.back() == '\r')) l.pop_back(); i = e + 1;
        if (l.size() > 11 && l[0] == '0' && l[1] == 'x' && l[10] == '\t') g_dict[strtoul(l.c_str() + 2, nullptr, 16)] = l.substr(11);
    }
}
const char* dict(uint32_t h) { auto i = g_dict.find(h); return i == g_dict.end() ? nullptr : i->second.c_str(); }

std::shared_ptr<Pack> pack_open(const std::string& packs, const std::string& name) {
    auto p = std::make_shared<Pack>(); p->name = name; p->b = slurp(packs + name + ".PCPACK"); if (p->b.size() < 0x400) return nullptr;
    uint32_t dir = p->u(0x18); p->base = p->u(0x1c); uint32_t m = dir + 16;
    auto al = [&](uint32_t q, uint32_t n) { uint32_t r = (q - dir) % n; return r ? q + n - r : q; };
    auto V = [&](int i) { return p->w(m + i * 8 + 4); };
    uint32_t q = al(m + 0x2BC, 8); q = al(q, 4) + 4 * V(0); q = al(q, 4); q = al(q, 8);
    for (int i = 0; i < V(1); i++, q += 16) p->res.push_back({p->u(q), p->u(q + 4), p->base + p->u(q + 8), p->u(q + 12)});
    q = al(q, 4);
    std::vector<Pack::Entry>* lists[13] = {};
    lists[2] = &p->tex; lists[3] = &p->meshfile; lists[7] = &p->matfile; lists[9] = &p->anim; lists[12] = &p->skel;
    for (int v = 2; v < 13; v++) {
        q = al(q, 8);
        for (int i = 0; i < V(v); i++, q += 12) if (lists[v]) lists[v]->push_back({p->u(q), p->u(q + 4) & 255, p->base + p->u(q + 8), p->u(q + 4) >> 8});
        q = al(q, 4);
    }
    return p;
}

static std::string fixed(const Pack& p, uint32_t o) {
    if (o + 32 > p.b.size()) return {}; char s[29] = {}; memcpy(s, &p.b[o + 4], 28);
    for (char* c = s; *c; c++) if ((unsigned char)*c < 32 || (unsigned char)*c > 126) return {}; return lower(s);
}

std::vector<SrcMesh> mesh_read(const Pack& p, const Pack::Entry& e) {
    std::vector<SrcMesh> out; uint32_t B = e.off; if (B + 0x20 > p.b.size() || memcmp(&p.b[B], "PCM ", 4)) return out;
    uint32_t nd = p.u(B + 8);
    // materials by name: in this file, else in any other file of the pack
    struct Mat { std::string shader, tex, tex2; uint32_t tint = 0xffffff; }; std::unordered_map<std::string, Mat> mats;
    auto collect = [&](const Pack::Entry& f) {
        uint32_t F = f.off; if (F + 0x20 > p.b.size() || memcmp(&p.b[F], "PCM ", 4)) return; uint32_t n = p.u(F + 8);
        for (uint32_t i = 0; i < n; i++) { uint32_t d = F + 0x20 + i * 12; if ((p.u(d) >> 24) != 1) continue; uint32_t mat = F + p.u(d + 4);
            auto str = [&](uint32_t o) { if (mat + o + 4 > p.b.size()) return std::string(); uint32_t v = p.u(mat + o); return v > 0x20 && v < f.size ? fixed(p, F + v) : std::string(); };
            Mat x; x.shader = str(4); bool interior = x.shader.find("interior") != std::string::npos || x.shader == "usfloor";
            x.tex = x.shader == "uscolorvol" ? "" : str(interior ? 28 : 96); if (x.shader == "usm_building" || x.shader == "usbuildingglass") x.tex2 = str(104);
            x.tint = mat_tint(p, mat, x.shader); mats.emplace(str(0), x); } };
    collect(e); if (mats.empty()) { for (auto& f : p.matfile) collect(f); for (auto& f : p.meshfile) if (&f != &e) collect(f); }
    for (uint32_t i = 0; i < nd; i++) {
        uint32_t d = B + 0x20 + i * 12; if ((p.u(d) >> 24) != 2) continue;
        uint32_t m = B + p.u(d + 4); SrcMesh me; me.name = fixed(p, B + p.u(m));
        me.nbones = p.u(m + 0x10); uint32_t bp = p.u(m + 0x14); me.nlods = p.u(m + 0x18);
        for (int k = 0; k < 3; k++) me.center[k] = p.f(m + 0x20 + k * 4); me.radius = p.f(m + 0x2c);
        if (me.nbones > 0 && me.nbones < 200 && bp) for (int k = 0; k < me.nbones * 16; k++) me.bones.push_back(p.f(B + bp + k * 4));
        uint32_t ns = p.u(m + 8), sl = B + p.u(m + 12);
        for (uint32_t s = 0; s < ns; s++) {
            uint32_t q = B + p.u(sl + s * 8 + 4), mat = B + p.u(q);
            SrcSection S; uint32_t prim = p.u(q + 0x28), ni = p.u(q + 0x2c), ip = B + p.u(q + 0x30), nv = p.u(q + 0x38), vp = B + p.u(q + 0x3c), st = p.u(q + 0x48);
            if (nv > 200000 || ni > 600000 || vp + (uint64_t)nv * st > p.b.size() || ip + 2ull * ni > p.b.size()) { printf("bad section %s\n", me.name.c_str()); continue; }
            S.stride = st;
            S.mat = fixed(p, mat); auto mi = mats.find(S.mat); if (mi != mats.end()) { S.shader = mi->second.shader; S.tex = mi->second.tex; S.tex2 = mi->second.tex2; S.tint = mi->second.tint; }
            for (uint32_t k = 0; k < nv; k++) {
                uint32_t v = vp + k * st; for (int c = 0; c < 3; c++) S.pos.push_back(p.f(v + c * 4));
                if (st == 60 || st == 64) {
                    for (int c = 3; c < 6; c++) S.nrm.push_back(p.f(v + c * 4));
                    S.uv.push_back(p.f(v + 48)); S.uv.push_back(p.f(v + 52)); S.col.push_back(p.u(v + 56));
                } else {
                    S.uv.push_back(st >= 20 ? p.f(v + 12) : 0); S.uv.push_back(st >= 20 ? p.f(v + 16) : 0);
                    S.col.push_back(st >= 24 ? p.u(v + 20) : 0xffffffff);
                    if (st == 32) { S.uv2.push_back(p.f(v + 24)); S.uv2.push_back(p.f(v + 28)); }
                }
            }
            std::vector<uint32_t> x(ni); for (uint32_t k = 0; k < ni; k++) x[k] = p.w(ip + k * 2); if (!ni) { ni = nv; x.resize(nv); for (uint32_t k = 0; k < nv; k++) x[k] = k; } // corners in order, no list
            auto tri = [&](uint32_t a, uint32_t b, uint32_t c) { if (a != b && b != c && a != c && a < nv && b < nv && c < nv) { S.idx.push_back(a); S.idx.push_back(b); S.idx.push_back(c); } };
            if (prim == 5) for (uint32_t k = 0; k + 2 < ni; k++) k & 1 ? tri(x[k], x[k + 1], x[k + 2]) : tri(x[k], x[k + 2], x[k + 1]);
            else for (uint32_t k = 0; k + 2 < ni; k += 3) tri(x[k], x[k + 2], x[k + 1]);
            me.secs.push_back(std::move(S));
        }
        out.push_back(std::move(me));
    }
    return out;
}

// Every absolute matrix in the scene resource belongs to an entity; the nearest name before it that is a mesh file is its mesh.
std::vector<Placed> placed_objects(const Pack& d, const Pack& arena) {
    std::vector<Placed> out; const Pack::Entry* r = nullptr; for (auto& e : d.res) if (e.type == 10) { r = &e; break; }
    if (!r) return out;
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (auto& e : d.meshfile) { const char* n = dict(e.hash); if (!n || strlen(n) != 3 || strncmp(n, d.name.c_str(), 2)) continue;
        for (auto& m : mesh_read(d, e)) for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], m.center[k] - m.radius); hi[k] = std::max(hi[k], m.center[k] + m.radius); } }
    auto find = [&](uint32_t h, const Pack*& from) -> std::string {
        const char* n = dict(h); if (!n) return {}; std::string s = n; if (s.find("COL") == 0 || s.find("_COL") != std::string::npos) return {};
        auto has = [&](const std::string& x) { uint32_t hh = name_hash(x); if (d.mesh(hh)) { from = &d; return true; } if (arena.mesh(hh)) { from = &arena; return true; } return false; };
        std::string b = s; while (!b.empty() && (isdigit((unsigned char)b.back()) || b.back() == '_')) b.pop_back();
        std::string s2 = s.size() > 3 && s[2] == '_' ? s.substr(3) : "", b2 = b.size() > 3 && b[2] == '_' ? b.substr(3) : "";
        for (auto& x : {s, b, s2, b2}) if (!x.empty() && has(x)) return x; return {};
    };
    uint32_t last = r->off;
    for (uint32_t q = r->off; q + 64 <= r->off + r->size; q += 4) {
        if (d.f(q + 60) != 1 || d.f(q + 12) != 0 || d.f(q + 28) != 0 || d.f(q + 44) != 0) continue;
        bool ok = true; for (int i = 0; i < 3 && ok; i++) { float a = d.f(q + i * 16), b = d.f(q + i * 16 + 4), c = d.f(q + i * 16 + 8); float l = sqrtf(a * a + b * b + c * c); ok = fabsf(l - 1) < 0.01f; }
        if (!ok) continue;
        float t[3] = {d.f(q + 48), d.f(q + 52), d.f(q + 56)};
        if (fabsf(t[0]) + fabsf(t[2]) < 12 || t[0] < lo[0] - 5 || t[0] > hi[0] + 5 || t[2] < lo[2] - 5 || t[2] > hi[2] + 5) continue;
        const Pack* from = nullptr; std::string n; { const char* near_ = nullptr; for (uint32_t k = q; k > last && k + 0xC0 > q && !near_; k -= 4) if (d.u(k - 4) > 0x100000) near_ = dict(d.u(k - 4)); if (near_ && strstr(near_, "PARKEDCAR")) { Placed P; P.mesh = "PARKEDCAR"; P.from = nullptr; memcpy(P.m, &d.b[q], 64); out.push_back(P); last = q + 64; continue; } }
        for (uint32_t k = q; k > last && k + 0x600 > q; k -= 4) { uint32_t h = d.u(k - 4); if (h > 0x100000) { n = find(h, from); if (!n.empty()) break; } }
        if (!n.empty()) { Placed P; P.mesh = n; P.from = from; memcpy(P.m, &d.b[q], 64); out.push_back(P); last = q + 64; }
    }
    return out;
}

const std::unordered_map<uint32_t, MatInfo>& pack_materials(const Pack& p) {
    static std::unordered_map<const Pack*, std::unordered_map<uint32_t, MatInfo>> all; auto f = all.find(&p); if (f != all.end()) return f->second; auto& out = all[&p];
    for (auto* l : {&p.matfile, &p.meshfile}) for (auto& e : *l) { uint32_t F = e.off; if (F + 0x20 > p.b.size() || memcmp(&p.b[F], "PCM ", 4)) continue; uint32_t n = p.u(F + 8);
        for (uint32_t i = 0; i < n; i++) { uint32_t d = F + 0x20 + i * 12; if ((p.u(d) >> 24) != 1) continue; uint32_t mat = F + p.u(d + 4); auto str = [&](uint32_t o) { uint32_t v = p.u(mat + o); return v > 0x20 && v < e.size ? fixed(p, F + v) : std::string(); };
            MatInfo x; x.name = str(0); x.shader = str(4); bool in = x.shader.find("interior") != std::string::npos || x.shader == "usfloor"; x.tex = x.shader == "uscolorvol" ? "" : str(in ? 28 : 96); if (x.shader == "usm_building" || x.shader == "usbuildingglass") x.tex2 = str(104); x.tint = mat_tint(p, mat, x.shader); out.emplace(name_hash(x.name), x); } }
    return out;
}
std::vector<Lego> lego_pieces(const Pack& d, const Pack& ar, const std::unordered_map<uint32_t, std::string>& nd, const std::unordered_map<uint32_t, std::string>& na) {
    std::vector<Lego> out; const Pack::Entry* r = nullptr; for (auto& e : d.res) if (e.type == 10) { r = &e; break; } if (!r) return out;
    struct B { uint32_t m = 0, nm = 0, nt = 0, np = 0, ok = 0; } best;
    for (uint32_t q = (r->off + 7) & ~7u; q + 0x20 < r->off + r->size; q += 4) { uint32_t nm = d.w(q + 16), nt = d.w(q + 18), np = d.w(q + 20); if (!nm || !np || nm > 600 || nt > 600 || np > 3000) continue; uint32_t x = q + 0x1f - r->off, m = x - x % 8 + r->off; if (m + 4ull * (nm + nt) + 32ull * np > r->off + r->size) continue;
        uint32_t ok = 0; for (uint32_t i = 0; i < nm; i++) { uint32_t h = d.u(m + 4 * i); if (nd.count(h) || na.count(h)) ok++; } if (ok > nm * .7f && ok > best.ok) best = {m, nm, nt, np, ok}; }
    uint32_t p0 = best.m + 4 * (best.nm + best.nt); for (uint32_t i = 0; i < best.np; i++) { uint32_t e = p0 + 32 * i, k = d.w(e + 24); if (k >= best.nm) continue; uint32_t h = d.u(best.m + 4 * k); Lego L{}; auto a = nd.find(h), b = na.find(h); if (a != nd.end()) L.mesh = a->second, L.from = &d; else if (b != na.end()) L.mesh = b->second, L.from = &ar; else continue;
        L.angle = d.w(e + 2) % 360; for (int j = 0; j < 3; j++) L.p[j] = d.f(e + 4 + j * 4); for (int j = 0; j < 4; j++) { uint32_t o = d.b[e + 28 + j]; if (o && o < best.nt) L.over[j] = d.u(best.m + 4 * (best.nm + o)); } out.push_back(L); }
    return out;
}
