// order.h: a fixed winner wherever two surfaces of the city lie in one plane, and the list of what is to be drawn (CITY-RULES 4 and 5).
// Worked out once when the store is made. Rank 0 is the front one and never moves: marks and shadows of the game lie on it.
// Rank N lies N steps behind. Surfaces that lie on top (dirt, posters: layer 1 to 3) are lifted instead and have ranks among themselves.
#pragma once
#include "city_store.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
namespace order_ns {
using namespace city_store;
struct result { std::vector<item> rows; std::vector<uint32_t> more; uint64_t triangles = 0, tests = 0, pairs = 0, behind[8] = {}, opposite = 0, gap = 0, split = 0, inside = 0, wide = 0, twins = 0, backs = 0, lifted = 0; };
struct tri { float p[3][3], n[3], d, size, area, twin, cover; uint32_t part; uint8_t layer, two, late, rank, one, near_back; };  // late: 0 lies in front by its nature (glass, masks), 1 solid, 2 hidden at the start
inline bool overlap(const tri& a, const tri& c, bool& turned, float& gap)  // same plane (3 mm) and more than 1 cm into each other
{
    const float nn = a.n[0] * c.n[0] + a.n[1] * c.n[1] + a.n[2] * c.n[2]; turned = nn < 0; if (fabsf(nn) < 0.9999f || (turned && !a.two && !c.two)) return false;
    gap = 0; for (auto& p : c.p) { const float g = fabsf((p[0] - a.p[0][0]) * a.n[0] + (p[1] - a.p[0][1]) * a.n[1] + (p[2] - a.p[0][2]) * a.n[2]); if (g > 0.003f) return false; gap = std::max(gap, g); }
    const int k = fabsf(a.n[0]) > fabsf(a.n[1]) ? fabsf(a.n[0]) > fabsf(a.n[2]) ? 0 : 2 : fabsf(a.n[1]) > fabsf(a.n[2]) ? 1 : 2, u = (k + 1) % 3, v = (k + 2) % 3;
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 3; ++e) {
        const tri& t = s ? c : a; const float *p = t.p[e], *q = t.p[(e + 1) % 3]; float x = q[v] - p[v], y = p[u] - q[u]; const float l = sqrtf(x * x + y * y); if (l < 1e-6f) return false; x /= l; y /= l;
        float r[2][2] = {{1e30f, -1e30f}, {1e30f, -1e30f}}; for (int i = 0; i < 3; ++i) { const float g0 = (a.p[i][u] - p[u]) * x + (a.p[i][v] - p[v]) * y, g1 = (c.p[i][u] - p[u]) * x + (c.p[i][v] - p[v]) * y; r[0][0] = fminf(r[0][0], g0); r[0][1] = fmaxf(r[0][1], g0); r[1][0] = fminf(r[1][0], g1); r[1][1] = fmaxf(r[1][1], g1); }
        if (fminf(r[0][1], r[1][1]) - fmaxf(r[0][0], r[1][0]) < 0.01f) return false; }
    return true;
}
inline float shared_area(const tri& a, const tri& c)  // of two triangles in one plane
{
    const int k = fabsf(a.n[0]) > fabsf(a.n[1]) ? fabsf(a.n[0]) > fabsf(a.n[2]) ? 0 : 2 : fabsf(a.n[1]) > fabsf(a.n[2]) ? 1 : 2, u = (k + 1) % 3, v = (k + 2) % 3; float P[12][2], Q[12][2]; int n = 3; for (int i = 0; i < 3; ++i) { P[i][0] = a.p[i][u] - a.p[0][u]; P[i][1] = a.p[i][v] - a.p[0][v]; }
    float c2[3][2]; for (int i = 0; i < 3; ++i) { c2[i][0] = c.p[i][u] - a.p[0][u]; c2[i][1] = c.p[i][v] - a.p[0][v]; } const float turn = (c2[1][0] - c2[0][0]) * (c2[2][1] - c2[0][1]) - (c2[1][1] - c2[0][1]) * (c2[2][0] - c2[0][0]) < 0 ? -1.f : 1.f;
    for (int e = 0; e < 3 && n; ++e) { const float *p = c2[e], *q = c2[(e + 1) % 3]; auto side = [&](const float* x) { return turn * ((q[0] - p[0]) * (x[1] - p[1]) - (q[1] - p[1]) * (x[0] - p[0])); }; int m = 0; for (int i = 0; i < n; ++i) { const float *x = P[i], *y = P[(i + 1) % n]; const float s = side(x), t = side(y); if (s >= 0) { Q[m][0] = x[0]; Q[m++][1] = x[1]; } if ((s >= 0) != (t >= 0)) { const float w = s / (s - t); Q[m][0] = x[0] + (y[0] - x[0]) * w; Q[m++][1] = x[1] + (y[1] - x[1]) * w; } } memcpy(P, Q, sizeof P); n = m; }
    float s = 0; for (int i = 0; i < n; ++i) s += P[i][0] * P[(i + 1) % n][1] - P[i][1] * P[(i + 1) % n][0]; return fabsf(s) / 2 / fabsf(a.n[k]);
}
inline uint32_t layer_of(const view& v, uint32_t mi, const submesh& s) { if (s.flags & S_BIAS_2) return 2; if (s.flags & S_BIAS_1) return 1; if (mi == NONE) return 0; const material& m = v.materials()[mi]; if (m.bias > 0) return (uint32_t)std::clamp((int)lroundf(m.bias), 1, 3); return m.flags & M_OVERLAY ? 1 : 0; }
inline void pack_dir(const float* n, int16_t* o)  // octahedral, snorm16 twice
{
    const float s = 1 / (fabsf(n[0]) + fabsf(n[1]) + fabsf(n[2])); float x = n[0] * s, y = n[1] * s; if (n[2] < 0) { const float a = (1 - fabsf(y)) * (x < 0 ? -1.f : 1.f), b = (1 - fabsf(x)) * (y < 0 ? -1.f : 1.f); x = a; y = b; } o[0] = (int16_t)lroundf(x * 32767); o[1] = (int16_t)lroundf(y * 32767);
}
inline result work(const view& v)
{
    result R; std::vector<tri> T; struct sub_ref { uint32_t part, sub, first; bool mirrored; }; std::vector<sub_ref> refs;
    for (uint32_t pi = 0; pi < v.count(PARTS); ++pi) {
        const part& P = v.parts()[pi]; if (P.kind == FAR_MESH || P.kind == WATER_MESH) continue; if (!strncmp(v.text(P.name), "col_", 4) || strstr(v.text(P.name), "_col_")) continue;
        const mesh& M = v.meshes()[P.mesh]; const float* m = P.m; const float sx = P.hi[0] - P.lo[0], sy = P.hi[1] - P.lo[1], sz = P.hi[2] - P.lo[2], size = sqrtf(sx * sx + sy * sy + sz * sz);
        const float det = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) + m[2] * (m[4] * m[9] - m[5] * m[8]);
        for (uint32_t si = M.first_submesh; si < M.first_submesh + M.submesh_count; ++si) {
            const submesh& S = v.submeshes()[si]; if (!S.index_count) continue; const uint32_t mi = v.material_of(P, S); const material* q = mi == NONE ? nullptr : &v.materials()[mi]; refs.push_back({pi, si, (uint32_t)T.size(), det < 0});
            const uint32_t* ix = v.indices() + S.first_index; for (uint32_t t = 0; t < S.index_count / 3; ++t) {
                tri x{}; x.part = pi; x.size = size; x.layer = (uint8_t)layer_of(v, mi, S); x.two = q && q->flags & M_TWO_SIDED; x.late = !v.shown(P) ? 2 : q && q->blend >= MIX ? 0 : 1;
                for (int k = 0; k < 3; ++k) { const float* c = v.vertices()[S.first_vertex + ix[3 * t + k]].p; for (int j = 0; j < 3; ++j) x.p[k][j] = m[4 * j] * c[0] + m[4 * j + 1] * c[1] + m[4 * j + 2] * c[2] + m[4 * j + 3]; }
                double f[2][3], n[3], l = 0; for (int j = 0; j < 3; ++j) { f[0][j] = (double)x.p[1][j] - x.p[0][j]; f[1][j] = (double)x.p[2][j] - x.p[0][j]; } for (int j = 0; j < 3; ++j) { const int a = (j + 1) % 3, b = (j + 2) % 3; n[j] = f[0][a] * f[1][b] - f[0][b] * f[1][a]; l += n[j] * n[j]; }
                l = sqrt(l) * (det < 0 ? -1 : 1); x.area = (float)fabs(l) / 2; if (fabs(l) > 1e-5) { double d = 0; for (int j = 0; j < 3; ++j) { x.n[j] = (float)(n[j] / l); d += n[j] / l * x.p[0][j]; } x.d = (float)d; } T.push_back(x); } } }
    R.triangles = T.size();
    // cells of 16 m, direction, distance of the plane from the middle of the cell; what is near a border of two numbers goes into both
    struct slot { uint64_t key; uint32_t t; }; std::vector<slot> H; H.reserve(T.size() * 3); constexpr float C = 16;
    for (uint32_t i = 0; i < T.size(); ++i) { const tri& t = T[i]; if (!t.n[0] && !t.n[1] && !t.n[2]) continue; int lo[3], hi[3]; uint64_t cells = 1; for (int a = 0; a < 3; ++a) { lo[a] = (int)floorf((std::min({t.p[0][a], t.p[1][a], t.p[2][a]}) - 0.01f) / C); hi[a] = (int)floorf((std::max({t.p[0][a], t.p[1][a], t.p[2][a]}) + 0.01f) / C); cells *= hi[a] - lo[a] + 1; } if (cells > 200000) { ++R.wide; continue; }
        const float g = t.n[0] * 0.83f + t.n[1] * 0.51f + t.n[2] * 0.37f < 0 ? -1.f : 1.f; int nq[3][2]; for (int a = 0; a < 3; ++a) { const float q = t.n[a] * g * 20 + 20.37f; nq[a][0] = (int)floorf(q - 0.3f); nq[a][1] = (int)floorf(q + 0.3f); }
        for (int x = lo[0]; x <= hi[0]; ++x) for (int y = lo[1]; y <= hi[1]; ++y) for (int z = lo[2]; z <= hi[2]; ++z) {
            const float d = g * (t.d - (t.n[0] * (x + .5f) + t.n[1] * (y + .5f) + t.n[2] * (z + .5f)) * C); if (fabsf(d) > C * 0.9f) continue; const int d0 = (int)floorf((d - 0.006f) * 20 + 0.29f), d1 = (int)floorf((d + 0.006f) * 20 + 0.29f);
            for (int a = nq[0][0]; a <= nq[0][1]; ++a) for (int b = nq[1][0]; b <= nq[1][1]; ++b) for (int c = nq[2][0]; c <= nq[2][1]; ++c) for (int e = d0; e <= d1; ++e) { uint64_t k = t.layer; for (int w : {x, y, z, a, b, c, e}) { k = (k ^ (uint32_t)w) * 0x9E3779B97F4A7C15ull; k ^= k >> 29; } H.push_back({k, i}); } } }
    std::sort(H.begin(), H.end(), [](const slot& a, const slot& b) { return a.key != b.key ? a.key < b.key : a.t < b.t; });
    // who is in front: glass and masks before walls, then the smaller thing, then the one the game draws later; hidden things last
    auto front = [&](uint32_t a, uint32_t b) { const tri &x = T[a], &y = T[b]; if (x.late != y.late) return x.late < y.late; if (x.size != y.size) return x.size < y.size; return a > b; };
    auto together = [&](uint32_t a, uint32_t b) { const uint32_t x = v.parts()[a].district, y = v.parts()[b].district; if (x == y) return true; const district &p = v.districts()[x], &q = v.districts()[y]; return (p.base == NONE ? x : p.base) != (q.base == NONE ? y : q.base); };  // two states of one district are never seen together
    std::vector<uint64_t> E; std::vector<std::array<uint32_t, 2>> opp; for (size_t i = 0; i < H.size();) { size_t j = i + 1; while (j < H.size() && H[j].key == H[i].key) ++j;
        for (size_t a = i; a < j; ++a) for (size_t b = a + 1; b < j; ++b) { const uint32_t x = H[a].t, y = H[b].t; if (x == y) continue; ++R.tests; bool turned; float gap; if ((!overlap(T[x], T[y], turned, gap) && !overlap(T[y], T[x], turned, gap)) || !together(T[x].part, T[y].part)) continue; if (turned) { ++R.opposite; opp.push_back({x, y}); T[x].twin = std::max(T[x].twin, T[y].area); T[y].twin = std::max(T[y].twin, T[x].area); continue; } if (gap > .001f) ++R.gap; if (T[x].part == T[y].part) ++R.inside; const bool f = front(x, y); E.push_back((uint64_t)(f ? y : x) << 32 | (f ? x : y)); } i = j; }
    // Backs of two sided surfaces in one plane with the front of another: who looks at that front must not see the back. Where the back is covered (90 %) it is switched off for these triangles.
    std::sort(opp.begin(), opp.end()); opp.erase(std::unique(opp.begin(), opp.end()), opp.end()); for (auto& p : opp) { tri &x = T[p[0]], &y = T[p[1]]; const float s = shared_area(x, y); x.cover += s; y.cover += s; } for (auto& t : T) { t.one = t.two && t.cover > .9f * t.area && t.area > 0; R.backs += t.one; }
    for (auto& p : opp) { tri &x = T[p[0]], &y = T[p[1]]; x.near_back |= x.two && !x.one; y.near_back |= y.two && !y.one; }  // only partly covered: lifted a little off the other
    std::vector<slot>().swap(H); std::sort(E.begin(), E.end()); E.erase(std::unique(E.begin(), E.end()), E.end()); R.pairs = E.size();
    std::vector<uint32_t> b; for (size_t i = 0; i < E.size(); ++i) if (!i || E[i] >> 32 != E[i - 1] >> 32) b.push_back((uint32_t)i); std::sort(b.begin(), b.end(), [&](uint32_t x, uint32_t y) { return front((uint32_t)(E[x] >> 32), (uint32_t)(E[y] >> 32)); });
    for (uint32_t i : b) { const uint32_t me = (uint32_t)(E[i] >> 32); int r = 0; for (size_t k = i; k < E.size() && E[k] >> 32 == me; ++k) r = std::max(r, T[(uint32_t)E[k]].rank + 1); T[me].rank = (uint8_t)std::min(r, 7); }
    for (auto& t : T) { t.near_back = t.near_back && !t.rank && !t.layer && t.area > 5e-6f; R.lifted += t.near_back; }
