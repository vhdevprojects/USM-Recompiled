// CITY_CAST=1: figures of the game drawn by the city renderer. The question comes when the game puts the mesh on its list: the parameters hold the bones in the world as they are drawn (the movement
// layer puts its own there for just this call), so they are copied at once. Which .fig belongs to a mesh stands in the header of the file (name of the model in the game). Taken is only what is sure
// to be drawn: file and look are there, blocks known, not see-through, a full view; all others stay with the game, so a missing file never makes a hole
struct figure_file { std::string name, near_, model; uint32_t bones = 0; std::vector<float> rest; bool pieces = false; };
static struct { bool on, read; std::unordered_map<std::string, figure_file> files, worn; std::vector<CastIn> list; std::vector<uint32_t> scene; std::vector<float> pose; std::vector<size_t> at; std::unordered_map<std::string, uint32_t> told; uint32_t n, none, clear; } fi;
static bool figure_read(const std::string& dir, const std::string& name, figure_file& f, std::string& model, bool& pieces)
{
    FILE* h = fopen(usm_over(dir + "figs/" + name + ".fig").c_str(), "rb"); if (!h) return false; uint8_t head[128]; bool ok = fread(head, 1, 128, h) == 128 && !memcmp(head, "FIG1", 4); uint32_t u[32]; memcpy(u, head, 128); ok = ok && u[1] == 1 && u[2] && u[2] <= 256 && u[3] && u[3] < 256;
    if (ok) { f.bones = u[2]; f.rest.resize(u[2] * 12); ok = !fseek(h, (long)u[15], SEEK_SET) && fread(f.rest.data(), 48, u[2], h) == u[2]; } pieces = false;
    if (ok) { std::vector<uint8_t> s(u[3] * 40); ok = !fseek(h, (long)u[16], SEEK_SET) && fread(s.data(), 40, u[3], h) == u[3]; for (uint32_t i = 0; i < u[3] && ok; ++i) pieces = pieces || s[i * 40] || s[i * 40 + 1]; }
    fclose(h); head[111] = 0; model = (const char*)head + 72; for (auto& c : model) c = (char)toupper(c); f.name = name; FILE* l = fopen(usm_over(dir + "looks/" + name + ".look").c_str(), "rb"); if (l) fclose(l); return ok && l;
}
// Whole figures by the name of their file. The folder also holds parts (web_*, face_*, strands_*) whose header names the same mesh of the game, and more kinds may come: what is not in this list and not the
// costume worn is never taken for a figure. A new figure needs a line here
static const char* const FIGURES[] = {"beetle", "boomerang", "businessman", "child", "cop", "cop_fat", "cop_igc", "eddie", "eddie_sr", "electro", "electro_no", "ftb", "ftb_boss", "ftb_lt", "fury", "goblin", "hooded", "jogger", "kong", "lab", "liz", "man", "medic", "merc", "mercs", "mercs_boss", "mercs_lt", "mj", "ohirn", "peter", "rhino", "rhino_igc", "richard", "sable", "sharon", "shield", "shield_jet", "shocker", "skin", "skin_boss", "skin_igc", "skin_lt", "srk", "srk_boss", "srk_lt", "storeowner", "storm", "student_f", "student_m", "toomes", "trask", "v08", "vendor", "venom_eddie", "wolverine", "woman", "worker"};
// Venom and Carnage as the game made them, without a costume: as the player and as an enemy. The mesh, the file
static const char* const ORIGINALS[][2] = {{"VENOM", "venom-standard"}, {"VENOM_SPIDER", "venom-spider"}, {"CARNAGE", "carnage-standard"}};
static bool figure_whole(const std::string& n) { for (auto f : FIGURES) if (n == f) return true; for (auto& o : ORIGINALS) if (n == o[1]) return true; return false; }
static void figures_find()
{
    fi.read = true; const std::string dir = CITY_PLACE("CITY_FIGURES", "characters/", "C:/usm-dev/work/ultra/characters/game/"); WIN32_FIND_DATAA d; HANDLE q = FindFirstFileA((dir + "figs/*.fig").c_str(), &d); if (q == INVALID_HANDLE_VALUE) { say("CITY figures: none in %s", dir.c_str()); return; } int pieces = 0; std::unordered_map<std::string, std::string> clash;
    do {
        std::string n = d.cFileName; n.resize(n.size() - 4); if (n.size() > 6 && n.substr(n.size() - 6) == "_close") continue; if (!figure_whole(n)) { if (n.find('-') == std::string::npos && n.compare(0, 4, "web_") && n.compare(0, 5, "face_") && n.compare(0, 8, "strands_")) say("CITY figures: %s.fig is not in the list of figures, left out", n.c_str()); continue; }  // costumes: figure_hero
        figure_file f; std::string model; bool p; if (!figure_read(dir, n, f, model, p)) { say("CITY figures: %s cannot be used", n.c_str()); continue; } f.pieces = p; pieces += p; if (GetFileAttributesA((dir + "figs/" + n + "_close.fig").c_str()) != INVALID_FILE_ATTRIBUTES) f.near_ = n + "_close"; if (model.empty()) { say("CITY figures: %s.fig names no mesh of the game, left out", n.c_str()); continue; }
        if (const auto it = fi.files.find(model); it != fi.files.end()) { say("CITY figures: %s.fig and %s.fig both claim %s, the game goes on drawing it", it->second.name.c_str(), n.c_str(), model.c_str()); clash[model] = n; continue; }
        fi.files[model] = std::move(f);
    } while (FindNextFileA(q, &d));
    for (auto& c : clash) fi.files.erase(c.first);
    FindClose(q); say("CITY figures: %zu models, %d of them of building blocks", fi.files.size(), pieces);
}
// The player's figure: the mod says which costume he wears ("spider/noir" = spider-noir.fig) and what else is on him. What the renderer or this hand-over cannot do yet stays with the game, whole:
// the head without its mask (its moods are not in the block), the backpack, the coat and the cape that swing (their corners are not in the block), the skull whose flames the mod still draws itself.
// With build 225 of the mod (hero_all) all of that comes along and he is always ours.
// 0: not his mesh, the list of the figures decides. -1: the game draws. 1: ours, f and shooters are set
static bool figure_fits(uint32_t mesh, const figure_file& f, const char* name);
static bool hero_ours; static bool hero_all(const look_state* l) { return l && l->size >= offsetof(look_state, face_marks) && host->size >= sizeof(usm_host) && host->hero; }
static void hero_said() { if (host->size >= sizeof(usm_host) && host->hero) host->hero(hero_ours ? 1 : 0); }  // the mod leaves its flames out then
static void hero_more(CastIn& c, const usm_mesh* m, const figure_file& f, int hero);
static void hero_stays(const char* mesh, const std::string& suit, const char* why) { const std::string k = suit + why; if (fi.told.size() < 200 && !fi.told[k]++) say("CITY hero stays with the game: %s, costume %s, %s", mesh, suit.empty() ? "original" : suit.c_str(), why); }
static int figure_hero(const usm_mesh* m, const char* u, const figure_file*& f, const char*& shooters);
// The played Carnage: the mod puts his mesh into the pack of Venom, on the 60 bones of Venom and with the name VENOM. His materials keep their names. The renderer takes the pose of Venom for a "carnage-*" figure
static bool is_carnage(uint32_t mesh)
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; const uint32_t n = at(mesh + 8), l = at(mesh + 12); if (!n || n > 128 || !l) return false;
    for (uint32_t i = 0; i < n; ++i) { const uint32_t s = at(l + 8 * i + 4), name = s ? at(s) : 0; if (name && !_strnicmp((const char*)host->guest(name + 4), "carnage", 7)) return true; }  /* section: name of its material */
    static int told; if (told < 20) { std::string t; for (uint32_t i = 0; i < n && i < 12; ++i) { const uint32_t s = at(l + 8 * i + 4), name = s ? at(s) : 0; if (name) t += " ", t.append((const char*)host->guest(name + 4), strnlen((const char*)host->guest(name + 4), 28)); } static std::unordered_map<std::string, int> had; if (!had[t]++) ++told, say("CITY VENOM is Venom, materials%s", t.c_str()); } return false;
}
static void figures_begin() { hero_ours = false; fi.list.clear(); fi.pose.clear(); fi.at.clear(); fi.scene.clear(); }
// Gangs and some civilians: the game joins a mesh of its own from meshes of one file (variant_interface::apply_variant, 0x4DB110). A block of the .fig = number of that mesh in the list of the file
// (first at file + 0x138, next at mesh + 0x38); its sections are not copied, so their addresses tell which blocks are in. 0 = not clear, the game draws
static uint64_t figure_blocks(uint32_t mesh)
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; const uint32_t file = at(mesh + 0x34), n = at(mesh + 8), list = at(mesh + 12); if (!file || !n || n > 128 || !list) return 0;
    static struct { uint32_t mesh, first, n; uint64_t blocks; } was[1024]; auto& w = was[(mesh >> 4) * 2654435761u >> 22]; const uint32_t first = at(list + 4); if (w.mesh == mesh && w.first == first && w.n == n) return w.blocks;
    uint64_t in = 0; uint32_t found = 0, k = 0; for (uint32_t m = at(file + 0x138); m && k < 63; m = at(m + 0x38), ++k) { const uint32_t c = at(m + 8), l = at(m + 12); if (!l || c > 128) continue; for (uint32_t i = 0; i < c; ++i) for (uint32_t j = 0; j < n; ++j) if (at(l + 8 * i + 4) == at(list + 8 * j + 4)) { in |= 1ull << k; ++found; break; } }
    static int told; if (told++ < 40) say("CITY figure of blocks: %s, %u sections, %u found, %u meshes in the file, blocks %llx", (const char*)host->guest(at(mesh) + 4), n, found, k, (unsigned long long)in); if (found < n) in = 0; w = {mesh, first, n, in}; return in;
}
// the mesh of the game has the same skeleton as the .fig: its inverse rest matrices (mesh + 0x14) against those of the file, once for each mesh
static bool figure_fits(uint32_t mesh, const figure_file& f, const char* name)
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; const uint32_t n = at(mesh + 0x10), rest = at(mesh + 0x14); static std::unordered_map<uint64_t, bool> known; const uint64_t key = (uint64_t)mesh << 32 | rest;
    const auto it = known.find(key); if (it != known.end()) return it->second; bool ok = rest && n >= f.bones; float worst = 0; uint32_t bone = 0; if (ok) { const float* M = (const float*)host->guest(rest); for (uint32_t i = 0; i < f.bones; ++i) for (int a = 0; a < 3; ++a) for (int k = 0; k < 4; ++k) { const float d = fabsf(M[i * 16 + k * 4 + a] - f.rest[i * 12 + a * 4 + k]); if (!(d <= worst)) worst = d, bone = i; } ok = worst < 0.002f; }
    if (known.size() > 4000) known.clear(); known[key] = ok; if (!ok) say("CITY figure stays: %s, its skeleton is another one than in %s.fig (%u and %u bones, off by %.4f at bone %u)", name, f.name.c_str(), n, f.bones, worst, bone); return ok;
}
// 1: drawn by the city renderer
static int figure_mesh(const usm_mesh* m)
{
    if (!m->params || !m->world) return 0; const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; };
    if (!(at(m->params) & 4)) return 0; const uint32_t bones = at(m->params + 4), list = at(m->params + 8); if (!bones || bones > 256 || !list) return 0;
    const uint32_t id = (uint32_t)((const uint8_t*)m->world - (const uint8_t*)host->guest(0)); for (size_t i = 0; i < fi.list.size(); ++i) if (fi.list[i].id == id && (fi.scene[i] == m->scene || !scene_is_part(m->scene))) return 1;  // the coarse second mesh of the player (..002) and anything else worn at the same place
    if (!fi.read) figures_find(); char u[64]; snprintf(u, sizeof u, "%s", m->name); for (char* c = u; *c; ++c) *c = (char)toupper(*c); if (const size_t n = strlen(u); n > 3 && isdigit(u[n - 1]) && isdigit(u[n - 2]) && isdigit(u[n - 3])) u[n - 3] = 0;  /* number of the level: ULTIMATE_SPIDERMAN000 */ const figure_file* own = nullptr; const char* shooters = nullptr; const bool carnage = !strcmp(u, "VENOM") && is_carnage(m->mesh); const int hero = figure_hero(m, carnage ? "CARNAGE" : u, own, shooters); if (hero < 0) { ++fi.none; return 0; } auto it = fi.files.find(carnage ? "CARNAGE" : u); const auto venom = fi.files.find("VENOM"); if (carnage && venom == fi.files.end()) { ++fi.none; return 0; }
    if (hero ? own->bones > bones : (it == fi.files.end() || it->second.bones > bones) || (carnage && venom->second.bones > bones)) { if (fi.told.size() < 60 && !fi.told[u]++) say("CITY figure stays: %s, %u bones, from %x", u, bones, m->caller); ++fi.none; return 0; }
    if (m->shader_params) if (const uint32_t set = at(m->shader_params)) { const uint32_t id = at(0x971E94); uint64_t bits; memcpy(&bits, host->guest(set), 8); if (id < 64 && bits >> id & 1) if (const uint32_t v = at(set + 8 + 4 * id)) { float c[4]; memcpy(c, host->guest(v), 16); if (c[3] < 0.996f) { ++fi.clear; return 0; } } }  // see-through (camera inside, fading out)
    const figure_file& f = hero ? *own : it->second; const figure_file& bones_ = carnage ? venom->second : f;  /* whose skeleton */ if (const int can = ci.part_can(ci.c, f.name.c_str(), nullptr); can != 1) { if (can < 0 && !fi.told[f.name]++) say("CITY figure stays: %s, the renderer cannot draw %s", u, f.name.c_str()); ++fi.none; return 0; }  /* 0: being loaded beside the pictures, the game draws until then */ CastIn c; c.id = id; if (!id || !figure_fits(m->mesh, bones_, u)) { ++fi.none; return 0; } if (f.pieces && !(c.blocks = figure_blocks(m->mesh))) { ++fi.none; return 0; } c.model = f.name.c_str(); c.bones = bones_.bones; c.attach[0] = shooters; if (hero) hero_more(c, m, f, hero);
    const float* w = m->world[3]; c.world[3] = w[0]; c.world[7] = w[1]; c.world[11] = w[2]; const float* B = (const float*)host->guest(list); const size_t p = fi.pose.size(); fi.pose.resize(p + bones_.bones * 12);
    for (uint32_t i = 0; i < bones_.bones; ++i, B += 16) { const float *r = &bones_.rest[i * 12]; float* o = &fi.pose[p + i * 12]; for (int a = 0; a < 3; ++a) { for (int k = 0; k < 4; ++k) o[a * 4 + k] = B[a] * r[k] + B[4 + a] * r[4 + k] + B[8 + a] * r[8 + k]; o[a * 4 + 3] += B[12 + a] - w[a]; } }
    fi.at.push_back(p); fi.list.push_back(c); fi.scene.push_back(m->scene); ++fi.n; if (fi.told.size() < 60 && !fi.told[u]++) say("CITY figure ours: %s = %s, %u bones of the game, %u of the file, first bone %.2f %.2f %.2f, figure %.2f %.2f %.2f", u, f.name.c_str(), bones, f.bones, fi.pose[p + 3] + w[0], fi.pose[p + 7] + w[1], fi.pose[p + 11] + w[2], w[0], w[1], w[2]); return 1;
}
// part: panels, all figures of all of them, each once (the same world at the same moment, seen by several cameras). Else those of the whole picture
static void figures_hand(city_in& in, bool part) { static std::vector<CastIn> own; static std::unordered_map<uint32_t, int> had; own.clear(); had.clear(); for (size_t i = 0; i < fi.list.size(); ++i) { if (part != scene_is_part(fi.scene[i]) || (part && had[fi.list[i].id]++)) continue; fi.list[i].pose = fi.at[i] == ~(size_t)0 ? nullptr : &fi.pose[fi.at[i]]; own.push_back(fi.list[i]); if (static const auto hero_ = [] { const auto at = [](uint32_t a) { return *(const uint32_t*)host->guest(a); }; const uint32_t world = at(0x95C770), h = world && (int32_t)at(world + 0x238) > 0 ? at(world + 0x230) : 0; return h ? at(h + 0x14) : 0; }; own.back().id && own.back().id == hero_()) own.back().state |= 1u << 29; /* the player, for the mirrors */ } in.things = own.data(); in.count = (uint32_t)own.size(); }
static int figure_hero(const usm_mesh* m, const char* u, const figure_file*& f, const char*& shooters)
{
    const auto at = [](uint32_t a) { uint32_t v; memcpy(&v, host->guest(a), 4); return v; }; static const std::string by_hand = text_or("CITY_SUIT", ""); const bool spider = !strcmp(u, "ULTIMATE_SPIDERMAN");
    const uint32_t world = at(0x95C770), hero = world && (int32_t)at(world + 0x238) > 0 ? at(world + 0x230) : 0; const bool player = hero && (const void*)host->guest(at(hero + 0x14)) == (const void*)m->world; if (!player && !spider) return 0;
    const look_state* l = look_now(); if (l && l->size < offsetof(look_state, rain)) l = nullptr; const bool all = hero_all(l); char id[33] = ""; if (l) memcpy(id, l->suit, 32); std::string suit = by_hand.empty() ? id : by_hand; const size_t cut = suit.find('/'); if (cut != std::string::npos) suit[cut] = '-';
    if (!player && suit.compare(0, 7, "spider-")) suit.clear();  // Spider-Man beside a player who is Venom or Carnage
    if (suit.empty()) { if (spider) suit = "spider-standard"; else for (auto& o : ORIGINALS) if (!strcmp(u, o[0]) && fi.files.count(u)) suit = o[1]; if (suit.empty()) return 0; }
    const uint32_t wearing = l && (player || !strncmp(id, "spider/", 7)) ? l->wearing : 0;
    if (!all && wearing & 1) return hero_stays(u, suit, "head without the mask"), -1; if (wearing & 2) return hero_stays(u, suit, "backpack"), -1; for (const char* s : {"spider-noir", "spider-arachknight", "spider-spirit_spider"}) if (!all && suit == s) return hero_stays(u, suit, "cloth or flames of the mod"), -1;
    auto it = fi.worn.find(suit); if (it == fi.worn.end()) { const std::string dir = CITY_PLACE("CITY_FIGURES", "characters/", "C:/usm-dev/work/ultra/characters/game/"); figure_file n; std::string model; bool p; if (!figure_read(dir, suit, n, model, p)) n.bones = 0; n.pieces = p; n.model = model; it = fi.worn.emplace(suit, std::move(n)).first; }
    if (!it->second.bones) return hero_stays(u, suit, "no file for it"), -1; if (it->second.model != u) return hero_stays(u, suit, ("its file belongs to " + it->second.model).c_str()), -1;
    static std::string shooter; if (wearing & 4 && l->shooters[0]) { char q[33] = ""; memcpy(q, l->shooters, 32); shooter = std::string("web_") + q; shooters = shooter.c_str(); }
    f = &it->second; static std::string told; if (const std::string now = suit + (shooters ? " with " + shooter : "") + (wearing & 1 ? ", no mask" : ""); now != told) { told = now; say("CITY hero: %s", now.c_str()); } return player ? 2 : 1;
}
// Mask, moods, battle damage, loose cloth and flames of his figure, see CastIn
static void hero_more(CastIn& c, const usm_mesh* m, const figure_file& f, int hero)
{
    const look_state* l = look_now(); if (!hero_all(l)) return; const bool player = hero == 2; static float face[15]; static std::string suit; if (player) hero_ours = true;
    if (l->wearing & 1) { c.state |= 32; if (player && l->size >= offsetof(look_state, face_marks) + 4) c.state |= std::min(l->face_marks, 6u) << 8; }  /* marks on the bare face: build 226 */ if (f.name == "spider-spirit_spider" && !(l->wearing & 8)) c.state |= 64; if (!player) return;
    face[0] = 0; memcpy(face + 1, l->face, sizeof l->face); if (f.name.compare(0, 7, "spider-") == 0) c.face = face, c.faces = 15;
    suit = f.name.substr(f.name.compare(0, 7, "spider-") ? 0 : 7); if (const size_t k = suit.find('-'); k != std::string::npos) suit[k] = '/';  // damage\\suits.txt: "standard", "venom/riot"
    c.suit = suit.c_str(); c.torn = l->torn; c.torn_head = l->torn_head; c.torn_flags = l->torn_flags;
    if (l->cloth && l->cloth_n && l->cloth_n < 100000) c.cloth = (const float*)host->guest(l->cloth), c.cloth_n = l->cloth_n;
}
