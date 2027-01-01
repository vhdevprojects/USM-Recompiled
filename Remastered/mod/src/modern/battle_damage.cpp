#include "battle_damage.h"

#include "modapi/mod_loader.h"

#include "battle_armor.h"
#include "battle_symbiote.h"
#include "controller_ini.h"
#include "photo.h"
#include "settings_reload.h"
#include "wardrobe.h"

#include "../ngl.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace battle_damage {
namespace {

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

constexpr int AUTO = -1;
constexpr const char *NAMES[KIND_COUNT] = {"none", "cloth", "mixed", "armor", "symbiote"};

struct {
    bool read = false;
    int level = AUTO;  // 0..3 = always
    bool early = false;  // automatic, but every level comes sooner
    bool scraps = true;
    int test_key = 0;
    float test_health = -1;
    int min_free_mb = 500;
    bool log = false;
} g_cfg;

void log_line(const char *format, ...)
{
    if (!g_cfg.log) {
        return;
    }
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Damage] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

int read_level()
{
    const auto text = modern_ini::get_string("BattleDamage", "Level", "auto");
    g_cfg.early = text == "early";
    return text.size() == 1 && text[0] >= '0' && text[0] <= '3' ? text[0] - '0' : AUTO;
}

void read_settings()
{
    g_cfg.read = true;
    g_cfg.level = read_level();
    g_cfg.scraps = modern_ini::get_int("BattleDamage", "Scraps", 1) != 0;
    g_cfg.log = modern_ini::get_int("BattleDamage", "Log", 0) != 0;
    g_cfg.min_free_mb = modern_ini::get_int("Suits", "MinFreeMB", 500);
    g_cfg.test_health = modern_ini::get_float("BattleDamage", "TestHealth", -1);
    const auto key = modern_ini::get_string("BattleDamage", "TestKey", "");
    const int number = key.size() >= 2 && (key[0] == 'F' || key[0] == 'f') ? std::atoi(key.c_str() + 1) : 0;
    g_cfg.test_key = number >= 1 && number <= 12 ? VK_F1 + number - 1 : 0;
}

// ---------------------------------------------------------------------------------------------
// Pictures. Read by a thread of their own as soon as the player wears something that can break, then one of them is
// created in every picture of the game: nothing happens at the moment of a hit.

constexpr const char *FILES[PICTURE_COUNT] = {"hole1.dds", "hole2.dds", "hole3.dds", "skin.dds", "grow.dds", "top2.dds", "top3.dds",
                                              "armor_a.dds", "armor_b.dds", "armor_when.dds", "area.dds"};
constexpr const char *CLOTHES_FILES[PICTURE_COUNT] = {"parts_hole1.dds", "parts_hole2.dds", "parts_hole3.dds", "parts_skin.dds", "parts_grow.dds", "parts_top2.dds", "parts_top3.dds",
                                                      "armor_a_parts.dds", "armor_b_parts.dds", "armor_when_parts.dds", nullptr};
// One texel for a file that is missing: nothing open, nothing on top, everything hard and everything may tear
constexpr uint32_t NEUTRAL[PICTURE_COUNT] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFF808080, 0xFFFFFFFF, 0, 0, 0, 0, 0, 0x00FFFF00};
constexpr int picture_count(kind_t kind)
{
    return kind == MIXED || kind == ARMOR ? PICTURE_COUNT : CLOTH_PICTURES;
}
constexpr int ALL_PICTURES = PICTURE_COUNT * 2;  // the second half: CLOTHES_FILES, for the clothes over the body

struct set_t {
    kind_t kind = NONE;
    std::string name;    // of the set
    std::string folder;
    rules_t rules;
    HANDLE thread = nullptr;
    std::string own;  // folder of the suit, "" = nothing of its own
    uint32_t number = 0;
    std::vector<uint8_t> files[ALL_PICTURES];
    IDirect3DTexture9 *pictures[ALL_PICTURES]{};
    std::vector<place_t> places;
    int next = 0;
    bool failed = false;
    bool done = false;
};
set_t g_set;

