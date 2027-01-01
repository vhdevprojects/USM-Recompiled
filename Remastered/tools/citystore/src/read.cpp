#include <windows.h>
// read.cpp: packs and scene files. Grammar of the scene file from un_mash_scene_entities (0x0055A680) and what it calls.
#include "read.h"

uint32_t name_hash(const std::string& s) { uint32_t r = 0; for (char c : s) r = (uint8_t)tolower((unsigned char)c) + 33 * r; return r; }

bool pack_file::open(const std::string& dir, const std::string& n)
{
    name = n; FILE* h = fopen((dir + n + ".PCPACK").c_str(), "rb"); if (!h) return false;
    fseek(h, 0, SEEK_END); b.resize(ftell(h)); fseek(h, 0, SEEK_SET); const size_t got = fread(b.data(), 1, b.size(), h); fclose(h); if (got != b.size() || got < 0x400) return false;
    const uint32_t d = u(0x18), base = u(0x1c), m = d + 16;
    auto al = [&](uint32_t q, uint32_t k) { const uint32_t r = (q - d) % k; return r ? q + k - r : q; };
    auto V = [&](int i) { return w(m + i * 8 + 4); };
    uint32_t q = al(m + 0x2BC, 8); q = al(q, 4) + 4 * V(0); q = al(al(q, 4), 8);
    for (int i = 0; i < V(1); ++i, q += 16) res.push_back({u(q), u(q + 4), base + u(q + 8), u(q + 12)});
    q = al(q, 4);
    for (int v = 2; v < 13; ++v) {
        q = al(q, 8); auto* l = v == 2 ? &tex : v == 3 ? &meshfile : v == 7 ? &matfile : nullptr;
        for (int i = 0; i < V(v); ++i, q += 12) if (l) l->push_back({u(q), u(q + 4) & 255, base + u(q + 8), u(q + 4) >> 8});
        q = al(q, 4);
    }
    for (uint32_t i = 0; i < tex.size(); ++i) tex_by.emplace(tex[i].hash, i);
    for (auto* l : {&matfile, &meshfile}) for (auto& e : *l) {
        if (e.off + 0x20 > b.size() || memcmp(&b[e.off], "PCM ", 4)) continue;
        for (uint32_t i = 0, c = u(e.off + 8); i < c; ++i) {
            const uint32_t k = e.off + 0x20 + 12 * i, at = e.off + u(k + 4), ty = u(k) >> 24;
            if (ty == 1) mat.emplace(u(e.off + u(at)), mat_ref{e.off, at}); else if (ty == 2) mesh.emplace(u(e.off + u(at)), mesh_ref{e.off, at});
        }
    }
    return true;
}

static bool matrix_at(const bytes& p, uint32_t q)
{
    if (p.f(q + 60) != 1 || p.f(q + 12) != 0 || p.f(q + 28) != 0 || p.f(q + 44) != 0) return false;
    for (int i = 0; i < 3; ++i) { const float a = p.f(q + 16 * i), b = p.f(q + 16 * i + 4), c = p.f(q + 16 * i + 8), l = a * a + b * b + c * c; if (!(l > 1e-6f && l < 1e6f)) return false; }
    return std::isfinite(p.f(q + 48)) && std::isfinite(p.f(q + 52)) && std::isfinite(p.f(q + 56));
}
static void mul(const float* a, const float* b, float* o)  // rows: first a, then b
{
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) { o[4 * i + j] = 0; for (int k = 0; k < 4; ++k) o[4 * i + j] += a[4 * i + k] * b[4 * k + j]; }
}
// text that belongs to its number: a fixed string
static bool fixed_at(const bytes& p, uint32_t q) { if (p.c(q + 4) < 48) return false; const std::string s = p.s(q + 4); return s.size() > 2 && (name_hash(s) == p.u(q) || (s.size() >= 27 && p.u(q) == p.u(q - 8))); }  // a longer name is cut off, its number is that of the whole name and stands twice

