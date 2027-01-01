#include <stdexcept>
// Vehicles that something else moves: steering, turning wheels, damage stages and lamps. Data: cars\drive\vehicles.bin, made by cars\tools\drive.js
#include "props.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
static std::vector<char> whole(const std::string& path) { std::ifstream f(usm_over(path), std::ios::binary); return std::vector<char>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
std::string side_file(const std::string& root, const std::string& name) { std::string a = root + name; if (FILE* h = fopen(usm_over(a).c_str(), "rb")) { fclose(h); return a; } return root + "../../" + name; }
struct VLamp { char mat[17]; uint32_t role, lod; float side, front; V3 lo, hi; float in, out; };
struct VWheel { std::string part; V3 piv; float r, steer; };
struct VLight { uint32_t use; V3 p, dir, col; float range, cone; };
struct Vehicle { float ground, fwd, base, steer; std::vector<VWheel> w; std::vector<VLamp> l; std::vector<VLight> s; };
static std::map<std::string, Vehicle> vehicles;
static const Vehicle* vehicle(const std::string& root, const std::string& name) {
    static bool done = false; if (!done) { done = true; auto b = whole(side_file(root, "cars/drive/vehicles.bin")); if (b.size() < 8 || memcmp(b.data(), "VEH1", 4)) printf("no vehicles.bin: no steering and no lamps\n"); else { size_t o = 4; const size_t end_ = b.size(); b.resize(end_ + 64); auto need = [&](uint64_t n) { if (o > end_ || n > end_ - o) throw std::runtime_error("cut off"); }; try { auto u = [&] { need(4); uint32_t x; memcpy(&x, &b[o], 4); o += 4; return x; }; auto f = [&] { need(4); float x; memcpy(&x, &b[o], 4); o += 4; return x; }; auto v = [&] { V3 a; a.x = f(); a.y = f(); a.z = f(); return a; }; auto t = [&](int n) { need(n); std::string a((const char*)&b[o], strnlen((const char*)&b[o], n)); o += n; return a; };
        for (uint32_t n = u(); n; n--) { std::string k = t(24); Vehicle c; c.ground = f(); c.fwd = f(); c.base = f(); c.steer = f(); uint32_t w = u(), l = u(), s = u(); while (w--) { VWheel q; q.part = t(16); q.piv = v(); q.r = f(); q.steer = f(); c.w.push_back(q); } while (l--) { VLamp q{}; auto m = t(16); memcpy(q.mat, m.data(), m.size()); q.role = u(); q.lod = u(); q.side = f(); q.front = f(); q.lo = v(); q.hi = v(); q.in = f(); q.out = f(); c.l.push_back(q); } while (s--) { VLight q; q.use = u(); q.p = v(); q.dir = v(); q.col = v(); q.range = f(); q.cone = f(); c.s.push_back(q); } vehicles[k] = c; } } catch (const std::exception& e) { printf("vehicles.bin: %s\n", e.what()); } } }
    auto i = vehicles.find(name); return i == vehicles.end() ? nullptr : &i->second;
}
// what a corner of a lamp is for: twice the role, +1 on the left; second number: 0 at the inner edge of the lamp, 1 at the outer
bool Props::lamp_role(const std::string& kind, const char* mat, uint32_t lod, V3 p, float& role, float& across) {
    auto* c = vehicle(root, kind); if (!c) return false; const float e = .002f; for (auto& q : c->l) { if ((q.lod != lod && q.lod != 9) || strcmp(q.mat, mat) || p.x < q.lo.x - e || p.x > q.hi.x + e || p.y < q.lo.y - e || p.y > q.hi.y + e || p.z < q.lo.z - e || p.z > q.hi.z + e) continue; role = (float)(q.role * 2 + (q.side > 0 ? 1 : 0)); float x = q.side > 0 ? p.x : -p.x; across = std::clamp((x - q.in) / std::max(.01f, q.out - q.in), 0.f, 1.f); return true; } return false;
}
void Props::ride(size_t mover, const std::string& kind, V3 paint, bool on) { Ride q; q.base = q.kind = kind; size_t i = kind.rfind("_d"); if (i != std::string::npos) { q.base = kind.substr(0, i); q.first = atoi(kind.c_str() + i + 2); } q.stage = q.first; q.paint = paint; q.on = on; q.phase = (float)(mover * 37 % 100) * .01f; rides[mover] = q; }
// a wheel or the fork: rolled by the way of its car, turned by the steering
void Props::pose_part(size_t mover, size_t w) {
    auto& W = r.movers[w]; float up = feet.count(mover) ? feet[mover].up : .9f, rad = W.piv.y + up, way = rolled.count(mover) ? rolled[mover] : 0, st = 0; const Vehicle* c = nullptr; auto q = rides.find(mover); if (q != rides.end()) c = vehicle(root, q->second.kind); const VWheel* v = nullptr; if (c) for (auto& x : c->w) if (len(x.piv - W.piv) < .12f) v = &x;
    if (v) { rad = v->r; way *= c->fwd; if (v->steer > 0 && c->base > 0) { float d = q->second.steer * v->steer; if (fabsf(d) > .002f) { float R = c->base / tanf(d); st = atanf(c->base / (R - v->piv.x * c->fwd)); } } /* the inner wheel turns further than the outer one */ }
    float g = rad < .1f ? 0.f : way / std::max(.2f, rad), cs = cosf(g), n = sinf(g); M4 x = identity(); x.at(1, 1) = cs; x.at(1, 2) = -n; x.at(2, 1) = n; x.at(2, 2) = cs;
    if (c && q->second.kind == "motorcycle") { bool fork = !v; if (fork) x = identity(); V3 hb{-.018f, .411f, .951f}, a{0, .819f, -.574f}; float d = v && v->steer == 0 ? 0 : q->second.steer, k = cosf(d), s_ = sinf(d), t = 1 - k; M4 S = identity(); S.at(0, 0) = k; S.at(0, 1) = -s_ * a.z; S.at(0, 2) = s_ * a.y; S.at(1, 0) = s_ * a.z; S.at(1, 1) = k + a.y * a.y * t; S.at(1, 2) = a.y * a.z * t; S.at(2, 0) = -s_ * a.y; S.at(2, 1) = a.y * a.z * t; S.at(2, 2) = k + a.z * a.z * t; W.m = mul(r.movers[mover].m, mul(placement(hb, 0), mul(S, mul(placement(W.piv - hb, 0), x)))); return; }
    W.m = mul(r.movers[mover].m, mul(placement(W.piv, st), x));
}
void Props::drive(size_t mover, const VehicleState& a) {
    auto i = rides.find(mover); if (i == rides.end()) return; auto& q = i->second; q.driven = true; auto* c = vehicle(root, q.kind); q.lamps = c && c->fwd < 0 ? a.lamps /* the backhoe drives towards -z: there +x is its left */ : (a.lamps & ~12u) | (a.lamps & 4 ? 8u : 0u) | (a.lamps & 8 ? 4u : 0u); /* +x is the right side of a car (left-handed axes, z forward); the data call it left: turned round here, once, for lamps and steering */ float most = c ? c->steer : .6f; q.steer = std::clamp(-a.steer, -most, most);
    int stage = std::max(q.first, (int)std::min(a.damage, 2u)); if (stage != q.stage && q.stage < 4 && q.kind != "motorcycle" && !(patient && !ask(q.base + (stage ? "_d" + std::to_string(stage) : ""), false, q.on))) { q.stage = stage; std::string k = q.base + (stage ? "_d" + std::to_string(stage) : ""); if (auto* n = new_car(k, q.on)) { q.kind = k; dress(mover, *n, q.paint); auto& M = r.movers[mover]; M.draws = n->l[0]; M.lod1 = n->l[1]; M.lod2 = n->l[2]; for (size_t w = mover + 1; w < r.movers.size() && r.movers[w].body == (int)mover; w++) { auto& W = r.movers[w]; if (w == mover + 1) continue; /* the shade below the car */ NewCar::Wheel* b = nullptr; float d = .25f; for (auto& x : n->w) if (!x.l[0].empty() && len(x.piv - W.piv) < d) d = len(x.piv - W.piv), b = &x; if (b) W.draws = b->l[0], W.lod1 = b->l[1], W.lod2 = b->l[2]; } } }
    float bl = r.time * 1.45f + q.phase; q.blink = bl - floorf(bl) < .55f; auto& M = r.movers[mover]; memcpy(&M.b[0], &q.lamps, 4); M.b[1] = 1; M.b[2] = q.blink; for (size_t w = mover + 1; w < r.movers.size() && r.movers[w].body == (int)mover; w++) { memcpy(r.movers[w].b, M.b, sizeof M.b); pose_part(mover, w); }
}
bool Props::siren(size_t mover) const { auto i = rides.find(mover); return i == rides.end() || !i->second.driven || (i->second.lamps & 32); }
void Props::lamp_lights() { // light on road and houses, only near: from 60 m on the lamp surface alone shines
    for (auto& e : rides) { auto& q = e.second; if (!q.driven || !q.lamps) continue; auto& M = r.movers[e.first].m; if (len(V3{M.m[12], M.m[13], M.m[14]} - r.cam.p) > 60) continue; auto* c = vehicle(root, q.kind); if (!c) continue; auto tr = [&](V3 p, float w) { return V3{M.m[0] * p.x + M.m[4] * p.y + M.m[8] * p.z + M.m[12] * w, M.m[1] * p.x + M.m[5] * p.y + M.m[9] * p.z + M.m[13] * w, M.m[2] * p.x + M.m[6] * p.y + M.m[10] * p.z + M.m[14] * w}; };
        for (auto& s_ : c->s) { if (!(s_.use & q.lamps) || ((s_.use & 12) && !q.blink)) continue; Light l{}; l.p = tr(s_.p, 1); l.dir = norm(tr(s_.dir, 0)); l.col = s_.col; l.range = s_.range; l.cone = s_.cone; l.kind = 3; r.extra.push_back(l); } }
}
