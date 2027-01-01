// citystore write PACKS FILE | info FILE | check FILE LOG [DrawDistanceScale LodScale] | list FILE DISTRICT | near FILE X Z R
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "city_store.h"
#include "read.h"
#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <windows.h>
#include <psapi.h>
using namespace city_store;
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static uint64_t mix(const void* p, size_t n, uint64_t h = 0xcbf29ce484222325ull)  // 8 bytes at a time
{
    const uint8_t* b = static_cast<const uint8_t*>(p); for (; n >= 8; n -= 8, b += 8) { uint64_t v; memcpy(&v, b, 8); h = (h ^ v) * 0x9E3779B97F4A7C15ull; h ^= h >> 29; }
    for (; n; --n, ++b) h = (h ^ *b) * 0x100000001b3ull; return h ^ h >> 32;
}
struct vec { float x, y, z; };
static vec sub(vec a, vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static vec cross(vec a, vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float dot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

#include "order.h"
static uint32_t spread(uint32_t x) { x &= 0xffff; x = (x | x << 8) & 0xff00ff; x = (x | x << 4) & 0xf0f0f0f; x = (x | x << 2) & 0x33333333; return (x | x << 1) & 0x55555555; }

struct writer {
    std::string dir; std::map<std::string, std::unique_ptr<pack_file>> packs; std::vector<uint8_t> str; std::unordered_map<std::string, uint32_t> strs;
    std::vector<pack> P; std::vector<district> D; std::vector<group> G; std::vector<material> M; std::vector<texture> T; std::vector<uint32_t> F, I; std::vector<mesh> E; std::vector<submesh> S; std::vector<vertex> V; std::vector<part> A; std::vector<box> B; std::vector<far_box> FB; std::vector<light> L; world WO{};
    uint64_t source = 0; std::map<std::string, uint32_t> odd;
    uint32_t name(const std::string& s) { auto i = strs.find(s); if (i != strs.end()) return i->second; const uint32_t o = (uint32_t)str.size(); str.insert(str.end(), s.begin(), s.end()); str.push_back(0); return strs[s] = o; }
    pack_file* open(const std::string& n) {
        auto p = std::make_unique<pack_file>(); if (!p->open(dir, n)) return nullptr; p->index = (uint32_t)P.size(); P.push_back({name(n), (uint32_t)p->b.size()});
        source += mix(p->b.data(), p->b.size(), mix(n.data(), n.size())); return (packs[n] = std::move(p)).get(); }

    pack_file *arena = nullptr, *common = nullptr;                                           // CITY_ARENA and GAME, both always loaded in the game
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> tex_done; std::map<std::pair<uint32_t, uint64_t>, uint32_t> tex_same;
    // texture by the number of its name: pack of the district, then the shared one
    uint32_t tex(const pack_file& from, uint32_t h, const std::string& nm) {
        for (const pack_file* p : {&from, (const pack_file*)arena, (const pack_file*)common}) { auto f = p->tex_by.find(h); if (f == p->tex_by.end()) continue;
            auto key = std::make_pair(p->index, f->second); auto d = tex_done.find(key); if (d != tex_done.end()) return d->second;
            const entry& e = p->tex[f->second]; if (e.off + (uint64_t)e.size > p->b.size()) { ++odd["texture outside its pack"]; return NONE; }
            const uint64_t sum = mix(&p->b[e.off], e.size); const bool dds = e.size > 128 && !memcmp(&p->b[e.off], "DDS ", 4);
            if (dds) { auto s = tex_same.find({name(nm), sum}); if (s != tex_same.end()) return tex_done[key] = s->second; }
            texture t{name(nm), p->index, e.off, e.size}; t.sum = sum; const uint32_t at = (uint32_t)T.size(); tex_done[key] = at;
            if (dds) { t.height = p->u(e.off + 12); t.width = p->u(e.off + 16); t.mips = p->u(e.off + 28); t.format = p->u(e.off + 80) & 4 ? p->u(e.off + 84) : p->u(e.off + 88); tex_same[{t.name, sum}] = at; T.push_back(t); return at; }
            T.push_back(t); std::vector<uint32_t> fr; std::string l;                            // IFL: one name a line, a number behind it = how many frames
            for (uint32_t i = 0; i <= e.size; ++i) { const char c = i < e.size ? (char)p->b[e.off + i] : '\n'; if (c && c != '\n' && c != '\r') { l += (char)tolower((unsigned char)c); continue; }
                if (l.empty()) continue; int n = 1; const size_t sp = l.find_first_of(" \t"); if (sp != std::string::npos) { n = std::max(1, atoi(l.c_str() + sp)); l.resize(sp); }
                const size_t dot_ = l.rfind('.'); if (dot_ != std::string::npos) l.resize(dot_); if (l.empty()) continue; const uint32_t x = tex(from, name_hash(l), l); if (x == NONE) ++odd["frame of an animated texture not found: " + l]; for (int k = 0; k < n && k < 10000; ++k) fr.push_back(x); l.clear(); }
            T[at].first_frame = (uint32_t)F.size(); T[at].frame_count = (uint32_t)fr.size(); F.insert(F.end(), fr.begin(), fr.end()); return at; }
        return NONE; }

    std::map<std::string, uint32_t> mat_same; std::map<std::pair<uint32_t, uint32_t>, uint32_t> mat_done;  // (district pack, place) since the textures depend on the district
    uint32_t mat_at(const pack_file& from, const pack_file& p, uint32_t file, uint32_t m) {
        const auto key = std::make_pair(from.index << 8 | (p.index != from.index), m); auto d = mat_done.find(key); if (d != mat_done.end()) return d->second;
        material x{}; auto ref = [&](uint32_t o, uint32_t& h) { const uint32_t v = p.u(m + o); if (v <= 0x20 || file + v + 32 > p.b.size()) { h = 0; return std::string(); } h = p.u(file + v); return p.s(file + v + 4); };
        uint32_t h; const std::string nm = ref(0, h), sh = ref(4, h); x.name = name(nm); x.shader = name(sh); x.texture = x.texture2 = NONE; x.pack = p.index; x.layer = p.u(m + 24);
        for (int i = 0; i < 16; ++i) x.tint[i / 4][i % 4] = 1; for (int i = 0; i < 36; ++i) x.raw[i] = p.u(m + 4 * i);
        const bool in = sh.find("interior") != std::string::npos || sh == "usfloor", person = sh.rfind("usperson", 0) == 0, simple = !in && !person && sh != "uscolorvol" && sh != "uslod" && sh.rfind("usocean", 0) && sh.rfind("usmsimple", 0);
        const int base = in ? 28 : simple ? 96 : person ? 24 : 0;
        if (base) { uint32_t th; const std::string t = ref(base, th); if (th) x.texture = tex(from, th, t); if (x.texture == NONE) { x.flags |= M_NO_TEXTURE; if (th) ++odd["texture not found: " + t + " (" + sh + ")"]; } } else x.flags |= M_NO_TEXTURE;
        const int second = sh == "usm_building" || sh == "usbuildingglass" ? 104 : sh == "us_grunge" ? 112 : sh == "smshiny" ? 108 : sh == "usshinyinterior" ? 40 : 0;
        if (second) { uint32_t th; const std::string t = ref(second, th); if (th) x.texture2 = tex(from, th, t); }
        if (simple || sh == "uslod") for (int i = 0; i < 16; ++i) x.tint[i / 4][i % 4] = p.f(m + 28 + 4 * i);
        const bool family = simple && sh != "usstreet" && sh != "us_decal3d" && sh != "us_outline" && sh != "us_grunge" && sh != "usbuildingsimple" && sh != "usm_building" && sh != "usbuildingglass" && sh != "smshiny" && sh != "ussimpleprop";
        const int o = in ? -68 : 0;
        if (family || (in && sh != "usshinyinterior")) { if (p.u(m + 124 + o) == 2 && sh != "usfloor") x.flags |= M_TWO_SIDED; if (sh == "usfloor" ? 0 : p.u(m + 128 + o)) x.flags |= M_OVERLAY; }
        if (sh == "usbuildingsimple" && p.u(m + 124) == 2) x.flags |= M_TWO_SIDED;
        if (sh == "usstreet" && p.u(m + 124)) x.flags |= M_OVERLAY;
        // from here on: fields the drawing functions of the shaders read (0x00418C70, 0x00419790, 0x004169E0, 0x00407B30, 0x0041A6B0), see README
        const auto num = [&](uint32_t at) { const uint32_t v = p.u(m + at); return v < 0x20 ? v : 0u; }; const auto real = [&](uint32_t at) { const float f = p.f(m + at); return std::isfinite(f) && fabsf(f) > 1e-5f && fabsf(f) < 1e5f ? f : 0.f; };
        const bool glassy = sh.find("translucent") != std::string::npos, scrolls = (family || in) && sh != "usfloor" && sh != "usshinyinterior", square = sh == "usbuildingsimple";
        if (family || square || sh == "usstreet" || (in && sh != "usfloor" && sh != "usshinyinterior")) x.blend = num(112 + o);
        if (glassy && x.blend < 2) x.blend = MIX;
        if (sh == "us_decal3d") { if (num(104) == 2) x.blend = MIX; else x.flags |= M_SPECIAL; } if (sh == "uscolorvol") x.flags |= M_SPECIAL;
        if (x.blend >= MIX) x.flags |= M_BLEND;
        if (square && num(116)) x.flags |= M_OVERLAY;
        if (x.flags & M_OVERLAY) x.bias = sh == "usstreet" ? 1.f : glassy ? 4.f : square ? num(116) + 1.f : num(128 + o) + 1.f;
        if (sh != "us_outline" && sh != "us_decal3d" && sh != "smshiny" && sh != "usm_building" && sh != "usbuildingglass" && (simple || scrolls)) { if (num(104 + o)) x.flags |= M_CLAMP_U; if (num(108 + o)) x.flags |= M_CLAMP_V; }
        if (scrolls) { x.scroll[0] = real(116 + o); x.scroll[1] = real(120 + o); if (x.scroll[0] || x.scroll[1]) x.flags |= M_MOVES; if (glassy) x.sort_offset = real(132 + o); }
        if ((sh == "usstreet" && p.u(m + 116)) || (sh == "smshiny" && p.u(m + 116) == 2) || (sh == "ussimpleprop" && p.u(m + 124) == 2)) x.flags |= M_TWO_SIDED;
        if (p.u(m + 92)) x.flags |= M_TIME_FRAMES;
        if (sh == "us_outline" && p.u(m + 104)) { for (int i = 0; i < 3; ++i) x.outline[i] = p.f(m + 108 + 4 * i); x.outline[3] = std::max(1.f, p.f(m + 124)); }
        if (sh == "uslod") for (auto& t : x.tint) for (int i = 0; i < 3; ++i) t[i] *= .5f;      // done by the game when it loads (us_lod.cpp)
        if (!simple && !in) x.flags |= M_UNKNOWN;
        std::string k((char*)&x, sizeof x); { material y = x; y.pack = 0; y.raw[0] = y.raw[1] = y.raw[2] = y.raw[3] = 0; for (uint32_t& r : y.raw) { float f; memcpy(&f, &r, 4); if (r > 0x20 && r < 0x1000000) r = 1; } k.assign((char*)&y, sizeof y); }
        auto s = mat_same.find(k); if (s != mat_same.end()) return mat_done[key] = s->second;
        M.push_back(x); return mat_done[key] = mat_same[k] = (uint32_t)M.size() - 1; }
    uint32_t mat_by_name(const pack_file& from, uint32_t h) { for (const pack_file* p : {&from, (const pack_file*)arena}) { auto i = p->mat.find(h); if (i != p->mat.end()) return mat_at(from, *p, i->second.file, i->second.at); } return NONE; }

    std::map<std::pair<uint32_t, uint32_t>, uint32_t> mesh_done; std::unordered_multimap<uint64_t, uint32_t> mesh_same, geo_same; uint64_t shared_bytes = 0; double front[2] = {}; uint64_t src_tri = 0, flat_tri = 0;
    uint32_t mesh_at(const pack_file& from, const pack_file& p, uint32_t file, uint32_t m) {
        const auto key = std::make_pair(from.index << 8 | (p.index != from.index), m); auto d = mesh_done.find(key); if (d != mesh_done.end()) return d->second;
        mesh x{}; x.name = name(p.s(file + p.u(m) + 4)); x.pack = p.index; x.levels = p.u(m + 0x18); if (p.u(m + 0x10)) x.flags |= MESH_BONES;
        for (int k = 0; k < 3; ++k) { x.center[k] = p.f(m + 0x20 + 4 * k); x.lo[k] = 1e30f; x.hi[k] = -1e30f; } x.radius = p.f(m + 0x2c);
        struct one { std::vector<vertex> v; std::vector<uint32_t> i; submesh s; }; std::vector<one> subs;
        for (uint32_t s = 0, ns = p.u(m + 8), sl = file + p.u(m + 12); s < ns; ++s) {
            const uint32_t q = file + p.u(sl + 8 * s + 4), mn = file + p.u(q), prim = p.u(q + 0x28), ip = file + p.u(q + 0x30), nv = p.u(q + 0x38), vp = file + p.u(q + 0x3c), st = p.u(q + 0x48); uint32_t ni = p.u(q + 0x2c);
            if (vp + (uint64_t)nv * st > p.b.size() || ip + 2ull * ni > p.b.size() || st < 12) { ++odd["section not read"]; continue; }
            one w; w.s = {}; w.s.slot = NONE; const std::string mname = p.s(mn + 4); if (mname.size() && mname[0] >= '0' && mname[0] <= '3') w.s.slot = mname[0] - '0';
            // material: in this file, then in the pack, then in the shared pack
            w.s.material = NONE; for (uint32_t i = 0, c = p.u(file + 8); i < c && w.s.material == NONE; ++i) { const uint32_t k = file + 0x20 + 12 * i; if (p.u(k) >> 24 == 1 && p.u(file + p.u(file + p.u(k + 4))) == p.u(mn)) w.s.material = mat_at(from, p, file, file + p.u(k + 4)); }
            if (w.s.material == NONE) { auto i = p.mat.find(p.u(mn)); w.s.material = i != p.mat.end() ? mat_at(from, p, i->second.file, i->second.at) : mat_by_name(from, p.u(mn)); if (w.s.material == NONE) ++odd["material not found: " + mname]; }
            w.v.resize(nv); const bool full = st == 60 || st == 64; w.s.flags = (full ? S_NORMALS_FROM_FILE : 0) | (st == 32 ? S_HAS_UV2 : 0) | (st >= 24 ? S_HAS_COLOR : 0);
            if (st != 12 && st != 24 && st != 32 && st != 60 && st != 64) ++odd["corner of " + std::to_string(st) + " bytes"];
            for (uint32_t k = 0; k < nv; ++k) { const uint32_t a = vp + k * st; vertex& o = w.v[k]; o = {}; for (int c = 0; c < 3; ++c) o.p[c] = p.f(a + 4 * c); o.color = 0xffffffff;
                if (full) { for (int c = 0; c < 3; ++c) o.n[c] = (int16_t)lrintf(std::clamp(p.f(a + 12 + 4 * c), -1.f, 1.f) * 32767); memcpy(o.uv, &p.b[a + 48], 8); o.color = p.u(a + 56); }
                else { if (st >= 20) memcpy(o.uv, &p.b[a + 12], 8); if (st >= 24) o.color = p.u(a + 20); if (st == 32) memcpy(o.uv2, &p.b[a + 24], 8); } }
            std::vector<uint32_t> l(ni ? ni : nv); for (uint32_t k = 0; k < l.size(); ++k) l[k] = ni ? p.w(ip + 2 * k) : k; ni = (uint32_t)l.size();
            auto tri = [&](uint32_t a, uint32_t b, uint32_t c) { if (a == b || b == c || a == c) return; if (a >= nv || b >= nv || c >= nv) { ++odd["index outside"]; return; } w.i.insert(w.i.end(), {a, b, c}); };
            if (prim == 5) for (uint32_t k = 0; k + 2 < ni; ++k) k & 1 ? tri(l[k], l[k + 1], l[k + 2]) : tri(l[k], l[k + 2], l[k + 1]); else { if (prim != 4) ++odd["primitive " + std::to_string(prim)]; for (uint32_t k = 0; k + 2 < ni; k += 3) tri(l[k], l[k + 2], l[k + 1]); }
            src_tri += w.i.size() / 3; subs.push_back(std::move(w)); }
        // normals for the files without them: over the whole mesh, corners at the same place, faces at less than 40 degrees
        struct at { uint32_t s, t, c; }; std::map<std::array<float, 3>, std::vector<at>> same; std::vector<std::vector<vec>> fn(subs.size());
        auto P3 = [&](const one& w, uint32_t i) { const vertex& v = w.v[i]; return vec{v.p[0], v.p[1], v.p[2]}; };
        for (uint32_t s = 0; s < subs.size(); ++s) { one& w = subs[s]; const bool file_n = w.s.flags & S_NORMALS_FROM_FILE; fn[s].resize(w.i.size() / 3);
            for (uint32_t t = 0; t < fn[s].size(); ++t) { const vec a = P3(w, w.i[3 * t]), n = cross(sub(P3(w, w.i[3 * t + 1]), a), sub(P3(w, w.i[3 * t + 2]), a)); fn[s][t] = n; if (dot(n, n) == 0) ++flat_tri;
                if (file_n) { const int16_t* k = w.v[w.i[3 * t]].n; front[dot(n, {(float)k[0], (float)k[1], (float)k[2]}) < 0] += sqrtf(dot(n, n)); }
                else for (uint32_t c = 0; c < 3; ++c) { const vec q = P3(w, w.i[3 * t + c]); same[{q.x + 0.f, q.y + 0.f, q.z + 0.f}].push_back({s, t, c}); } } }
        std::vector<std::map<std::pair<uint32_t, uint64_t>, uint32_t>> made(subs.size()); std::vector<std::vector<vertex>> nv(subs.size()); std::vector<std::vector<uint32_t>> ni(subs.size()); for (uint32_t s = 0; s < subs.size(); ++s) ni[s].resize(subs[s].i.size());
        std::map<std::pair<uint32_t, uint32_t>, vec> cn;
        for (auto& [pos, l] : same) for (auto& a : l) { const vec n = fn[a.s][a.t]; const float len = sqrtf(dot(n, n)); vec sum{0, 0, 0}; for (auto& b : l) { const vec k = fn[b.s][b.t]; if (dot(n, k) >= 0.766044f * len * sqrtf(dot(k, k))) sum = {sum.x + k.x, sum.y + k.y, sum.z + k.z}; } const float q = sqrtf(dot(sum, sum)); cn[{a.s, 3 * a.t + a.c}] = q > 0 ? vec{sum.x / q, sum.y / q, sum.z / q} : vec{0, 1, 0}; }
        for (uint32_t s = 0; s < subs.size(); ++s) { one& w = subs[s]; for (uint32_t k = 0; k < w.i.size(); ++k) { vertex v = w.v[w.i[k]]; auto c = cn.find({s, k}); if (c != cn.end()) { v.n[0] = (int16_t)lrintf(c->second.x * 32767); v.n[1] = (int16_t)lrintf(c->second.y * 32767); v.n[2] = (int16_t)lrintf(c->second.z * 32767); }
                uint64_t nk = 0; memcpy(&nk, v.n, 6); auto [it, fresh] = made[s].try_emplace({w.i[k], nk}, (uint32_t)nv[s].size()); if (fresh) nv[s].push_back(v); ni[s][k] = it->second; }
            for (auto& v : nv[s]) for (int k = 0; k < 3; ++k) { x.lo[k] = std::min(x.lo[k], v.p[k]); x.hi[k] = std::max(x.hi[k], v.p[k]); } }
        if (x.lo[0] > x.hi[0]) for (int k = 0; k < 3; ++k) x.lo[k] = x.hi[k] = x.center[k];
        // same corners and triangles stand in the file once
        std::vector<submesh> out; for (uint32_t s = 0; s < subs.size(); ++s) { submesh k = subs[s].s; k.vertex_count = (uint32_t)nv[s].size(); k.index_count = (uint32_t)ni[s].size(); const size_t vb = nv[s].size() * sizeof(vertex), ib = ni[s].size() * 4;
            const uint64_t h = mix(ni[s].data(), ib, mix(nv[s].data(), vb)); bool have = false; auto r = geo_same.equal_range(h);
            for (auto i = r.first; i != r.second && !have; ++i) { const submesh& o = S[i->second]; if (o.vertex_count == k.vertex_count && o.index_count == k.index_count && !memcmp(V.data() + o.first_vertex, nv[s].data(), vb) && !memcmp(I.data() + o.first_index, ni[s].data(), ib)) { k.first_vertex = o.first_vertex; k.first_index = o.first_index; have = true; shared_bytes += vb + ib; } }
            if (!have) { k.first_vertex = (uint32_t)V.size(); k.first_index = (uint32_t)I.size(); V.insert(V.end(), nv[s].begin(), nv[s].end()); I.insert(I.end(), ni[s].begin(), ni[s].end()); if (k.index_count) geo_same.emplace(h, (uint32_t)(S.size() + out.size())); }
            out.push_back(k);
            if (!have && k.index_count) {} }
        // whole mesh the same as one before (the states of a district): take that one
        const uint64_t mh = mix(out.data(), out.size() * sizeof(submesh), x.name); auto r = mesh_same.equal_range(mh);
        for (auto i = r.first; i != r.second; ++i) { const mesh& o = E[i->second]; if (o.name != x.name || o.submesh_count != out.size() || memcmp(o.center, x.center, 16)) continue; bool eq = true; for (uint32_t s = 0; s < out.size() && eq; ++s) { submesh a = S[o.first_submesh + s]; a.mesh = 0; eq = !memcmp(&a, &out[s], sizeof a); } if (eq) { // the places noted for geometry of this one are not used
                for (auto j = geo_same.begin(); j != geo_same.end();) j = j->second >= S.size() ? geo_same.erase(j) : std::next(j); return mesh_done[key] = i->second; } }
        x.first_submesh = (uint32_t)S.size(); x.submesh_count = (uint32_t)out.size(); const uint32_t me = (uint32_t)E.size(); for (auto k : out) { k.mesh = me; S.push_back(k); } E.push_back(x); mesh_same.emplace(mh, me); return mesh_done[key] = me; }
    uint32_t mesh_by(const pack_file& from, uint32_t h) { for (const pack_file* p : {&from, (const pack_file*)arena}) { auto i = p->mesh.find(h); if (i != p->mesh.end()) return mesh_at(from, *p, i->second.file, i->second.at); } return NONE; }

    // Rule of the game's code at 0x00408A70: surfaces in the order it draws them, texture places and the split of every quad as there (checked with tools/boxcheck.js)
    uint32_t box_mesh(const pack_file& p, const box& b, const std::string& nm) {
        static std::map<std::vector<uint32_t>, uint32_t> have; std::vector<uint32_t> key{b.squares_x, b.squares_y, b.squares_z, b.flags, b.rows}; auto h = have.find(key); if (h != have.end()) return h->second;
        const uint32_t me = (uint32_t)E.size(); mesh x{}; x.name = name(nm); x.pack = p.index; x.flags = MESH_BOX; x.first_submesh = (uint32_t)S.size(); for (int k = 0; k < 3; ++k) { x.hi[k] = b.size[k] * .5f; x.lo[k] = -x.hi[k]; }
        const vec H{x.hi[0], x.hi[1], x.hi[2]}; const float nx = (float)b.squares_x, ny = (float)b.squares_y, nz = (float)b.squares_z; if (b.flags & BF_PARAPET) x.hi[1] += 1; x.radius = sqrtf(H.x * H.x + H.z * H.z + x.hi[1] * x.hi[1]);
        struct uvp { vec p; float u, v; }; submesh s{};
        auto begin = [&](uint32_t surface, uint32_t flags) { s = {}; s.mesh = me; s.material = NONE; s.slot = BOX_SLOT + surface; s.flags = flags; s.first_vertex = (uint32_t)V.size(); s.first_index = (uint32_t)I.size(); };
        auto end = [&] { s.vertex_count = (uint32_t)V.size() - s.first_vertex; s.index_count = (uint32_t)I.size() - s.first_index; if (s.index_count) { S.push_back(s); ++x.submesh_count; } };
        auto quad = [&](vec n, uvp q0, uvp q1, uvp q2, uvp q3) {                                 // split between q1 and q2
            const uint32_t o = (uint32_t)V.size() - s.first_vertex; for (const uvp& q : {q0, q1, q2, q3}) { vertex v{}; v.p[0] = q.p.x; v.p[1] = q.p.y; v.p[2] = q.p.z; v.uv[0] = q.u; v.uv[1] = q.v; if (s.flags & S_WINDOWS) { v.uv2[0] = q.u * .2f; v.uv2[1] = q.v * .2f; } v.color = 0xffffffff; v.n[0] = (int16_t)(n.x * 32767); v.n[1] = (int16_t)(n.y * 32767); v.n[2] = (int16_t)(n.z * 32767); V.push_back(v); }
            const bool turn = dot(cross(sub(q1.p, q0.p), sub(q2.p, q0.p)), n) < 0; for (uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) I.push_back(o + k); if (turn) { std::swap(I[I.size() - 5], I[I.size() - 4]); std::swap(I[I.size() - 2], I[I.size() - 1]); } };
        // corners in the order the game counts along the sides: +x, +z, -x, -z
        const vec C[4] = {{H.x, 0, -H.z}, {H.x, 0, H.z}, {-H.x, 0, H.z}, {-H.x, 0, -H.z}}; const vec N[4] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}}; const float w[4] = {nz, nx, nz, nx};
        auto at = [](vec c, float y) { return vec{c.x, y, c.z}; };
        const float e = b.flags & BF_EDGES ? .2f : 0; const bool par = b.flags & BF_PARAPET, cop = b.flags & BF_COPING;
        const float W[4][2] = {{0 - e, nz + e}, {nz + e, 0 - e}, {0 - e, nz + e}, {nz + e, 0 - e}};   // the front and back wall count with nz as well, which only fits square houses: so it is in the game
        for (int i = 0; i < 4; ++i) { const bool blank = b.flags >> ((i + 3) % 4) & 1; begin(blank ? B_WALL_BLANK : B_WALL_WINDOWS, blank ? 0 : S_WINDOWS); const vec a = C[i], c = C[(i + 1) % 4]; quad(N[i], {at(a, -H.y), W[i][0], ny}, {at(c, -H.y), W[i][1], ny}, {at(a, H.y), W[i][0], 0}, {at(c, H.y), W[i][1], 0}); end(); }
        if (par) { begin(B_PARAPET_OUTSIDE, 0); for (int i = 0; i < 4; ++i) { const vec a = C[i], c = C[(i + 1) % 4]; quad(N[i], {at(a, H.y), 4 * w[i], 1}, {at(c, H.y), 0, 1}, {at(a, H.y + 1), 4 * w[i], 0}, {at(c, H.y + 1), 0, 0}); } end();
            const float d = cop ? .3f : 0; auto in = [&](int i, float y) { const vec c = C[i % 4]; return vec{c.x > 0 ? c.x - d : c.x + d, y, c.z > 0 ? c.z - d : c.z + d}; };
            begin(B_PARAPET_INSIDE, 0); for (int i = 0; i < 4; ++i) quad({-N[i].x, 0, -N[i].z}, {in(i, H.y), 0, 0}, {in(i + 1, H.y), 4 * w[i], 0}, {in(i, H.y + 1), 0, 1}, {in(i + 1, H.y + 1), 4 * w[i], 1}); end(); }
        if (b.flags & BF_EDGES) { begin(B_CORNER_EDGE, S_BIAS_1); for (int i = 0; i < 4; ++i) for (int k = 0; k < 2; ++k) { const vec c = C[i]; vec d = c; const bool on_x = (i & 1) ? k == 0 : k == 1; if (on_x) d.z += c.z > 0 ? -1 : 1; else d.x += c.x > 0 ? -1 : 1; const vec n{on_x ? (c.x > 0 ? 1.f : -1.f) : 0, 0, on_x ? 0 : (c.z > 0 ? 1.f : -1.f)};
                const uvp ct{at(c, H.y), 0, 0}, cb{at(c, -H.y), 0, 4 * ny}, it{at(d, H.y), 1, 0}, ib{at(d, -H.y), 1, 4 * ny}; if (k) quad(n, ct, cb, it, ib); else quad(n, it, ib, ct, cb); }
            end(); }
        if (b.rows) { const float U[5] = {0, 4 * nz, 4 * (nx + nz), 4 * nx, 0}; for (uint32_t i = 0; i < (b.squares_y + b.rows - 1) / b.rows; ++i) { if (i < 2) begin(B_CORNICE, S_BIAS_2 | (i ? S_EXTRA : 0)); const float y = H.y - 5.f * i * b.rows; for (int k = 0; k < 4; ++k) { const vec a = C[k], c = C[(k + 1) % 4]; quad(N[k], {at(a, y), U[k], 0}, {at(a, y - 1), U[k], 1}, {at(c, y), U[k + 1], 0}, {at(c, y - 1), U[k + 1], 1}); } if (!i || i + 1 == (b.squares_y + b.rows - 1) / b.rows) end(); } }   // the game means all of them, but its list of corners starts at 0 again for each: only the top one is seen
        if (cop) { begin(B_COPING, par ? 0 : S_BIAS_1); const float y = par ? H.y + 1 : H.y; for (int i = 0; i < 4; ++i) { const vec a = C[i], c = C[(i + 1) % 4]; auto in = [&](vec q) { return vec{q.x > 0 ? q.x - .3f : q.x + .3f, y, q.z > 0 ? q.z - .3f : q.z + .3f}; }; quad({0, 1, 0}, {at(a, y), 0, 0}, {at(c, y), 4 * w[i], 0}, {in(a), .06f, 1}, {in(c), 4 * w[i] - .06f, 1}); } end(); }
        begin(B_ROOF, 0); quad({0, 1, 0}, {at(C[0], H.y), 0, 0}, {at(C[1], H.y), nz, 0}, {at(C[3], H.y), 0, nx}, {at(C[2], H.y), nz, nx}); end();
        E.push_back(x); return have[key] = me; }

    void add(part& x) { const mesh& e = E[x.mesh]; for (int k = 0; k < 3; ++k) { x.lo[k] = 1e30f; x.hi[k] = -1e30f; } for (int c = 0; c < 8; ++c) for (int k = 0; k < 3; ++k) { const float* m = x.m + 4 * k; const float v = m[0] * (c & 1 ? e.hi[0] : e.lo[0]) + m[1] * (c & 2 ? e.hi[1] : e.lo[1]) + m[2] * (c & 4 ? e.hi[2] : e.lo[2]) + m[3]; x.lo[k] = std::min(x.lo[k], v); x.hi[k] = std::max(x.hi[k], v); } A.push_back(x); }

    void add_light(const lamp& q, const pack_file& p, uint32_t di) {
        const pack_file& f = *q.from; const uint32_t a = q.at; light l{}; for (int k = 0; k < 3; ++k) { l.p[k] = q.m[12 + k]; l.down[k] = -q.m[4 + k]; } l.type = f.u(a); l.district = di; l.owner = q.owner; l.object_flags = q.object_flags;
        for (int k = 0; k < 4; ++k) { l.color[k] = f.f(a + 4 + 4 * k); l.ambient[k] = f.f(a + 20 + 4 * k); l.add[k] = f.f(a + 36 + 4 * k); } l.range_near = f.f(a + 52); l.range_far = f.f(a + 56); l.cone_near = f.f(a + 64); l.cone_far = f.f(a + 68); l.contrast = f.f(a + 76); l.category = f.u(a + 80); l.light_flags = f.u(a + 84); for (int k = 0; k < 3; ++k) l.scale[k] = f.f(a + 92 + 4 * k);
        l.texture = NONE; if (q.texture) { l.texture = tex(p, q.texture, q.texture_name); if (l.texture == NONE) ++odd["picture of a light not found: " + q.texture_name]; } L.push_back(l); }

    // highest surface of the open city (base state) over the ground, one number for each square of 2 m
    struct heights { static constexpr int X0 = -2500, Z0 = -3000, N = 2700; std::vector<float> h = std::vector<float>((size_t)N * N, -1e9f);
        void triangle(vec a, vec b, vec c) { const float d = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z); if (fabsf(d) < 1e-6f) return; auto g = [](float v, int o) { return (int)ceilf((v - o) / 2 - .5f); };
            for (int z = std::max(0, g(std::min({a.z, b.z, c.z}), Z0)), z1 = std::min(N - 1, g(std::max({a.z, b.z, c.z}), Z0)); z <= z1; ++z) for (int x = std::max(0, g(std::min({a.x, b.x, c.x}), X0)), x1 = std::min(N - 1, g(std::max({a.x, b.x, c.x}), X0)); x <= x1; ++x) {
                const float px = X0 + 2 * x + 1.f - a.x, pz = Z0 + 2 * z + 1.f - a.z, u = (px * (c.z - a.z) - (c.x - a.x) * pz) / d, v = ((b.x - a.x) * pz - px * (b.z - a.z)) / d; if (u < 0 || v < 0 || u + v > 1) continue; float& t = h[(size_t)z * N + x]; t = std::max(t, a.y + u * (b.y - a.y) + v * (c.y - a.y)); } }
        float at(float x, float z) const { const int i = (int)floorf((x - X0) / 2), k = (int)floorf((z - Z0) / 2); return i < 0 || k < 0 || i >= N || k >= N ? -1e9f : h[(size_t)k * N + i]; } };

    // the far city and the sea lie in the shared pack
    void far_and_sea() {
        const pack_file& a = *arena; district d{}; d.name = name("EVERYWHERE"); d.kind = EVERYWHERE; d.base = NONE; d.pack = a.index; d.first_part = (uint32_t)A.size(); d.first_group = (uint32_t)G.size(); const uint32_t di = (uint32_t)D.size();
        auto put = [&](uint32_t me, uint32_t kind, uint32_t order, uint32_t owner) { part x{}; x.district = di; x.owner = owner; x.box = NONE; x.distance_class = 255; for (auto& r : x.replace) r = NONE; x.m[0] = x.m[5] = x.m[10] = 1; x.kind = (uint8_t)kind; x.mesh = me; x.name = E[me].name; x.order = order; add(x); };
        auto corner = [&](const part& x, const submesh& s, uint32_t k) { const float* q = V[s.first_vertex + I[s.first_index + k]].p; const float* m = x.m; return vec{m[0] * q[0] + m[1] * q[1] + m[2] * q[2] + m[3], m[4] * q[0] + m[5] * q[1] + m[6] * q[2] + m[7], m[8] * q[0] + m[9] * q[1] + m[10] * q[2] + m[11]}; };
        heights top; std::map<std::pair<int, int>, std::map<uint32_t, uint32_t>> cell;
        for (auto& x : A) { const district& t = D[x.district]; if (t.kind != CITY || t.variant) continue; ++cell[{(int)floorf((x.lo[0] + x.hi[0]) / 80), (int)floorf((x.lo[2] + x.hi[2]) / 80)}][x.district]; const mesh& e = E[x.mesh]; for (uint32_t s = e.first_submesh; s < e.first_submesh + e.submesh_count; ++s) for (uint32_t k = 0; k < S[s].index_count; k += 3) top.triangle(corner(x, S[s], k), corner(x, S[s], k + 1), corner(x, S[s], k + 2)); }
        // which district a place belongs to: the one with most parts around it
        auto owner = [&](float x, float z) { std::map<uint32_t, uint32_t> n; const int cx = (int)floorf(x / 40), cz = (int)floorf(z / 40); for (int i = -1; i <= 1; ++i) for (int k = -1; k <= 1; ++k) { auto c = cell.find({cx + i, cz + k}); if (c != cell.end()) for (auto& [q, w] : c->second) n[q] += w; } uint32_t best = NONE, most = 0; for (auto& [q, w] : n) if (w > most) { most = w; best = q; } return best; };
        const entry* r = nullptr; for (auto& e : a.res) if (e.type == 40) r = &e; if (!r) { ++odd["far city not found"]; return; }
        const uint32_t o = r->off, ng = a.w(o + 0x1c), nm = a.w(o + 0x24);
        uint32_t q = o + 0x1660; for (uint32_t g = 0; g < ng; ++g) for (uint32_t i = 0, c = a.w(o + 0x28 + 72 * g + 8); i < c; ++i, q += 24) {
            far_box f{}; const uint32_t col = a.w(q + 12); f.size[0] = .98f * a.c(q + 16); f.size[1] = .98f * a.w(q + 14); f.size[2] = .98f * a.c(q + 17); f.center[0] = a.f(q); f.center[1] = a.f(q + 4) + .5f * a.w(q + 14); f.center[2] = a.f(q + 8);
            const float t = (a.c(q + 19) + (a.c(q + 18) & 16 ? 256 : 0)) * 0.01745329238474369f, C = cosf(t), N = sinf(t); f.m[0] = C; f.m[1] = -N; f.m[2] = N; f.m[3] = C;
            for (int k = 0; k < 3; ++k) f.color[k] = (col >> 5 * k & 31) * 8 / 255.f * 2; f.color[3] = 1; f.group = g; f.district = owner(f.center[0], f.center[2]); if (a.u(q + 20) != 0xffff0000u) ++odd["far box not understood"];
            uint32_t in = 0; for (int u = 0; u < 8; ++u) for (int v = 0; v < 8; ++v) { const float x = (u + .5f) / 8 * f.size[0] - f.size[0] / 2, z = (v + .5f) / 8 * f.size[2] - f.size[2] / 2; in += top.at(f.center[0] + f.m[0] * x + f.m[1] * z, f.center[2] + f.m[2] * x + f.m[3] * z) >= f.center[1]; } f.covered = in / 64.f; FB.push_back(f); }
        std::map<std::string, uint32_t> base; for (uint32_t i = 0; i < D.size(); ++i) if (D[i].kind == CITY && !D[i].variant) base[(char*)&str[D[i].name]] = i;
        uint32_t n = 0; for (uint32_t i = 0; i < nm; ++i) { const uint32_t me = mesh_by(a, a.u(o + 0x207a0 + 8 * i)); if (me == NONE) { ++odd["stand-in of the far city not found"]; continue; } std::string t((char*)&str[E[me].name], 2); for (auto& c : t) c = (char)toupper(c); auto b = base.find(t); put(me, FAR_MESH, n++, b == base.end() ? NONE : b->second); if (b == base.end()) ++odd["(fine) stand-in without a district of that name: " + t];
            // how much of its ground plan (from its own corners) the real city stands on
            heights* mine = nullptr; static heights own; own.h.assign(own.h.size(), -1e9f); mine = &own; const part& x = A.back(); const mesh& e = E[me]; for (uint32_t s = e.first_submesh; s < e.first_submesh + e.submesh_count; ++s) for (uint32_t k = 0; k < S[s].index_count; k += 3) mine->triangle(corner(x, S[s], k), corner(x, S[s], k + 1), corner(x, S[s], k + 2));
            uint32_t all = 0, in = 0; for (size_t k = 0; k < own.h.size(); ++k) if (own.h[k] > -1e8f) { ++all; in += top.h[k] >= x.lo[1] + (own.h[k] - x.lo[1]) / 2 - .5f; } A.back().covered = all ? (float)in / all : 0; }
        WO.water_mesh = mesh_by(a, name_hash("oceanmesh000")); WO.water_material = NONE; WO.far_wall = WO.far_roof = NONE;
        const pack_file& game = *common;
        for (auto& e : game.meshfile) if (e.hash == name_hash("bldg_box")) for (uint32_t i = 0, c = game.u(e.off + 8); i < c; ++i) { const uint32_t k = e.off + 0x20 + 12 * i; if (game.u(k) >> 24 != 2) continue; const mesh& b = E[mesh_at(game, game, e.off, e.off + game.u(k + 4))]; for (uint32_t s = b.first_submesh; s < b.first_submesh + b.submesh_count; ++s) (std::string((char*)&str[M[S[s].material].name]) == "boxmattop" ? WO.far_roof : WO.far_wall) = S[s].material; break; }
        if (WO.far_wall == NONE || WO.far_roof == NONE) ++odd["materials of the far boxes not found"];
        if (WO.water_mesh == NONE) ++odd["sea not found"]; else { const submesh& s = S[E[WO.water_mesh].first_submesh]; WO.water_material = s.material;
            auto i = a.mat.find(name_hash((char*)&str[M[s.material].name])); if (i != a.mat.end()) { const uint32_t F = i->second.file, m = i->second.at; auto t = [&](uint32_t at) { const uint32_t v = a.u(m + at); const uint32_t x = tex(a, a.u(F + v), a.s(F + v + 4)); if (x == NONE) ++odd["picture of the sea not found: " + a.s(F + v + 4)]; return x; };
                WO.water_waves = t(24); for (int k = 0; k < 4; ++k) WO.water_glint[k] = t(32 + 8 * k); WO.water_mask = t(64); for (int k = 0; k < 16; ++k) { WO.water_a[k / 4][k % 4] = a.f(m + 0x48 + 4 * k); WO.water_b[k / 4][k % 4] = a.f(m + 0x88 + 4 * k); WO.water_spec[k / 4][k % 4] = a.f(m + 0xC8 + 4 * k); } WO.water_uv = a.f(m + 0x108); WO.water_height = a.f(m + 0x10C); }
            put(WO.water_mesh, WATER_MESH, 0, NONE); part& x = A.back(); x.m[7] = WO.water_height; x.lo[1] += WO.water_height; x.hi[1] += WO.water_height; }
        WO.mask_x0 = 1600; WO.mask_x1 = -1900; WO.mask_z0 = -1900; WO.mask_z1 = 2500; WO.far_hide = 167; WO.far_mesh_from = 147; WO.far_end = 3000; WO.frames_per_second = 30;
        d.part_count = (uint32_t)A.size() - d.first_part; for (int k = 0; k < 3; ++k) { d.lo[k] = 1e30f; d.hi[k] = -1e30f; } for (uint32_t i = d.first_part; i < A.size(); ++i) for (int k = 0; k < 3; ++k) { d.lo[k] = std::min(d.lo[k], A[i].lo[k]); d.hi[k] = std::max(d.hi[k], A[i].hi[k]); } D.push_back(d); }

    bool run(const std::string& out) {
        // first the sine table of the game for the turned pieces: 256 floats made by its start code (0x004D0FC0), addressed by a byte per degree
        static float sine[256]; static uint8_t deg[0x1c2] = {}; for (int i = -90; i <= 90; ++i) sine[90 + i] = (float)sin(i * 0.01745329238474369); // one entry more than the game fills: for 359 degrees it reads the 0 behind its table and gets cosine -1, so these pieces stand turned half way round
        for (int i = 0; i < 0x1c1; ++i) deg[i] = (uint8_t)(i < 90 ? i + 90 : i < 270 ? 14 - i : i - 270);
        std::vector<std::string> names; WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((dir + "*.PCPACK").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) { printf("no packs in %s\n", dir.c_str()); return false; }
        do { std::string n = fd.cFileName; n.resize(n.size() - 7); for (auto& c : n) c = (char)toupper((unsigned char)c); const bool aa = n.size() >= 2 && isalpha((unsigned char)n[0]) && isalpha((unsigned char)n[1]); if (aa && (n.size() == 2 || (n.size() == 5 && n[2] == '_' && n[3] == 'V' && isdigit((unsigned char)n[4])) || n.compare(2, 5, "_INT_") == 0)) names.push_back(n); } while (FindNextFileA(h, &fd)); FindClose(h);
        std::sort(names.begin(), names.end()); arena = open("CITY_ARENA"); common = open("GAME"); if (!arena || !common) { printf("CITY_ARENA or GAME is missing\n"); return false; }
        std::map<std::string, uint32_t> index; uint32_t total_odd = 0;
        uint32_t done = 0; for (auto& n : names) {
            if (done++ % 16 == 0) { printf("progress %u\n", (uint32_t)(75 * (done - 1) / names.size())); fflush(stdout); }
            pack_file* p = open(n); if (!p) { ++odd["pack not read: " + n]; continue; } const scene s = read_scene(*p, *arena); if (!s.whole) { ++odd["scene file not read to its end: " + n]; continue; }
            district d{}; d.name = name(n); d.kind = n.find("_INT") != std::string::npos ? INTERIOR : CITY; d.base = NONE; const size_t v = n.rfind("_V"); if (v != std::string::npos) { d.variant = n[v + 2] - '0'; auto i = index.find(n.substr(0, v)); if (i != index.end()) d.base = i->second; } d.pack = p->index;
            const uint32_t di = (uint32_t)D.size(); index[n] = di; d.first_group = (uint32_t)G.size(); d.first_part = (uint32_t)A.size(); d.group_count = (uint32_t)s.distance_sq.size(); for (uint32_t i = 0; i < d.group_count; ++i) G.push_back({s.centre[4 * i], s.centre[4 * i + 1], s.centre[4 * i + 2], s.distance_sq[i], di});
            auto blank = [&] { part x{}; x.district = di; x.owner = x.box = NONE; x.distance_class = 255; for (auto& r : x.replace) r = NONE; x.m[0] = x.m[5] = x.m[10] = 1; return x; };
            // meshes of the district: the file named like the district and a C, in 26 districts (with next to nothing of their own) an R
            const std::string key = v != std::string::npos ? n.substr(0, v) : n; uint32_t c = 0; for (auto& suffix : {n + "C", key + "C", n + "R", key + "R"}) { if (c) break; const uint32_t hh = name_hash(suffix); for (auto& e : p->meshfile) if (e.hash == hh) { for (uint32_t i = 0, k = p->u(e.off + 8); i < k; ++i) { const uint32_t a = e.off + 0x20 + 12 * i; if (p->u(a) >> 24 != 2) continue; part x = blank(); x.kind = REGION_MESH; x.mesh = mesh_at(*p, *p, e.off, e.off + p->u(a + 4)); x.name = E[x.mesh].name; x.order = c; x.group = c < s.group_of_region_mesh.size() ? (uint16_t)s.group_of_region_mesh[c] : 0; add(x); ++c; } break; } }
            for (uint32_t i = 0; i < c; ++i) A[d.first_part + i].order = c - 1 - i;                // the game goes from the last to the first
            if (c != s.group_of_region_mesh.size()) ++odd["district meshes " + std::to_string(c) + " of " + std::to_string(s.group_of_region_mesh.size()) + " in " + n];
            for (uint32_t i = 0; i < s.pieces.size(); ++i) { const piece& q = s.pieces[i]; part x = blank(); x.order = i; x.group = (uint16_t)q.group; x.distance_class = q.flags & 15; x.m[3] = q.p[0]; x.m[7] = q.p[1]; x.m[11] = q.p[2];
                const uint32_t a = q.angle % 360; const float sn = sine[deg[a]], cs = sine[deg[a + 90]]; x.m[0] = cs; x.m[2] = -sn; x.m[8] = sn; x.m[10] = cs;
                auto lm = [&](uint32_t k) { if (k >= s.lego_mats.size()) { ++odd["piece material outside"]; return NONE; } const uint32_t r = mat_by_name(*p, s.lego_mats[k]); if (r == NONE && k) ++odd["piece material not found"]; return r; };
                if (q.flags & 16) { box b{}; b.squares_x = p->c(q.at + 0x1d); b.squares_z = p->c(q.at + 0x1e); b.squares_y = p->c(q.at + 0x1f); b.flags = p->c(q.at + 0x13); b.rows = p->c(q.at + 0x12); b.size[0] = 5.f * b.squares_x; b.size[1] = 5.f * b.squares_y; b.size[2] = 5.f * b.squares_z; for (int k = 0; k < 9; ++k) b.material[k] = lm(p->c(q.at + 0x14 + k)); x.kind = BOX; x.box = (uint32_t)B.size(); B.push_back(b); x.mesh = box_mesh(*p, b, "box_" + std::to_string(b.squares_x) + "x" + std::to_string(b.squares_y) + "x" + std::to_string(b.squares_z) + "_" + std::to_string(b.flags) + "_" + std::to_string(b.rows)); }
                else { x.kind = PIECE; x.mesh = mesh_by(*p, q.mesh_hash); if (x.mesh == NONE) { ++odd["piece mesh not found in " + n]; continue; } for (int k = 0; k < 4; ++k) if (q.over[k]) x.replace[k] = lm(q.over[k]); }
                x.name = E[x.mesh].name; add(x); }
            uint32_t o = 0; for (auto& q : s.placed_) { part x = blank(); x.kind = OBJECT; x.mesh = mesh_by(*p, q.mesh_hash); if (x.mesh == NONE) { ++odd["object mesh not found"]; continue; } x.name = E[x.mesh].name; x.order = o++; x.owner = q.owner; x.entity = q.entity; x.object_flags = q.flags; for (int r = 0; r < 3; ++r) for (int k = 0; k < 4; ++k) x.m[4 * r + k] = q.m[4 * k + r]; add(x); }
            for (auto& q : s.lamps) add_light(q, *p, di);
            if (s.lamps_lost) odd["light without a place"] += s.lamps_lost;
            if (s.odd) odd["object not understood"] += s.odd; if (s.clones_missing) odd["object copy without original"] += s.clones_missing; if (s.parents_guessed) odd["object: order of its parts guessed"] += s.parents_guessed; if (s.matrix_guessed) odd["object: matrix of its parts guessed"] += s.matrix_guessed; if (s.no_mesh) odd["(fine) object without a mesh: lights, marks"] += s.no_mesh; if (s.frame_maps) odd["(fine) lists of pictures for signs, not taken over"] += s.frame_maps;
            d.part_count = (uint32_t)A.size() - d.first_part; for (int k = 0; k < 3; ++k) { d.lo[k] = 1e30f; d.hi[k] = -1e30f; } if (!d.part_count) for (int k = 0; k < 3; ++k) d.lo[k] = d.hi[k] = 0;
            for (uint32_t i = d.first_part; i < A.size(); ++i) for (int k = 0; k < 3; ++k) { d.lo[k] = std::min(d.lo[k], A[i].lo[k]); d.hi[k] = std::max(d.hi[k], A[i].hi[k]); }
            D.push_back(d); if (n != "CITY_ARENA") packs.erase(n);                                  // only one district in memory at a time
        }
        far_and_sea();
        // numbers that stay the same; two equal things at the same place get a running number
        std::unordered_map<uint64_t, uint32_t> ids; for (auto& x : A) { const std::string k = std::string((char*)&str[D[x.district].name]) + "|" + (char*)&str[x.name] + "|" + (char)('0' + x.kind); uint64_t hh = mix(k.data(), k.size()); hh = mix(x.m, sizeof x.m, hh); const uint32_t c = ids[hh]++; if (c) { ++total_odd; hh = mix(&c, 4, hh); ids[hh]++; } x.id = hh; }
        if (total_odd) odd["(fine) same mesh at the very same place again"] = total_odd;
        std::map<uint64_t, uint32_t> lamp_part; std::map<uint32_t, uint32_t> any; for (uint32_t i = 0; i < A.size(); ++i) { any.emplace(A[i].district, i); if (A[i].kind == OBJECT) lamp_part.emplace((uint64_t)A[i].district << 32 | A[i].owner, i); }
        for (auto& l : L) { auto i = lamp_part.find((uint64_t)l.district << 32 | l.owner); if (i != lamp_part.end()) l.part = i->second; else { auto k = any.find(l.district); l.part = k == any.end() ? NONE : k->second; } }
        std::vector<item> IT;
        header H{}; memcpy(H.magic, MAGIC, 8); H.version = VERSION; H.header_size = sizeof H; H.source = source; for (int k = 0; k < 3; ++k) { H.lo[k] = 1e30f; H.hi[k] = -1e30f; } for (auto& d : D) if (d.kind == CITY && !d.variant && d.part_count) for (int k = 0; k < 3; ++k) { H.lo[k] = std::min(H.lo[k], d.lo[k]); H.hi[k] = std::max(H.hi[k], d.hi[k]); }
        static const float CLS[16] = {100, 225, 400, 900, 1600, 2500, 3600, 4900, 6400, 8100, 10000, 22500, 40000, 78400, 250000, 1e10f};  // 0x00921E88
        std::vector<uint8_t> all; uint64_t o = 0;
        auto pack_all = [&] { struct t { const void* p; size_t n; uint32_t s; } tb[TABLES] = {{str.data(), str.size(), 1}, {D.data(), D.size(), sizeof(district)}, {G.data(), G.size(), sizeof(group)}, {M.data(), M.size(), sizeof(material)}, {T.data(), T.size(), sizeof(texture)}, {F.data(), F.size(), 4}, {E.data(), E.size(), sizeof(mesh)}, {S.data(), S.size(), sizeof(submesh)}, {V.data(), V.size(), sizeof(vertex)}, {I.data(), I.size(), 4}, {A.data(), A.size(), sizeof(part)}, {B.data(), B.size(), sizeof(box)}, {CLS, 16, 4}, {P.data(), P.size(), sizeof(pack)}, {FB.data(), FB.size(), sizeof(far_box)}, {L.data(), L.size(), sizeof(light)}, {&WO, 1, sizeof(world)}, {IT.data(), IT.size(), sizeof(item)}};
        o = (sizeof H + 63) & ~63ull; for (int i = 0; i < TABLES; ++i) { H.t[i] = {o, (uint32_t)tb[i].n, tb[i].s}; o = (o + tb[i].n * tb[i].s + 63) & ~63ull; } H.file_size = o;
        all.assign(o, 0); for (int i = 0; i < TABLES; ++i) if (tb[i].n) memcpy(&all[H.t[i].offset], tb[i].p, tb[i].n * tb[i].s); H.body_sum = mix(&all[sizeof H], all.size() - sizeof H); memcpy(all.data(), &H, sizeof H); };
        pack_all(); printf("progress 80\n"); fflush(stdout); { view w; if (!w.open(all.data(), all.size())) { printf("own check failed\n"); return false; } order_ns::result R = order_ns::work(w); I.insert(I.end(), R.more.begin(), R.more.end()); IT.swap(R.rows);
            std::vector<uint64_t> key(IT.size()); for (size_t i = 0; i < IT.size(); ++i) { const item& q = IT[i]; const uint64_t c = q.flags & I_BLENDED ? 2 : q.flags & I_HOLES ? 1 : 0; key[i] = c << 60 | (c == 2 ? (uint64_t)q.district << 32 | A[q.part].order : (uint64_t)(q.radius > 60) << 40 | (uint64_t)(spread((uint32_t)((q.center[0] + 4000) / 8)) | (uint64_t)spread((uint32_t)((q.center[2] + 4000) / 8)) << 1)); }
            std::vector<uint32_t> s(IT.size()); for (uint32_t i = 0; i < s.size(); ++i) s[i] = i; std::stable_sort(s.begin(), s.end(), [&](uint32_t a, uint32_t b) { return key[a] < key[b]; }); std::vector<item> t(IT.size()); for (size_t i = 0; i < s.size(); ++i) t[i] = IT[s[i]]; IT.swap(t); 
            printf("fixed order: %llu pairs of triangles in one plane, %llu behind another, %zu rows, %.2f MB of own triangle lists\n", (unsigned long long)R.pairs, (unsigned long long)(R.triangles - R.behind[0]), IT.size(), R.more.size() * 4 / 1048576.); printf("backs switched off: %llu triangles, lifted off another: %llu\n", (unsigned long long)R.backs, (unsigned long long)R.lifted); }
        pack_all(); printf("progress 95\n"); fflush(stdout);
        const std::string tmp = out + ".new"; FILE* f = fopen(tmp.c_str(), "wb"); if (!f || fwrite(all.data(), 1, all.size(), f) != all.size() || fclose(f)) { printf("cannot write %s\n", tmp.c_str()); return false; } if (!MoveFileExA(tmp.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING)) { printf("cannot put %s in place\n", out.c_str()); return false; }
        printf("written %s, %.1f MB, saved by keeping equal shapes once %.1f MB\nfront side against the normals of the file: %.0f m2 the same way, %.0f m2 the other way; triangles without area %llu\n", out.c_str(), o / 1048576., shared_bytes / 1048576., front[0] / 2, front[1] / 2, (unsigned long long)flat_tri);
        for (auto& [k, n] : odd) printf("note: %6u  %s\n", n, k.c_str()); return true; }
};

