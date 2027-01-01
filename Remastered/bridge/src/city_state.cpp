// copy of ..\city\match\city_state.cpp with state_can: only parts the renderer says it can draw are left out of the game's list
#include "city_state.h"
static const uint32_t* can_draw; static uint32_t can_words; void state_can(const uint32_t* bits, uint32_t words) { can_draw = bits; can_words = words; }
#include "city_match.h"
struct city_state { city_store::view v; city_match::matcher m; std::vector<uint32_t> words; state_numbers n{}; uint32_t last_turned = city_store::NONE; explicit city_state(const city_store::view& s) : v(s), m(v), words((s.count(city_store::PARTS) + 31) / 32) { m.begin(); m.end(); m.bits(words.data()); } };
template <class T> static T get(const uint8_t* b, uint32_t a) { T x; std::memcpy(&x, b + (uintptr_t)a, sizeof x); return x; }
static const char* text(const uint8_t* b, uint32_t a) { return a ? (const char*)(b + (uintptr_t)a) : ""; }
city_state* state_open(const void* p, uint64_t size) { city_store::view v; return v.open(p, size) ? new city_state(v) : nullptr; }
void state_close(city_state* s) { delete s; }
int state_update(city_state* s, const uint8_t* b, uint32_t slots)
{
    s->n = {}; const uint32_t world = get<uint32_t>(b, 0x0095C770), terrain = world ? get<uint32_t>(b, world + 0x1AC) : 0, all = terrain ? get<uint32_t>(b, terrain) : 0; if (!all) return 0;
    const uint32_t n = get<uint32_t>(b, terrain + 0xC); bool any = false; for (uint32_t i = 0; i < n && i < 4096 && !any; ++i) { const uint32_t r = get<uint32_t>(b, all + 4 * i); any = r && get<uint32_t>(b, r + 0x50) & 0x10; } if (!any) return 0;
    s->m.begin(); for (uint32_t i = 0; i < n && i < 4096; ++i) { const uint32_t r = get<uint32_t>(b, all + 4 * i); if (!r || !(get<uint32_t>(b, r + 0x50) & 0x10)) continue; ++s->n.regions; if (s->m.region(i, text(b, get<uint32_t>(b, r + 0x80)), text(b, get<uint32_t>(b, r + 0x90)), get<int32_t>(b, r + 0xC4)) == city_store::NONE) ++s->n.regions_unknown; }
    uint32_t t = get<uint32_t>(b, 0x0095A6F4); if (!t) t = get<uint32_t>(b, 0x0095A0D0);
    if (get<uint32_t>(b, 0x004D0F21) != 0x20000) slots = std::min(slots, 10240u);  /* push size * 8, where the game makes this table: only more than 12 district slots (quality above low) enlarge it. Without this, memory behind the table was read as objects */
    if (t) for (uint32_t i = 0; i < slots; ++i) { const uint32_t e = get<uint32_t>(b, t + 8 * i); if (!e) continue; const uint32_t m = get<uint32_t>(b, e + 0x14), id = get<uint32_t>(b, e + 0x10); if (!m || !id) continue; ++s->n.objects; float p[16]; std::memcpy(p, b + (uintptr_t)m, sizeof p); s->n.objects_ours += s->m.object(get<uint16_t>(b, e + 0x3C), id, get<uint32_t>(b, e + 4), get<uint32_t>(b, e + 8), p + 12, p); }
    s->m.end(); return s->m.bits(s->words.data());
}
const uint32_t* state_bits(const city_state* s, uint32_t* n) { if (n) *n = (uint32_t)s->words.size(); return s->words.data(); }
uint32_t state_name(const char* t) { return city_match::name_hash(t); }
int state_ours(city_state* s, uint32_t name, const float* m)
{
    ++s->n.asked; bool same; const uint32_t i = s->m.find(name, m, same); if (i == city_store::NONE) return 0; const uint32_t bit = 1u << (i & 31);
    if (can_draw && (i / 32 >= can_words || !(can_draw[i / 32] & bit))) return 0;
    if (!same) { ++s->n.turned; s->last_turned = i; s->m.keep_off(i, true); s->words[i / 32] &= ~bit; return 0; }
    s->m.keep_off(i, false); if (!(s->words[i / 32] & bit)) return 0; ++s->n.ours; return 1;
}
const char* state_last_turned(const city_state* s) { return s->last_turned == city_store::NONE ? "" : s->v.text(s->v.parts()[s->last_turned].name); }
state_numbers state_report(const city_state* s) { state_numbers n = s->n; for (uint32_t i = 0; i < s->v.count(city_store::PARTS); ++i) { const city_store::part& p = s->v.parts()[i]; if (p.kind != city_store::OBJECT || !s->m.is_loaded(p.district)) continue; const auto x = s->m.of(i); ++(x == city_match::HIDDEN ? n.hidden : x == city_match::MOVED ? n.moved : x == city_match::GONE ? n.gone : n.shown); } return n; }