std::vector<uint8_t> read_file(const std::string &path)
{
    std::vector<uint8_t> data;
    if (FILE *file = std::fopen(path.c_str(), "rb")) {
        std::fseek(file, 0, SEEK_END);
        const long size = std::ftell(file);
        std::fseek(file, 0, SEEK_SET);
        if (size > 0 && size < 32 * 1024 * 1024) {
            data.resize(static_cast<size_t>(size));
            if (std::fread(data.data(), 1, data.size(), file) != data.size()) {
                data.clear();
            }
        }
        std::fclose(file);
    }
    return data;
}

std::vector<uint8_t> read_own(const char *name)
{
    for (const auto &from : {g_set.own, g_set.folder, g_set.kind == MIXED ? set_folder("cloth") : std::string{}}) {
        if (auto data = from.empty() ? std::vector<uint8_t>{} : read_file(from + name); !data.empty()) {
            return data;
        }
    }
    return {};
}

uint32_t color_of(const std::string &text)
{
    unsigned value = 0;
    return std::sscanf(text.c_str(), "%6x", &value) == 1 ? 0xFF000000u | value : 0;
}

void read_rules(rules_t &r, const std::string &path)
{
    const auto text = [&](const char *key) {
        char value[64]{};
        GetPrivateProfileStringA("Damage", key, "", value, sizeof(value), path.c_str());
        return std::string{value};
    };
    const auto number = [&](const char *key, float &value, float least, float most) {
        float found = 0;
        if (std::sscanf(text(key).c_str(), "%f", &found) == 1) {
            value = std::clamp(found, least, most);
        }
    };
    const auto color = [&](const char *key, uint32_t &value) {
        const auto found = color_of(text(key));
        value = found != 0 ? found : value;
    };
    const auto flag = [&](const char *key, bool &value) {
        const auto found = text(key);
        value = found.empty() ? value : found != "0";
    };
    number("Open", r.open, 0.05f, 5);
    number("OpenHead", r.open_head, 0.05f, 5);
    number("Close", r.close, 0.05f, 10);
    number("HeadFrom", r.head_from, -10, 10);
    number("HeadSide", r.head_side, 0, 99);
    number("Lip", r.lip, 0.0005f, 0.1f);
    number("Swing", r.swing, 0, 20);
    auto whole = static_cast<float>(r.face_from);
    number("FaceFrom", whole, 1, 4);
    r.face_from = static_cast<int>(whole);
    whole = static_cast<float>(r.scraps);
    number("Scraps", whole, 0, 10);
    r.scraps = static_cast<int>(whole);
    color("Mass", r.mass);
    color("MassHead", r.mass_head);
    color("Gloss", r.gloss);
    color("Splinters", r.splinters);
    flag("Helmet", r.helmet);
    flag("Strands", r.strands);
    flag("Sparks", r.sparks);
    flag("Flicker", r.flicker);
}

