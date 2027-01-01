// Test only. CITY_HIT_CAR=SECONDS: every so many seconds the hero is put to the nearest standing car, in turn beside it, looking at it, and above it, so that a pad script can really hit it.
// The place of the car is the one the game drew in the last picture.
// Test only. CITY_HERO=FROM,EACH,NAME+NAME/x/y/z,NAME/x/y/z...: from second FROM on, every EACH seconds the game loads the next rooms (as its script function unlock_district does: rooms are locked until a mission wants them) and the hero is put to that place, once more 3 seconds later when the room is there
static void hero_tour(const usm_frame* f)
{
    struct stop { std::vector<std::string> n; float p[3]; }; static double from = 50, each = 12; static std::vector<stop> v; static bool read = false;
    if (!read) { read = true; if (const char* e = getenv("CITY_HERO")) { std::string t = e; std::vector<std::string> q(1); for (char c : t) if (c == ',') q.emplace_back(); else q.back() += c; for (size_t i = 0; i < q.size(); ++i) { if (i == 0) { from = atof(q[i].c_str()); continue; } if (i == 1) { each = atof(q[i].c_str()); continue; } stop s{}; const size_t k = q[i].find('/'); if (k == std::string::npos) continue; std::string w; for (char c : q[i].substr(0, k) + "+") if (c == '+') { if (!w.empty()) s.n.push_back(w); w.clear(); } else w += c; if (sscanf(q[i].c_str() + k, "/%f/%f/%f", s.p, s.p + 1, s.p + 2) == 3) v.push_back(s); } } }
    if (v.empty()) return; static double next = 0, jump = 0; static size_t i = 0; if (!next) next = f->time + from;
    const auto at = [](uint32_t a) { uint32_t x; memcpy(&x, host->guest(a), 4); return x; }; const uint32_t world = at(0x95C770); if (!world || (int32_t)at(world + 0x238) <= 0) return;
    const uint32_t terrain = at(world + 0x1AC), all = terrain ? at(terrain) : 0, regions = all ? at(terrain + 0xC) : 0;
    const auto put = [&](const stop& s) { const uint32_t hero = at(world + 0x230), m = hero ? at(hero + 0x14) : 0; if (!m) return; memcpy((float*)host->guest(m) + 12, s.p, 12); const uint32_t a[2] = {m + 48, 1}; host->call(0x64D280, 0, 2, a); };
    if (jump && f->time >= jump) { jump = 0; const stop& s = v[i++]; put(s); say("CITY hero: in %s at %.1f %.1f %.1f", s.n[0].c_str(), s.p[0], s.p[1], s.p[2]); }
    static const bool hold = getenv("CITY_HOLD") != nullptr; if (hold && !jump && i && f->time < next) put(v[i - 1]); /* places the free city sends the hero away from */
    if (const char* e = getenv("CITY_STATE")) { static bool set = false; if (!set && f->time > from - 5) { set = true; const uint32_t a[3] = {(uint32_t)atoi(e), (uint32_t)atoi(strchr(e, ':') ? strchr(e, ':') + 1 : "1"), 1}; host->call(0x557480, terrain, 3, a); say("CITY hero: state %s", e); } } /* DISTRICT NUMBER:STATE, terrain::set_district_variant */
    if (jump || f->time < next || i >= v.size()) return; next = f->time + each; jump = f->time + 3; put(v[i]); static std::vector<uint32_t> held; for (uint32_t g : held) *(uint32_t*)host->guest(g + 0x50) |= 1u; held.clear();
    for (uint32_t q = 0; q < regions && q < 4096; ++q) { const uint32_t g = at(all + 4 * q), t = g ? at(g + 0x80) : 0; if (t) for (auto& n : v[i].n) if (!_stricmp((const char*)host->guest(t), n.c_str())) { if (at(g + 0x50) & 1) { *(uint32_t*)host->guest(g + 0x50) &= ~1u; held.push_back(g); }  say("CITY hero: %s wanted, flags %x", n.c_str(), at(g + 0x50)); } }
    float* centre = (float*)host->guest(terrain + 0x18); centre[0] = centre[1] = centre[2] = 3.4028235e38f; // terrain::force_streamer_refresh
}
static void hit_car(const usm_frame* f)
{
    static const double each = getenv("CITY_HIT_CAR") ? atof(getenv("CITY_HIT_CAR")) : 0; if (each <= 0 || !(f->hero[0] || f->hero[2])) return;
    static double next; static uint32_t id, turn; if (!next) next = f->time + 8; if (f->time < next) return; next = f->time + each;
    const uint32_t world = *(const uint32_t*)host->guest(0x95C770); if (!world || *(const int32_t*)host->guest(world + 0x238) <= 0) return;
    const uint32_t hero = *(const uint32_t*)host->guest(world + 0x230), m = hero ? *(const uint32_t*)host->guest(hero + 0x14) : 0; if (!m) return;
    const driver* best = nullptr; float least = 80 * 80; for (const auto& d : ca.all) if (ca.picture - d.picture < 3 && !d.moved && fabsf(d.speed) < 0.1f) {
        if (d.id == id) { best = &d; break; } const float x = d.p[0] - f->hero[0], y = d.p[1] - f->hero[1], z = d.p[2] - f->hero[2], e = x * x + 4 * y * y + z * z; if (e < least) least = e, best = &d; }
    if (!best) { say("CITY hit: no standing car within 80 m of %.0f %.0f %.0f, %zu known", f->hero[0], f->hero[1], f->hero[2], ca.all.size()); return; }
    id = best->id; const bool above = turn++ % 3 == 2; float rx = cosf(best->yaw), rz = -sinf(best->yaw); if ((f->hero[0] - best->p[0]) * rx + (f->hero[2] - best->p[2]) * rz < 0) rx = -rx, rz = -rz;
    float* po = (float*)host->guest(m); const float side = above ? 0.0f : 1.9f; if (!above) { po[0] = -rz; po[1] = 0; po[2] = rx; po[4] = 0; po[5] = 1; po[6] = 0; po[8] = -rx; po[9] = 0; po[10] = -rz; }
    po[12] = best->p[0] + rx * side; po[13] = best->p[1] + (above ? 9.0f : 1.3f); po[14] = best->p[2] + rz * side; const uint32_t a[2] = {m + 48, 1}; host->call(0x64D280, 0, 2, a);
    say("CITY hit: hero put %s car %x (%s) at %.1f %.1f %.1f, turned %.2f", above ? "above" : "beside", best->id, best->kind.c_str(), best->p[0], best->p[1], best->p[2], best->yaw);
}
