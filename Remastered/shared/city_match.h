#pragma once
// Which mesh of the running game is which part of the city store, and which parts are hidden, moved or gone just now. No Windows, no game headers: the bridge fills in what it reads.
//
// The rule
//   districts   A region of the game that is loaded (flags & 0x10) is the district of the same name; with a state of the story (region + 0xC4 > 0) the one of its scene name ("GK_V2").
//               Only these are taken from the game's side. A district that is not loaded is drawn from the store in its base state, or in the last state it was seen in.
//   fixed parts kind REGION_MESH, PIECE, BOX: belong to the district, never change by themselves. What the game draws of them is left out: all calls from 0x0053746A, and those from
//               0x004D72B8 / 0x004E35AB whose mesh name and place are in the store.
//   objects     kind OBJECT: each belongs to an object of the game with the number part.entity (word +0x10). hidden: flags (word +4) lack 0x200 (0x100 says nothing here: compound objects never have it at the root, seen in the running game). gone: not in the table any more
//               although its district is loaded. moved: not where it was when the district was loaded. Only a part that is none of these is drawn from the store; everything else, and
//               everything whose name and place are not in the store, stays with the game (cars, people, things a mission brings, broken pieces).
#include "city_store.h"

#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace city_match {
using namespace city_store;

inline uint32_t name_hash(const char* s) { uint32_t r = 0; for (; *s; ++s) { const char c = *s; r = (uint8_t)(c >= 'A' && c <= 'Z' ? c + 32 : c) + 33 * r; } return r; }

enum status : uint8_t { AWAY /* district not loaded: initial state counts */, SHOWN, HIDDEN, MOVED, GONE };

class matcher {
public:
    explicit matcher(const view& v) : v_(v), state_(v.count(PARTS), AWAY), loaded_(v.count(DISTRICTS)), turned_(v.count(PARTS))
    {
        for (uint32_t i = 0; i < v.count(DISTRICTS); ++i) districts_[name_hash(v.text(v.districts()[i].name))] = i;
        for (uint32_t i = 0; i < v.count(PARTS); ++i) { const part& p = v.parts()[i]; by_name_.emplace(name_hash(v.text(p.name)), i); if (p.kind == OBJECT && p.entity) by_number_.emplace(p.entity, i); if (p.kind == OBJECT && p.entity) by_object_.emplace(key(p.district, p.entity), i); }
    }

    // ---- once a picture (or less often): begin, region for every loaded region, object for every object in the table, end
    void begin() { ++round_; now_.assign(loaded_.size(), 0); regions_.clear(); }
    // number: place in the game's list of regions, what objects carry at +0x3C and +0x3E. Returns the district or NONE
    uint32_t region(uint32_t number, const char* name, const char* scene, int state)
    {
        const auto f = districts_.find(name_hash(state > 0 ? scene : name)); if (f == districts_.end()) return NONE;
        if (regions_.size() <= number) regions_.resize(number + 1, NONE); regions_[number] = f->second; now_[f->second] = 1; return f->second;
    }
    // Returns true if the object belongs to the city store. matrix: its 16 floats, or 0 when only the place is known (then an object that only turns is not noticed)
    bool object(uint32_t number_of_region, uint32_t entity, uint32_t flags, uint32_t ext, const float* place, const float* matrix = nullptr)
    {
        uint32_t d = number_of_region < regions_.size() ? regions_[number_of_region] : NONE;
        if (number_of_region == 0xFFFF && entity && !(ext & 0x40000000)) {  // stands in several regions at once (power poles, lifts of window cleaners): the game keeps no single number. ext (word +8) with 0x40000000: only the root of a compound object, not a thing of its own; the nearest of this name in a loaded district
            float best = 1e30f; const auto n = by_number_.equal_range(entity); for (auto i = n.first; i != n.second; ++i) { const part& p = v_.parts()[i->second]; if (!now_[p.district]) continue; const float x = p.m[3] - place[0], y = p.m[7] - place[1], z = p.m[11] - place[2], s = x * x + y * y + z * z; if (s < best) { best = s; d = p.district; } } }
        if (d == NONE) return false;
        const auto r = by_object_.equal_range(key(d, entity)); if (r.first == r.second) return false;
        known& k = objects_[key(d, entity)]; if (!k.seen || k.seen + 1 < round_) { std::memcpy(k.at, place, 12); if (matrix) std::memcpy(k.turn, matrix, sizeof k.turn); } k.seen = round_;
        bool turned = false; if (matrix) for (int i = 0; i < 11; ++i) if (i % 4 != 3) turned |= std::fabs(matrix[i] - k.turn[i]) > 0.002f;
        const status s = !(flags & 0x200) ? HIDDEN : std::fabs(place[0] - k.at[0]) + std::fabs(place[1] - k.at[1]) + std::fabs(place[2] - k.at[2]) > 0.02f || turned ? MOVED : SHOWN;
        for (auto i = r.first; i != r.second; ++i) { state_[i->second] = s; } return true;
    }
    void end()
    {
        for (uint32_t d = 0; d < now_.size(); ++d) if (now_[d] || loaded_[d]) { const district& q = v_.districts()[d];
            for (uint32_t i = q.first_part; i < q.first_part + q.part_count; ++i) { const part& p = v_.parts()[i]; if (!now_[d]) turned_[i] = 0; if (p.kind != OBJECT) continue;
                if (!now_[d]) { state_[i] = AWAY; continue; } const auto k = objects_.find(key(d, p.entity)); if (k == objects_.end() || k->second.seen != round_) state_[i] = GONE; } }
        loaded_ = now_;
    }

