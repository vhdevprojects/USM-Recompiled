// The people on the streets, real figures of the game and those the mod draws far away: PED_MALE and PED_FEM, 21 bones, in the pose the game has given them. The renderer knows bodies, faces and
// colours; one number (people/people_colours.h) says which. The far ones have no address of their own and change into real ones on the way, so everybody is followed by his place from picture to picture.
#include "people_colours.h"
struct walker { uint32_t id, code; float p[3], v[2]; double seen; uint32_t picture; bool woman; char name[24]; };
static struct { std::vector<walker> all; uint32_t serial, picture; double now, before; std::vector<people_colours::neighbour> near_by; uint64_t n, born; } pe;
static void people_begin()
{
    ++pe.picture; pe.before = pe.now; pe.now = ms() / 1e3; for (size_t i = 0; i < pe.all.size();) if (pe.now - pe.all[i].seen > 20) pe.all[i] = pe.all.back(), pe.all.pop_back(); else ++i;  // who was behind the camera for a while comes back in the same clothes
}
static walker& person_at(const float* p, bool woman)
{
    walker* best = nullptr; float least = 1e9f;
    for (auto& w : pe.all) {
        if (w.woman != woman) continue; if (w.picture == pe.picture) { if (fabsf(w.p[0] - p[0]) + fabsf(w.p[1] - p[1]) + fabsf(w.p[2] - p[2]) < 0.002f) return w; continue; }  /* the same one in a second panel */ const float t = (float)(pe.now - w.seen), reach = 0.7f + 0.6f * std::min(t, 6.0f); if (fabsf(w.p[1] - p[1]) > 1.5f + t) continue;
        const float x = w.p[0] + w.v[0] * t - p[0], z = w.p[2] + w.v[1] * t - p[2], d = x * x + z * z; if (d < reach * reach && d < least) least = d, best = &w;
    }
    if (!best) {
        pe.near_by.clear(); for (auto& w : pe.all) if (fabsf(w.p[0] - p[0]) < 60 && fabsf(w.p[2] - p[2]) < 60) pe.near_by.push_back({w.p[0], w.p[2], w.code});
        walker n{}; n.id = 0xA0000000u | (++pe.serial & 0xFFFFFFF); n.woman = woman; n.code = people_colours::choose(woman, pe.serial, p[0], p[2], pe.near_by.data(), (int)pe.near_by.size()); snprintf(n.name, sizeof n.name, "person:%u", n.code); memcpy(n.p, p, 12); n.seen = pe.now; pe.all.push_back(n); best = &pe.all.back(); ++pe.born;
    } else if (const float t = (float)(pe.now - best->seen); t > 0.001f) { const float k = std::min(1.0f, t * 6); for (int a = 0; a < 2; ++a) { const float v = (p[a * 2] - best->p[a * 2]) / t; best->v[a] += (std::clamp(v, -8.0f, 8.0f) - best->v[a]) * k; } }
    memcpy(best->p, p, 12); best->seen = pe.now; best->picture = pe.picture; return *best;
}
// 1: drawn by the city renderer
static int person_mesh(const usm_mesh* m)
{
    if (_strnicmp(m->name, "ped_", 4) || !m->params || !m->world) return 0; const bool woman = !_strnicmp(m->name + 4, "fem", 3); if (!woman && _strnicmp(m->name + 4, "male", 4)) return 0;
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; if (!(at(m->params) & 4) || at(m->params + 4) != 21 || !at(m->params + 8) || at(m->mesh + 0x10) != 21 || !at(m->mesh + 0x14)) return 0;
    if (ci.part_can(ci.c, "person:0", nullptr) != 1) return 0;
    if (m->shader_params) if (const uint32_t set = at(m->shader_params)) { const uint32_t id = at(0x971E94); uint64_t bits; memcpy(&bits, host->guest(set), 8); if (id < 64 && bits >> id & 1) if (const uint32_t v = at(set + 8 + 4 * id)) { float c[4]; memcpy(c, host->guest(v), 16); if (c[3] < 0.5f) return 1; } }  // fading in or out far away: the renderer has no see-through people, half way they are there or gone
    const float *w = m->world[3], *f = m->world[2], *B = (const float*)host->guest(at(m->params + 8)), *R = (const float*)host->guest(at(m->mesh + 0x14)); const float yaw = atan2f(f[0], f[2]), c = cosf(yaw), s = sinf(yaw), T[3] = {w[0], w[1] - people_colours::SOLE, w[2]};
    walker& who = person_at(w, woman); static std::unordered_map<uint32_t, std::array<char, 24>> names; auto& nm = names[who.code]; memcpy(nm.data(), who.name, 24);  // the list of the walkers may move
    CastIn q; q.id = who.id; q.model = nm.data(); q.bones = 21; q.state = 8; q.world[0] = c; q.world[2] = s; q.world[8] = -s; q.world[10] = c; q.world[3] = T[0]; q.world[7] = T[1]; q.world[11] = T[2];
    const size_t p = fi.pose.size(); fi.pose.resize(p + 21 * 12);
    for (int i = 0; i < 21; ++i, B += 16, R += 16) {  // inverse rest x pose, then as seen from the soles, looking ahead
        float o[3][4]; for (int a = 0; a < 3; ++a) { for (int k = 0; k < 4; ++k) o[a][k] = B[a] * R[k * 4] + B[4 + a] * R[k * 4 + 1] + B[8 + a] * R[k * 4 + 2]; o[a][3] += B[12 + a] - T[a]; }
        float* d = &fi.pose[p + i * 12]; for (int k = 0; k < 4; ++k) { d[k] = o[0][k] * c - o[2][k] * s; d[4 + k] = o[1][k]; d[8 + k] = o[0][k] * s + o[2][k] * c; }
    }
    fi.at.push_back(p); fi.list.push_back(q); fi.scene.push_back(m->scene); ++pe.n; return 1;
}
