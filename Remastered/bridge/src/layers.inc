// BLOCK_LAYERS=1: a fixed winner where two surfaces of the city lie in one plane. In the game rounding decides there, anew in every picture (torn walls, flicker).
// Every triangle that shares its plane and some of its area with one that is there already gets the next free number; number N lies N * 4 mm deeper (along its own
// normal, exact near the eye) and N * 4 steps of the depth behind (enough far away). The one in front never moves, so marks and shadows of the game still lie on it.
struct placed_t { bool own; uint32_t first[8], count[8]; };  // own: corners of our own, by number; otherwise the mesh as it is
struct placed_key { uint32_t sum, isum, count; int32_t at[6];  // by content: a part that is loaded again is the same part
    bool operator==(const placed_key& o) const { return !memcmp(this, &o, sizeof *this); } };
struct placed_hash { size_t operator()(const placed_key& k) const { uint64_t h = 1469598103934665603ull; for (size_t i = 0; i < sizeof k; ++i) h = (h ^ ((const uint8_t*)&k)[i]) * 1099511628211ull; return (size_t)h; } };
struct tri { float p[3][3], n[3], d; uint8_t rank, sides, level; };
static struct { bool on; std::unordered_map<placed_key, placed_t, placed_hash> placed; std::vector<tri> tris; std::unordered_map<uint64_t, std::vector<uint32_t>> cells; std::unordered_map<placed_key, uint8_t, placed_hash> seen; uint32_t behind, parts, most; double cpu; } ly;
static void layers_clear() { ly.placed.clear(); ly.tris.clear(); ly.cells.clear(); ly.seen.clear(); ly.behind = ly.parts = ly.most = 0; }
static bool overlap(const tri& a, const tri& c)  // same plane (4 mm) and more than 1 cm into each other
{
    if (a.level != c.level) return false;
    const float nn = a.n[0] * c.n[0] + a.n[1] * c.n[1] + a.n[2] * c.n[2];
    if (nn < 0.9999f && !(nn < -0.9999f && (a.sides == 2 || c.sides == 2))) return false;
    for (auto& p : c.p) if (fabsf(p[0] * a.n[0] + p[1] * a.n[1] + p[2] * a.n[2] - a.d) > 0.004f) return false;
    const int k = fabsf(a.n[0]) > fabsf(a.n[1]) ? fabsf(a.n[0]) > fabsf(a.n[2]) ? 0 : 2 : fabsf(a.n[1]) > fabsf(a.n[2]) ? 1 : 2, u = (k + 1) % 3, v = (k + 2) % 3;
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 3; ++e) {
        const tri& t = s ? c : a; const float *p = t.p[e], *q = t.p[(e + 1) % 3]; float x = q[v] - p[v], y = p[u] - q[u]; const float l = sqrtf(x * x + y * y); if (l < 1e-6f) return false; x /= l; y /= l;
        float r[2][2] = {{1e30f, -1e30f}, {1e30f, -1e30f}}; for (int i = 0; i < 3; ++i) { const float g0 = a.p[i][u] * x + a.p[i][v] * y, g1 = c.p[i][u] * x + c.p[i][v] * y; r[0][0] = fminf(r[0][0], g0); r[0][1] = fmaxf(r[0][1], g0); r[1][0] = fminf(r[1][0], g1); r[1][1] = fmaxf(r[1][1], g1); }
        if (fminf(r[0][1], r[1][1]) - fmaxf(r[0][0], r[1][0]) < 0.01f) return false;
    }
    return true;
}
static void rank_of(tri& t)  // looked up by cell of 16 m, direction and distance of the plane from the middle of the cell
{
    uint32_t used = 0; const uint32_t me = (uint32_t)ly.tris.size(); int lo[3], hi[3]; constexpr float C = 16;
    for (int a = 0; a < 3; ++a) { lo[a] = (int)floorf(fminf(fminf(t.p[0][a], t.p[1][a]), t.p[2][a]) / C - 0.001f); hi[a] = (int)floorf(fmaxf(fmaxf(t.p[0][a], t.p[1][a]), t.p[2][a]) / C + 0.001f); if (hi[a] - lo[a] > 60) return; }
    const float g = t.n[0] * 0.83f + t.n[1] * 0.51f + t.n[2] * 0.37f < 0 ? -1.0f : 1.0f; const uint64_t dir = (uint64_t)(int)floorf(t.n[0] * g * 20 + 20.37f) * 41 * 41 + (uint64_t)(int)floorf(t.n[1] * g * 20 + 20.37f) * 41 + (uint64_t)(int)floorf(t.n[2] * g * 20 + 20.37f);
    for (int x = lo[0]; x <= hi[0]; ++x) for (int y = lo[1]; y <= hi[1]; ++y) for (int z = lo[2]; z <= hi[2]; ++z) {
        const float d = g * (t.d - (t.n[0] * (x + 0.5f) + t.n[1] * (y + 0.5f) + t.n[2] * (z + 0.5f)) * C); if (fabsf(d) > C * 0.9f) continue;
        const uint64_t cell = ((uint64_t)(uint32_t)(x + 1000) * 2048 + (uint32_t)(y + 1000)) * 2048 + (uint32_t)(z + 1000); const int q = (int)floorf(d * 20 + 0.29f) + 400;
        for (int k = -1; k <= 1; ++k) { const uint64_t key = (cell * 68921 + dir) * 1024 + (uint64_t)(q + k); if (k) { if (auto i = ly.cells.find(key); i != ly.cells.end()) for (uint32_t w : i->second) { if (w != me && overlap(ly.tris[w], t)) used |= 1u << ly.tris[w].rank; } } else { auto& c = ly.cells[key]; for (uint32_t w : c) if (overlap(ly.tris[w], t)) used |= 1u << ly.tris[w].rank; c.push_back(me); } }
    }
    t.rank = 0; while (t.rank < 7 && used >> t.rank & 1) ++t.rank; ly.tris.push_back(t);
}
static double side_of_view()  // +1: a triangle seen clockwise has its normal (first x second edge) towards the eye
{
    double w[4][3]; const double c[4][4] = {{-1, -1, 9.9, 10}, {-1, 1, 9.9, 10}, {1, -1, 9.9, 10}, {-0.5, -0.5, 4.9, 5}};
    for (int k = 0; k < 4; ++k) { double h[4]; for (int j = 0; j < 4; ++j) { h[j] = 0; for (int i = 0; i < 4; ++i) h[j] += c[k][i] * b.inverse[i][j]; } for (int j = 0; j < 3; ++j) w[k][j] = h[j] / h[3]; }
    double s = 0; for (int j = 0; j < 3; ++j) { const int a = (j + 1) % 3, e = (j + 2) % 3; s += ((w[1][a] - w[0][a]) * (w[2][e] - w[0][e]) - (w[1][e] - w[0][e]) * (w[2][a] - w[0][a])) * (w[3][j] - w[0][j]); } return s < 0 ? -1 : 1;
}
static const placed_t* layer_place(const mesh& m, const usm_draw* q, const float (*c)[4], uint32_t cull, float bias)
{
    // the place in the world from x, y and w only: through z every rounding would be ten times larger (near plane at 10 cm)
    static double I[3][3], T[3]; static uint32_t at = ~0u;
    if (at != b.frame) {
        at = b.frame; double M[3][3]; static const int col[3] = {0, 1, 3}; for (int i = 0; i < 3; ++i) { T[i] = q->clip[3][col[i]]; for (int j = 0; j < 3; ++j) M[i][j] = q->clip[i][col[j]]; }
        const double D = M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { const int a = (j + 1) % 3, e = (j + 2) % 3, f = (i + 1) % 3, h = (i + 2) % 3; I[i][j] = (M[a][f] * M[e][h] - M[a][h] * M[e][f]) / D; }
    }
    double W[4][3]; for (int k = 0; k < 4; ++k) { const double v[3] = {c[0][k] - (k == 3 ? T[0] : 0), c[1][k] - (k == 3 ? T[1] : 0), c[3][k] - (k == 3 ? T[2] : 0)}; for (int j = 0; j < 3; ++j) W[k][j] = v[0] * I[0][j] + v[1] * I[1][j] + v[2] * I[2][j]; }
    placed_key key; memset(&key, 0, sizeof key); key.sum = m.sum; key.isum = m.isum; key.count = m.count; (void)q;
    double f6[6]; for (int j = 0; j < 3; ++j) { f6[j] = W[3][j] * 2 + 0.5; f6[3 + j] = W[0][j] * 8 + 0.5; } for (int j = 0; j < 6; ++j) key.at[j] = (int)floor(f6[j]);
    if (auto i = ly.placed.find(key); i != ly.placed.end()) return i->second.own ? &i->second : nullptr;
    for (int s = 0; s < 6; ++s) { const double r = f6[s] - floor(f6[s]); if (r > 0.1 && r < 0.9) continue; placed_key k2 = key; k2.at[s] += r > 0.5 ? 1 : -1; if (auto i = ly.placed.find(k2); i != ly.placed.end()) { const placed_t o = i->second; const placed_t& n = ly.placed[key] = o; return n.own ? &n : nullptr; } }  // on the border of two numbers
    { const double x = W[3][0] + m.center[0] * W[0][0] + m.center[2] * W[2][0] - b.x, z = W[3][2] + m.center[0] * W[0][2] + m.center[2] * W[2][2] - b.z; if (x * x + z * z > 250.0 * 250) return nullptr; }  // far ones when they come near
    if (++ly.seen[key] < 4) return nullptr;  // only what stands still
    if (ly.seen.size() > 400000) ly.seen.clear();
    const double t0 = ms(); placed_t r{}; ++ly.parts; struct corner { float p[3]; uint32_t rest[5]; }; const corner* v = (const corner*)b.shadow + m.vertex; const uint16_t* ix = (const uint16_t*)b.shadow + m.index;
    const double det = W[0][0] * (W[1][1] * W[2][2] - W[1][2] * W[2][1]) - W[0][1] * (W[1][0] * W[2][2] - W[1][2] * W[2][0]) + W[0][2] * (W[1][0] * W[2][1] - W[1][1] * W[2][0]);
    // dirt, posters and marks of the road lie exactly on their wall and only a depth bias keeps them in front: near the eye rounding is larger than the bias.
    // So they are lifted by 1.5 mm for every step of the bias (1 to 3), and among themselves they take numbers as well, half a millimetre each
    const int level = bias < 0 ? (int)fmin(3.0, fmax(1.0, floor(-bias * 1e5 + 0.5))) : 0;
    const float in = (float)((cull == 2 ? 1 : -1) * side_of_view() * (det < 0 ? -1 : 1)) * 0.004f;
    std::vector<corner> out[8]; bool any = false; const uint32_t n = m.strip ? m.count - 2 : m.count / 3;
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t e[3]; for (uint32_t k = 0; k < 3; ++k) { const uint32_t w = m.strip ? i + k : i * 3 + k; e[k] = m.indexed ? ix[w] : w; } if (m.strip && i & 1) { const uint32_t w = e[1]; e[1] = e[2]; e[2] = w; }
        if (e[0] == e[1] || e[1] == e[2] || e[0] == e[2]) continue;
        corner a[3] = {v[e[0]], v[e[1]], v[e[2]]}; tri t; float f[2][3], l[2][3], ln[3];
        for (int k = 0; k < 3; ++k) for (int j = 0; j < 3; ++j) t.p[k][j] = (float)(a[k].p[0] * W[0][j] + a[k].p[1] * W[1][j] + a[k].p[2] * W[2][j] + W[3][j]);
        for (int j = 0; j < 3; ++j) { f[0][j] = t.p[1][j] - t.p[0][j]; f[1][j] = t.p[2][j] - t.p[0][j]; l[0][j] = a[1].p[j] - a[0].p[j]; l[1][j] = a[2].p[j] - a[0].p[j]; }
        float len = 0, ll = 0; for (int j = 0; j < 3; ++j) { const int g1 = (j + 1) % 3, g2 = (j + 2) % 3; t.n[j] = f[0][g1] * f[1][g2] - f[0][g2] * f[1][g1]; ln[j] = l[0][g1] * l[1][g2] - l[0][g2] * l[1][g1]; len += t.n[j] * t.n[j]; ll += ln[j] * ln[j]; }
        len = sqrtf(len); ll = sqrtf(ll); t.rank = 0; t.sides = cull == 1 ? 2 : 1; t.level = (uint8_t)level;
        if (len > 1e-5f && ll > 1e-5f) { t.d = 0; for (int j = 0; j < 3; ++j) { t.n[j] /= len; t.d += t.n[j] * t.p[0][j]; } rank_of(t); }
        if (t.rank) { ++ly.behind; if (t.rank > ly.most) ly.most = t.rank; }
        if (const float deep = level ? fminf(t.rank * 0.125f, 0.3f) - level * 0.375f : (float)t.rank; deep != 0 && ll > 1e-5f) { any = true; for (auto& k : a) for (int j = 0; j < 3; ++j) k.p[j] += ln[j] / ll * in * deep; }
        for (auto& k : a) out[t.rank].push_back(k);
    }
    if (any) { uint32_t need = 64; for (auto& o : out) need += (uint32_t)o.size() * 32; if (b.used + need > ARENA) { b.full = true; any = false; } }
    if (any) { r.own = true; b.used = (b.used + 31) & ~31u; for (int k = 0; k < 8; ++k) { r.first[k] = b.used / 32; r.count[k] = (uint32_t)out[k].size(); if (r.count[k]) memcpy(b.map + b.used, out[k].data(), out[k].size() * 32); b.used += r.count[k] * 32; } }
    ly.cpu += ms() - t0; const placed_t& s = ly.placed[key] = r; return s.own ? &s : nullptr;
}