bool is_there(const std::string &path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void read_places(const std::vector<uint8_t> &data, float more)
{
    uint32_t count = 0;
    if (data.size() >= 4) {
        std::memcpy(&count, data.data(), 4);
    }
    if (count == 0 || count > 200 || data.size() != 4 + count * sizeof(place_t)) {
        return;
    }
    const auto old = g_set.places.size();
    g_set.places.resize(old + count);
    std::memcpy(g_set.places.data() + old, data.data() + 4, count * sizeof(place_t));
    for (auto p = old; p < g_set.places.size(); ++p) {
        g_set.places[p].level += more;
    }
}

DWORD WINAPI read_thread(void *)
{
    g_set.rules = {};
    g_set.rules.scraps = g_set.kind == SYMBIOTE ? 0 : 3;
    read_rules(g_set.rules, g_set.folder + "damage.ini");
    if (!g_set.own.empty()) {
        read_rules(g_set.rules, g_set.own + "damage.ini");
    }
    for (int i = 0; i < picture_count(g_set.kind); ++i) {
        g_set.files[i] = read_own(FILES[i]);
        if (!g_set.own.empty() && CLOTHES_FILES[i] != nullptr) {
            g_set.files[PICTURE_COUNT + i] = read_file(g_set.own + CLOTHES_FILES[i]);
        }
    }
    read_places(read_own("points.bin"), 0);
    if (g_set.kind == ARMOR) {
        // In the files of whole armour the plain levels are sparks
        for (auto &p : g_set.places) {
            p.level += p.level < 10 ? 20.0f : 0.0f;
        }
    }
    // Places of its own only say where the body is covered with cloth, the clothes over it tear at the usual ones
    if (!g_set.files[PICTURE_COUNT].empty() && is_there(g_set.own + "points.bin")) {
        read_places(read_file(set_folder("cloth") + "points.bin"), 100);
    }
    return 0;
}

// DXT5, one channel (ATI1) or 32 bits, with the smaller sizes in the file. Managed: Direct3D brings it back after a reset.
IDirect3DTexture9 *create(const std::vector<uint8_t> &file, const char *name)
{
    constexpr size_t HEADER = 128;
    const auto u32 = [&](size_t at) {
        uint32_t value = 0;
        std::memcpy(&value, file.data() + at, 4);
        return value;
    };
    if (file.size() <= HEADER || std::memcmp(file.data(), "DDS ", 4) != 0) {
        log_line("%s%s is missing or no DDS file", g_set.folder.c_str(), name);
        return nullptr;
    }
    const uint32_t code = (u32(80) & 4) != 0 ? u32(84) : 0;
    const auto format = code != 0 ? static_cast<D3DFORMAT>(code) : D3DFMT_A8R8G8B8;
    const size_t block = code == MAKEFOURCC('A', 'T', 'I', '1') || code == D3DFMT_DXT1 ? 8 : (code == D3DFMT_DXT5 ? 16 : 0);
    const uint32_t side = u32(12);
    uint32_t levels = std::max(u32(28), 1u);
    if ((code != 0 && block == 0) || side != u32(16) || side < 4 || side > 4096 || levels > 13) {
        log_line("%s: unusable format or size", name);
        return nullptr;
    }
    const auto row_size = [&](uint32_t level) { return block != 0 ? (std::max(side >> level, 1u) + 3) / 4 * block : size_t{std::max(side >> level, 1u)} * 4; };
    const auto rows = [&](uint32_t level) { return block != 0 ? (std::max(side >> level, 1u) + 3) / 4 : std::max(side >> level, 1u); };

    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    const uint32_t skip = static_cast<int>(status.ullAvailVirtual >> 20) < g_cfg.min_free_mb && side > 1024 && levels > 2 ? 1 : 0;
    size_t at = HEADER;
    for (uint32_t i = 0; i < skip; ++i) {
        at += row_size(i) * rows(i);
    }

    IDirect3DTexture9 *texture = nullptr;
    if (FAILED(IDirect3DDevice9_CreateTexture(g_Direct3DDevice, side >> skip, side >> skip, levels - skip, 0, format, D3DPOOL_MANAGED, &texture, nullptr))) {
        log_line("%s could not be created", name);
        return nullptr;
    }
    for (uint32_t i = skip; i < levels; ++i) {
        const size_t size = row_size(i);
        D3DLOCKED_RECT rect{};
        if (at + size * rows(i) > file.size() || FAILED(IDirect3DTexture9_LockRect(texture, i - skip, &rect, nullptr, 0))) {
            IDirect3DTexture9_Release(texture);
            return nullptr;
        }
        // Direct3D 9 does not know ATI1 and gives a wrong pitch for it, its rows follow each other without a gap
        const size_t pitch = code == MAKEFOURCC('A', 'T', 'I', '1') ? size : static_cast<size_t>(rect.Pitch);
        for (uint32_t y = 0; y < rows(i); ++y, at += size) {
            std::memcpy(static_cast<uint8_t *>(rect.pBits) + y * pitch, file.data() + at, size);
        }
        IDirect3DTexture9_UnlockRect(texture, i - skip);
    }
    IDirect3DTexture9_PreLoad(texture);
    log_line("%s, %u, %u MB address space left", name, static_cast<unsigned>(side >> skip), static_cast<unsigned>(status.ullAvailVirtual >> 20));
    return texture;
}

IDirect3DTexture9 *create_neutral(uint32_t color)
{
    IDirect3DTexture9 *texture = nullptr;
    D3DLOCKED_RECT rect{};
    if (FAILED(IDirect3DDevice9_CreateTexture(g_Direct3DDevice, 1, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr)) ||
        FAILED(IDirect3DTexture9_LockRect(texture, 0, &rect, nullptr, 0))) {
        return texture;
    }
    std::memcpy(rect.pBits, &color, 4);
    IDirect3DTexture9_UnlockRect(texture, 0);
    return texture;
}

// Most suits have nothing of their own, then the pictures stay when the suit changes
std::string own_folder(const std::string &suit)
{
    static std::string s_suit, s_own;
    if (s_suit != suit) {
        s_suit = suit;
        const auto own = suit + "damage\\";
        s_own.clear();
        for (const char *name : {"hole1.dds", "hole3.dds", "parts_hole1.dds", "points.bin", "damage.ini", "area.dds", "armor_a.dds", "armor_b.dds", "armor_a_parts.dds"}) {
            if (is_there(own + name)) {
                s_own = own;
                break;
            }
        }
    }
    return s_own;
}

// false = the thread is still reading
bool throw_away()
{
    auto &s = g_set;
    if (s.thread != nullptr) {
        if (WaitForSingleObject(s.thread, 0) != WAIT_OBJECT_0) {
            return false;
        }
        CloseHandle(s.thread);
    }
    for (auto *&p : s.pictures) {
        if (p != nullptr) {
            IDirect3DTexture9_Release(p);
        }
    }
    s = set_t{};
    return true;
}

void log_space(const char *what)
{
    if (g_cfg.log) {
        MEMORYSTATUSEX status{};
        status.dwLength = sizeof(status);
        GlobalMemoryStatusEx(&status);
        log_line("%s, %u MB address space left", what, static_cast<unsigned>(status.ullAvailVirtual >> 20));
    }
}

void load(const wearer_t &w)
{
    auto &s = g_set;
    const auto own = own_folder(w.folder);
    if (s.kind != w.kind || s.name != w.set || s.own != own) {
        if (!throw_away()) {
            return;
        }
        static uint32_t s_number = 0;
        s.number = ++s_number;
        s.own = own;
        s.kind = w.kind;
        s.name = w.set;
        s.folder = set_folder(w.set);
        s.thread = CreateThread(nullptr, 0, read_thread, nullptr, 0, nullptr);
        s.failed = s.thread == nullptr;
        return;
    }
    if (s.failed || s.done || WaitForSingleObject(s.thread, 0) != WAIT_OBJECT_0) {
        return;
    }
    const int at = s.next;
    const int which = at % PICTURE_COUNT;
    if (!s.files[at].empty()) {
        s.pictures[at] = create(s.files[at], FILES[which]);
        s.files[at] = {};
    }
    // Armour has only the hole of the head, area.dds is not always there. Cloth and symbiote need everything
    if (s.pictures[at] == nullptr && at < picture_count(s.kind)) {
        const bool may_be_missing = which >= CLOTH_PICTURES || s.kind == ARMOR;
        s.pictures[at] = may_be_missing ? create_neutral(NEUTRAL[which]) : nullptr;
        if (s.pictures[at] == nullptr) {
            log_line("%s: %s is missing, the costume stays whole", s.name.c_str(), FILES[which]);
            s.failed = true;
            return;
        }
    }
    // The next one that is there, one in every picture of the game
    do {
        ++s.next;
    } while (s.next < ALL_PICTURES && s.next >= picture_count(s.kind) && s.files[s.next].empty());
    if (s.next == ALL_PICTURES) {
        s.done = true;
        log_space("all pictures there");
        log_line("%s ready%s, %u places for scraps", (s.own.empty() ? s.folder : s.own).c_str(), has_clothes() ? " with clothes" : "", static_cast<unsigned>(s.places.size()));
    }
}

// ---------------------------------------------------------------------------------------------
// How torn the costume is

struct {
    uint32_t hero = 0;
    uint32_t key = 0;
    int target = 0;
    float body = 0;  // 0..3
    float head = 0;
    bool scene = false;
    bool photo = false;
    int fixed = -2;
    float health = -1;
    int64_t time = 0;
    float scrap_time = 0;
    int scrap_level = 0;
    bool closing = false;
    bool jumped = false;
    float seconds = 0;
    float since_hit = 1000;
    wearer_t wearer;
    openings_t openings;
    bool changeable = false;
} g_now;

int g_photo_level = -1;

float *health_values(uint32_t entity)
{
    using get_t = uint32_t(__fastcall *)(uint32_t);
    if (entity == 0) {
        return nullptr;
    }
    const auto table = mem<uint32_t>(entity);
    if ((reinterpret_cast<get_t>(mem<uint32_t>(table + 0x114))(entity) & 0xFF) == 0) {
        return nullptr;
    }
    const auto damage = reinterpret_cast<get_t>(mem<uint32_t>(table + 0x118))(entity);
    return damage != 0 ? &mem<float>(damage + 0x1FC) : nullptr;  // now, lowest, highest
}

float health_of(uint32_t entity)
{
    const auto *f = health_values(entity);
    return f != nullptr && f[2] - f[1] > 0.001f ? std::clamp((f[0] - f[1]) / (f[2] - f[1]), 0.0f, 1.0f) : -1;
}

void set_health(uint32_t entity, float value)
{
    if (auto *f = health_values(entity); f != nullptr) {
        f[0] = f[1] + (f[2] - f[1]) * std::clamp(value, 0.01f, 1.0f);
    }
}

void test_helpers(uint32_t hero)
{
    static bool s_down = false;
    const bool down = g_cfg.test_key != 0 && (GetAsyncKeyState(g_cfg.test_key) & 0x8000) != 0;
    if (down && !s_down) {
        static int s_step = 0;
        constexpr float STEPS[] = {0.70f, 0.45f, 0.20f, 1.0f, 0.20f, 1.0f};
        set_health(hero, STEPS[s_step]);
        log_line("test key: health %.2f", static_cast<double>(STEPS[s_step]));
        s_step = (s_step + 1) % static_cast<int>(std::size(STEPS));
    }
    s_down = down;

    // Plays all levels by itself: down in three hits, up again, then down in one hit
    static DWORD s_start = 0;
    static int s_done = 0;
    if (g_cfg.test_health >= 0) {
        static uint32_t s_hero = 0;
        if (s_hero != 0 && s_hero != hero) {  // another figure or a new fight: the plan is over, or begins again before its first hit
            s_done = s_done > 0 ? 99 : 0;
            s_start = 0;
        }
        s_hero = hero;
        s_start = s_start != 0 ? s_start : GetTickCount();
        const float start = std::max(g_cfg.test_health, 1.0f);  // seconds until the first hit
        constexpr struct {
            float after, health;
        } PLAN[] = {{0, 0.70f}, {4, 0.45f}, {8, 0.20f}, {12, 1}, {20, 0.20f}, {24, 0.45f}};
        const float t = static_cast<float>(GetTickCount() - s_start) / 1000 - start;
        while (s_done < static_cast<int>(std::size(PLAN)) && t >= PLAN[s_done].after) {
            set_health(hero, PLAN[s_done].health);
            log_line("test: health %.2f", static_cast<double>(PLAN[s_done].health));
            ++s_done;
        }
    }
}

// A level opens below 75, 50 and 25 % (early: 90, 75 and 50 %) and closes only 5 % above that
int level_for(float health, int before)
{
    int level = 0;
    for (int i = 1; i <= 3; ++i) {
        level += health < limit(i) + (before >= i ? 0.05f : 0.0f);
    }
    return level;
}

// Share of the time -> how far an opening is: a cut runs along it first, then the cloth springs apart
float spring(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.4f ? t * 0.9f : 0.36f + 0.64f * (1 - std::pow(1 - (t - 0.4f) / 0.6f, 2.2f));
}

void move(float &value, float target, float step)
{
    value = value < target ? std::min(value + step, target) : std::max(value - step, target);
}

void fill(openings_t &o, bool closing)
{
    // Only cloth springs apart, a living suit draws back
    const auto way = [](float t) {
        const float s = std::clamp(t, 0.0f, 1.0f);
        return g_now.wearer.kind == SYMBIOTE ? s * s * (3 - 2 * s) : spring(t);
    };
    for (int i = 0; i < 3; ++i) {
        o.body[i] = way(g_now.body - static_cast<float>(i));
        o.head[i] = way(g_now.head - static_cast<float>(i));
    }
    // The plates of a helmet lie in the last part of the way, with the spring they would shut in two pictures
    if (g_now.wearer.kind == ARMOR || g_now.wearer.kind == MIXED) {
        const float t = std::clamp(g_now.head - 2, 0.0f, 1.0f);
        o.head[2] = t < 0.15f ? t * 2.4f : 0.36f + (t - 0.15f) * 0.753f;
    }
    o.closing = closing ? 1.0f : 0.0f;
}

}  // namespace