// One object. head: its (or its group's) header, shared: [s0, s1), body: [S, E)
static void read_entity(const pack_file& p, uint32_t head, uint32_t s0, uint32_t s1, uint32_t S, uint32_t E, const float* set, scene& out, const pack_file& arena, int depth, uint32_t given = 0)
{
    const uint32_t cls = p.w(head + 12), hf = p.u(head + 4); const uint32_t owner = out.objects - 1;
    const uint32_t flags = p.u(S + 4), ext = p.u(S + 8), entity = depth ? given : p.u(S + 0x10);
    auto root = [&](uint32_t from, bool last, float* m) { bool ok = false; for (uint32_t q = (from + 15) & ~15u; q + 64 <= E; q += 16) if (matrix_at(p, q)) { for (int i = 0; i < 16; ++i) m[i] = p.f(q + 4 * i); ok = true; if (!last) break; q += 48; } return ok; };
    float R[16];
    auto light_at = [&](uint32_t at, uint32_t from, uint32_t to, const float* m, uint32_t of) { lamp l{}; memcpy(l.m, m, 64); l.at = at; l.owner = owner; l.object_flags = of; l.from = &p; for (uint32_t k = from; k + 32 <= to; k += 4) if (fixed_at(p, k)) { l.texture = p.u(k); l.texture_name = p.s(k + 4); break; } if (p.u(at) > 2) { ++out.lamps_lost; return; } out.lamps.push_back(l); };
    if (cls == 14) { if (!root(S + 0x6C, false, R)) { ++out.lamps_lost; return; } const uint32_t at = ((S + 0x6C + 15) & ~15u) + 64; if (set) memcpy(R, set, 64); light_at(at, s0 + 8, s1, R, flags); return; }
    if (cls == 3) {                                                                            // actor: one mesh
        if (!(hf & 8)) { ++out.no_mesh; return; }
        uint32_t q = s0; while (q + 32 <= s1 && !fixed_at(p, q)) q += 4;
        if (q + 32 > s1 || !root(S + 0xC0, false, R)) { out.miss(0, p.name, cls, s0 - head); return; }
        if (set) memcpy(R, set, 64);
        placed x{p.u(q), {}, owner, flags, ext, cls}; memcpy(x.m, R, 64); x.entity = entity; out.placed_.push_back(x); return;
    }
    if (cls == 6) {                                                                            // copy of a conglomerate that stands in its own file (type 4)
        ++out.clones; if (depth || !root(S + 0xD0, false, R)) { out.miss(1, p.name, cls, s0 - head); return; }
        for (auto* k : {&p, &arena}) for (auto& e : k->res) if (e.type == 4 && e.hash == p.u(s0 + 16)) {
            read_entity(*k, e.off, e.off + k->u(e.off + 8), e.off + e.size, e.off + 16, e.off + e.size, R, out, arena, 1, entity); return; }
        ++out.clones_missing; return;
    }
    if (cls != 5) { ++out.no_mesh; return; }
    const uint32_t n = p.w(S + 0xC4), na = p.w(S + 0xD4), nr = p.w(S + 0xDC), nb = p.w(S + 0xCC);
    uint32_t q = (S + 0x130 + 15) & ~15u; bool found = false;
    for (; q + 64 * (na + nr) <= E; q += 16) { found = true; for (uint32_t i = 0; i < na + nr && found; ++i) found = matrix_at(p, q + 64 * i); if (found) break; }
    if (!found || na != n || nr < n + nb + 1 || !root(q + 64 * (na + nr), true, R)) { out.miss(2, p.name, cls, s0 - head); return; }
    if (set) memcpy(R, set, 64);
    const uint32_t rel = q + 64 * na; std::vector<uint8_t> par(n);
    bool good = true; for (uint32_t i = 0; i < n; ++i) { par[i] = p.c(s0 + 4 + i); good = good && (par[i] == 255 || (par[i] < n && par[i] != i)); }
    if (good) for (uint32_t i = 0; i < n && good; ++i) { uint32_t k = i, c = 0; while (par[k] != 255 && c++ <= n) k = par[k]; good = c <= n; }
    if (!good) { ++out.parents_guessed; for (auto& x : par) x = 255; }
    std::vector<float> M(16 * n + 16);
    std::vector<uint32_t> bone, own; for (uint32_t k = q + 64 * (na + nr); k + 0x44 <= E; k += 16) if (p.u(k) == 0x7ace5bad) { const uint32_t i = p.w(k + 0x42); if (i && i < nr) { bone.push_back(i); own.push_back(k); } }  // every part says which matrix is its own
    if (bone.size() != n) { bone.resize(n); for (uint32_t i = 0; i < n; ++i) bone[i] = i + 1; if (nr != n + nb + 1) ++out.matrix_guessed; }
    std::vector<bool> done(n); for (uint32_t left = n; left;) for (uint32_t i = 0; i < n; ++i) { if (done[i] || (par[i] != 255 && !done[par[i]])) continue; float r[16]; for (int k = 0; k < 16; ++k) r[k] = p.f(rel + 64 * bone[i] + 4 * k); mul(r, par[i] == 255 ? R : &M[16 * par[i]], &M[16 * i]); done[i] = true; --left; }  // a parent may stand behind its child
    // members in the shared part: u16 class, up to a multiple of 4, header (0, flags, 0, class), then what belongs to it
    std::vector<uint32_t> at;
    for (uint32_t k = s0 + 4; k + 20 <= s1 && at.size() < n; k += 4) if (p.w(k) == p.w(k + 16) && p.w(k) <= 27 && p.u(k + 4) == 0 && p.u(k + 12) == 0 && p.u(k + 8) < 0x10000 && p.w(k + 16)) { at.push_back(k); k += 24; }
    if (at.size() != n) { out.miss(3, p.name, cls, s0 - head); }
    for (uint32_t i = 0; i < at.size(); ++i) {
        const uint32_t a = at[i] + 4, e = i + 1 < at.size() ? at[i + 1] : s1; const uint32_t c = p.w(a + 12); if (c == 14) { if (own.size() == n && at.size() == n) light_at(own[i] + 0x6C, a + 24, e, &M[16 * i], p.u(a + 16)); else ++out.lamps_lost; } if (!(p.u(a + 4) & 8)) continue;
        uint32_t k = a + 16; while (k + 32 <= e && !fixed_at(p, k)) k += 4;
        if (k + 32 > e) { out.miss(4, p.name, cls, s0 - head); continue; }
        placed x{p.u(k), {}, owner, p.u(a + 16), p.u(a + 20), c}; memcpy(x.m, &M[16 * i], 64); x.entity = entity; out.placed_.push_back(x);
    }
    if (hf & 8) {                                                                               // the conglomerate has a mesh of its own (with bones)
        uint32_t k = at.empty() ? s0 : at.back() + 20, last = 0; for (; k + 32 <= s1; k += 4) if (fixed_at(p, k)) last = k;
        if (last) { placed x{p.u(last), {}, owner, flags, ext, cls}; memcpy(x.m, R, 64); x.entity = entity; out.placed_.push_back(x); } else out.miss(5, p.name, cls, s0 - head);
    }
}

