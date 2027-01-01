// The cars on the streets, real ones and those the mod draws far away. The game sends each car as loose meshes: a body (or nose and tail), doors, panes, wheels. The renderer has whole cars in the same
// frames, so the body gives the place and the kind, and what else belongs to it is left out. A part that has flown off a car stays with the game. Followed by place like the people.
struct body_kind { const char* mesh; const char* car; int wheelbase; };
static const body_kind BODIES[] = {{"vcl_checkercab000", "taxi", 33}, {"vcl_sablecar_traffic000", "saloon", 36}, {"vcl_sablecar000", "saloonbig", 41}, {"vcl_blingsuv000", "bigsuv", 35}, {"vcl_hummer000", "boxy", 40}, {"vcl_limoa000", "limo", 55}, {"vcl_redcar000", "redcar", 29},
    {"vcl_armored_car000", "security", 44}, {"vcl_ambulance000", "ambulance", 45}, {"ambulance_broken000", "ambulanceopen", 45}, {"vcl_shieldvan000", "darkvan", 37}, {"vcl_tam_suv000", "storysuv", 31}};
struct driver { uint32_t id; std::string kind; float p[3], v[3], yaw, turn, speed, slow, paint[3]; double seen; uint32_t picture; int braking; bool moved; char family[24]; int shown = 0; double born = -9; };  // carfade: born, if it began far away and alone  // shown: step of damage drawn last
struct car_now { uint32_t scene; int nose = -1, tail = -1, base; bool suv = false, police = false; const char* fixed = nullptr; char family[24]; float m[12], paint[3]; bool gone; int damage; float alpha = 1; };
static struct { std::vector<driver> all; std::vector<car_now> now; std::vector<std::array<char, 24>> names; uint32_t serial, picture; double t; uint64_t n, born, loose; } ca;
// The renderer reads and builds each kind of car beside the pictures. Which car it will be is known only after its last part, so a whole family is either ours or the game's, and that changes only between two pictures
static struct { std::unordered_map<std::string, int> all; void* c; } kinds;  // family without its number -> 0 being made, 1 ready, -1 stays with the game
static int kind_state(const char* family)
{
    int least = 1; const auto ask = [&](const char* name) { const int can = ci.part_can(ci.c, name, nullptr); least = can < 0 || least < 0 ? -1 : std::min(least, can); }; char n[40];
    if (!strcmp(family, "vcl_modcar")) { for (int i = 0; i < 9; ++i) { snprintf(n, sizeof n, "car:mod%d", i); ask(n); } ask("car:police"); }
    else if (!strcmp(family, "vcl_modsuv")) for (int i = 0; i < 9; ++i) { snprintf(n, sizeof n, "car:suv%d%d", i / 3, i % 3); ask(n); }
    else { const size_t len = strlen(family); for (auto& b : BODIES) if (!_strnicmp(b.mesh, family, len) && isdigit((unsigned char)b.mesh[len])) { snprintf(n, sizeof n, "car:%s", b.car); ask(n); } }
    return least;
}
static void kinds_begin()
{
    if (kinds.c != ci.c) { kinds.c = ci.c; kinds.all.clear(); if (ci.c) for (const char* n : {"vcl_modcar", "vcl_modsuv", "vcl_checkercab"}) kinds.all.emplace(n, 0); } if (!ci.c) return;
    for (auto& k : kinds.all) if (!k.second && (k.second = kind_state(k.first.c_str())) != 0) say("CITY cars: %s %s", k.first.c_str(), k.second > 0 ? "ready" : "stays with the game");
}
static bool kind_ready(const char* family) { return kinds.all.emplace(family, 0).first->second > 0; }
static void cars_begin() { kinds_begin(); ++ca.picture; ca.t = ms() / 1e3; ca.now.clear(); for (size_t i = 0; i < ca.all.size();) if (ca.t - ca.all[i].seen > 5) { if (i + 1 < ca.all.size()) ca.all[i] = std::move(ca.all.back()); ca.all.pop_back(); } else ++i; }
static float light_of(float c) { return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); }  // the game's colours are for the display, the renderer wants light
static uint32_t guest_u32(uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }
// the colour with which the mod and the game tint a mesh, w fades it
static bool tint_of(const usm_mesh* m, float c[4])
{
    const uint32_t set = m->shader_params ? guest_u32(m->shader_params) : 0, id = guest_u32(0x971E94); if (!set || id >= 64) return false; uint64_t bits; memcpy(&bits, host->guest(set), 8);
    const uint32_t v = bits >> id & 1 ? guest_u32(set + 8 + 4 * id) : 0; if (!v) return false; memcpy(c, host->guest(v), 16); return true;
}
// 0 whole, 1 to 3: the picture of damage the game asks for (USDamageFrameParam), for each part
static int damage_of(const usm_mesh* m) { static const int forced = number("CITY_CAR_DAMAGE", 0); if (forced) return forced; const uint32_t set = m->shader_params ? guest_u32(m->shader_params) : 0, id = guest_u32(0x956784); if (!set || !id || id >= 64) return 0; uint64_t bits; memcpy(&bits, host->guest(set), 8); return bits >> id & 1 ? std::clamp((int)guest_u32(set + 8 + 4 * id), 0, 3) : 0; }
// 1: drawn by the city renderer
static int car_mesh(const usm_mesh* m)
{
    const char* n = m->name; if (!m->world || (_strnicmp(n, "vcl_", 4) && _strnicmp(n, "ambulance_broken", 16))) return 0; char family[24]{}; size_t len = strlen(n), cut = len; while (cut && isdigit((unsigned char)n[cut - 1])) --cut; if (cut == len || cut >= sizeof family) return 0;
    for (size_t i = 0; i < cut; ++i) family[i] = (char)tolower((unsigned char)n[i]); const int number_ = atoi(n + cut); const bool mod = !strcmp(family, "vcl_modcar"), suv = !strcmp(family, "vcl_modsuv"); int nose = -1, tail = -1; const body_kind* body = nullptr; bool known = mod || suv;
    if (mod) { if (number_ == 1 || number_ == 7 || number_ == 13) nose = number_ / 6; else if (number_ == 19 || number_ == 21 || number_ == 23) tail = (number_ - 19) / 2; }
    else if (suv) { if (number_ == 5 || number_ == 7 || number_ == 9) nose = (number_ - 5) / 2; else if (number_ == 11 || number_ == 13 || number_ == 15) tail = (number_ - 11) / 2; }
    else for (auto& b : BODIES) { if (!_strnicmp(b.mesh, family, cut) && isdigit((unsigned char)b.mesh[cut])) known = true; if (!_stricmp(b.mesh, n)) body = &b; }
    if (!known || !kind_ready(family)) return 0; if (!strcmp(family, "vcl_checkercab") && number_ == 5) return 1;  /* cone of its headlamps */ const float* p = m->world[3]; const auto near_to = [&](const car_now& c, float far_) { const float x = c.m[3] - p[0], y = c.m[7] - p[1], z = c.m[11] - p[2]; return c.scene == m->scene && !strcmp(c.family, family) && x * x + y * y + z * z < far_ * far_; };
    if (nose < 0 && tail < 0 && !body) {  // a loose part: goes with the nearest car of its family
        car_now* best = nullptr; float least = 12.3f; for (auto& c : ca.now) if (near_to(c, 3.5f)) { const float x = c.m[3] - p[0], y = c.m[7] - p[1], z = c.m[11] - p[2], d = x * x + y * y + z * z; if (d < least) least = d, best = &c; }
        if (!best) for (auto& d : ca.all) if (ca.picture - d.picture < 2 && !strcmp(d.family, family)) {  // wheels are often drawn before their body: the cars of the last picture answer for it
            const float t = (float)(ca.t - d.seen), x = d.p[0] + d.v[0] * t - p[0], y = d.p[1] + d.v[1] * t - p[1], z = d.p[2] + d.v[2] * t - p[2]; if (x * x + y * y + z * z < 12.3f) return 1;
        }
        if (!best) { ++ca.loose; return 0; } if (mod && number_ == 25) best->police = true; best->damage = std::max(best->damage, damage_of(m)); return 1;
    }
    float tint[4] = {1, 1, 1, 1}; const bool tinted = tint_of(m, tint);
    if (nose >= 0 || tail >= 0) for (auto& c : ca.now) if ((nose >= 0 ? c.nose : c.tail) < 0 && near_to(c, 0.05f)) { (nose >= 0 ? c.nose : c.tail) = nose >= 0 ? nose : tail; c.damage = std::max(c.damage, damage_of(m)); return 1; }
    car_now c; c.scene = m->scene; c.nose = nose; c.tail = tail; c.suv = suv; c.fixed = body ? body->car : nullptr; c.base = body ? body->wheelbase : suv ? 31 : 32; memcpy(c.family, family, sizeof family); c.alpha = tinted ? std::clamp(tint[3], 0.0f, 1.0f) : 1.0f; c.gone = c.alpha < 0.02f; c.damage = damage_of(m);
    for (int i = 0; i < 3; ++i) { for (int j = 0; j < 4; ++j) c.m[i * 4 + j] = m->world[j][i]; c.paint[i] = light_of(std::clamp(tint[i], 0.0f, 1.0f)); } ca.now.push_back(c); return 1;
}
static driver& driver_of(const car_now& c, const char* kind)
{
    driver* best = nullptr; float least = 1e9f; const float p[3] = {c.m[3], c.m[7], c.m[11]}, yaw = atan2f(c.m[2], c.m[10]); const bool own = !strncmp(kind, "car:mod", 7);
    for (auto& d : ca.all) {
        if (d.kind != kind || (own && fabsf(d.paint[0] - c.paint[0]) + fabsf(d.paint[1] - c.paint[1]) + fabsf(d.paint[2] - c.paint[2]) > 0.02f)) continue; const float t = (float)(ca.t - d.seen); if (d.picture == ca.picture) { if (fabsf(d.p[0] - p[0]) + fabsf(d.p[1] - p[1]) + fabsf(d.p[2] - p[2]) < 0.002f) return d; continue; }
        const float x = d.p[0] + d.v[0] * t - p[0], y = d.p[1] + d.v[1] * t - p[1], z = d.p[2] + d.v[2] * t - p[2], e = x * x + y * y + z * z, reach = std::min(0.8f + 25 * t, 6.0f); if (e < reach * reach && e < least) least = e, best = &d;
    }
    if (!best) { driver d{}; d.id = 0xB0000000u | (++ca.serial & 0xFFFFFFF); d.kind = kind; memcpy(d.family, c.family, sizeof d.family); memcpy(d.p, p, 12); memcpy(d.paint, c.paint, 12); d.yaw = yaw; d.seen = ca.t; { const float ex = p[0] - ci.eye[0], ey = p[1] - ci.eye[1], ez = p[2] - ci.eye[2]; bool alone = ex * ex + ey * ey + ez * ez > 3600; for (auto& o : ca.all) if (ca.t - o.seen < 0.4 && fabsf(o.p[0] - p[0]) + fabsf(o.p[2] - p[2]) < 7) alone = false; if (alone) d.born = ca.t; } ca.all.push_back(d); best = &ca.all.back(); ++ca.born; }
    else if (const float t = (float)(ca.t - best->seen); t > 0.001f) {
        const float k = std::min(1.0f, t * 8), old = best->speed; float ahead = 0; for (int a = 0; a < 3; ++a) { const float v = std::clamp((p[a] - best->p[a]) / t, -50.0f, 50.0f); best->v[a] += (v - best->v[a]) * k; } ahead = best->v[0] * c.m[2] + best->v[1] * c.m[6] + best->v[2] * c.m[10];
        best->speed = fabsf(ahead) < 0.05f ? 0 : ahead; float turn = yaw - best->yaw; turn = remainderf(turn, 6.2831853f) / t; if (fabsf(best->speed) > 0.6f) best->moved = true; best->turn += (std::clamp(turn, -3.0f, 3.0f) - best->turn) * k; best->slow += ((best->speed - old) / t - best->slow) * k;
        if (best->slow < -1.2f || (fabsf(best->speed) < 0.3f && old >= 0)) best->braking = 12; else if (best->braking) --best->braking;  // stands or gets slower
    }
    memcpy(best->p, p, 12); best->yaw = yaw; best->seen = ca.t; best->picture = ca.picture; return *best;
}
// all cars of the picture into the list of the renderer
static void cars_hand(float hour, float rain)
{
    if (ca.now.empty()) return; ca.names.clear(); ca.names.reserve(ca.now.size()); const bool dark = hour < 6.7f || hour > 18.6f || rain > 0.35f;
    for (auto& c : ca.now) {
        if (c.gone) continue; std::array<char, 24> nm{}; if (c.fixed) snprintf(nm.data(), 24, "car:%s", c.fixed); else if (c.police) snprintf(nm.data(), 24, "car:police"); else if (c.suv) snprintf(nm.data(), 24, "car:suv%d%d", std::max(0, c.nose), std::max(0, c.tail)); else snprintf(nm.data(), 24, "car:mod%d", std::max(0, c.nose) + 3 * std::max(0, c.tail));
        driver& d = driver_of(c, nm.data()); if (c.damage) {  // a model of its own for each step, not every kind has them
            // while a step is being made the car keeps the one it had; a step that does not exist: the next lower one
            static std::unordered_set<std::string> told; const std::string base = nm.data(); const bool own = !strncmp(nm.data(), "car:mod", 7); int step = c.damage, can = 0; char f[40];
            for (; step > 0; --step) { if (own) snprintf(f, sizeof f, "car:mod%d", std::max(0, c.nose) + 3 * std::max(0, c.tail) + 9 * step); else snprintf(f, sizeof f, "%s_d%d", base.c_str(), step); can = ci.part_can(ci.c, f, nullptr); if (can && told.insert(f).second) say("CITY car damaged: %s%s", f, can > 0 ? "" : ", not there"); if (can >= 0) break; }
            if (step > 0 && !can) { step = std::min(d.shown, step - 1); if (step > 0) { if (own) snprintf(f, sizeof f, "car:mod%d", std::max(0, c.nose) + 3 * std::max(0, c.tail) + 9 * step); else snprintf(f, sizeof f, "%s_d%d", base.c_str(), step); } }
            if (step > 0) snprintf(nm.data(), 24, "%s", f); d.shown = std::max(step, 0);
        } else d.shown = 0;
        ca.names.push_back(nm); CastIn q; q.id = d.id; q.model = ca.names.back().data(); memcpy(q.world, c.m, 48); if (!strncmp(nm.data(), "car:mod", 7)) memcpy(q.paint, c.paint, 12); q.speed = d.speed;
        if (fabsf(d.speed) > 1) q.steer = std::clamp(-atanf(c.base * 0.1f * d.turn / d.speed), -0.6f, 0.6f);  // yaw grows to the right
        q.lamps = (dark && d.moved ? 1u : 0u) | (d.braking && d.moved ? 2u : 0u) | (d.speed < -0.4f ? 16u : 0u) | (c.police || (c.fixed && !strcmp(c.fixed, "ambulance")) ? 32u : 0u); if (fabsf(d.speed) > 0.8f && fabsf(d.speed) < 12 && fabsf(d.turn) > 0.2f) q.lamps |= d.turn < 0 ? 4u : 8u;
        { const float there = std::min(c.alpha, std::clamp((float)(ca.t - d.born) / 0.8f, 0.0f, 1.0f)); if (there < 0.98f) q.lamps |= (uint32_t)std::clamp((1 - there) * 255.0f, 1.0f, 255.0f) << 8; }
        fi.at.push_back(~(size_t)0); fi.list.push_back(q); fi.scene.push_back(c.scene); ++ca.n;
    }
    ca.now.clear();
}