kind_t kind_of(const char *name)
{
    for (int i = 1; i < KIND_COUNT; ++i) {
        if (_stricmp(name, NAMES[i]) == 0) {
            return static_cast<kind_t>(i);
        }
    }
    return NONE;
}

void log_metal(int level, int sparks)
{
    log_line("splinters of level %d, %d places for sparks", level, sparks);
}

bool openings_t::any() const
{
    return this->body[0] > 0 || this->head[0] > 0;
}

bool enabled()
{
    if (!g_cfg.read) {
        read_settings();
    }
    return g_cfg.level != 0 || g_photo_level > 0;
}

std::string set_folder(const std::string &set)
{
    static const std::string s_root = mod_loader::find_file("suits\\_base") + "\\damage_";
    return s_root + set + "\\";
}

const char *default_set(kind_t kind, bool venom, bool carnage)
{
    return kind == SYMBIOTE ? (venom ? "venom" : carnage ? "carnage" : "symbiote_black") : NAMES[kind];
}

std::string find_file(const wearer_t &w, const char *name)
{
    if (w.kind == NONE) {
        return {};
    }
    for (const auto &path : {w.folder.empty() ? std::string{} : w.folder + "damage\\" + name, set_folder(w.set) + name,
                             w.kind == MIXED || w.kind == ARMOR ? set_folder("cloth") + name : std::string{}}) {
        if (!path.empty() && is_there(path)) {
            return path;
        }
    }
    return {};
}