#ifdef OPPOSITE_LIST
    { for (auto& f : refs) { const uint32_t n = v.submeshes()[f.sub].index_count / 3; double all = 0, back = 0; for (uint32_t t = 0; t < n; ++t) { all += T[f.first + t].area; if (T[f.first + t].twin > .4f * T[f.first + t].area) back += T[f.first + t].area; } for (uint32_t t = 0; t < n; ++t) T[f.first + t].size = back > .6 * all || T[f.first + t].one ? 1.f : 0.f; }
      std::map<std::string, double> w; double left = 0; uint32_t cnt = 0; for (auto& p : opp) { tri &x = T[p[0]], &y = T[p[1]]; const bool cx = x.two && !x.size && (x.rank || x.layer), cy = y.two && !y.size && (y.rank || y.layer); if (!cx && !cy) continue; const float s = shared_area(x, y); ++cnt; left += s; auto nm = [&](const tri& t) { return std::string(v.text(v.parts()[t.part].name)) + (t.two ? t.size ? "(two, one side)" : "(two)" : ""); }; w[nm(cx ? x : y) + " back against " + nm(cx ? y : x)] += s; }
      std::vector<std::pair<double, std::string>> l; for (auto& [k, q] : w) l.push_back({q, k}); std::sort(l.rbegin(), l.rend()); printf("pairs left %u, %.0f m2, %zu kinds\n", cnt, left, l.size()); for (size_t i = 0; i < l.size() && i < 25; ++i) printf("  %.1f m2 %s\n", l[i].first, l[i].second.c_str()); }