scene read_scene(const pack_file& p, const pack_file& arena)
{
    scene s; const entry* r = nullptr; for (auto& e : p.res) if (e.type == 10) { r = &e; break; } if (!r) return s;
    const uint32_t o = r->off, end = o + r->size; auto up = [&](uint32_t q, uint32_t n) { return o + ((q - o + n - 1) & ~(n - 1)); };
    uint32_t q = up(o + 8, 16) + 0x30 * p.u(o + 4) + 8; const uint32_t groups = p.u(q); q += 4;
    for (uint32_t g = 0; g < groups && q < end; ++g) {
        uint32_t head = 0, first = 0; const uint32_t c = p.u(q); q += 4;
        for (uint32_t i = 0; i < c && q < end; ++i) {
            const uint32_t size = p.u(q); q = up(q + 4, 16); if (!i) { head = q; first = size; }
            ++s.objects; read_entity(p, head, head + p.u(head + 8), head + first, i ? q : q + 16, i ? q + size : head + p.u(head + 8), nullptr, s, arena, 0);
            q = up(q + size, 4); const uint32_t more = p.u(q); q = up(q + 4, 8) + 32 * more; s.regions_more += more;
        }
    }
    while (q + 4 <= end) {
        const uint32_t t = p.u(q); q += 4;
        if (t == 18) { s.whole = q == end; break; }
        if (t == 6) { const uint32_t c = p.u(q); s.triggers += c; q += 4 + 0xA8 * c; }
        else if (t == 3) q += p.u((o + ((q - o + 63) & ~63u)) + 0x60);
        else if (t == 9) { const uint32_t c = p.u(q); q += 8; for (uint32_t i = 0; i < c && q < end; ++i) q += 0x30 + 36 * p.u(q + 0x28); s.frame_maps += c; }
        else if (t == 14 || t == 17) { const uint32_t n = p.u(q); q += 4; s.group_of_region_mesh.resize(n); for (uint32_t i = 0; i < n; ++i) s.group_of_region_mesh[i] = p.c(q + i); q = up(q + n, 4); }
        else if (t == 15) {
            const uint32_t c = p.u(q); q += 4; if (!c) continue;
            for (uint32_t i = 0; i < c; ++i) s.distance_sq.push_back(p.f(q + 4 * i)); q = up(q + 4 * c, 16);
            for (uint32_t i = 0; i < 4 * c; ++i) s.centre.push_back(p.f(q + 4 * i)); q += 16 * c;
        } else if (t == 11) {
            q = up(q, 8); const uint32_t nm = p.w(q + 16), nt = p.w(q + 18), np = p.w(q + 20), len = p.w(q + 22), hm = o + ((q - o + 0x1f) & ~7u), ht = hm + 4 * nm, pc = up(ht + 4 * nt, 4);
            for (uint32_t i = 0; i < nt; ++i) s.lego_mats.push_back(p.u(ht + 4 * i));
            for (uint32_t i = 0; i < np; ++i) {
                const uint32_t e = pc + 32 * i; piece x{{p.f(e + 4), p.f(e + 8), p.f(e + 12)}, p.w(e + 2), p.c(e + 16), p.c(e + 17), {}, 0, e};
                if (!(x.flags & 16)) { x.mesh_hash = p.u(hm + 4 * p.u(e + 24)); for (int k = 0; k < 4; ++k) x.over[k] = p.c(e + 28 + k); }
                s.pieces.push_back(x);
            }
            q += len;
        } else break;
    }
    return s;
}