struct mapped { HANDLE f = INVALID_HANDLE_VALUE, m = nullptr; const void* p = nullptr; uint64_t n = 0;
    bool open(const char* s) { f = CreateFileA(s, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false; LARGE_INTEGER l; GetFileSizeEx(f, &l); n = l.QuadPart; m = CreateFileMappingA(f, nullptr, PAGE_READONLY, 0, 0, nullptr); return m && (p = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0)); } };

static int info(const view& v, double t_open)
{
    const header& H = v.head(); const double t0 = now(); const uint64_t sum = mix(v.base + sizeof H, H.file_size - sizeof H); const double t1 = now();
    printf("version %u, %.1f MB, content %s\nmapped and checked in %.2f ms, every byte read once in %.1f ms\n", H.version, H.file_size / 1048576., sum == H.body_sum ? "whole" : "DAMAGED", t_open * 1e3, (t1 - t0) * 1e3);
    static const char* N[TABLES] = {"texts", "districts", "groups", "materials", "textures", "frames", "meshes", "submeshes", "corners", "indices", "parts", "boxes", "classes", "packs", "far boxes", "lights", "world", "items"};
    for (uint32_t i = 0; i < TABLES; ++i) printf("  %-10s %9u  %8.2f MB\n", N[i], v.count((table_id)i), v.count((table_id)i) * (double)H.t[i].stride / 1048576);
    printf("bounds of the open city: %.1f %.1f %.1f to %.1f %.1f %.1f\n", H.lo[0], H.lo[1], H.lo[2], H.hi[0], H.hi[1], H.hi[2]);
    std::vector<uint64_t> mt(v.count(MESHES)), mv(mt.size()); uint64_t bad = 0;
    for (uint32_t i = 0; i < mt.size(); ++i) { const mesh& e = v.meshes()[i]; for (uint32_t s = e.first_submesh; s < e.first_submesh + e.submesh_count; ++s) { const submesh& q = v.submeshes()[s]; mt[i] += q.index_count / 3; mv[i] += q.vertex_count; for (uint32_t k = 0; k < q.index_count; ++k) bad += v.indices()[q.first_index + k] >= q.vertex_count; bad += (uint64_t)q.first_vertex + q.vertex_count > v.count(VERTICES) || (q.material != NONE && q.material >= v.count(MATERIALS)); } }
    struct sum_ { uint32_t d = 0, n[6] = {}, over = 0; uint64_t t[6] = {}, tv = 0; } S[4]; static const char* K[4] = {"open city, base state", "states of the story (_V1, _V2)", "interiors", "far city and sea"};
    for (uint32_t i = 0; i < v.count(DISTRICTS); ++i) { const district& d = v.districts()[i]; sum_& s = S[d.kind == EVERYWHERE ? 3 : d.kind == INTERIOR ? 2 : d.variant ? 1 : 0]; if (d.part_count) ++s.d; for (uint32_t k = d.first_part; k < d.first_part + d.part_count; ++k) { const part& p = v.parts()[k]; if (p.mesh >= mt.size() || p.group >= std::max(1u, d.group_count) || p.district != i) { ++bad; continue; } ++s.n[p.kind]; s.t[p.kind] += mt[p.mesh]; s.tv += mv[p.mesh]; const mesh& e = v.meshes()[p.mesh]; for (uint32_t q = e.first_submesh; q < e.first_submesh + e.submesh_count; ++q) { const uint32_t m = v.material_of(p, v.submeshes()[q]); if (m != NONE && v.materials()[m].flags & (M_OVERLAY | M_BLEND)) { ++s.over; break; } } } }
    printf("%-32s %9s %9s %9s %7s %9s %12s\n", "", "districts", "own mesh", "pieces", "boxes", "objects", "triangles"); uint64_t all = 0, allv = 0;
    for (int i = 0; i < 4; ++i) { const uint64_t t = S[i].t[0] + S[i].t[1] + S[i].t[2] + S[i].t[3] + S[i].t[4] + S[i].t[5]; printf("%-32s %9u %9u %9u %7u %9u %12llu   parts with something blended or lying on top: %u\n", K[i], S[i].d, S[i].n[0], S[i].n[1], S[i].n[2], S[i].n[3], (unsigned long long)t, S[i].over); if (!i) { all = t; allv = S[i].tv; } }
    // textures the parts of the open city use, each once
    std::vector<uint8_t> use(v.count(TEXTURES)); auto take = [&](auto& self, uint32_t t) -> void { if (t == NONE || use[t]) return; use[t] = 1; const texture& x = v.textures()[t]; for (uint32_t k = 0; k < x.frame_count; ++k) self(self, v.frames()[x.first_frame + k]); };
    for (uint32_t k = 0; k < v.count(PARTS); ++k) { const part& p = v.parts()[k]; if (v.districts()[p.district].kind == INTERIOR) continue; const mesh& e = v.meshes()[p.mesh]; for (uint32_t q = e.first_submesh; q < e.first_submesh + e.submesh_count; ++q) { const uint32_t m = v.material_of(p, v.submeshes()[q]); if (m != NONE) { take(take, v.materials()[m].texture); take(take, v.materials()[m].texture2); } } if (p.kind == BOX) for (uint32_t m : v.boxes()[p.box].material) if (m != NONE) take(take, v.materials()[m].texture); }
    std::set<uint32_t> um; for (uint32_t k = 0; k < v.count(PARTS); ++k) { const part& p = v.parts()[k]; const district& d = v.districts()[p.district]; if (d.kind == INTERIOR || d.variant) continue; const mesh& e = v.meshes()[p.mesh]; for (uint32_t q = 0; q < e.submesh_count; ++q) um.insert(v.material_of(p, v.submeshes()[e.first_submesh + q])); } printf("materials the open city uses: %zu\n", um.size());
    uint64_t tu = 0, raw = 0; uint32_t nu = 0; std::map<std::string, uint32_t> fm; std::set<uint64_t> seen; for (uint32_t i = 0; i < use.size(); ++i) { const texture& x = v.textures()[i]; if (!use[i]) continue; if (!seen.insert(x.sum).second) continue; ++nu; tu += x.size; raw += (uint64_t)x.width * x.height * 4 * 4 / 3; char c[5] = {}; memcpy(c, &x.format, 4); ++fm[x.format < 256 ? std::to_string(x.format) + " bit" : c]; }
    const double geo = (v.count(VERTICES) * 40. + v.count(INDICES) * 4.) / 1048576, tab = H.file_size / 1048576. - geo;
    printf("memory for the whole city at once:\n  corners and triangles        %8.1f MB (each shape once)\n  tables                       %8.1f MB\n  pictures of the open city    %8.1f MB (%u, packed as in the game; unpacked it would be %.0f MB)\n  together                     %8.1f MB\n  without sharing shapes       %8.1f MB of corners and triangles instead\n", geo, tab, tu / 1048576., nu, raw / 1048576., geo + tab + tu / 1048576., (allv * 40. + all * 12.) / 1048576);
    printf("picture formats:"); for (auto& [k, n] : fm) printf(" %s %u", k.c_str(), n); printf("\nreferences that point nowhere: %llu\n", (unsigned long long)bad); std::map<std::string, std::array<uint32_t, 5>> sh; for (uint32_t i = 0; i < v.count(MATERIALS); ++i) { const material& m = v.materials()[i]; auto& a = sh[v.text(m.shader)]; ++a[0]; a[1] += !!(m.flags & M_OVERLAY); a[2] += !!(m.flags & M_BLEND); a[3] += !!(m.flags & M_TWO_SIDED); a[4] += !!(m.flags & M_NO_TEXTURE); }
    printf("materials: shader, number, lying on top, blended, two sided, without texture\n"); for (auto& [k, a] : sh) printf("  %-28s %5u %5u %5u %5u %5u\n", k.c_str(), a[0], a[1], a[2], a[3], a[4]);
    PROCESS_MEMORY_COUNTERS pm{}; pm.cb = sizeof pm; GetProcessMemoryInfo(GetCurrentProcess(), &pm, sizeof pm); printf("this program needed at most %.0f MB\n", pm.PeakWorkingSetSize / 1048576.); return sum != H.body_sum || bad ? 1 : 0;
}