    // ---- answers
    bool is_loaded(uint32_t district) const { return loaded_[district] != 0; }
    status of(uint32_t part) const { return (status)state_[part]; }
    bool draw(uint32_t i) const { const part& p = v_.parts()[i]; if (p.kind != OBJECT) return true; return state_[i] == SHOWN || (state_[i] == AWAY && v_.shown(p)); }
    // One bit for each part: drawn from the store now. For the card; call it after end(). out: count(PARTS) bits, whole words. Returns true if a bit changed.
    // Of the states of a district only one is on: the loaded one, else the one seen last, else the base state. Interiors only while they are loaded.
    bool bits(uint32_t* out)
    {
        const uint32_t n = v_.count(DISTRICTS); if (on_.size() != n) { on_.resize(n); for (uint32_t i = 0; i < n; ++i) on_[i] = v_.districts()[i].base == NONE && v_.districts()[i].kind != INTERIOR; }
        for (uint32_t i = 0; i < n; ++i) { const district& d = v_.districts()[i]; if (d.kind == INTERIOR) { on_[i] = loaded_[i]; continue; } if (!loaded_[i]) continue; const uint32_t b = d.base == NONE ? i : d.base; for (uint32_t k = 0; k < n; ++k) if (k == b || v_.districts()[k].base == b) on_[k] = k == i; }
        bool changed = false; const uint32_t c = v_.count(PARTS); for (uint32_t w = 0; w * 32 < c; ++w) { uint32_t x = 0; for (uint32_t i = w * 32; i < c && i < w * 32 + 32; ++i) if (on_[v_.parts()[i].district] && draw(i) && !(turned_[i] && loaded_[v_.parts()[i].district])) x |= 1u << (i & 31); changed |= out[w] != x; out[w] = x; } return changed;
    }
    // A mesh the game wants to draw: the part of a loaded district with this name at this place, NONE: stays with the game. m: the last row of its matrix
    uint32_t find(uint32_t mesh_name, const float* place) const
    {
        const auto r = by_name_.equal_range(mesh_name); for (auto i = r.first; i != r.second; ++i) { const part& p = v_.parts()[i->second]; if (loaded_[p.district] && std::fabs(p.m[3] - place[0]) < .02f && std::fabs(p.m[7] - place[1]) < .02f && std::fabs(p.m[11] - place[2]) < .02f) return i->second; } return NONE;
    }
    // The same with the whole matrix (16 floats). same: false if the mesh stands there but is turned or scaled another way than in the store: then the game draws it, and the part stays off
    // from now on (keep_off) until it is seen as in the store again or its district is taken out
    uint32_t find(uint32_t mesh_name, const float* matrix, bool& same) const
    {
        uint32_t other = NONE; const float* place = matrix + 12; same = false; const auto r = by_name_.equal_range(mesh_name);
        for (auto i = r.first; i != r.second; ++i) { const part& p = v_.parts()[i->second]; if (!loaded_[p.district] || !(std::fabs(p.m[3] - place[0]) < .02f && std::fabs(p.m[7] - place[1]) < .02f && std::fabs(p.m[11] - place[2]) < .02f)) continue; float d = 0; for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) d = std::fmax(d, std::fabs(p.m[4 * a + b] - matrix[4 * b + a])); if (d < .005f) { same = true; return i->second; } other = i->second; }
        return other;
    }
    void keep_off(uint32_t part, bool off) { turned_[part] = off; }

private:
    struct known { float at[3], turn[11]; uint32_t seen; };
    static uint64_t key(uint32_t district, uint32_t entity) { return (uint64_t)district << 32 | entity; }
    const view& v_; uint32_t round_ = 1;
    std::vector<uint8_t> state_, loaded_, now_, on_, turned_; std::vector<uint32_t> regions_;
    std::unordered_map<uint32_t, uint32_t> districts_; std::unordered_multimap<uint32_t, uint32_t> by_name_; std::unordered_multimap<uint32_t, uint32_t> by_number_; std::unordered_multimap<uint64_t, uint32_t> by_object_; std::unordered_map<uint64_t, known> objects_;
};
}  // namespace city_match