const wearer_t &wearer()
{
    return g_now.wearer;
}

const rules_t &rules()
{
    static const rules_t s_none;
    return g_set.done ? g_set.rules : s_none;
}

bool face_open()
{
    const int from = rules().face_from;
    return from <= 3 && g_now.openings.head[from - 1] > 0;
}

float seconds()
{
    return g_now.seconds;
}

float since_hit()
{
    return g_now.since_hit;
}

bool is_closing()
{
    return g_now.closing;
}

bool has_jumped()
{
    return g_now.jumped;
}

bool ready(kind_t kind)
{
    return kind != NONE && g_set.kind == kind && g_set.done && !g_set.failed;
}

bool follow(const wearer_t &w)
{
    auto &n = g_now;
    const auto hero = w.hero;
    const auto kind = w.kind;
    n.wearer = w;
    if (!g_cfg.read) {
        read_settings();
    }
    n.changeable = kind != NONE;
    const bool photo = photo_is_active();
    if (kind == NONE || (g_cfg.level == 0 && !photo)) {
        n.hero = 0;
        n.body = n.head = 0;
        n.openings = {};
        n.scrap_time = 0;
        // Another hero or a costume that stays whole: the pictures go after a moment, so that a change between two suits
        // does not load them twice
        if (g_set.kind != NONE) {
            static DWORD s_last = 0, s_since = 0;
            const auto now = GetTickCount();
            s_since = now - s_last > 500 ? now : s_since;
            s_last = now;
            if (now - s_since > 3000 && throw_away()) {
                log_space("pictures released");
            }
        }
        return false;
    }
    load(w);
    test_helpers(hero);

    LARGE_INTEGER count, frequency;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&frequency);
    const float passed = static_cast<float>(static_cast<double>(count.QuadPart - n.time) / static_cast<double>(frequency.QuadPart));
    n.time = count.QuadPart;

    // What is to be seen
    const float health = health_of(hero);
    int fixed = photo && g_photo_level >= 0 ? g_photo_level : g_cfg.level;
    const bool scene = w.scene || wardrobe_is_open();
    if (fixed == AUTO && scene) {
        fixed = 0;  // damage of the last fight does not fit into a scene
    }
    // Back on his feet after a defeat, or everything was loaded anew
    const bool reborn = n.health >= 0 && n.health < 0.005f && health > 0.5f;
    const bool jump = n.hero != hero || n.key != w.key || n.scene != scene || n.photo != photo || n.fixed != fixed || photo || reborn || passed > 1.0f;
    n.since_hit = health >= 0 && health < n.health - 0.005f && !jump ? 0 : std::min(n.since_hit + passed, 1000.0f);
    n.seconds = std::fmod(n.seconds + std::min(passed, 0.1f), 1000.0f);
    if (health >= 0) {
        n.health = health;
    }
    const int before = n.target;
    if (fixed != AUTO) {
        n.target = fixed;
    } else if (n.health >= 0) {
        n.target = level_for(n.health, jump && !photo ? 0 : n.target);
    }
    battle_symbiote::advice_t advice;
    if (fixed == AUTO && kind == SYMBIOTE) {
        advice = battle_symbiote::advise(w, n.health, passed, jump);
        n.target = advice.level;
    }
    n.hero = hero;
    n.key = w.key;
    n.scene = scene;
    n.photo = photo;
    n.fixed = fixed;

    const auto target = static_cast<float>(n.target);
    // Other people must not see who he is
    const auto &r = rules();
    const float open = advice.open > 0 ? advice.open : r.open, open_head = advice.open > 0 ? advice.open : r.open_head;
    const float close = advice.close > 0 ? advice.close : r.close;
    const float head_target = w.scene || !w.face ? std::min(target, static_cast<float>(r.face_from - 1)) : target;
    bool closing = false;
    if (jump) {
        if (n.target != before || static_cast<int>(n.body + 0.5f) != n.target) {
            log_line("level %d -> %d at once, health %.2f", before, n.target, static_cast<double>(n.health));
        }
        n.body = target;
        n.head = head_target;
        n.scrap_time = 0;
    } else {
        const float dt = std::min(passed, 0.05f);
        const auto gap = [](float a, float b) { return std::max(std::fabs(a - b), 1.0f) - 1; };
        if (n.target > before) {
            log_line("level %d -> %d at %.2f", before, n.target, static_cast<double>(n.health));
            n.scrap_time = 0.0001f;
            n.scrap_level = n.target;
        }
        if (n.body < target) {
            move(n.body, target, dt / open * (1 + 0.7f * gap(n.body, target)));
        } else if (n.body > target) {
            move(n.body, target, dt / close * (1 + 0.5f * gap(n.body, target)));
            closing = true;
        }
        // The face starts a little later, and is closed last
        if (n.head < head_target) {
            if (n.body > std::min(n.head + 0.3f, target - 0.001f)) {
                move(n.head, head_target, dt / open_head * (1 + 0.8f * gap(n.head, head_target)));
            }
        } else if (n.head > head_target && n.body <= target + 0.25f) {
            move(n.head, head_target, dt / close * (1 + 0.9f * gap(n.head, head_target)));
            closing = true;
        }
        if (n.scrap_time > 0) {
            n.scrap_time += dt;
            n.scrap_time = n.scrap_time > 1.4f || !g_cfg.scraps || r.scraps == 0 ? 0 : n.scrap_time;
        }
    }
    n.closing = closing;
    n.jumped = jump;
    fill(n.openings, closing);
    if (kind == MIXED || kind == ARMOR) {
        battle_armor::follow(jump || scene || !ready(kind), std::min(passed, 0.1f));
    } else {
        battle_armor::rest();
    }
    return ready(kind) && (n.openings.any() || advice.whips);
}