// What the running game put on its scene list (log of the bridge) against the store.
//   "[native] list: from CALLER N meshes, S sections"  (BRIDGE_LIST=N, exists): only an upper limit can be checked, since the log has no names
//   "[native] part: CALLER NAME X Y Z"                 (one line for each mesh of ONE picture, does not exist yet): every line must be in the store
static int check(const view& v, const char* file, float draw, float lod)
{
    FILE* f = fopen(file, "rb"); if (!f) { printf("cannot open %s\n", file); return 1; } char l[1024]; float h[3] = {}; bool place = false; std::map<uint32_t, std::array<double, 2>> last; std::vector<uint32_t> hit(v.count(PARTS)); uint32_t lines = 0, found = 0, other = 0;
    std::unordered_multimap<std::string, uint32_t> by; for (uint32_t i = 0; i < v.count(PARTS); ++i) by.emplace(v.text(v.parts()[i].name), i);
    while (fgets(l, sizeof l, f)) { uint32_t at; float n, s, x, y, z; char nm[256]; const char* p;
        if ((p = strstr(l, " place ")) && strstr(l, "[native] world") && sscanf(p, " place %f %f %f", &x, &y, &z) == 3) { h[0] = x; h[1] = y; h[2] = z; place = true; }
        if ((p = strstr(l, "[native] list: from ")) && sscanf(p + 20, "%x %f meshes, %f sections", &at, &n, &s) == 3) last[at] = {n, s};
        if ((p = strstr(l, "[native] part: ")) && sscanf(p + 15, "%x %255s %f %f %f", &at, nm, &x, &y, &z) == 5) { if (at != 0x53746a && at != 0x4d72b8 && at != 0x4e35ab) { ++other; continue; } ++lines; for (char* q = nm; *q; ++q) *q = (char)tolower((unsigned char)*q); bool ok = false; auto r = by.equal_range(nm); for (auto i = r.first; i != r.second && !ok; ++i) { const part& q = v.parts()[i->second]; ok = fabsf(q.m[3] - x) + fabsf(q.m[7] - y) + fabsf(q.m[11] - z) < .02f; if (ok) hit[i->second] = 1; } if (ok) ++found; else printf("NOT IN THE STORE: %x %s %.2f %.2f %.2f\n", at, nm, x, y, z); } }
    fclose(f); int bad = 0;
    if (lines) { printf("%u meshes of the picture come from the city, %u of them are in the store, %u from elsewhere left out\n", lines, found, other); bad = lines != found; } else puts("no line with names in this log: only upper limits");
    if (place && !last.empty()) { uint32_t n[2] = {}, all[2] = {}; double sec[2] = {}; for (uint32_t i = 0; i < v.count(PARTS); ++i) { const part& p = v.parts()[i]; const district& d = v.districts()[p.district]; if (d.kind || d.variant || p.kind > PIECE) continue; const uint32_t ns = v.meshes()[p.mesh].submesh_count; ++all[p.kind]; sec[p.kind] += ns; const float dx = p.m[3] - h[0], dy = p.m[7] - h[1], dz = p.m[11] - h[2]; bool in = true; if (p.group) { const group& g = v.groups()[d.first_group + p.group]; const float gx = g.x - h[0], gz = g.z - h[2]; in = gx * gx + gz * gz < g.distance_sq * lod * lod; } else if (p.kind == PIECE) { const float y = std::max(0.f, fabsf(dy) - v.meshes()[p.mesh].radius - .5f); in = dx * dx + y * y + dz * dz < v.classes()[p.distance_class & 15] * lod * lod; } if (p.kind == REGION_MESH) { float q = 0; for (int k = 0; k < 3; ++k) { const float o = std::max({p.lo[k] - h[k], 0.f, h[k] - p.hi[k]}); q += o * o; } in = in && q < 167.f * 167.f * draw * draw; } n[p.kind] += in; }
        for (int k = 0; k < 2; ++k) { auto g = last.find(k ? 0x4d72b8 : 0x53746a); if (g == last.end()) continue; const bool ok = g->second[0] <= n[k]; bad |= !ok; printf("%s at %.0f %.0f %.0f: the game listed %.1f (%.2f sections each); the store has %u near enough in all directions, %u in the city (%.2f sections each): %s\n", k ? "pieces" : "district meshes", h[0], h[1], h[2], g->second[0], g->second[1] / g->second[0], n[k], all[k], sec[k] / all[k], ok ? "possible" : "TOO FEW"); } }
    return bad;
}