#endif
    // rows. What stays in place (rank 0, layer 0) is one row for each part and submesh; what is moved has one row for each rank and direction, because the whole row is moved along its dir.
    std::unordered_map<std::string, uint32_t> had; std::map<uint64_t, uint32_t> thing;
    for (size_t fi = 0; fi < refs.size(); ++fi) { auto& f = refs[fi];
        const submesh& S = v.submeshes()[f.sub]; const part& P = v.parts()[f.part]; const uint32_t n = S.index_count / 3; double all = 0, back = 0; std::map<uint64_t, std::vector<uint32_t>> set;
        for (uint32_t t = 0; t < n; ++t) { const tri& x = T[f.first + t]; all += x.area; if (x.twin > .4f * x.area) back += x.area; ++R.behind[x.rank]; uint64_t k = 0; if ((x.rank || x.layer || x.near_back) && x.area > 5e-6f) { int16_t o[2]; const float r[3] = {roundf(x.n[0] * 100), roundf(x.n[1] * 100), roundf(x.n[2] * 100)}; pack_dir(r, o); k = (uint64_t)(x.rank + 1) << 32 | (uint32_t)(uint16_t)o[0] << 16 | (uint16_t)o[1];
                bool same = true; for (int e = 0; e < 3; ++e) { const int16_t* q = v.vertices()[S.first_vertex + v.indices()[S.first_index + 3 * t + e]].n; float s = 0, l2 = 0; for (int j = 0; j < 3; ++j) { const float c = P.m[4 * j] * q[0] + P.m[4 * j + 1] * q[1] + P.m[4 * j + 2] * q[2]; s += c * x.n[j]; l2 += c * c; } same = same && s > .9995f * sqrtf(l2) && l2 > 1; } if (same) k = (uint64_t)(x.rank + 1) << 32 | 1ull << 40; } if (x.one) k |= 1ull << 41; if (x.near_back) k |= 1ull << 42; set[k].push_back(t); }
        item w{}; w.part = f.part; w.object = P.kind == OBJECT ? thing.emplace((uint64_t)P.district << 32 | P.owner, f.part).first->second : f.part; w.district = P.district; w.submesh = f.sub; w.material = v.material_of(P, S); w.first_vertex = S.first_vertex; const tri& t0 = T[f.first]; w.layer = t0.layer;
        const uint32_t bl = w.material == NONE ? SOLID : v.materials()[w.material].blend; w.flags = (f.mirrored ? I_MIRRORED : 0) | (t0.two ? I_TWO_SIDED : 0) | (all > 0 && back > .6 * all ? I_ONE_SIDE : 0) | (bl == TEST ? I_HOLES : bl >= MIX ? I_BLENDED : 0) | (t0.late == 2 ? I_START_HIDDEN : 0); R.twins += !!(w.flags & I_ONE_SIDE);
        if (set.size() > 1) ++R.split;
        for (auto& [k, l] : set) { item q = w; float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f}; const tri& a = T[f.first + l[0]]; q.rank = a.rank; if (a.one) q.flags |= I_ONE_SIDE; if (a.near_back) q.flags |= I_LIFT; if (k >> 40 & 1) q.flags |= I_BY_NORMAL; else if (k & ~(1ull << 41)) pack_dir(a.n, q.dir); else if (set.size() == 1) q.layer = 0;
            for (uint32_t t : l) for (auto& p : T[f.first + t].p) for (int j = 0; j < 3; ++j) { lo[j] = std::min(lo[j], p[j]); hi[j] = std::max(hi[j], p[j]); } for (int j = 0; j < 3; ++j) q.center[j] = (lo[j] + hi[j]) / 2;
            float r2 = 0; for (uint32_t t : l) for (auto& p : T[f.first + t].p) { float s = 0; for (int j = 0; j < 3; ++j) s += (p[j] - q.center[j]) * (p[j] - q.center[j]); r2 = std::max(r2, s); } q.radius = sqrtf(r2);
            if (set.size() == 1) { q.first_index = S.first_index; q.index_count = S.index_count; }
            else { std::string s; s.reserve(l.size() * 12); for (uint32_t t : l) s.append((const char*)(v.indices() + S.first_index + 3 * t), 12); auto [i, fresh] = had.emplace(s, (uint32_t)R.more.size()); if (fresh) { const size_t o = R.more.size(); R.more.resize(o + s.size() / 4); memcpy(&R.more[o], s.data(), s.size()); } q.first_index = v.count(INDICES) + i->second; q.index_count = (uint32_t)s.size() / 4; }
            R.rows.push_back(q); } }
    return R;
}
}