const openings_t &openings()
{
    return g_now.openings;
}

float limit(int level)
{
    constexpr float EARLY[]{0.90f, 0.75f, 0.50f};
    return g_cfg.early ? EARLY[level - 1] : 1 - 0.25f * static_cast<float>(level);
}

float level(bool head)
{
    return head ? g_now.head : g_now.body;
}

float scraps(int &level)
{
    level = g_now.scrap_level;
    return g_now.scrap_time;
}

const place_t *places(int &count)
{
    count = g_set.done ? static_cast<int>(g_set.places.size()) : 0;
    return g_set.places.data();
}

// ---------------------------------------------------------------------------------------------

namespace {
std::vector<section_t> g_sections;
uint32_t g_sections_of = 0;
}  // namespace

void begin_sections(uint32_t picture)
{
    if (g_sections_of != picture) {
        g_sections_of = picture;
        g_sections.clear();
    }
}

void add_section(const section_t &section)
{
    if (section_of(section.vertices) == nullptr) {
        g_sections.push_back(section);
    }
}

const section_t *section_of(const IDirect3DVertexBuffer9 *vertices)
{
    for (const auto &s : g_sections) {
        if (s.vertices == vertices) {
            return mem<uint32_t>(0x00972904) - g_sections_of <= 2 ? &s : nullptr;
        }
    }
    return nullptr;
}

IDirect3DTexture9 *picture(picture_t which, bool clothes)
{
    return g_set.pictures[which + (clothes ? PICTURE_COUNT : 0)];
}

bool has_clothes()
{
    return std::all_of(g_set.pictures + PICTURE_COUNT, g_set.pictures + PICTURE_COUNT + CLOTH_PICTURES, [](const auto *p) { return p != nullptr; });
}

bool has_armor_parts()
{
    return std::all_of(g_set.pictures + PICTURE_COUNT + ARMOR_A, g_set.pictures + PICTURE_COUNT + AREA, [](const auto *p) { return p != nullptr; });
}

uint32_t version()
{
    return g_set.done ? g_set.number : 0;
}

int photo_level()
{
    return g_photo_level;
}

void set_photo_level(int level)
{
    g_photo_level = std::clamp(level, -1, 3);
}

bool can_change()
{
    return g_now.changeable;
}

}  // namespace battle_damage

void reload::battle_damage()
{
    ::battle_damage::g_cfg.level = ::battle_damage::read_level();
}