// Is this store the right one for these packs? Quick: version, and every pack with the same size and not newer than the store. 0 yes, 1 no (write it again), 2 packs missing
static int fresh(std::string dir, const char* file)
{
    if (dir.back() != '/' && dir.back() != '\\') dir += '/'; WIN32_FILE_ATTRIBUTE_DATA s, p; if (!GetFileAttributesExA((dir + "CITY_ARENA.PCPACK").c_str(), GetFileExInfoStandard, &p)) { puts("packs missing"); return 2; }
    mapped m; view v; if (!GetFileAttributesExA(file, GetFileExInfoStandard, &s) || !m.open(file) || !v.open(m.p, m.n)) { puts("no store of this version"); return 1; }
    for (uint32_t i = 0; i < v.count(PACKS); ++i) { const pack& k = v.packs()[i]; if (!GetFileAttributesExA((dir + v.text(k.name) + ".PCPACK").c_str(), GetFileExInfoStandard, &p) || p.nFileSizeLow != k.size || p.nFileSizeHigh || CompareFileTime(&p.ftLastWriteTime, &s.ftLastWriteTime) > 0) { printf("changed: %s\n", v.text(k.name)); return 1; } }
    puts("fresh"); return 0;
}

int main(int c, char** a)
{
    SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS); setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
    if (c >= 4 && !strcmp(a[1], "write")) { const double t = now(); writer w; w.dir = a[2]; if (w.dir.back() != '/' && w.dir.back() != '\\') w.dir += '/'; if (GetFileAttributesA((w.dir + "CITY_ARENA.PCPACK").c_str()) == INVALID_FILE_ATTRIBUTES || GetFileAttributesA((w.dir + "GAME.PCPACK").c_str()) == INVALID_FILE_ATTRIBUTES) { printf("the packs of the city are not in %s\n", w.dir.c_str()); return 2; } const bool ok = w.run(a[3]); if (ok) printf("progress 100\n"); printf("%.1f s\n", now() - t); return !ok; }
    if (c >= 4 && !strcmp(a[1], "fresh")) return fresh(a[2], a[3]);
    if (c < 3) { puts("citystore write PACKS FILE | info FILE | check FILE LOG [DrawDistanceScale LodScale] | list FILE DISTRICT | near FILE X Z R"); return 2; }
    mapped m; view v; const double t = now(); if (!m.open(a[2]) || !v.open(m.p, m.n)) { printf("%s is no city store of version %u\n", a[2], VERSION); return 1; } const double dt = now() - t;
    if (!strcmp(a[1], "info")) return info(v, dt); if (!strcmp(a[1], "check") && c >= 4) return check(v, a[3], c > 4 ? (float)atof(a[4]) : 1, c > 5 ? (float)atof(a[5]) : 1);
    auto show = [&](const part& p) { static const char* K[] = {"mesh", "piece", "box", "object", "far", "water"}; uint32_t t = 0; const mesh& e = v.meshes()[p.mesh]; for (uint32_t s = 0; s < e.submesh_count; ++s) t += v.submeshes()[e.first_submesh + s].index_count / 3; printf("%016llx %-9s %-6s %-28s order %4u group %2u class %3u  %9.3f %8.3f %9.3f  %5u triangles %2u parts\n", (unsigned long long)p.id, v.text(v.districts()[p.district].name), K[p.kind], v.text(p.name), p.order, p.group, p.distance_class, p.m[3], p.m[7], p.m[11], t, e.submesh_count); };
    if (!strcmp(a[1], "list") && c >= 4) { for (uint32_t i = 0; i < v.count(DISTRICTS); ++i) if (!_stricmp(v.text(v.districts()[i].name), a[3])) for (uint32_t k = 0; k < v.districts()[i].part_count; ++k) show(v.parts()[v.districts()[i].first_part + k]); return 0; }
    if (!strcmp(a[1], "near") && c >= 6) { const float x = (float)atof(a[3]), z = (float)atof(a[4]), r = (float)atof(a[5]); uint32_t n[4] = {}; for (uint32_t i = 0; i < v.count(PARTS); ++i) { const part& p = v.parts()[i]; const district& d = v.districts()[p.district]; if (d.kind || d.variant) continue; const float dx = std::max({p.lo[0] - x, 0.f, x - p.hi[0]}), dz = std::max({p.lo[2] - z, 0.f, z - p.hi[2]}); if (dx * dx + dz * dz < r * r) { ++n[p.kind]; show(p); } } printf("%u district meshes, %u pieces, %u boxes, %u objects\n", n[0], n[1], n[2], n[3]); return 0; }
    puts("unknown command"); return 2;
}
