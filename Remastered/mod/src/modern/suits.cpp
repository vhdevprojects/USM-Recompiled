// Suits: other textures for the figure of the player only.
//
// Large parts of the original figures have no usable texture coordinates, and their textures are shared with bosses
// and scenes. So nothing of the game is changed: while the player's figure is put into the list of the picture
// (nglListAddMesh), its mesh shows for the length of this one call to our own copies of the sections and materials.
// Their buffers hold the original vertices with new texture coordinates (mods\suits\_base\*.atlas). Everything that
// points into the memory of the game is copied again for every picture, so nothing can become stale when a figure or a
// district is unloaded.
//
// Tokens: the saved counters of the scripts are compared with what has been paid for already. A savegame that is seen
// for the first time therefore gets its starting balance by itself, and loading an old savegame pays nothing twice.
#include "suits.h"
#include "webshooters.h"

#include "motion.h"

#include "modapi/mod_loader.h"

#include "battle_armor.h"
#include "battle_damage.h"
#include "battle_symbiote.h"
#include "look_menu.h"
#include "render_choice_api.h"

#include "arena.h"
#include "controller_ini.h"

#include "../fixedstring.h"
#include "../ngl.h"
#include "../string_hash.h"
#include "utility.h"
#include "carnage.h"
#include "face_expression.h"
#include "heroes.h"
#include "language.h"
#include "rewards.h"
#include "wardrobe.h"
#include "settings_reload.h"
#include "../modapi/mod_events.h"
#include "../modapi/playthrough_records.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <set>

namespace suits {
namespace {

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

struct {
    bool enabled = false;
    bool unlock_all = false;
    bool original_unlocks = false;
    bool tentacles = true;
    bool log = false;
    bool scenes = true;
    bool parts = true;
    bool masks = true;
    bool arms = true;
    float rate = 1;
    int min_free_mb = 500;
    std::string test_suit;
    std::string test_buy;
    int test_tokens = -1;
    int test_key = 0;
} g_cfg;

bool g_installed = false;
std::string g_root;  // mods\suits with a backslash at the end
std::vector<suit_t> g_suits;

constexpr const char *FIGURE_NAMES[FIGURE_COUNT] = {"spider", "venom", "carnage"};

// Opening and closing a file can take half a second, so a thread of its own writes (as in crimes.cpp).
std::string progress_path()
{
    return modern_ini::exe_dir() + "usm_suits.ini";
}

struct {
    SRWLOCK lock{};
    HANDLE wake = nullptr;
    std::string log;       // not written yet
    std::string progress;  // whole file, empty = nothing new
} g_writer;

DWORD WINAPI write_thread(void *)
{
    while (WaitForSingleObject(g_writer.wake, INFINITE) == WAIT_OBJECT_0) {
        AcquireSRWLockExclusive(&g_writer.lock);
        std::string log;
        std::string progress;
        log.swap(g_writer.log);
        progress.swap(g_writer.progress);
        ReleaseSRWLockExclusive(&g_writer.lock);

        if (!log.empty()) {
            if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
                std::fwrite(log.data(), 1, log.size(), file);
                std::fclose(file);
            }
        }
        if (!progress.empty()) {
            // Complete new file first, so that a crash never leaves half of it
            const auto fresh = progress_path() + ".new";
            if (FILE *file = std::fopen(fresh.c_str(), "w")) {
                const bool complete = std::fwrite(progress.data(), 1, progress.size(), file) == progress.size();
                if (std::fclose(file) == 0 && complete) {
                    MoveFileExA(fresh.c_str(), progress_path().c_str(), MOVEFILE_REPLACE_EXISTING);
                }
            }
        }
    }
    return 0;
}

// Only called by the game's own thread
void write_later(const std::string &log, const std::string &progress)
{
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.log += log;
    if (!progress.empty()) {
        g_writer.progress = progress;
    }
    ReleaseSRWLockExclusive(&g_writer.lock);
    if (g_writer.wake == nullptr) {
        g_writer.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (const HANDLE thread = CreateThread(nullptr, 0, write_thread, nullptr, 0, nullptr); thread != nullptr) {
            CloseHandle(thread);
        }
    }
    SetEvent(g_writer.wake);
}

void log_line(const char *format, ...)
{
    if (!g_cfg.log) {
        return;
    }
    char line[600];
    const int start = std::snprintf(line, sizeof(line), "%10lu [Suits] ", GetTickCount());
    va_list args;
    va_start(args, format);
    std::vsnprintf(line + start, sizeof(line) - static_cast<size_t>(start), format, args);
    va_end(args);
    write_later(std::string{line} + "\n", {});
}

std::vector<uint8_t> read_file(const std::string &path)
{
    std::vector<uint8_t> data;
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return data;
    }
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    if (size > 0 && size < 64 * 1024 * 1024) {
        data.resize(static_cast<size_t>(size));
        if (std::fread(data.data(), 1, data.size(), file) != data.size()) {
            data.clear();
        }
    }
    std::fclose(file);
    return data;
}

// ---------------------------------------------------------------------------------------------
// List of the suits

constexpr int COSTUME_COUNT = 6;
constexpr int SPIDER_SYMBOL = COSTUME_COUNT;  // is_spider_symbol()
constexpr const char *VENOM_PACK = "venom";
constexpr const char *VENOM_SPIDER_PACK = "venom_spider";

bool valid_id(const std::string &id)
{
    return !id.empty() && id.size() <= 24 && std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

std::string ini_value(const std::string &path, const char *key)
{
    char buffer[256]{};
    GetPrivateProfileStringA("Suit", key, "", buffer, sizeof(buffer), path.c_str());
    std::string text{buffer};
    if (const auto comment = text.find(';'); comment != std::string::npos) {
        text.erase(comment);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
        text.pop_back();
    }
    return text;
}

// Colour of the hem at the neck. Made from the cloth of each suit by work\wardrobe2\tools\collars.js
uint32_t collar_of(const std::string &id, const std::string &own)
{
    char buffer[32]{};
    if (own.empty()) {
        GetPrivateProfileStringA("Collars", id.c_str(), "", buffer, sizeof(buffer), (g_root + "_base\\collars.ini").c_str());
    }
    unsigned color = 0;
    return std::sscanf(own.empty() ? buffer : own.c_str(), "%6x", &color) == 1 ? color : 0;
}

bool exists(const std::string &path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void find_suits_in(const std::string &root)
{
    for (int f = 0; f < FIGURE_COUNT; ++f) {
        const auto base = root + FIGURE_NAMES[f] + "\\";
        if (!exists(g_root + "_base\\" + FIGURE_NAMES[f] + ".atlas")) {
            continue;
        }

        WIN32_FIND_DATAA entry{};
        const HANDLE search = FindFirstFileA((base + "*").c_str(), &entry);
        if (search == INVALID_HANDLE_VALUE) {
            continue;
        }
        do {
            suit_t suit;
            suit.figure = static_cast<figure_t>(f);
            suit.id = entry.cFileName;
            std::transform(suit.id.begin(), suit.id.end(), suit.id.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
            suit.folder = base + entry.cFileName + "\\";
            const auto ini = suit.folder + "suit.ini";
            if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || !valid_id(suit.id) || !exists(ini)) {
                continue;
            }
            if (std::any_of(g_suits.begin(), g_suits.end(), [&suit](const suit_t &s) { return s.figure == suit.figure && s.id == suit.id; })) {
                continue;
            }
            if (const auto number = ini_value(ini, "Costume"); !number.empty()) {
                suit.costume = std::atoi(number.c_str());
            }
            if (suit.costume >= 0 ? f != SPIDER || suit.costume >= COSTUME_COUNT : !exists(suit.folder + "body.dds")) {
                continue;
            }
            suit.adds = suit.costume >= 0 && exists(suit.folder + "parts.mesh");
            suit.mask = f == SPIDER && ini_value(ini, "Mask") != "0" &&
                        exists((suit.costume >= 0 ? suit.folder : g_root + "_base\\") + "unmasked.mesh");
            suit.arms = f == SPIDER && suit.costume < 0 && ini_value(ini, "Arms") == "1" && exists(suit.folder + "parts.mesh");

            if (suit.mask) {
                suit.collar = collar_of(suit.id, ini_value(ini, "Collar"));
            }

            suit.damage = battle_damage::kind_of(ini_value(ini, "Damage").c_str());
            suit.damage_set = ini_value(ini, "DamageSet");
            suit.damage_line = std::sscanf(ini_value(ini, "DamageLine").c_str(), "%6x", &suit.damage_line) == 1 ? 0xFF000000u | suit.damage_line : 0;
            suit.damage_face = ini_value(ini, "DamageFace") != "0";

            suit.flame = suit_flame::parse(ini_value(ini, "Flame").c_str());
            suit_flame::parse_head(suit.flame, ini_value(ini, "FlameHead").c_str());
            suit.name = ini_value(ini, "Name");
            if (suit.name.empty()) {
                suit.name = suit.id;
            }
            suit.origin = ini_value(ini, "Origin");
            suit.price = std::clamp(std::atoi(ini_value(ini, "Price").c_str()), 0, 999);
            suit.need = ini_value(ini, "Need");
            suit.webs = ini_value(ini, "Webs");
            suit.web_shape = ini_value(ini, "WebShape");
            suit.order = std::atoi(ini_value(ini, "Order").c_str());
            float tint[3];
            if (std::sscanf(ini_value(ini, "Tint").c_str(), "%f %f %f", &tint[0], &tint[1], &tint[2]) == 3) {
                for (int i = 0; i < 3; ++i) {
                    suit.tint[i] = std::clamp(tint[i], 0.0f, 2.0f);
                }
            }
            const auto shade = ini_value(ini, "Shade");
            suit.shade = shade == "ink" ? 'i' : (shade == "soft" ? 's' : (shade == "mask" ? 'm' : '\0'));
            suit.outline = ini_value(ini, "Outline") != "0";
            suit.tongue = ini_value(ini, "Tongue") != "0";
            const auto color = ini_value(ini, "Tentacles");
            unsigned first = 0;
            unsigned second = 0;
            const int count = std::sscanf(color.c_str(), "%6x %6x", &first, &second);
            suit.tentacles[0] = count >= 1 ? 0xFF000000u | first : 0;
            suit.tentacles[1] = count >= 2 ? 0xFF000000u | second : suit.tentacles[0];
            g_suits.push_back(suit);
        } while (FindNextFileA(search, &entry));
        FindClose(search);
    }
}

void find_suits()
{
    for (const auto &root : mod_loader::folders("suits")) {
        find_suits_in(root);
    }

    if (exists(g_root + "_base\\venom.atlas") && exists(g_root + "_base\\venom_spider.atlas") && exists(g_root + "_base\\icon_venom_spider.dds")) {
        suit_t suit;
        suit.figure = VENOM;
        suit.id = "spider_symbol";
        suit.folder = g_root + "_base\\";
        suit.name = "Spider Symbol";
        suit.origin = "Ultimate Spider-Man (2005)";
        suit.costume = SPIDER_SYMBOL;
        suit.order = -1000;  // next to the original
        g_suits.push_back(suit);
    }

    std::stable_sort(g_suits.begin(), g_suits.end(), [](const suit_t &a, const suit_t &b) {
        return a.figure != b.figure ? a.figure < b.figure : (a.order != b.order ? a.order < b.order : a.id < b.id);
    });
}

// "venom/slagheart" or only "slagheart"
const suit_t *find_key(const std::string &text)
{
    for (const auto &suit : g_suits) {
        if (!text.empty() && (suit.key() == text || suit.id == text)) {
            return &suit;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------
// Progress per savegame slot

struct record_t {
    uint32_t playthrough = 0;  // see playthrough_records.h
    int cents = 0;  // hundredths of a token
    std::set<std::string> unlocked;
    std::string equipped[FIGURE_COUNT];  // Venom: empty = nothing chosen yet, "-" = original without the symbol
    std::string arena[FIGURE_COUNT];    // empty = as equipped, "-" = original
    std::set<std::string> unmasked;     // costumes worn without the mask, "spider/-" = the original look
    std::set<std::string> armless;      // costumes worn without their extra arms
    std::map<std::string, int> feats;   // see rewards.cpp
    std::map<std::string, float> paid;  // counter -> highest value that has been paid for
    bool refunded = false;              // tokens for the costumes earned in the original way, see refund_costumes
};

constexpr int UNSAVED = -1;
std::map<int, record_t> g_records;  // slot -> progress; UNSAVED is only kept in memory
int g_slot = UNSAVED;
int g_shown_slot = UNSAVED;  // look_at_slot()
bool g_test_wallet = false;  // [Suits] TestTokens: nothing is written

record_t &record()
{
    return g_records[g_shown_slot != UNSAVED ? g_shown_slot : g_slot];
}

void load_progress()
{
    const auto data = read_file(progress_path());
    const std::string text{data.begin(), data.end()};
    record_t *into = nullptr;
    for (size_t at = 0; at < text.size();) {
        auto end = text.find('\n', at);
        end = end == std::string::npos ? text.size() : end;
        auto line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        if (line.rfind("[Slot", 0) == 0) {
            const int slot = std::atoi(line.c_str() + 5);
            into = playthrough_records::is_key(slot) ? &g_records[slot] : nullptr;
            continue;
        }
        const auto equal = line.find('=');
        if (into == nullptr || equal == std::string::npos || line[0] == ';') {
            continue;
        }
        const auto key = line.substr(0, equal);
        const auto value = line.substr(equal + 1);
        if (key == "Playthrough") {
            into->playthrough = static_cast<uint32_t>(std::strtoul(value.c_str(), nullptr, 10));
        } else if (key == "Tokens") {
            into->cents = std::clamp(static_cast<int>(std::lround(std::atof(value.c_str()) * 100)), 0, 99999900);
        } else if (key == "CostumesRefunded") {
            into->refunded = value == "1";
        } else if (key == "Unlocked") {
            into->unlocked.insert(value);
        } else if (key == "Unmasked") {
            into->unmasked.insert(value);
        } else if (key == "Armless") {
            into->armless.insert(value);
        } else if (key.rfind("Feat.", 0) == 0) {
            into->feats[key.substr(5)] = std::atoi(value.c_str());
        } else if (key.rfind("Paid.", 0) == 0) {
            into->paid[key.substr(5)] = static_cast<float>(std::atof(value.c_str()));
        } else {
            for (int f = 0; f < FIGURE_COUNT; ++f) {
                if (key == std::string{"Suit."} + FIGURE_NAMES[f]) {
                    into->equipped[f] = value;
                } else if (key == std::string{"Arena."} + FIGURE_NAMES[f]) {
                    into->arena[f] = value;
                }
            }
        }
    }
}

void save_progress()
{
    if ((g_slot == UNSAVED && g_shown_slot == UNSAVED) || g_test_wallet) {
        return;
    }
    char line[160];
    std::string text = "; Tokens and costumes of each savegame slot (usm_modern.ini, [Suits]). Deleting this file only resets these.\n"
                       "; Slot1000 and higher: an older playthrough, it comes back with its savegame.\n";
    for (const auto &[slot, r] : g_records) {
        if (slot == UNSAVED) {
            continue;
        }
        std::snprintf(line, sizeof(line), "[Slot%d]\nPlaythrough=%u\nTokens=%d.%02d\n", slot, static_cast<unsigned>(r.playthrough), r.cents / 100, r.cents % 100);
        text += line;
        for (int f = 0; f < FIGURE_COUNT; ++f) {
            text += std::string{"Suit."} + FIGURE_NAMES[f] + "=" + r.equipped[f] + "\n";
            text += std::string{"Arena."} + FIGURE_NAMES[f] + "=" + r.arena[f] + "\n";
        }
        text += r.refunded ? "CostumesRefunded=1\n" : "";
        for (const auto &key : r.unlocked) {
            text += "Unlocked=" + key + "\n";
        }
        for (const auto &key : r.unmasked) {
            text += "Unmasked=" + key + "\n";
        }
        for (const auto &key : r.armless) {
            text += "Armless=" + key + "\n";
        }
        for (const auto &[key, value] : r.feats) {
            text += "Feat." + key + "=" + std::to_string(value) + "\n";
        }
        for (const auto &[key, value] : r.paid) {
            std::snprintf(line, sizeof(line), "Paid.%s=%.2f\n", key.c_str(), static_cast<double>(value));
            text += line;
        }
    }
    write_later({}, text);
}

// ---------------------------------------------------------------------------------------------
// Tokens

// Saved counters of the scripts (floats). "back" is the rate for what was done before the first contact.
struct source_t {
    const char *key;
    int offset;
    int count;  // so many numbers in a row are added up
    float now;
    float back;
    float back_limit;
};

// 85 suits cost about 2400. A crime brings 4 to 13 with its extras (crime_won). Everything that exists only once brings
// about 1500 with the awards and the complete collections (COLLECTIONS).
constexpr source_t SOURCES[] = {
    {"story", 0x28, 1, 6, 2, 999},          // number of the chapter, see story_step
    {"finished", 0x3C, 1, 30, 15, 15},
    {"races_easy", 0x770, 1, 2, 0.5f, 999},
    {"races_medium", 0x774, 1, 3, 1, 999},
    {"races_hard", 0x778, 1, 4, 1, 999},
    {"races_insane", 0x77C, 1, 5, 1.5f, 999},
    {"venom_races_easy", 0x780, 1, 2, 0.5f, 999},
    {"venom_races_medium", 0x784, 1, 3, 1, 999},
    {"venom_races_hard", 0x788, 1, 4, 1, 999},
    {"venom_races_insane", 0x78C, 1, 5, 1.5f, 999},
    {"tours", 0x156C, 1, 5, 0.5f, 999},
    {"events", 0x7B8, 1, 5, 0.5f, 60},      // crimes and other events of the city
    {"gang_members", 0x79C, 4, 0.05f, 0.02f, 20},
    {"collected", 0x1068, 4, 2, 0.25f, 999},
    {"storm_races", 0x1050, 1, 8, 2, 999},
    {"torch_races", 0x1054, 5, 6, 2, 999},
};

// gv_num_current_story counts the chapters in the order they were written, not in the order they are played.
// Same table as in arena.cpp.
constexpr int STORY_STEPS[][2] = {{1, 0}, {2, 1}, {3, 4}, {4, 5}, {5, 7}, {6, 8}, {7, 10}, {8, 18}, {9, 19}, {10, 24}, {11, 11},
                                  {15, 14}, {16, 15}, {17, 21}, {18, 26}, {19, 27}, {20, 28}, {22, 30}, {23, 29}, {24, 32}, {25, 16},
                                  {27, 23}, {28, 25}, {30, 9}, {31, 13}, {32, 20}, {33, 22}, {34, 17}, {35, 2}, {36, 3}, {38, 12},
                                  {40, 6}, {41, 31}};

uint32_t world() { return mem<uint32_t>(0x0095C770); }

uint32_t hero()
{
    const auto w = world();
    return w != 0 && mem<int>(w + 0x238) > 0 ? mem<uint32_t>(w + 0x230) : 0;
}

uint32_t save_manager()
{
    const auto game = mem<uint32_t>(0x009682E0);
    return game != 0 ? mem<uint32_t>(game + 0xC0) : 0;
}

struct {
    int cents = 0;
    bool first = false;  // the starting balance of a savegame
    DWORD last = 0;
} g_reward;

void keep_costume();

void add_tokens(float amount, const char *why, bool first = false, bool quiet = false)
{
    const int cents = static_cast<int>(std::lround(amount * g_cfg.rate * 100));
    if (cents <= 0) {
        return;
    }
    auto &r = record();
    r.cents = std::min(r.cents + cents, 99999900);
    if (!arena::is_session() && !quiet) {  // its result page tells it
        g_reward.first = first || (g_reward.first && g_reward.cents > 0);
        g_reward.cents += cents;
        g_reward.last = GetTickCount();
    }
    log_line("+%.2f tokens (%s), %.2f now, slot %d", cents / 100.0, why, r.cents / 100.0, g_slot);
}

// Flags of the original costumes, a script variable of the savegame: 1 = earned in the original way. Never written here.
const float *original_flags()
{
    if (mem<uint32_t>(0x00965EEC) == 0 || mem<uint32_t>(0x00965EF0) == 0) {
        return nullptr;
    }
    constexpr char NAME[] = "gv_unlockable_costumes";
    const struct {
        int count;
        int length;
        const char *text;
        int block;
    } name{0, sizeof(NAME) - 1, NAME, 0};  // mString, only the text is read (as in daytime.cpp)
    return reinterpret_cast<const float *(__cdecl *)(const void *, void *, void *)>(0x005A09B0)(&name, nullptr, nullptr);
}

bool is_earned(const suit_t &suit)
{
    const auto *flags = suit.costume >= 0 && suit.costume < COSTUME_COUNT ? original_flags() : nullptr;
    return flags != nullptr && std::abs(flags[suit.costume] - 1.0f) < 0.001f;
}

// Everybody pays tokens for the costumes of the game now. Who has earned some already gets their price back, once.
bool refund_costumes()
{
    if (record().refunded || g_cfg.original_unlocks || original_flags() == nullptr) {
        return false;
    }
    record().refunded = true;
    for (const auto &suit : g_suits) {
        if (is_earned(suit) && !suit.adds) {
            add_tokens(static_cast<float>(suit.price) / std::max(g_cfg.rate, 0.0001f), (suit.id + ", earned before").c_str(), true);
        }
    }
    return true;
}

void check_counters()
{
    const auto holder = mem<uint32_t>(0x00965EEC);
    const auto block = holder != 0 ? mem<uint32_t>(holder + 4) : 0;
    if (block == 0) {
        return;
    }

    bool changed = refund_costumes();
    for (const auto &source : SOURCES) {
        float value = 0;
        for (int i = 0; i < source.count; ++i) {
            const float part = mem<float>(block + static_cast<uint32_t>(source.offset + i * 4));
            if (!(part >= 0 && part < 1000000)) {
                value = -1;
                break;
            }
            value += part;
        }
        if (source.offset == 0x28 && value >= 0) {
            const int number = static_cast<int>(std::lround(value));
            const auto *entry = std::find_if(std::begin(STORY_STEPS), std::end(STORY_STEPS), [&](const auto &e) { return e[0] == number; });
            value = entry != std::end(STORY_STEPS) ? static_cast<float>((*entry)[1]) : -1;
        } else if (source.offset == 0x3C) {
            value = value > 0.5f ? 1.0f : 0.0f;
        }
        if (value < 0) {
            continue;
        }

        auto &paid = record().paid;
        const auto it = paid.find(source.key);
        if (it == paid.end()) {
            paid[source.key] = value;
            add_tokens(std::min(value * source.back, source.back_limit), (std::string{source.key} + ", so far").c_str(), true);
            changed = true;
        } else if (value > it->second) {
            const float more = value - it->second;
            it->second = value;
            add_tokens(more * source.now, source.key);
            changed = true;
        }
    }
    // Complete collections. The city holds 15, 75 and 100 tokens of three kinds.
    constexpr struct {
        const char *key;
        int offset;
        float all;
        int tokens;
    } COLLECTIONS[] = {{"full_1", 0x1068, 15, 15}, {"full_2", 0x106C, 75, 30}, {"full_3", 0x1070, 100, 40}};
    for (const auto &c : COLLECTIONS) {
        if (mem<float>(block + static_cast<uint32_t>(c.offset)) > c.all - 0.5f && record().paid[c.key] < 0.5f) {
            record().paid[c.key] = 1;
            add_tokens(static_cast<float>(c.tokens), c.key);
            changed = true;
        }
    }
    if (changed) {
        save_progress();
    }
    rewards::check();
}

// ---------------------------------------------------------------------------------------------
// Geometry: original vertices with the texture coordinates of the atlas

struct atlas_section_t {
    uint32_t lod;
    uint32_t index;
    uint32_t old_vertices;
    uint32_t old_indices;
    uint32_t checksum;
    uint32_t vertices;
    uint32_t indices;
    const uint16_t *vertex_data;  // source vertex, u, v
    const uint16_t *index_data;
    bool part = false;  // eyes or mouth: other coordinates, but not the texture of the body
};

struct atlas_t {
    bool tried = false;
    std::vector<uint8_t> data;
    std::vector<atlas_section_t> sections;
};

// After the story the script plays "venom_spider" instead of "venom": Venom with the spider on his chest, a mesh of its own.
constexpr struct {
    const char *name;
    figure_t figure;
} ATLASES[] = {{"spider", SPIDER}, {"venom", VENOM}, {"carnage", CARNAGE}, {"venom_spider", VENOM}};
constexpr int ATLAS_COUNT = static_cast<int>(std::size(ATLASES));

atlas_t g_atlas[ATLAS_COUNT];

const atlas_t &read_atlas(atlas_t &atlas, const std::string &path, const char *name)
{
    if (atlas.tried) {
        return atlas;
    }
    atlas.tried = true;
    atlas.data = read_file(path);
    const auto &d = atlas.data;
    const auto u32 = [&](size_t at) {
        uint32_t value = 0;
        std::memcpy(&value, d.data() + at, 4);
        return value;
    };
    bool good = d.size() >= 16 && std::memcmp(d.data(), "USA1", 4) == 0 && u32(8) == d.size();
    size_t at = 16;
    for (uint32_t i = 0; good && i < u32(4); ++i) {
        good = at + 24 <= d.size();
        if (!good) {
            break;
        }
        atlas_section_t s{u32(at) & 0xFFFF, u32(at) >> 16, u32(at + 4), u32(at + 8), u32(at + 12), u32(at + 16), u32(at + 20), nullptr, nullptr};
        s.part = (s.lod & 0x100) != 0;
        s.lod &= 0xFF;
        at += 24;
        if (s.vertices == 0 && s.indices == 0) {
            continue;  // empty in the original as well (coarsest level of Spider-Man)
        }
        good = s.vertices > 0 && s.vertices < 65536 && s.indices > 0 && s.indices < 1000000 && s.indices % 3 == 0 &&
               at + s.vertices * size_t{6} + s.indices * size_t{2} <= d.size();
        if (!good) {
            break;
        }
        s.vertex_data = reinterpret_cast<const uint16_t *>(d.data() + at);
        at += s.vertices * size_t{6};
        s.index_data = reinterpret_cast<const uint16_t *>(d.data() + at);
        at += s.indices * size_t{2};
        for (uint32_t v = 0; good && v < s.vertices; ++v) {
            good = s.vertex_data[v * 3] < s.old_vertices;
        }
        for (uint32_t n = 0; good && n < s.indices; ++n) {
            good = s.index_data[n] < s.vertices;
        }
        atlas.sections.push_back(s);
    }
    if (!good) {
        atlas.sections.clear();
    }
    log_line("atlas %s: %u sections%s", name, static_cast<unsigned>(atlas.sections.size()), good ? "" : ", unusable");
    return atlas;
}

const atlas_t &atlas_of(int number)
{
    return read_atlas(g_atlas[number], g_root + "_base\\" + ATLASES[number].name + ".atlas", ATLASES[number].name);
}

constexpr int STRIDE = 64;  // position, normal, texture coordinates at 24, bones, weights
constexpr uint32_t MAX_LEVELS = 4;
constexpr uint32_t MAX_SECTIONS = 40;

struct own_section_t {
    IDirect3DVertexBuffer9 *vertices = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    uint32_t vertex_count = 0;
    uint32_t index_count = 0;
    bool part = false;
    // Refreshed for every picture
    nglMeshSection section{};
    alignas(16) uint8_t material[0x60]{};  // starts at 8, so that the colour lies on a multiple of 16
};

struct list_entry_t {
    int kind;
    nglMeshSection *section;
};

constexpr uint32_t MAX_PARTS = 8;
constexpr uint32_t MAX_STRANDS = 9;
constexpr uint32_t MAX_SHOOTERS = 2;
constexpr uint32_t MAX_FACE_PARTS = 24;  // unmasked.mesh

// For the battle damage, see tear(). The vertices are those of the atlas with the texture coordinates of the game, so
// the original look does not change by a single pixel.
struct torn_section_t {
    IDirect3DVertexBuffer9 *plain = nullptr;
    IDirect3DVertexBuffer9 *spots = nullptr;   // coordinates of the atlas, two floats
    IDirect3DVertexBuffer9 *scraps = nullptr;  // vertex of the figure and four floats more, see vs_scrap
    IDirect3DIndexBuffer9 *indices = nullptr;  // null = those of the atlas in own_section_t
    uint32_t vertex_count = 0;
    uint32_t index_count = 0;
    uint32_t scrap_count = 0;  // triangles
    bool lens = false;
    bool tooth = false;
};

struct level_t {
    std::vector<torn_section_t> torn;
    int torn_step = 0;  // 1 = tried, 2 = usable
    uint32_t torn_scraps = 0;  // battle_damage::version() they were made for
    std::vector<uint32_t> counts;  // vertices and indices of every original section, for recognising the mesh
    std::vector<const void *> buffers;
    std::vector<own_section_t> sections;
    std::array<own_section_t, MAX_PARTS> parts;  // clothes of the suit, see parts_t. The buffers belong to g_look
    std::array<own_section_t, MAX_STRANDS> strands;
    std::array<own_section_t, MAX_SHOOTERS> shooters;  // buffers of g_shooters
    std::array<own_section_t, MAX_FACE_PARTS> face;  // the head without the mask, buffers of g_face
    std::vector<list_entry_t> list;
    bool usable = false;
    bool face_tried = false;  // see animate_face
    bool has_face = false;
};

struct figure_mesh_t {
    const nglMesh *mesh = nullptr;
    int atlas = -1;                  // number in ATLASES
    figure_t figure = FIGURE_COUNT;  // FIGURE_COUNT = none of ours, remembered as well
    std::vector<level_t> levels;
    uint32_t used = 0;
};

std::vector<std::unique_ptr<figure_mesh_t>> g_meshes;
uint32_t g_picture = 0;

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

void release_level(level_t &level)
{
    for (auto &s : level.sections) {
        face_expression::remove_piece(s.vertices);
        release(s.vertices);
        release(s.indices);
    }
    for (auto &t : level.torn) {
        release(t.plain);
        release(t.spots);
        release(t.scraps);
        release(t.indices);
    }
    level.torn.clear();
    level.torn_step = 0;
}

nglMesh *level_mesh(const nglMesh *mesh, uint32_t level)
{
    const auto address = reinterpret_cast<uint32_t>(mesh);
    if (level == 0) {
        return const_cast<nglMesh *>(mesh);
    }
    return mem<nglMesh *>(mem<uint32_t>(address + 0x1C) + (level - 1) * 8);
}

uint32_t section_count(const nglMesh *mesh) { return mem<uint32_t>(reinterpret_cast<uint32_t>(mesh) + 8); }
list_entry_t *&section_list(nglMesh *mesh) { return mem<list_entry_t *>(reinterpret_cast<uint32_t>(mesh) + 0xC); }
uint32_t level_count(const nglMesh *mesh) { return 1 + std::min(mem<uint32_t>(reinterpret_cast<uint32_t>(mesh) + 0x18), MAX_LEVELS - 1); }

void describe(nglMesh *mesh, level_t &level)
{
    const auto count = std::min(section_count(mesh), MAX_SECTIONS + 1);
    for (uint32_t i = 0; i < count; ++i) {
        auto *s = section_list(mesh)[i].section;
        level.counts.push_back(static_cast<uint32_t>(s->NVertices));
        level.counts.push_back(static_cast<uint32_t>(s->NIndices));
        level.buffers.push_back(s->field_3C.getVertexBuffer());
    }
}

// Still the mesh this entry was made for? The address may belong to another one by now.
bool is_same(const figure_mesh_t &entry)
{
    for (uint32_t l = 0; l < entry.levels.size(); ++l) {
        auto *mesh = level_mesh(entry.mesh, l);
        const auto &level = entry.levels[l];
        if (mesh == nullptr || std::min(section_count(mesh), MAX_SECTIONS + 1) != level.buffers.size()) {
            return false;
        }
        for (size_t i = 0; i < level.buffers.size(); ++i) {
            auto *s = section_list(mesh)[i].section;
            if (static_cast<uint32_t>(s->NVertices) != level.counts[i * 2] || static_cast<uint32_t>(s->NIndices) != level.counts[i * 2 + 1] ||
                s->field_3C.getVertexBuffer() != level.buffers[i]) {
                return false;
            }
        }
    }
    return true;
}

bool checksum_fits(nglMeshSection *s, const atlas_section_t &a)
{
    if (static_cast<uint32_t>(s->NVertices) != a.old_vertices || static_cast<uint32_t>(s->NIndices) != a.old_indices || s->m_stride != STRIDE ||
        s->m_indexBuffer == nullptr || s->field_3C.getVertexBuffer() == nullptr || s->field_4C != 0 || s->StartIndex != 0) {
        return false;
    }
    void *data = nullptr;
    if (FAILED(IDirect3DIndexBuffer9_Lock(s->m_indexBuffer, 0, a.old_indices * 2, &data, D3DLOCK_READONLY)) || data == nullptr) {
        return false;
    }
    uint32_t sum = 0;
    for (uint32_t i = 0; i < a.old_indices; ++i) {
        sum = sum * 31 + static_cast<const uint16_t *>(data)[i];
    }
    IDirect3DIndexBuffer9_Unlock(s->m_indexBuffer);
    return sum == a.checksum;
}

bool build_section(nglMeshSection *s, const atlas_section_t &a, own_section_t &own)
{
    const UINT size = a.vertices * STRIDE;
    if (FAILED(IDirect3DDevice9_CreateVertexBuffer(g_Direct3DDevice, size, 0, 0, D3DPOOL_MANAGED, &own.vertices, nullptr)) ||
        FAILED(IDirect3DDevice9_CreateIndexBuffer(g_Direct3DDevice, a.indices * 2, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED,
                                                  &own.indices, nullptr))) {
        return false;
    }

    auto *source = s->field_3C.getVertexBuffer();
    void *from = nullptr;
    void *to = nullptr;
    if (FAILED(IDirect3DVertexBuffer9_Lock(source, 0, a.old_vertices * STRIDE, &from, D3DLOCK_READONLY)) || from == nullptr) {
        return false;
    }
    const bool open = SUCCEEDED(IDirect3DVertexBuffer9_Lock(own.vertices, 0, size, &to, 0)) && to != nullptr;
    if (open) {
        auto *out = static_cast<uint8_t *>(to);
        for (uint32_t v = 0; v < a.vertices; ++v, out += STRIDE) {
            const auto *in = a.vertex_data + v * 3;
            std::memcpy(out, static_cast<const uint8_t *>(from) + in[0] * STRIDE, STRIDE);
            // The coordinates of the mouth leave 0..1, they are stored as (uv + 1) / 3
            const float scale = a.part ? 3.0f : 1.0f;
            const float uv[2] = {in[1] / 65535.0f * scale - (scale - 1) / 2, in[2] / 65535.0f * scale - (scale - 1) / 2};
            std::memcpy(out + 24, uv, sizeof(uv));
        }
        IDirect3DVertexBuffer9_Unlock(own.vertices);
    }
    IDirect3DVertexBuffer9_Unlock(source);
    if (!open || FAILED(IDirect3DIndexBuffer9_Lock(own.indices, 0, a.indices * 2, &to, 0)) || to == nullptr) {
        return false;
    }
    std::memcpy(to, a.index_data, a.indices * size_t{2});
    IDirect3DIndexBuffer9_Unlock(own.indices);
    own.vertex_count = a.vertices;
    own.index_count = a.indices;
    own.part = a.part;
    return true;
}

bool build_level(nglMesh *mesh, uint32_t number, const atlas_t &atlas, level_t &level)
{
    const auto count = level.buffers.size();
    level.sections.resize(count);
    level.list.resize(count + MAX_PARTS + MAX_FACE_PARTS + MAX_STRANDS + MAX_SHOOTERS);
    uint32_t built = 0;
    for (const auto &a : atlas.sections) {
        if (a.lod != number) {
            continue;
        }
        if (a.index >= count || !checksum_fits(section_list(mesh)[a.index].section, a) ||
            !build_section(section_list(mesh)[a.index].section, a, level.sections[a.index])) {
            release_level(level);
            return false;
        }
        ++built;
    }
    return built > 0;
}

// Do the sections have the size the atlas expects?
bool has_size_of(const nglMesh *mesh, int number)
{
    const auto &atlas = atlas_of(number);
    const auto count = section_count(mesh);
    const auto *list = section_list(const_cast<nglMesh *>(mesh));
    return count <= MAX_SECTIONS && !atlas.sections.empty() && std::all_of(atlas.sections.begin(), atlas.sections.end(), [&](const auto &a) {
        return a.lod != 0 || (a.index < count && static_cast<uint32_t>(list[a.index].section->NVertices) == a.old_vertices &&
                              static_cast<uint32_t>(list[a.index].section->NIndices) == a.old_indices);
    });
}

bool may_be(const nglMesh *mesh, figure_t figure)
{
    for (int i = 0; i < ATLAS_COUNT; ++i) {
        if (ATLASES[i].figure == figure && has_size_of(mesh, i)) {
            return true;
        }
    }
    return false;
}

figure_mesh_t &recognise(const nglMesh *mesh)
{
    for (size_t i = 0; i < g_meshes.size(); ++i) {
        if (g_meshes[i]->mesh == mesh) {
            if (is_same(*g_meshes[i])) {
                return *g_meshes[i];
            }
            for (auto &level : g_meshes[i]->levels) {
                release_level(level);
            }
            g_meshes.erase(g_meshes.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }

    // The one that was not needed for the longest time makes room. The list of the running picture may still use the
    // youngest ones.
    if (g_meshes.size() >= 6) {
        const auto old = std::min_element(g_meshes.begin(), g_meshes.end(), [](const auto &a, const auto &b) { return a->used < b->used; });
        if (g_picture - (*old)->used > 3) {
            for (auto &level : (*old)->levels) {
                release_level(level);
            }
            g_meshes.erase(old);
        }
    }

    auto entry = std::make_unique<figure_mesh_t>();
    entry->mesh = mesh;
    entry->used = g_picture;
    entry->levels.resize(level_count(mesh));
    for (uint32_t l = 0; l < entry->levels.size(); ++l) {
        describe(level_mesh(mesh, l), entry->levels[l]);
    }

    const auto count = entry->levels[0].buffers.size();
    for (int f = 0; f < ATLAS_COUNT && entry->figure == FIGURE_COUNT; ++f) {
        const auto &atlas = atlas_of(f);
        if (!has_size_of(mesh, f)) {
            continue;
        }
        for (uint32_t l = 0; l < entry->levels.size(); ++l) {
            entry->levels[l].usable = build_level(level_mesh(mesh, l), l, atlas, entry->levels[l]);
        }
        if (entry->levels[0].usable) {
            entry->figure = ATLASES[f].figure;
            entry->atlas = f;
        } else {
            for (auto &level : entry->levels) {
                release_level(level);
            }
        }
    }

    const auto *name = mem<const tlFixedString *>(reinterpret_cast<uint32_t>(mesh));
    std::string levels;
    for (const auto &level : entry->levels) {
        levels += level.usable ? "+" : "-";
    }
    log_line("mesh %s at %p: %s, %u sections, levels %s", name != nullptr ? name->to_string() : "?", static_cast<const void *>(mesh),
             entry->figure == FIGURE_COUNT ? "not one of ours" : FIGURE_NAMES[entry->figure], static_cast<unsigned>(count), levels.c_str());
    g_meshes.push_back(std::move(entry));
    return *g_meshes.back();
}

// ---------------------------------------------------------------------------------------------
// Textures: only the ones of the visible suit are loaded

// Clothes and other geometry of a suit: parts.mesh next to body.dds, made by work\suitparts\tools\parts.js. Every piece is
// one more section of the figure with bones and weights of the same skeleton, so ink, light and shadow treat it like the
// body. "covers" are shorter index lists for sections of the body: skin under a coat is not drawn and cannot pierce it.
//   "USP1", pieces, covers, size of the file
//   piece: levels (bit 0 = nearest), bones, vertices, indices; bones as u16, filled up to a multiple of 4 bytes;
//          vertices of 64 bytes as in the game; indices as u16, filled up as well
//          Bit 19 of "levels": a head of its own, stays when the head burns (Flame= in suit.ini) while spikes and hats go
//          Bit 18 of "levels": extra arms on the back, left out while they are off (Arms=1 in suit.ini, work\arms\tools\arms.js)
//   cover: level | section << 16, vertices of this section in the atlas, indices, 0; indices as u16, filled up
//
// unmasked.mesh has the same format (work\suits3\mask\tools\heads.js): Peter's head on the bones of Spider-Man, the cut
// edge of the costume at the neck, and covers that leave out the mask. More bits in "levels" of a piece: 8..15 = number
// of the section + 1 whose material it takes (0 = the texture of the face), 16 = without outline, 17 = hem of the
// collar, plain in the colour of the suit ("Collar" in suit.ini, else _base\collars.ini). Three kinds:
//   _base\unmasked.mesh            for all suits, covers count in the atlas
//   _base\unmasked_original.mesh   for the original look, and <costume>\unmasked.mesh for the costumes of the game: the
//                                  covers count in the original vertices, their last number is the original index count
//   _base\unmasked_torn.mesh       for the original look with battle damage, which has the vertices of the atlas but the
//                                  texture of the game: pieces of the second file, covers of the first
struct piece_t {
    uint32_t levels = 0;
    std::vector<uint16_t> bones;
    uint32_t vertex_count = 0;
    uint32_t index_count = 0;
    IDirect3DVertexBuffer9 *vertices = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    // Without what is fixed to the head of Spider-Man (goggles, hat, hood, spikes): that goes with the mask. null = nothing does
    IDirect3DIndexBuffer9 *bare_indices = nullptr;
    uint32_t bare_count = 0;
};

struct cover_t {
    uint32_t level = 0;
    uint32_t section = 0;
    uint32_t vertex_count = 0;
    uint32_t index_count = 0;
    uint32_t old_indices = 0;
    IDirect3DIndexBuffer9 *indices = nullptr;
    std::vector<uint16_t> triangles;  // the same once more, for join_covers
};

struct parts_t {
    std::vector<piece_t> pieces;
    std::vector<cover_t> covers;
    uint32_t highest_bone = 0;
    uint32_t number = 0;  // never used twice, unlike an address

    parts_t()
    {
        static uint32_t s_last = 0;
        this->number = ++s_last;
    }
    parts_t(const parts_t &) = delete;
    parts_t &operator=(const parts_t &) = delete;
    ~parts_t()
    {
        for (auto &p : pieces) {
            face_expression::remove_piece(p.vertices);
            motion::forget_cloth(p.vertices);
            release(p.vertices);
            release(p.indices);
            release(p.bare_indices);
        }
        for (auto &c : covers) {
            release(c.indices);
        }
    }
};

bool fill_indices(const uint8_t *data, uint32_t count, uint32_t vertices, IDirect3DIndexBuffer9 *&buffer)
{
    for (uint32_t i = 0; i < count; ++i) {
        uint16_t index = 0;
        std::memcpy(&index, data + i * 2, 2);
        if (index >= vertices) {
            return false;
        }
    }
    void *to = nullptr;
    if (FAILED(IDirect3DDevice9_CreateIndexBuffer(g_Direct3DDevice, count * 2, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &buffer, nullptr)) ||
        FAILED(IDirect3DIndexBuffer9_Lock(buffer, 0, count * 2, &to, 0)) || to == nullptr) {
        return false;
    }
    std::memcpy(to, data, count * size_t{2});
    IDirect3DIndexBuffer9_Unlock(buffer);
    return true;
}

// Every number of a vertex must be usable: one wrong bone would read past the matrices of the figure.
bool vertices_fit(const uint8_t *data, uint32_t count, size_t bones)
{
    for (uint32_t v = 0; v < count; ++v, data += STRIDE) {
        float f[16];
        std::memcpy(f, data, sizeof(f));
        float sum = 0;
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(f[i]) || std::fabs(f[i]) > 100) {
                return false;
            }
        }
        for (int i = 0; i < 4; ++i) {
            if (f[8 + i] < 0 || f[8 + i] > std::floor(f[8 + i]) || f[8 + i] >= static_cast<float>(bones) || f[12 + i] < 0) {
                return false;
            }
            sum += f[12 + i];
        }
        if (std::fabs(sum - 1) > 0.01f) {
            return false;
        }
    }
    return true;
}

constexpr uint32_t HEAD_BONE = 5;  // Bip01 Head of Spider-Man

// Index list without everything that is fixed to the head: a connected part goes as a whole as soon as one of its corners
// moves with the head alone. So a hood leaves no torn edge behind, and a collar that only leans on the head stays.
bool make_bare(piece_t &p, const uint8_t *vertices, const uint8_t *indices)
{
    const auto on_head = [&](uint32_t v) {
        float f[8];
        std::memcpy(f, vertices + v * size_t{STRIDE} + 32, sizeof(f));
        for (int i = 0; i < 4; ++i) {
            if (f[4 + i] > 0 && p.bones[static_cast<size_t>(f[i])] != HEAD_BONE) {
                return false;
            }
        }
        return true;
    };
    std::vector<uint16_t> all(p.index_count);
    std::memcpy(all.data(), indices, p.index_count * size_t{2});

    // Corners that belong together: by a triangle, or by the same place on both sides of a seam
    std::vector<uint32_t> next(p.vertex_count);
    for (uint32_t v = 0; v < p.vertex_count; ++v) {
        next[v] = v;
    }
    const auto root = [&](uint32_t v) {
        while (next[v] != v) {
            v = next[v] = next[next[v]];
        }
        return v;
    };
    std::map<std::array<float, 3>, uint32_t> places;
    for (uint32_t v = 0; v < p.vertex_count; ++v) {
        std::array<float, 3> place{};
        std::memcpy(place.data(), vertices + v * size_t{STRIDE}, sizeof(place));
        if (const auto [it, added] = places.emplace(place, v); !added) {
            next[root(v)] = root(it->second);
        }
    }
    for (size_t i = 0; i + 2 < all.size(); i += 3) {
        next[root(all[i])] = root(all[i + 1]);
        next[root(all[i + 1])] = root(all[i + 2]);
    }
    std::vector<bool> gone(p.vertex_count);
    for (uint32_t v = 0; v < p.vertex_count; ++v) {
        if (on_head(v)) {
            gone[root(v)] = true;
        }
    }

    std::vector<uint16_t> rest;
    for (size_t i = 0; i + 2 < all.size(); i += 3) {
        if (!gone[root(all[i])]) {
            rest.insert(rest.end(), all.begin() + static_cast<std::ptrdiff_t>(i), all.begin() + static_cast<std::ptrdiff_t>(i + 3));
        }
    }
    if (rest.size() == all.size()) {
        return true;
    }
    if (rest.empty()) {
        rest.assign(3, 0);  // a triangle without area
    }
    p.bare_count = static_cast<uint32_t>(rest.size());
    return fill_indices(reinterpret_cast<const uint8_t *>(rest.data()), p.bare_count, p.vertex_count, p.bare_indices);
}

std::unique_ptr<parts_t> create_parts(const std::vector<uint8_t> &d, uint32_t max_pieces = MAX_PARTS, bool clothes = true)
{
    const auto u32 = [&](size_t at) {
        uint32_t value = 0;
        std::memcpy(&value, d.data() + at, 4);
        return value;
    };
    if (d.size() < 16 || std::memcmp(d.data(), "USP1", 4) != 0 || u32(12) != d.size() || u32(4) > max_pieces || u32(8) > MAX_SECTIONS * MAX_LEVELS) {
        return nullptr;
    }
    constexpr uint32_t MAX_BONES = 20;  // the most any section of the three figures has
    const auto even = [](size_t bytes) { return (bytes + 3) & ~size_t{3}; };
    auto parts = std::make_unique<parts_t>();
    size_t at = 16;
    for (uint32_t i = 0; i < u32(4); ++i) {
        if (at + 16 > d.size()) {
            return nullptr;
        }
        const uint32_t bones = u32(at + 4);
        auto &p = parts->pieces.emplace_back();
        p.levels = u32(at);
        p.vertex_count = u32(at + 8);
        p.index_count = u32(at + 12);
        at += 16;
        if (bones == 0 || bones > MAX_BONES || p.vertex_count == 0 || p.vertex_count > 65535 || p.index_count == 0 || p.index_count > 300000 ||
            p.index_count % 3 != 0 ||
            at + even(bones * size_t{2}) + p.vertex_count * size_t{STRIDE} + even(p.index_count * size_t{2}) > d.size()) {
            return nullptr;
        }
        p.bones.resize(bones);
        std::memcpy(p.bones.data(), d.data() + at, bones * size_t{2});
        for (const auto bone : p.bones) {
            parts->highest_bone = std::max<uint32_t>(parts->highest_bone, bone);
        }
        at += even(bones * size_t{2});
        const auto *vertices = d.data() + at;
        const UINT size = p.vertex_count * STRIDE;
        at += size;
        void *to = nullptr;
        if (!vertices_fit(vertices, p.vertex_count, bones) || !fill_indices(d.data() + at, p.index_count, p.vertex_count, p.indices) ||
            FAILED(IDirect3DDevice9_CreateVertexBuffer(g_Direct3DDevice, size, 0, 0, D3DPOOL_MANAGED, &p.vertices, nullptr)) ||
            FAILED(IDirect3DVertexBuffer9_Lock(p.vertices, 0, size, &to, 0)) || to == nullptr) {
            return nullptr;
        }
        std::memcpy(to, vertices, size);
        IDirect3DVertexBuffer9_Unlock(p.vertices);
        if (!clothes) {
            face_expression::add_piece(p.vertices, vertices, p.vertex_count);
        }
        if (clothes && !make_bare(p, vertices, d.data() + at)) {
            return nullptr;
        }
        at += even(p.index_count * size_t{2});
    }
    for (uint32_t i = 0; i < u32(8); ++i) {
        if (at + 16 > d.size()) {
            return nullptr;
        }
        auto &c = parts->covers.emplace_back();
        c.level = u32(at) & 0xFFFF;
        c.section = u32(at) >> 16;
        c.vertex_count = u32(at + 4);
        c.index_count = u32(at + 8);
        c.old_indices = u32(at + 12);
        at += 16;
        if (c.index_count == 0 || c.index_count > 1000000 || c.index_count % 3 != 0 || at + even(c.index_count * size_t{2}) > d.size() ||
            !fill_indices(d.data() + at, c.index_count, c.vertex_count, c.indices)) {
            return nullptr;
        }
        c.triangles.resize(c.index_count);
        std::memcpy(c.triangles.data(), d.data() + at, c.index_count * size_t{2});
        at += even(c.index_count * size_t{2});
    }
    return parts;
}

struct look_t {
    const suit_t *suit = nullptr;
    std::unique_ptr<parts_t> parts;
    nglTexture *cloth = nullptr;  // of the parts, parts.dds. Without it: body.dds
    nglTexture *body = nullptr;
    nglTexture *eye = nullptr;
    nglTexture *mouth = nullptr;
    std::string parts_from;  // another parts.mesh than its own
    bool masked = false;
};

look_t g_look;
nglTexture *g_ink = nullptr;
nglTexture *g_soft = nullptr;

struct waste_t {
    nglTexture *texture;
    uint32_t picture;
};
std::vector<waste_t> g_waste;  // the list of the last picture may still use them

struct old_parts_t {
    std::unique_ptr<parts_t> parts;
    uint32_t picture;
};
std::vector<old_parts_t> g_old_parts;  // the same for their buffers

uint32_t free_address_space_mb()
{
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    return static_cast<uint32_t>(status.ullAvailVirtual >> 20);
}

nglTexture *create_texture(const std::string &path, std::vector<uint8_t> data)
{
    // The loader of the game gets no size, so the header has to be right.
    const auto u32 = [&](size_t at) -> uint32_t & { return *reinterpret_cast<uint32_t *>(data.data() + at); };
    constexpr size_t HEADER = 128;
    if (data.size() <= HEADER || std::memcmp(data.data(), "DDS ", 4) != 0 || (u32(80) & 4) == 0) {
        log_line("%s is no compressed DDS file", path.c_str());
        return nullptr;
    }
    const uint32_t format = u32(84);
    const size_t block = format == D3DFMT_DXT1 ? 8 : (format == D3DFMT_DXT3 || format == D3DFMT_DXT5 ? 16 : 0);
    const auto is_power = [](uint32_t n) { return n >= 4 && n <= 4096 && (n & (n - 1)) == 0; };
    const auto level_size = [&](uint32_t level) {
        const auto side = [&](uint32_t n) { return (std::max(n >> level, 1u) + 3) / 4; };
        return size_t{side(u32(16))} * side(u32(12)) * block;
    };
    const uint32_t levels = std::max(u32(28), 1u);
    size_t needed = HEADER;
    for (uint32_t i = 0; i < std::min(levels, 13u); ++i) {
        needed += level_size(i);
    }
    if (block == 0 || !is_power(u32(12)) || !is_power(u32(16)) || levels > 13 || needed > data.size()) {
        log_line("%s: unusable format or size", path.c_str());
        return nullptr;
    }

    const auto free_mb = free_address_space_mb();
    if (static_cast<int>(free_mb) < g_cfg.min_free_mb && u32(12) > 1024 && levels > 2) {
        const auto first = level_size(0);
        data.erase(data.begin() + HEADER, data.begin() + static_cast<std::ptrdiff_t>(HEADER + first));
        u32(12) /= 2;
        u32(16) /= 2;
        u32(28) = levels - 1;
        u32(20) = static_cast<uint32_t>(level_size(0));
        log_line("%u MB address space left, %s without its largest level", free_mb, path.c_str());
    }

    const tlFixedString name{"openusm_suit"};
    auto *texture = reinterpret_cast<nglTexture *>(CDECL_CALL(0x0077AB30, &name, 0, data.data(), data.size()));
    if (texture == nullptr || texture->DXTexture == nullptr) {
        log_line("%s: the texture could not be created", path.c_str());
        return nullptr;
    }
    log_line("loaded %s, %ux%u, %u MB free", path.c_str(), static_cast<unsigned>(u32(16)), static_cast<unsigned>(u32(12)), free_mb);
    return texture;
}

// The files are read by a thread of its own: another suit in a frozen picture must not make it stutter.
constexpr int LOOK_COUNT = 5;
constexpr const char *LOOK_FILES[LOOK_COUNT] = {"body.dds", "eye.dds", "mouth.dds", "parts.dds", "parts.mesh"};
constexpr int PARTS_FILE = 4;

struct {
    SRWLOCK lock{};
    HANDLE wake = nullptr;
    std::string wanted;  // folder of the suit, "|" and another parts.mesh, see webshooters::parts_without_own
    std::string ready;
    std::vector<uint8_t> files[LOOK_COUNT];
    std::vector<std::string> icons_wanted;
    std::map<std::string, std::vector<uint8_t>> icons;
    std::vector<std::string> extras_wanted;  // files of extra_t
    std::map<std::string, std::vector<uint8_t>> extras;
} g_reader;

DWORD WINAPI read_thread(void *)
{
    while (WaitForSingleObject(g_reader.wake, INFINITE) == WAIT_OBJECT_0) {
        for (;;) {
            AcquireSRWLockExclusive(&g_reader.lock);
            const std::string folder = g_reader.wanted != g_reader.ready ? g_reader.wanted : std::string{};
            std::string icon;
            std::string extra;
            if (folder.empty() && !g_reader.extras_wanted.empty()) {
                extra = g_reader.extras_wanted.front();
                g_reader.extras_wanted.erase(g_reader.extras_wanted.begin());
            } else if (folder.empty() && !g_reader.icons_wanted.empty()) {
                icon = g_reader.icons_wanted.front();
                g_reader.icons_wanted.erase(g_reader.icons_wanted.begin());
            }
            ReleaseSRWLockExclusive(&g_reader.lock);

            if (!folder.empty()) {
                std::vector<uint8_t> files[LOOK_COUNT];
                for (int i = 0; i < (g_cfg.parts ? LOOK_COUNT : 3); ++i) {
                    const auto bar = folder.find('|');
                    files[i] = read_file(i == PARTS_FILE && bar != std::string::npos ? folder.substr(bar + 1) : folder.substr(0, bar) + LOOK_FILES[i]);
                }
                AcquireSRWLockExclusive(&g_reader.lock);
                if (g_reader.wanted == folder) {
                    for (int i = 0; i < LOOK_COUNT; ++i) {
                        g_reader.files[i] = std::move(files[i]);
                    }
                    g_reader.ready = folder;
                }
                ReleaseSRWLockExclusive(&g_reader.lock);
            } else if (!extra.empty()) {
                auto data = read_file(extra);
                AcquireSRWLockExclusive(&g_reader.lock);
                g_reader.extras[extra] = std::move(data);
                ReleaseSRWLockExclusive(&g_reader.lock);
            } else if (!icon.empty()) {
                auto data = read_file(icon);
                AcquireSRWLockExclusive(&g_reader.lock);
                g_reader.icons[icon] = std::move(data);
                ReleaseSRWLockExclusive(&g_reader.lock);
            } else {
                break;
            }
        }
    }
    return 0;
}

void wake_reader()
{
    if (g_reader.wake == nullptr) {
        g_reader.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (const HANDLE thread = CreateThread(nullptr, 0, read_thread, nullptr, 0, nullptr); thread != nullptr) {
            CloseHandle(thread);
        }
    }
    SetEvent(g_reader.wake);
}

// true = the files of the suit are there, empty when missing. Folder "" = nothing is needed any more.
bool fetch_look(const std::string &folder, std::vector<uint8_t> (&files)[LOOK_COUNT])
{
    AcquireSRWLockExclusive(&g_reader.lock);
    const bool fresh = g_reader.wanted != folder;
    const bool done = !fresh && !folder.empty() && g_reader.ready == folder;
    if (fresh || done) {
        for (int i = 0; i < LOOK_COUNT; ++i) {
            if (done) {
                files[i] = std::move(g_reader.files[i]);
            }
            g_reader.files[i] = {};
        }
        g_reader.wanted = done ? std::string{} : folder;
        g_reader.ready.clear();
    }
    ReleaseSRWLockExclusive(&g_reader.lock);
    if (fresh && !folder.empty()) {
        wake_reader();
    }
    return done;
}

struct icon_t {
    float area[4]{};  // of a preview_face.dds: x, y, width, height in the preview, 0..1
    bool asked = false;
    bool missing = false;
    uint32_t used = 0;  // number of the picture
    nglTexture *texture = nullptr;
};
std::map<std::string, icon_t> g_icons;  // by path
std::map<std::string, icon_t> g_previews;

void throw_away(nglTexture *&texture)
{
    if (texture != nullptr) {
        g_waste.push_back({texture, g_picture});
        texture = nullptr;
    }
}

void empty_waste()
{
    for (auto it = g_waste.begin(); it != g_waste.end();) {
        if (g_picture - it->picture > 3) {
            CDECL_CALL(0x0077BB20, it->texture);
            it = g_waste.erase(it);
        } else {
            ++it;
        }
    }
    g_old_parts.erase(std::remove_if(g_old_parts.begin(), g_old_parts.end(), [](const auto &old) { return g_picture - old.picture > 3; }),
                      g_old_parts.end());
}

nglTexture *load_shared(const char *name)
{
    const auto path = g_root + "_base\\" + name;
    return create_texture(path, read_file(path));
}

// true = g_look can be shown. That may still be the last suit while the files of the new one are being read.
bool prepare_look(const suit_t *suit)
{
    std::vector<uint8_t> files[LOOK_COUNT];
    const auto other_parts = suit != nullptr ? webshooters::parts_without_own(suit) : std::string{};
    if (g_look.suit == suit && g_look.parts_from == other_parts) {
        fetch_look({}, files);
        return suit != nullptr && g_look.body != nullptr;
    }
    if (suit != nullptr && !fetch_look(other_parts.empty() ? suit->folder : suit->folder + "|" + other_parts, files)) {
        return g_look.suit != nullptr && g_look.body != nullptr;
    }
    if (suit == nullptr) {
        fetch_look({}, files);
    }
    throw_away(g_look.body);
    throw_away(g_look.eye);
    throw_away(g_look.mouth);
    throw_away(g_look.cloth);
    if (g_look.parts != nullptr) {
        g_old_parts.push_back({std::move(g_look.parts), g_picture});
    }
    g_look.suit = suit;
    g_look.parts_from = other_parts;
    g_look.masked = false;
    if (suit == nullptr) {
        return false;
    }

    nglTexture **const textures[4] = {&g_look.body, &g_look.eye, &g_look.mouth, &g_look.cloth};
    for (int i = 0; i < 4; ++i) {
        if (!files[i].empty()) {
            *textures[i] = create_texture(suit->folder + LOOK_FILES[i], std::move(files[i]));
        }
    }
    if (g_look.body == nullptr) {
        log_line("%s: no usable body.dds, the original stays", suit->key().c_str());
        const_cast<suit_t *>(suit)->broken = true;
        return false;
    }
    if (!files[4].empty()) {
        g_look.parts = create_parts(files[4]);
        if (g_look.parts != nullptr) {
            log_line("%s: %u parts, %u covered sections", suit->key().c_str(), static_cast<unsigned>(g_look.parts->pieces.size()),
                     static_cast<unsigned>(g_look.parts->covers.size()));
        } else {
            log_line("%s: parts.mesh is unusable, shown without parts", suit->key().c_str());
        }
    }
    D3DSURFACE_DESC desc{};
    IDirect3DTexture9_GetLevelDesc(g_look.body->DXTexture, 0, &desc);
    g_look.masked = suit->shade == 'm' && desc.Format == D3DFMT_DXT5;
    if (suit->shade == 'm' && !g_look.masked) {
        log_line("%s: Shade=mask needs a DXT5 body.dds, uses soft", suit->key().c_str());
    }
    if ((suit->shade == 'i' || suit->shade == 'm') && g_ink == nullptr) {
        g_ink = load_shared("ink.dds");
    }
    if ((suit->shade == 's' || suit->shade == 'm') && g_soft == nullptr) {
        g_soft = load_shared("soft.dds");
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// What a figure gets besides its suit: Peter's head instead of the mask, or the backpack of a costume of the game

struct extra_t {
    std::string mesh_path;  // "" = not in use
    std::string texture_path;
    bool failed = false;
    std::unique_ptr<parts_t> parts;
    nglTexture *texture = nullptr;
    std::unique_ptr<parts_t> joined;  // see join_covers
    uint32_t joined_with = 0;  // number of the clothes, 0 = none
    uint32_t collar = 0;       // see suit_t

    bool ready() const { return this->parts != nullptr && (this->texture != nullptr || this->texture_path.empty()) && !this->failed; }
};
extra_t g_face;
extra_t g_pack;
extra_t g_strained;  // the head below the torn mask
extra_t g_strands;   // strands.mesh of a living suit, no texture
extra_t g_shooters;  // web shooters on the wrists

void throw_away(std::unique_ptr<parts_t> &parts)
{
    if (parts != nullptr) {
        g_old_parts.push_back({std::move(parts), g_picture});
    }
}

void ask_for_extra(const std::string &path)
{
    AcquireSRWLockExclusive(&g_reader.lock);
    g_reader.extras.erase(path);
    g_reader.extras_wanted.push_back(path);
    ReleaseSRWLockExclusive(&g_reader.lock);
    wake_reader();
}

bool take_extra(const std::string &path, std::vector<uint8_t> &data)
{
    AcquireSRWLockExclusive(&g_reader.lock);
    const auto it = g_reader.extras.find(path);
    const bool there = it != g_reader.extras.end();
    if (there) {
        data = std::move(it->second);
        g_reader.extras.erase(it);
    }
    ReleaseSRWLockExclusive(&g_reader.lock);
    return there;
}

void forget_extra(const std::string &path)
{
    AcquireSRWLockExclusive(&g_reader.lock);
    auto &list = g_reader.extras_wanted;
    list.erase(std::remove(list.begin(), list.end(), path), list.end());
    g_reader.extras.erase(path);
    ReleaseSRWLockExclusive(&g_reader.lock);
}

// Loads in the background, one step in every picture. Paths "" = no longer needed. true = can be drawn
bool prepare_extra(extra_t &x, const std::string &mesh_path, const std::string &texture_path)
{
    if (x.mesh_path != mesh_path) {
        if (!x.mesh_path.empty()) {
            forget_extra(x.mesh_path);
        }
        throw_away(x.parts);
        throw_away(x.joined);
        x.joined_with = 0;
        x.failed = false;
        x.mesh_path = mesh_path;
        if (!mesh_path.empty()) {
            ask_for_extra(mesh_path);
        }
    }
    if (x.texture_path != texture_path) {
        if (!x.texture_path.empty()) {
            forget_extra(x.texture_path);
        }
        throw_away(x.texture);
        x.texture_path = texture_path;
        if (!texture_path.empty()) {
            ask_for_extra(texture_path);
        }
    }
    if (mesh_path.empty() || x.failed) {
        return false;
    }
    std::vector<uint8_t> data;
    if (x.parts == nullptr && take_extra(mesh_path, data)) {
        x.parts = create_parts(data, MAX_FACE_PARTS, false);
        x.failed = x.parts == nullptr;
        log_line("%s: %s", mesh_path.c_str(), x.failed ? "unusable" : "loaded");
    }
    data.clear();
    if (x.texture == nullptr && take_extra(texture_path, data)) {
        x.texture = create_texture(texture_path, std::move(data));
        x.failed = x.failed || x.texture == nullptr;
        if (x.texture != nullptr) {
            face_expression::new_texture(reinterpret_cast<IDirect3DTexture9 *>(x.texture->DXTexture));
        }
    }
    if (g_ink == nullptr) {
        g_ink = load_shared("ink.dds");
    }
    if (g_soft == nullptr) {
        g_soft = load_shared("soft.dds");
    }
    return x.ready();
}

// Flames of a burning head, one picture for all costumes. Read in the background when such a costume is put on
nglTexture *g_flames = nullptr;
bool g_flames_missing = false;

// true = this costume burns. The picture may still be on its way
bool prepare_flames(const suit_t *suit)
{
    static bool s_asked = false;
    const auto path = g_root + "_base\\flame.dds";
    if (suit == nullptr || !suit->flame.on || !suit_flame::is_installed() || g_flames_missing) {
        if (s_asked) {
            forget_extra(path);
            s_asked = false;
        }
        throw_away(g_flames);
        return false;
    }
    if (g_flames == nullptr) {
        std::vector<uint8_t> data;
        if (!s_asked) {
            s_asked = true;
            ask_for_extra(path);
        } else if (take_extra(path, data)) {
            s_asked = false;
            g_flames = create_texture(path, std::move(data));
            g_flames_missing = g_flames == nullptr;
        }
    }
    return !g_flames_missing;
}

// Skin under the clothes and the mask are left out together: only triangles both covers keep are drawn.
void join_covers(extra_t &face, const parts_t *clothes)
{
    const uint32_t number = clothes != nullptr ? clothes->number : 0;
    if (face.joined_with == number) {
        return;
    }
    throw_away(face.joined);
    face.joined_with = number;
    if (clothes == nullptr) {
        return;
    }
    using triangle = std::array<uint16_t, 3>;
    const auto triangle_at = [](const std::vector<uint16_t> &list, size_t at) {
        triangle t{list[at], list[at + 1], list[at + 2]};
        std::rotate(t.begin(), std::min_element(t.begin(), t.end()), t.end());
        return t;
    };
    auto joined = std::make_unique<parts_t>();
    for (const auto &a : face.parts->covers) {
        for (const auto &b : clothes->covers) {
            if (a.level != b.level || a.section != b.section || a.vertex_count != b.vertex_count) {
                continue;
            }
            std::set<triangle> kept;
            for (size_t i = 0; i + 2 < b.triangles.size(); i += 3) {
                kept.insert(triangle_at(b.triangles, i));
            }
            std::vector<uint16_t> both;
            for (size_t i = 0; i + 2 < a.triangles.size(); i += 3) {
                if (kept.count(triangle_at(a.triangles, i)) != 0) {
                    both.insert(both.end(), a.triangles.begin() + static_cast<std::ptrdiff_t>(i), a.triangles.begin() + static_cast<std::ptrdiff_t>(i + 3));
                }
            }
            if (both.empty()) {
                both.assign(3, 0);
            }
            cover_t cover;
            cover.level = a.level;
            cover.section = a.section;
            cover.vertex_count = a.vertex_count;
            cover.index_count = static_cast<uint32_t>(both.size());
            if (fill_indices(reinterpret_cast<const uint8_t *>(both.data()), cover.index_count, cover.vertex_count, cover.indices)) {
                joined->covers.push_back(std::move(cover));
            } else {
                release(cover.indices);
            }
        }
    }
    face.joined = std::move(joined);
}

// ---------------------------------------------------------------------------------------------
// Drawing

constexpr uint32_t ARMS_PIECE = 1u << 18;  // in piece_t::levels
constexpr uint32_t HEAD_PIECE = 1u << 19;  // a head of its own (skull): stays while it burns, goes with the mask
extern bool g_burning;
constexpr uint32_t PERSON_SHADER = 0x008717DC;  // tables of functions of the two shaders for figures
constexpr uint32_t SOLID_SHADER = 0x00871808;
constexpr uint32_t PLAIN_PERSON_SHADER = 0x0095683C;  // the one object of the first kind for figures without a moving face
constexpr float ORIGINAL_TINT[FIGURE_COUNT] = {0.706f, 0.592f, 0.471f};

// Material of a figure, see src\ngl\shaders\us_person.h
namespace material {
constexpr int SHADER = 0x4;
constexpr int TEXTURE = 0x1C;
constexpr int SPHERE = 0x24;
constexpr int TINT = 0x28;
constexpr int EYE = 0x38;  // 1 for the eyes of the figures, otherwise 0
constexpr int INK = 0x3C;
constexpr int HIGHLIGHT = 0x40;
constexpr int OUTLINE = 0x48;
constexpr size_t SIZE = 0x58;
}  // namespace material

bool is_figure_shader(uint32_t shader, bool only_textured)
{
    const auto table = shader != 0 ? mem<uint32_t>(shader) : 0;
    return table == PERSON_SHADER || (table == SOLID_SHADER && !only_textured);
}

// The blue areas are drawn by a shader without texture. A section with the other shader is always there. 0 = none
uint32_t textured_shader(nglMesh *mesh)
{
    for (uint32_t i = 0; i < section_count(mesh); ++i) {
        const auto from = reinterpret_cast<uint32_t>(section_list(mesh)[i].section->Material);
        const auto shader = from != 0 ? mem<uint32_t>(from + material::SHADER) : 0;
        if (is_figure_shader(shader, true)) {
            return shader;
        }
    }
    return 0;
}

// The parts follow after the sections of the body and take everything else (vertex format, sphere, shading) from one of
// them. Result: number of sections
uint32_t add_parts(level_t &level, uint32_t number, uint32_t count, const own_section_t &pattern, bool bare, bool armless)
{
    const auto &parts = *g_look.parts;
    for (size_t i = 0; i < parts.pieces.size(); ++i) {
        const auto &p = parts.pieces[i];
        if ((p.levels >> number & 1) == 0 || (armless && (p.levels & ARMS_PIECE) != 0)) {
            continue;
        }
        auto &own = level.parts[i];
        std::memcpy(own.material, pattern.material, sizeof(own.material));
        const auto copy = reinterpret_cast<uint32_t>(own.material + 8);
        mem<nglTexture *>(copy + material::TEXTURE) = g_look.cloth != nullptr ? g_look.cloth : g_look.body;
        own.section = pattern.section;
        own.section.Material = reinterpret_cast<nglMaterialBase *>(copy);
        own.section.NBones = static_cast<int>(p.bones.size());
        own.section.BonesIdx = const_cast<uint16_t *>(p.bones.data());
        const bool less = (bare || (g_burning && (p.levels & HEAD_PIECE) == 0)) && p.bare_indices != nullptr;
        own.section.m_indexBuffer = less ? p.bare_indices : p.indices;
        own.section.NIndices = static_cast<int>(less ? p.bare_count : p.index_count);
        own.section.NVertices = static_cast<int>(p.vertex_count);
        own.section.field_3C.getVertexBuffer() = p.vertices;
        level.list[count++] = {level.list[0].kind, &own.section};
    }
    return count;
}

// The pieces of the head or the backpack follow after everything else. "list" shows the sections as they are drawn now.
uint32_t add_extra(level_t &level, uint32_t number, uint32_t count, uint32_t original_count, const extra_t &extra, uint32_t textured, float tint)
{
    const nglMeshSection *pattern = nullptr;
    for (uint32_t i = 0; i < original_count; ++i) {
        const auto *s = level.list[i].section;
        const auto from = reinterpret_cast<uint32_t>(s->Material);
        if (s->m_stride != STRIDE || from == 0 || !is_figure_shader(mem<uint32_t>(from + material::SHADER), false)) {
            continue;
        }
        // The eyes only if there is nothing else. They are the first section of Arachno-Man, and with their material black
        // lines went across Peter's face
        const bool eye = mem<int>(from + material::EYE) != 0;
        if (pattern == nullptr || !eye) {
            pattern = s;
        }
        if (!eye) {
            break;
        }
    }
    if (pattern == nullptr) {
        return count;
    }
    for (size_t i = 0; i < extra.parts->pieces.size(); ++i) {
        const auto &p = extra.parts->pieces[i];
        const uint32_t like = p.levels >> 8 & 0xFF;
        const bool too_early = (p.levels >> 19 & 1) != 0 && &extra == &g_strained && battle_damage::openings().head[2] <= 0;
        if ((p.levels >> number & 1) == 0 || like > original_count || too_early) {
            continue;
        }
        const auto *from = like != 0 ? level.list[like - 1].section : pattern;
        if (from->Material == nullptr || from->m_stride != STRIDE) {
            continue;
        }
        auto &own = level.face[i];
        std::memcpy(own.material + 8, reinterpret_cast<const void *>(from->Material), material::SIZE);
        const auto copy = reinterpret_cast<uint32_t>(own.material + 8);
        if (like == 0) {
            mem<uint32_t>(copy + material::SHADER) = textured;
            mem<nglTexture *>(copy + material::TEXTURE) = extra.texture;
            if (g_soft != nullptr) {
                mem<nglTexture *>(copy + material::SPHERE) = g_soft;
                mem<int>(copy + material::INK) = 1;
                mem<int>(copy + material::HIGHLIGHT) = 1;
            }
            for (int c = 0; c < 3; ++c) {
                mem<float>(copy + material::TINT + c * 4) = tint;
            }
            // The coordinates of the hem lie on a white spot of face.dds
            if ((p.levels >> 17 & 1) != 0) {
                // This value is no colour, only the share of the light from all sides: in the sun the hem would be white.
                // So its colour goes into the texture.
                const uint32_t color = extra.collar != 0 ? extra.collar : 0x1E1C24;
                const bool painted = face_expression::paint_hem(reinterpret_cast<IDirect3DTexture9 *>(extra.texture->DXTexture), color);
                for (int c = 0; c < 3; ++c) {
                    mem<float>(copy + material::TINT + c * 4) = painted ? face_expression::HEM_TINT : static_cast<float>(color >> (16 - c * 8) & 0xFF) / 255.0f;
                }
            }
            mem<int>(copy + material::OUTLINE) = (p.levels >> 16 & 1) != 0 ? 0 : 1;
        }
        own.section = *from;
        own.section.Material = reinterpret_cast<nglMaterialBase *>(copy);
        own.section.NBones = static_cast<int>(p.bones.size());
        own.section.BonesIdx = const_cast<uint16_t *>(p.bones.data());
        own.section.m_primitiveType = D3DPT_TRIANGLELIST;
        own.section.m_indices = nullptr;
        own.section.m_indexBuffer = p.indices;
        own.section.NIndices = static_cast<int>(p.index_count);
        own.section.NVertices = static_cast<int>(p.vertex_count);
        own.section.field_3C.getVertexBuffer() = p.vertices;
        face_expression::shape(p.vertices);
        level.list[count++] = {level.list[0].kind, &own.section};
    }
    return count;
}

// A figure in its original look with a head or a backpack. Result: number of sections, 0 = leave this level as it is
uint32_t add_to_original(nglMesh *mesh, uint32_t number, level_t &level, const extra_t &extra, uint32_t textured, float tint)
{
    const auto count = section_count(mesh);
    if (count == 0 || count > MAX_SECTIONS || extra.parts->highest_bone >= mem<uint32_t>(reinterpret_cast<uint32_t>(mesh) + 0x10)) {
        return 0;
    }
    auto *original = section_list(mesh);
    for (const auto &c : extra.parts->covers) {
        if (c.level != number) {
            continue;
        }
        const auto *s = c.section < count ? original[c.section].section : nullptr;
        if (s == nullptr || static_cast<uint32_t>(s->NVertices) != c.vertex_count || static_cast<uint32_t>(s->NIndices) != c.old_indices ||
            s->m_stride != STRIDE || s->field_4C != 0 || s->StartIndex != 0 || s->m_indexBuffer == nullptr) {
            return 0;
        }
    }
    level.sections.resize(std::max<size_t>(level.sections.size(), count));
    level.list.resize(std::max<size_t>(level.list.size(), count + MAX_PARTS + MAX_FACE_PARTS + MAX_STRANDS + MAX_SHOOTERS));
    std::copy(original, original + count, level.list.begin());
    for (const auto &c : extra.parts->covers) {
        if (c.level == number) {
            auto &own = level.sections[c.section];
            own.section = *original[c.section].section;
            own.section.m_primitiveType = D3DPT_TRIANGLELIST;
            own.section.m_indices = nullptr;
            own.section.m_indexBuffer = c.indices;
            own.section.NIndices = static_cast<int>(c.index_count);
            level.list[c.section].section = &own.section;
        }
    }
    return add_extra(level, number, count, count, extra, textured, tint);
}

// Peter in his everyday clothes: only the nearest level of detail has a face. Its pieces get buffers of their own that can
// move. count = sections so far, 0 = the list is not ours yet. Result: number of sections, 0 = leave it as it is
uint32_t animate_face(nglMesh *mesh, level_t &level, uint32_t count)
{
    const auto original_count = section_count(mesh);
    if (original_count == 0 || original_count > MAX_SECTIONS) {
        return count;
    }
    level.sections.resize(std::max<size_t>(level.sections.size(), original_count));
    level.list.resize(std::max<size_t>(level.list.size(), original_count + MAX_PARTS + MAX_FACE_PARTS));
    auto *original = section_list(mesh);
    if (!level.face_tried) {
        level.face_tried = true;
        for (uint32_t i = 0; i < original_count; ++i) {
            auto *s = original[i].section;
            auto &own = level.sections[i];
            auto *source = s->field_3C.getVertexBuffer();
            const UINT size = static_cast<UINT>(s->NVertices) * STRIDE;
            void *from = nullptr;
            void *to = nullptr;
            if (own.vertices != nullptr || s->m_stride != STRIDE || s->field_4C != 0 || s->NVertices <= 0 || source == nullptr ||
                FAILED(IDirect3DVertexBuffer9_Lock(source, 0, size, &from, D3DLOCK_READONLY)) || from == nullptr) {
                continue;
            }
            const auto *data = static_cast<const uint8_t *>(from);
            if (face_expression::knows(data, static_cast<uint32_t>(s->NVertices)) &&
                SUCCEEDED(IDirect3DDevice9_CreateVertexBuffer(g_Direct3DDevice, size, 0, 0, D3DPOOL_MANAGED, &own.vertices, nullptr)) &&
                SUCCEEDED(IDirect3DVertexBuffer9_Lock(own.vertices, 0, size, &to, 0)) && to != nullptr) {
                std::memcpy(to, data, size);
                IDirect3DVertexBuffer9_Unlock(own.vertices);
                face_expression::add_piece(own.vertices, data, static_cast<uint32_t>(s->NVertices));
                level.has_face = true;
            }
            IDirect3DVertexBuffer9_Unlock(source);
        }
        log_line("Peter's own face: %s", level.has_face ? "can move" : "not known");
    }
    if (!level.has_face) {
        return count;
    }
    if (count == 0) {
        std::copy(original, original + original_count, level.list.begin());
        count = original_count;
    }
    for (uint32_t i = 0; i < original_count; ++i) {
        auto &own = level.sections[i];
        if (own.vertices == nullptr) {
            continue;
        }
        if (level.list[i].section != &own.section) {
            own.section = *level.list[i].section;
            level.list[i].section = &own.section;
        }
        own.section.field_3C.getVertexBuffer() = own.vertices;
        face_expression::shape(own.vertices);
    }
    return count;
}

const cover_t *lens_cover(const parts_t &face, uint32_t number, uint32_t section, const nglMeshSection &s)
{
    if (s.m_stride != STRIDE || s.field_4C != 0 || s.StartIndex != 0 || s.m_indexBuffer == nullptr) {
        return nullptr;
    }
    const auto it = std::find_if(face.covers.begin(), face.covers.end(), [&](const cover_t &c) {
        return c.level == number && c.section == section && c.vertex_count == static_cast<uint32_t>(s.NVertices);
    });
    return it != face.covers.end() ? &*it : nullptr;
}

// ---------------------------------------------------------------------------------------------
// Battle damage (battle_damage.cpp): what the figure needs to be drawn with openings. Every section gets the coordinates
// of the atlas as second ones, because the texture of the game uses the same place for left and right.

atlas_t g_lens_atlas;
std::string g_lens_atlas_path;
atlas_t g_body_atlas;  // of a costume with a model of its own
std::string g_body_atlas_path;

bool is_lens(const nglMeshSection *s)
{
    const auto *name = s->MaterialName;
    return name != nullptr && _strnicmp(name->to_string(), "eye", 3) == 0;
}

bool is_tooth(const nglMeshSection *s)
{
    const auto *name = s->MaterialName;
    if (name != nullptr) {
        for (const char *start : {"teeth", "mouth", "no_outline"}) {
            if (_strnicmp(name->to_string(), start, std::strlen(start)) == 0) {
                return true;
            }
        }
    }
    return false;
}

bool fill_torn(nglMeshSection *s, const atlas_section_t &a, torn_section_t &t, bool with_indices)
{
    const UINT size = a.vertices * STRIDE;
    void *from = nullptr;
    void *to = nullptr;
    void *spots = nullptr;
    auto *source = s->field_3C.getVertexBuffer();
    if (FAILED(IDirect3DDevice9_CreateVertexBuffer(g_Direct3DDevice, size, 0, 0, D3DPOOL_MANAGED, &t.plain, nullptr)) ||
        FAILED(IDirect3DDevice9_CreateVertexBuffer(g_Direct3DDevice, a.vertices * 8, 0, 0, D3DPOOL_MANAGED, &t.spots, nullptr)) ||
        FAILED(IDirect3DVertexBuffer9_Lock(source, 0, a.old_vertices * STRIDE, &from, D3DLOCK_READONLY)) || from == nullptr) {
        return false;
    }
    const bool one = SUCCEEDED(IDirect3DVertexBuffer9_Lock(t.plain, 0, size, &to, 0)) && to != nullptr;
    const bool two = SUCCEEDED(IDirect3DVertexBuffer9_Lock(t.spots, 0, a.vertices * 8, &spots, 0)) && spots != nullptr;
    for (uint32_t v = 0; one && two && v < a.vertices; ++v) {
        const auto *in = a.vertex_data + v * 3;
        std::memcpy(static_cast<uint8_t *>(to) + v * STRIDE, static_cast<const uint8_t *>(from) + in[0] * STRIDE, STRIDE);
        static_cast<float *>(spots)[v * 2] = in[1] / 65535.0f;
        static_cast<float *>(spots)[v * 2 + 1] = in[2] / 65535.0f;
    }
    if (one) {
        IDirect3DVertexBuffer9_Unlock(t.plain);
    }
    if (two) {
        IDirect3DVertexBuffer9_Unlock(t.spots);
    }
    IDirect3DVertexBuffer9_Unlock(source);
    t.vertex_count = a.vertices;
    t.index_count = a.indices;
    t.lens = is_lens(s);
    t.tooth = is_tooth(s);
    return one && two && (!with_indices || fill_indices(reinterpret_cast<const uint8_t *>(a.index_data), a.indices, a.vertices, t.indices));
}

// Once for every mesh, as soon as the player is seen with it
// own_model: body.atlas of a costume with a model of its own, "" = the plain figure
// known: wearer() is already this figure. Before that it is still the hero of the last fight, his eyes do not fit
bool prepare_torn(nglMesh *mesh, figure_mesh_t &entry, const std::string &own_model, bool known = true)
{
    if (std::none_of(entry.levels.begin(), entry.levels.end(), [](const level_t &l) { return l.torn_step == 0; })) {
        return entry.levels[0].torn_step >= 2;
    }
    const bool own = !own_model.empty();
    if (own && g_body_atlas_path != own_model) {
        g_body_atlas = {};
        g_body_atlas_path = own_model;
        read_atlas(g_body_atlas, own_model, own_model.c_str());
    }
    if (!own && entry.atlas < 0) {
        return false;
    }
    const auto &atlas = own ? g_body_atlas : atlas_of(entry.atlas);
    // Eyes, gums and teeth. The second model of Venom counts them differently
    std::string lens_path = own || !known ? std::string{} : battle_damage::find_file(battle_damage::wearer(), (std::string{"lens_"} + ATLASES[entry.atlas].name + ".atlas").c_str());
    lens_path = lens_path.empty() && known ? battle_damage::find_file(battle_damage::wearer(), "lens.atlas") : lens_path;
    lens_path = lens_path.empty() ? battle_damage::set_folder("cloth") + "lens.atlas" : lens_path;
    if (g_lens_atlas_path != lens_path) {
        g_lens_atlas = {};
        g_lens_atlas_path = lens_path;
    }
    read_atlas(g_lens_atlas, lens_path, "lens");
    const auto &lens = g_lens_atlas;
    for (uint32_t l = 0; l < entry.levels.size(); ++l) {
        auto &level = entry.levels[l];
        if (level.torn_step != 0) {
            continue;
        }
        level.torn_step = 1;
        if (own ? atlas.sections.empty() : !level.usable) {
            continue;
        }
        level.sections.resize(std::max(level.sections.size(), level.buffers.size()));
        level.list.resize(std::max<size_t>(level.list.size(), level.buffers.size() + MAX_PARTS + MAX_FACE_PARTS + MAX_STRANDS + MAX_SHOOTERS));
        level.torn.resize(level.buffers.size());
        bool good = true;
        for (const auto *from : {&atlas, &lens}) {
            if (own && from == &lens) {
                continue;
            }
            for (const auto &a : from->sections) {
                if (a.lod != l || a.index >= level.torn.size() || level.torn[a.index].plain != nullptr) {
                    continue;
                }
                auto *s = section_list(level_mesh(mesh, l))[a.index].section;
                good = good && checksum_fits(s, a) && fill_torn(s, a, level.torn[a.index], own || from == &lens);
            }
        }
        level.torn_step = good ? 2 : 1;
        log_line("level %u %s for the battle damage", static_cast<unsigned>(l), good ? "ready" : "not usable");
    }
    return entry.levels[0].torn_step >= 2;
}

// strands.mesh: bits 20 and 21 of "levels" name the level a piece belongs to, 0 = always. Only what is open or still
// closing is drawn. They are figures without an outline of their own, look_scene.cpp knows them by torn.strands
uint32_t add_strands(level_t &level, uint32_t number, uint32_t count, uint32_t original_count)
{
    const nglMeshSection *pattern = nullptr;
    for (uint32_t i = 0; i < original_count && pattern == nullptr; ++i) {
        const auto *s = level.list[i].section;
        const auto from = reinterpret_cast<uint32_t>(s->Material);
        pattern = s->m_stride == STRIDE && from != 0 && is_figure_shader(mem<uint32_t>(from + material::SHADER), false) ? s : nullptr;
    }
    const auto &pieces = g_strands.parts->pieces;
    for (size_t i = 0; pattern != nullptr && i < pieces.size() && i < level.strands.size(); ++i) {
        const auto &p = pieces[i];
        if ((p.levels >> number & 1) == 0 || !battle_symbiote::is_piece_open(p.levels)) {
            continue;
        }
        auto &own = level.strands[i];
        std::memcpy(own.material + 8, reinterpret_cast<const void *>(pattern->Material), material::SIZE);
        const auto copy = reinterpret_cast<uint32_t>(own.material + 8);
        mem<int>(copy + material::OUTLINE) = 0;
        own.section = *pattern;
        own.section.Material = reinterpret_cast<nglMaterialBase *>(copy);
        own.section.NBones = static_cast<int>(p.bones.size());
        own.section.BonesIdx = const_cast<uint16_t *>(p.bones.data());
        own.section.m_primitiveType = D3DPT_TRIANGLELIST;
        own.section.m_indices = nullptr;
        own.section.m_indexBuffer = p.indices;
        own.section.NIndices = static_cast<int>(p.index_count);
        own.section.NVertices = static_cast<int>(p.vertex_count);
        own.section.field_3C.getVertexBuffer() = p.vertices;
        level.list[count++] = {level.list[0].kind, &own.section};

        battle_damage::section_t torn;
        torn.vertices = p.vertices;
        torn.kind = battle_damage::wearer().kind;
        torn.strands = true;
        torn.tint = mem<float>(copy + material::TINT);
        battle_damage::add_section(torn);
    }
    return count;
}

// Web shooters, see webshooters.h. They follow after everything else, whatever is drawn below them. count 0 = this level is
// the original so far. They are no part of the battle damage: metal and plastic stay whole.
uint32_t add_shooters(nglMesh *mesh, level_t &level, uint32_t number, uint32_t count, uint32_t textured)
{
    const auto original_count = section_count(mesh);
    if (original_count == 0 || original_count > MAX_SECTIONS || g_shooters.parts->highest_bone >= mem<uint32_t>(reinterpret_cast<uint32_t>(mesh) + 0x10)) {
        return count;
    }
    auto *original = section_list(mesh);
    const nglMeshSection *pattern = nullptr;
    for (uint32_t i = 0; i < original_count; ++i) {
        const auto *s = original[i].section;
        const auto from = reinterpret_cast<uint32_t>(s->Material);
        if (s->m_stride == STRIDE && from != 0 && is_figure_shader(mem<uint32_t>(from + material::SHADER), false) && mem<int>(from + material::EYE) == 0) {
            pattern = s;
            break;
        }
    }
    if (pattern == nullptr) {
        return count;
    }
    level.list.resize(std::max<size_t>(level.list.size(), std::max(count, original_count) + MAX_PARTS + MAX_FACE_PARTS + MAX_STRANDS + MAX_SHOOTERS));
    const uint32_t before = count;
    if (count == 0) {
        std::copy(original, original + original_count, level.list.begin());
        count = original_count;
    }
    bool added = false;
    const auto &pieces = g_shooters.parts->pieces;
    for (size_t i = 0; i < pieces.size() && i < level.shooters.size(); ++i) {
        const auto &p = pieces[i];
        if ((p.levels >> number & 1) == 0) {
            continue;
        }
        auto &own = level.shooters[i];
        std::memcpy(own.material + 8, reinterpret_cast<const void *>(pattern->Material), material::SIZE);
        const auto copy = reinterpret_cast<uint32_t>(own.material + 8);
        mem<uint32_t>(copy + material::SHADER) = textured;
        mem<nglTexture *>(copy + material::TEXTURE) = g_shooters.texture;
        if (g_soft != nullptr) {
            mem<nglTexture *>(copy + material::SPHERE) = g_soft;
            mem<int>(copy + material::INK) = 1;
            mem<int>(copy + material::HIGHLIGHT) = 1;
        }
        mem<int>(copy + material::OUTLINE) = 1;
        for (int c = 0; c < 3; ++c) {
            mem<float>(copy + material::TINT + c * 4) = ORIGINAL_TINT[SPIDER];
        }
        own.section = *pattern;
        own.section.Material = reinterpret_cast<nglMaterialBase *>(copy);
        own.section.NBones = static_cast<int>(p.bones.size());
        own.section.BonesIdx = const_cast<uint16_t *>(p.bones.data());
        own.section.m_primitiveType = D3DPT_TRIANGLELIST;
        own.section.m_indices = nullptr;
        own.section.m_indexBuffer = p.indices;
        own.section.NIndices = static_cast<int>(p.index_count);
        own.section.NVertices = static_cast<int>(p.vertex_count);
        own.section.field_3C.getVertexBuffer() = p.vertices;
        level.list[count++] = {level.list[0].kind, &own.section};
        added = true;
    }
    return added ? count : before;
}

// Small pieces of cloth at the places the files name, each moves with the nearest point of the figure until it flies off
void add_scraps(figure_mesh_t &entry)
{
    int count = 0;
    const auto *places = battle_damage::places(count);
    const auto level = std::find_if(entry.levels.begin(), entry.levels.end(), [](const level_t &l) { return l.torn_step >= 2 && l.torn_scraps != battle_damage::version(); });
    if (count == 0 || battle_damage::rules().scraps == 0 || level == entry.levels.end()) {
        return;
    }
    level->torn_scraps = battle_damage::version();
    for (auto &t : level->torn) {
        release(t.scraps);
        t.scrap_count = 0;
    }

    struct found_t {
        float distance = 1e9f;
        size_t section = 0;
        uint8_t vertex[STRIDE]{};
        float spot[2]{};
    };
    std::vector<found_t> found(static_cast<size_t>(count));
    for (size_t i = 0; i < level->torn.size(); ++i) {
        void *data = nullptr;
        auto &t = level->torn[i];
        if (t.plain == nullptr || t.lens || t.tooth ||
            FAILED(IDirect3DVertexBuffer9_Lock(t.plain, 0, 0, &data, D3DLOCK_READONLY)) || data == nullptr) {
            continue;
        }
        // Suits have their texture in the atlas, a costume with a model of its own where the game has it
        void *spots = nullptr;
        const bool in_atlas = entry.figure != FIGURE_COUNT && SUCCEEDED(IDirect3DVertexBuffer9_Lock(t.spots, 0, 0, &spots, D3DLOCK_READONLY)) && spots != nullptr;
        for (uint32_t v = 0; v < t.vertex_count; ++v) {
            const auto *in = static_cast<const uint8_t *>(data) + v * STRIDE;
            const auto *p = reinterpret_cast<const float *>(in);
            for (size_t k = 0; k < found.size(); ++k) {
                const auto *q = places[k].position;
                const float d = (p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]);
                if (d < found[k].distance) {
                    found[k].distance = d;
                    found[k].section = i;
                    std::memcpy(found[k].vertex, in, STRIDE);
                    std::memcpy(found[k].spot, in_atlas ? static_cast<const uint8_t *>(spots) + v * 8 : in + 24, 8);
                }
            }
        }
        if (in_atlas) {
            IDirect3DVertexBuffer9_Unlock(t.spots);
        }
        IDirect3DVertexBuffer9_Unlock(t.plain);
    }

    // Where clothes lie over the body, the scraps have their colour
    std::vector<float> nearest(found.size(), 0.06f * 0.06f);
    std::vector<uint8_t> worn(found.size(), 0);
    if (g_look.parts != nullptr && battle_damage::has_clothes()) {
        for (const auto &p : g_look.parts->pieces) {
            void *data = nullptr;
            if (p.vertices == nullptr || (p.levels & 1) == 0 || FAILED(IDirect3DVertexBuffer9_Lock(p.vertices, 0, 0, &data, D3DLOCK_READONLY)) || data == nullptr) {
                continue;
            }
            for (uint32_t v = 0; v < p.vertex_count; ++v) {
                const auto *in = static_cast<const float *>(data) + v * (STRIDE / 4);
                for (size_t k = 0; k < found.size(); ++k) {
                    const auto *q = places[k].position;
                    const float d = (in[0] - q[0]) * (in[0] - q[0]) + (in[1] - q[1]) * (in[1] - q[1]) + (in[2] - q[2]) * (in[2] - q[2]);
                    if (d < nearest[k]) {
                        nearest[k] = d;
                        worn[k] = 1;
                        std::memcpy(found[k].spot, in + 6, sizeof(found[k].spot));
                    }
                }
            }
            IDirect3DVertexBuffer9_Unlock(p.vertices);
        }
    }

    constexpr int PIECES = 1;  // at every place
    constexpr float CORNERS[6] = {0, 1, 2, 0, 2, 3};
    for (size_t i = 0; i < level->torn.size(); ++i) {
        std::vector<uint8_t> data;
        for (size_t k = 0; k < found.size(); ++k) {
            if (found[k].section != i || found[k].distance > 0.03f * 0.03f || (places[k].level > 3.5f && places[k].level < 50) || (places[k].level > 50 && worn[k] == 0)) {
                continue;
            }
            for (int piece = 0; piece < PIECES; ++piece) {
                const float chance = std::fmod(static_cast<float>(k * PIECES + static_cast<size_t>(piece)) * 0.6180339f, 1.0f);
                float more[4] = {places[k].level > 50 ? places[k].level - 100 : places[k].level, chance, 0.024f + 0.022f * std::fmod(chance * 7.13f, 1.0f), 0};
                for (const float corner : CORNERS) {
                    more[3] = corner + (worn[k] != 0 ? 4.0f : 0.0f);
                    const auto at = data.size();
                    data.resize(at + STRIDE + sizeof(more));
                    std::memcpy(&data[at], found[k].vertex, STRIDE);
                    std::memcpy(&data[at + 24], found[k].spot, sizeof(found[k].spot));
                    std::memcpy(&data[at + STRIDE], more, sizeof(more));
                }
            }
        }
        void *to = nullptr;
        auto &t = level->torn[i];
        if (data.empty() || FAILED(IDirect3DDevice9_CreateVertexBuffer(g_Direct3DDevice, static_cast<UINT>(data.size()), 0, 0, D3DPOOL_MANAGED, &t.scraps, nullptr))) {
            continue;
        }
        if (FAILED(IDirect3DVertexBuffer9_Lock(t.scraps, 0, 0, &to, 0)) || to == nullptr) {
            release(t.scraps);
            continue;
        }
        std::memcpy(to, data.data(), data.size());
        IDirect3DVertexBuffer9_Unlock(t.scraps);
        t.scrap_count = static_cast<uint32_t>(data.size() / (STRIDE + 16) / 3);
    }
}

// Sparks and splinters of armour (battle_armor.cpp): every place of points.bin moves with the nearest point of the figure or
// of what lies over it (shoulder plates, arms on the back)
struct metal_points_t {
    const void *owner = nullptr;  // torn_section_t or the vertex buffer of a piece of parts.mesh
    IDirect3DVertexBuffer9 *buffer = nullptr;
    uint32_t splinters = 0;  // triangles
    std::vector<int> sparks;
    std::vector<float> spark_vertices;  // 16 floats for each of them
};
std::vector<std::unique_ptr<metal_points_t>> g_metal_points;
uint32_t g_metal_version = 0;

void add_metal_points(const void *owner, const std::vector<std::pair<int, std::array<uint8_t, STRIDE>>> &found, const battle_damage::place_t *places)
{
    auto points = std::make_unique<metal_points_t>();
    points->owner = owner;
    std::vector<uint8_t> data;
    const auto add = [&](int place, const uint8_t *vertex) {
        const float chance = std::fmod(static_cast<float>(place) * 0.6180339f, 1.0f);
        for (const float corner : {0.0f, 1.0f, 2.0f, 0.0f, 2.0f, 3.0f}) {
            const float more[4] = {places[place].level, chance, 0.024f + 0.022f * std::fmod(chance * 7.13f, 1.0f), corner};
            const auto at = data.size();
            data.resize(at + STRIDE + sizeof(more));
            std::memcpy(&data[at], vertex, STRIDE);
            std::memcpy(&data[at + STRIDE], more, sizeof(more));
        }
    };
    for (const auto &[place, vertex] : found) {
        if (places[place].level < 20) {
            add(place, vertex.data());
            points->splinters += 2;
        }
    }
    for (const auto &[place, vertex] : found) {
        if (places[place].level > 20) {
            add(place, vertex.data());
            points->sparks.push_back(place);
            const auto *v = reinterpret_cast<const float *>(vertex.data());
            points->spark_vertices.insert(points->spark_vertices.end(), v, v + STRIDE / sizeof(float));
        }
    }
    void *to = nullptr;
    if (data.empty() || FAILED(IDirect3DDevice9_CreateVertexBuffer(g_Direct3DDevice, static_cast<UINT>(data.size()), 0, 0, D3DPOOL_MANAGED, &points->buffer, nullptr))) {
        return;
    }
    if (FAILED(IDirect3DVertexBuffer9_Lock(points->buffer, 0, 0, &to, 0)) || to == nullptr) {
        release(points->buffer);
        return;
    }
    std::memcpy(to, data.data(), data.size());
    IDirect3DVertexBuffer9_Unlock(points->buffer);
    log_line("metal: %u splinters, %u sparks", static_cast<unsigned>(points->splinters / 2), static_cast<unsigned>(points->sparks.size()));
    g_metal_points.push_back(std::move(points));
}

void prepare_metal(figure_mesh_t &entry)
{
    static const figure_mesh_t *s_entry = nullptr;
    const auto kind = battle_damage::wearer().kind;
    const uint32_t version = kind == battle_damage::MIXED || kind == battle_damage::ARMOR ? battle_damage::version() : 0;
    if (g_metal_version == version && (version == 0 || s_entry == &entry)) {
        return;
    }
    for (auto &p : g_metal_points) {
        release(p->buffer);
    }
    g_metal_points.clear();
    g_metal_version = version;
    s_entry = &entry;
    int count = 0;
    const auto *places = battle_damage::places(count);
    if (version == 0 || count == 0) {
        return;
    }
    log_line("%d places for sparks and splinters", count);
    for (uint32_t l = 0; l < entry.levels.size(); ++l) {
        auto &level = entry.levels[l];
        struct source_t {
            const void *owner;
            IDirect3DVertexBuffer9 *vertices;
            uint32_t count;
            std::vector<std::pair<int, std::array<uint8_t, STRIDE>>> found;
        };
        std::vector<source_t> sources;
        for (const auto &t : level.torn) {
            if (t.plain != nullptr && !t.lens && !t.tooth) {
                sources.push_back({&t, t.plain, t.vertex_count, {}});
            }
        }
        if (g_look.parts != nullptr && battle_damage::has_armor_parts()) {
            for (const auto &p : g_look.parts->pieces) {
                if (p.vertices != nullptr && (p.levels >> l & 1) != 0) {
                    sources.push_back({p.vertices, p.vertices, p.vertex_count, {}});
                }
            }
        }
        std::vector<float> nearest(static_cast<size_t>(count), 0.04f * 0.04f);
        std::vector<size_t> source_of(static_cast<size_t>(count), sources.size());
        std::vector<std::array<uint8_t, STRIDE>> vertex_of(static_cast<size_t>(count));
        for (size_t i = 0; i < sources.size(); ++i) {
            void *data = nullptr;
            if (FAILED(IDirect3DVertexBuffer9_Lock(sources[i].vertices, 0, 0, &data, D3DLOCK_READONLY)) || data == nullptr) {
                continue;
            }
            for (uint32_t v = 0; v < sources[i].count; ++v) {
                const auto *in = static_cast<const uint8_t *>(data) + v * STRIDE;
                const auto *p = reinterpret_cast<const float *>(in);
                for (size_t k = 0; k < nearest.size(); ++k) {
                    const auto *q = places[k].position;
                    const float d = (p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]);
                    if (places[k].level > 10 && places[k].level < 30 && d < nearest[k]) {
                        nearest[k] = d;
                        source_of[k] = i;
                        std::memcpy(vertex_of[k].data(), in, STRIDE);
                    }
                }
            }
            IDirect3DVertexBuffer9_Unlock(sources[i].vertices);
        }
        for (size_t k = 0; k < nearest.size(); ++k) {
            if (source_of[k] < sources.size()) {
                sources[source_of[k]].found.emplace_back(static_cast<int>(k), vertex_of[k]);
            }
        }
        for (const auto &s : sources) {
            if (!s.found.empty()) {
                add_metal_points(s.owner, s.found, places);
            }
        }
    }
}

void tell_metal(battle_damage::section_t &torn, const void *owner)
{
    for (const auto &p : g_metal_points) {
        if (p->owner == owner) {
            torn.metal = p->buffer;
            torn.splinter_count = p->splinters;
            torn.spark_places = &p->sparks;
            torn.spark_vertices = p->spark_vertices.data();
            torn.picture = g_picture;
        }
    }
}

void tell_torn(const torn_section_t &t, const nglMeshSection &section, bool own_cloth, bool clothes = false)
{
    const auto material = reinterpret_cast<uint32_t>(section.Material);
    battle_damage::section_t torn;
    torn.vertices = const_cast<nglMeshSection &>(section).field_3C.getVertexBuffer();
    torn.spots = t.spots;
    torn.scraps = t.scraps;
    torn.scrap_count = t.scrap_count;
    torn.lens = t.lens;
    torn.tooth = t.tooth;
    torn.kind = battle_damage::wearer().kind;
    if (const auto *texture = g_look.cloth != nullptr ? g_look.cloth : g_look.body; texture != nullptr) {
        torn.worn = texture->DXTexture;
    }
    const auto shader = material != 0 ? mem<uint32_t>(material + material::SHADER) : 0;
    torn.blue = shader != 0 && mem<uint32_t>(shader) == SOLID_SHADER;
    torn.tint = material != 0 ? mem<float>(material + material::TINT) : 1;
    torn.own_cloth = own_cloth;
    if (clothes) {
        torn.clothes = true;
        torn.spot_offset = 24;
        torn.spot_stride = STRIDE;
    }
    tell_metal(torn, clothes ? static_cast<const void *>(torn.vertices) : &t);
    battle_damage::add_section(torn);
}

void use_buffers(nglMeshSection &s, IDirect3DVertexBuffer9 *vertices, IDirect3DIndexBuffer9 *indices, uint32_t vertex_count, uint32_t index_count)
{
    s.m_primitiveType = D3DPT_TRIANGLELIST;
    s.m_indices = nullptr;
    s.m_indexBuffer = indices;
    s.NIndices = static_cast<int>(index_count);
    s.NVertices = static_cast<int>(vertex_count);
    s.field_3C.getVertexBuffer() = vertices;
}

// The original look with vertices of our own. face: without the mask. Result: number of sections, 0 = leave this level as it is
uint32_t tear_original(nglMesh *mesh, uint32_t number, level_t &level, const extra_t *face, bool torn, bool strained, uint32_t textured, bool own_model)
{
    const auto count = section_count(mesh);
    if (level.torn_step < 2 || count != level.torn.size() || (!torn && face == nullptr)) {
        return 0;
    }
    auto *original = section_list(mesh);
    const auto bones = mem<uint32_t>(reinterpret_cast<uint32_t>(mesh) + 0x10);
    if (face != nullptr && face->parts->highest_bone >= bones) {
        return 0;
    }
    std::copy(original, original + count, level.list.begin());
    for (uint32_t i = 0; i < count; ++i) {
        const auto &t = level.torn[i];
        auto &own = level.sections[i];
        if (const auto *lens = face != nullptr && own.vertices == nullptr ? lens_cover(*face->parts, number, i, *original[i].section) : nullptr; lens != nullptr) {
            own.section = *original[i].section;
            use_buffers(own.section, own.section.field_3C.getVertexBuffer(), lens->indices, lens->vertex_count, lens->index_count);
            level.list[i].section = &own.section;
            continue;
        }
        if (t.plain == nullptr) {
            continue;
        }
        own.section = *original[i].section;
        use_buffers(own.section, t.plain, t.indices != nullptr ? t.indices : own.indices, t.vertex_count, t.index_count);
        if (face != nullptr && !t.lens) {
            for (const auto &c : face->parts->covers) {
                if (c.level == number && c.section == i && c.vertex_count == t.vertex_count) {
                    own.section.m_indexBuffer = c.indices;
                    own.section.NIndices = static_cast<int>(c.index_count);
                }
            }
        }
        level.list[i].section = &own.section;
        if (torn) {
            tell_torn(t, own.section, own_model);
        }
    }
    const auto *head = face != nullptr ? face : (strained && g_strained.parts->highest_bone < bones ? &g_strained : nullptr);
    return head != nullptr ? add_extra(level, number, count, count, *head, textured, 1) : count;
}

// A suit has been put on already, its sections only have to be known. Result: number of sections
uint32_t tear_suit(nglMesh *mesh, uint32_t number, level_t &level, uint32_t drawn, bool unmasked, bool strained, uint32_t textured)
{
    const auto count = section_count(mesh);
    if (level.torn_step < 2 || count != level.torn.size()) {
        return drawn;
    }
    for (uint32_t i = 0; i < count; ++i) {
        const auto &t = level.torn[i];
        auto &own = level.sections[i];
        if (t.plain == nullptr || (t.indices != nullptr && unmasked)) {
            continue;
        }
        if (level.list[i].section != &own.section) {
            own.section = *level.list[i].section;
            level.list[i].section = &own.section;
        }
        if (t.indices != nullptr) {
            use_buffers(own.section, t.plain, t.indices, t.vertex_count, t.index_count);
        }
        tell_torn(t, own.section, true);
    }
    // Clothes over the body, their texture coordinates lead to the pictures as well
    if (g_look.parts != nullptr && (battle_damage::has_clothes() || battle_damage::has_armor_parts())) {
        for (uint32_t i = count; i < drawn; ++i) {
            const auto *s = level.list[i].section;
            auto *vertices = const_cast<nglMeshSection *>(s)->field_3C.getVertexBuffer();
            const auto &pieces = g_look.parts->pieces;
            if (std::none_of(pieces.begin(), pieces.end(), [&](const piece_t &p) { return p.vertices == vertices; })) {
                continue;
            }
            torn_section_t t;
            t.spots = vertices;
            tell_torn(t, *s, true, true);
        }
    }
    const bool fits = strained && g_strained.parts->highest_bone < mem<uint32_t>(reinterpret_cast<uint32_t>(mesh) + 0x10);
    return fits ? add_extra(level, number, drawn, count, g_strained, textured, 1) : drawn;
}

bool g_burning = false;  // the figure that is being drawn has a flame instead of what is fixed to its head

// Copies of all sections of a level, with the textures of the suit. Result: number of sections
uint32_t dress(nglMesh *mesh, uint32_t number, level_t &level, uint32_t textured, figure_t figure, const suit_t &suit, const extra_t *face)
{
    const own_section_t *pattern = nullptr;
    const bool with_parts = g_look.parts != nullptr && g_look.parts->highest_bone < mem<uint32_t>(reinterpret_cast<uint32_t>(mesh) + 0x10);
    const auto count = section_count(mesh);
    auto *original = section_list(mesh);

    for (uint32_t i = 0; i < count; ++i) {
        level.list[i] = original[i];
        // The lenses are not in the atlas, they have no buffers of their own. Without the mask they would stay in front of
        // the face like goggles.
        // A costume with a head of its own hides them the same way, with covers in parts.mesh
        const auto *lenses = face != nullptr ? face->parts.get() : with_parts ? g_look.parts.get() : nullptr;
        if (const auto *lens = lenses != nullptr && level.sections[i].vertices == nullptr ? lens_cover(*lenses, number, i, *original[i].section) : nullptr; lens != nullptr) {
            auto &own = level.sections[i];
            own.section = *original[i].section;
            own.section.m_primitiveType = D3DPT_TRIANGLELIST;
            own.section.m_indices = nullptr;
            own.section.m_indexBuffer = lens->indices;
            own.section.NIndices = static_cast<int>(lens->index_count);
            level.list[i].section = &own.section;
            continue;
        }
        const auto from = reinterpret_cast<uint32_t>(original[i].section->Material);
        if (from == 0 || !is_figure_shader(mem<uint32_t>(from + material::SHADER), false)) {
            continue;
        }

        auto &own = level.sections[i];
        const bool body = own.vertices != nullptr && !own.part;
        nglTexture *texture = g_look.body;
        if (!body) {
            const auto *name = original[i].section->MaterialName;
            const bool eye = name != nullptr && std::strstr(name->to_string(), "eye") != nullptr;
            texture = eye ? g_look.eye : g_look.mouth;
            if (texture == nullptr) {
                continue;
            }
        }

        std::memcpy(own.material + 8, reinterpret_cast<const void *>(from), material::SIZE);
        const auto copy = reinterpret_cast<uint32_t>(own.material + 8);
        mem<nglTexture *>(copy + material::TEXTURE) = texture;
        mem<uint32_t>(copy + material::SHADER) = textured;
        own.section = *original[i].section;
        own.section.Material = reinterpret_cast<nglMaterialBase *>(copy);
        if (body) {
            for (int c = 0; c < 3; ++c) {
                mem<float>(copy + material::TINT + c * 4) = suit.tint[c] >= 0 ? suit.tint[c] : ORIGINAL_TINT[figure];
            }
            auto *sphere = suit.shade == 'i' ? g_ink : (suit.shade == 's' || suit.shade == 'm' ? g_soft : nullptr);
            if (sphere != nullptr) {
                mem<nglTexture *>(copy + material::SPHERE) = sphere;
                mem<int>(copy + material::INK) = 1;
                mem<int>(copy + material::HIGHLIGHT) = 1;
            }
            if (!suit.outline) {
                mem<int>(copy + material::OUTLINE) = 0;
            }
        }
        if (own.vertices != nullptr) {
            own.section.m_primitiveType = D3DPT_TRIANGLELIST;
            own.section.m_indices = nullptr;
            own.section.m_indexBuffer = own.indices;
            own.section.NIndices = static_cast<int>(own.index_count);
            own.section.NVertices = static_cast<int>(own.vertex_count);
            own.section.field_3C.getVertexBuffer() = own.vertices;
            if (body) {
                pattern = &own;
            }
            if (with_parts) {
                for (const auto &c : g_look.parts->covers) {
                    if (c.level == number && c.section == i && c.vertex_count == own.vertex_count && c.index_count <= own.index_count) {
                        own.section.m_indexBuffer = c.indices;
                        own.section.NIndices = static_cast<int>(c.index_count);
                    }
                }
            }
            for (const auto *covers : {face != nullptr ? face->parts.get() : nullptr, face != nullptr && with_parts ? face->joined.get() : nullptr}) {
                for (size_t k = 0; covers != nullptr && k < covers->covers.size(); ++k) {
                    const auto &c = covers->covers[k];
                    if (c.level == number && c.section == i && c.vertex_count == own.vertex_count) {
                        own.section.m_indexBuffer = c.indices;
                        own.section.NIndices = static_cast<int>(c.index_count);
                    }
                }
            }
        }
        level.list[i].section = &own.section;
    }
    const auto dressed = with_parts && pattern != nullptr ? add_parts(level, number, count, *pattern, face != nullptr, is_armless(figure, &suit)) : count;
    return face != nullptr ? add_extra(level, number, dressed, count, *face, textured, 1) : dressed;
}

bool in_cutscene()
{
    const auto scene = static_cast<uint32_t>(CDECL_CALL(0x007411C0));
    return scene != 0 && (mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2));
}

figure_t g_hero_figure = FIGURE_COUNT;
int g_test_index = -1;  // suit chosen with TestKey, -1 = none

struct {
    bool active = false;
    figure_t figure = FIGURE_COUNT;
    const suit_t *suit = nullptr;
} g_layers[LAYER_COUNT];

const suit_t *wanted(figure_t figure)
{
    for (int i = LAYER_COUNT - 1; i >= 0; --i) {
        if (g_layers[i].active && g_layers[i].figure == figure) {
            return g_layers[i].suit;
        }
    }
    if (g_test_index >= 0 && g_test_index < static_cast<int>(g_suits.size()) && g_suits[static_cast<size_t>(g_test_index)].figure == figure) {
        return &g_suits[static_cast<size_t>(g_test_index)];
    }
    if (!g_cfg.test_suit.empty() && g_test_index == -1) {
        for (const auto &suit : g_suits) {
            if (suit.figure == figure && (suit.id == g_cfg.test_suit || suit.key() == g_cfg.test_suit)) {
                return &suit;
            }
        }
    }
    return arena::is_session() ? arena_suit(figure) : equipped(figure);
}

int g_photo_mask = -1;  // in the photo mode: 1 = with, 0 = without mask, -1 = as it is kept for the costume
int g_photo_arms = -1;  // the same for the extra arms

std::string mask_key(const suit_t *suit)
{
    return suit != nullptr ? suit->key() : "spider/-";
}

int costume_worn();

// Files of the head for what is seen now, "" = the mask is on or there is none
std::string face_mesh(const suit_t *suit, bool original_figure, bool split)
{
    if (!is_unmasked(SPIDER, suit)) {
        return {};
    }
    return suit != nullptr && suit->costume >= 0 ? suit->folder + "unmasked.mesh"
                                                 : g_root + "_base\\" + (!original_figure ? "unmasked.mesh" : split ? "unmasked_torn.mesh" : "unmasked_original.mesh");
}

using add_mesh_t = void(__cdecl *)(nglMesh *, const void *, void *, void *);
add_mesh_t g_add_mesh = nullptr;

// The tentacles of Venom and Carnage are tubes the game builds for every figure on its own (tentacle_interface): the grey
// picture "shaded_tentacles" times the colour of the tube. Only the tubes of the player are touched, never the data of
// the figure, so a boss of the same kind keeps his colour. The fifth tube is the tongue with another picture.
//
// Below a mask that has drawn back is the face of a man, the long tongue would hang out of his mouth.
// A mask without a mouth has no tongue at all (Tongue=0).
void hide_tongue(uint32_t tube, bool closed)
{
    constexpr uint32_t LENGTH = 0xFC;  // polytube::max_length, read at every drawing; below 0 = no limit
    constexpr float NOTHING = 0.0005f;
    static uint32_t s_hidden = 0;
    static float s_length = -1.0f;
    auto &length = mem<float>(tube + LENGTH);
    if (closed || battle_damage::openings().head[2] > 0.3f) {
        if (length < 0.0f || length > NOTHING) {
            s_length = length;
            s_hidden = tube;
            length = NOTHING;
        }
    } else if (s_hidden == tube) {
        length = length < 0.0f || length > NOTHING ? length : s_length;
        s_hidden = 0;
    }
}

void color_tentacles(uint32_t player, const suit_t *suit)
{
    constexpr char PICTURE[] = "shaded_tentacles";
    constexpr uint32_t COLOR = 0x128;  // of a polytube, see its virtual function at 0x0048B8E0
    using has_t = bool(__fastcall *)(uint32_t);
    using get_t = uint32_t(__fastcall *)(uint32_t);
    const auto table = mem<uint32_t>(player);
    if (!reinterpret_cast<has_t>(mem<uint32_t>(table + 0x294))(player)) {
        return;
    }
    const auto tentacles = reinterpret_cast<get_t>(mem<uint32_t>(table + 0x298))(player);
    const auto infos = tentacles != 0 ? mem<uint32_t>(tentacles + 0x1C) : 0;
    const auto tubes = tentacles != 0 ? mem<uint32_t>(tentacles + 0x24) : 0;
    if (infos == 0 || tubes == 0) {
        return;
    }
    int number = 0;
    for (uint32_t i = 0; i < mem<uint16_t>(tentacles + 0x20); ++i) {
        const auto info = infos + i * 0x4C;
        const auto tube = mem<uint32_t>(tubes + i * 4);
        if (tube == 0) {
            continue;
        }
        if (_strnicmp(&mem<char>(info + 0x10), PICTURE, sizeof(PICTURE) - 1) != 0) {
            hide_tongue(tube, suit != nullptr && !suit->tongue);
            continue;
        }
        if (!g_cfg.tentacles) {
            continue;
        }
        const auto own = suit != nullptr ? suit->tentacles[number % 2] : 0;
        mem<uint32_t>(tube + COLOR) = own != 0 ? own : mem<uint32_t>(info);
        ++number;
    }
    static const suit_t *s_logged = nullptr;
    if (number != 0 && s_logged != suit) {
        s_logged = suit;
        log_line("%d tentacles in the colour of %s", number, suit != nullptr ? suit->id.c_str() : "the original");
    }
}

// Only these have a coat or a cape. Trousers, bandages and armour also reach below the belt, but they lie on the body
bool hangs_loose(const suit_t *suit)
{
    return suit != nullptr && suit->figure == SPIDER && (suit->id == "noir" || suit->id == "arachknight");
}

// Clothes that hang loose are moved by motion.cpp, in a vertex buffer of its own
void move_cloth(nglMeshSection &section, nglMesh *mesh)
{
    if (!hangs_loose(g_look.suit)) {
        return;
    }
    auto *&buffer = section.field_3C.getVertexBuffer();
    for (const auto &p : g_look.parts->pieces) {
        if (p.vertices != buffer || p.vertex_count == 0) {
            continue;
        }
        void *data = nullptr;
        if (FAILED(IDirect3DVertexBuffer9_Lock(p.vertices, 0, 0, &data, D3DLOCK_READONLY)) || data == nullptr) {
            return;
        }
        void *indices = nullptr;
        if (FAILED(IDirect3DIndexBuffer9_Lock(p.indices, 0, 0, &indices, D3DLOCK_READONLY)) || indices == nullptr) {
            IDirect3DVertexBuffer9_Unlock(p.vertices);
            return;
        }
        void *moved = motion::cloth_buffer({p.vertices, static_cast<const uint8_t *>(data), p.vertex_count, p.bones.data(), static_cast<uint32_t>(p.bones.size()),
                                            mem<const float *>(reinterpret_cast<uint32_t>(mesh) + 0x14), static_cast<const uint16_t *>(indices), p.index_count});
        IDirect3DIndexBuffer9_Unlock(p.indices);
        IDirect3DVertexBuffer9_Unlock(p.vertices);
        if (moved != nullptr) {
            buffer = static_cast<IDirect3DVertexBuffer9 *>(moved);
        }
        return;
    }
}

void draw(add_mesh_t next, nglMesh *mesh, const void *matrix, void *params, void *shader_params)
{
    const auto player = hero();
    const bool is_player = player != 0 && mem<const void *>(player + 0x14) == matrix;
    if (mesh == nullptr || (!is_player && (!g_cfg.scenes || g_hero_figure == FIGURE_COUNT || !in_cutscene()))) {
        next(mesh, matrix, params, shader_params);
        return;
    }

    if (!is_player && !may_be(mesh, g_hero_figure)) {
        next(mesh, matrix, params, shader_params);
        return;
    }

    g_picture = mem<uint32_t>(0x00972904);
    empty_waste();
    auto &entry = recognise(mesh);
    entry.used = g_picture;
    if (is_player) {
        // The game draws the player a second time with a coarse mesh (ultimate_spiderman002). It is no other costume.
        static uint32_t s_known_picture = 0;
        if (entry.figure != FIGURE_COUNT) {
            s_known_picture = g_picture;
        } else if (g_hero_figure != FIGURE_COUNT && g_picture - s_known_picture <= 3) {
            next(mesh, matrix, params, shader_params);
            return;
        }
        g_hero_figure = entry.figure;
    }
    const suit_t *suit = entry.figure == g_hero_figure && entry.figure != FIGURE_COUNT ? wanted(entry.figure) : nullptr;
    if (suit != nullptr && (suit->broken || suit->costume >= 0)) {
        suit = nullptr;
    }
    if (is_player && (entry.figure == VENOM || entry.figure == CARNAGE)) {
        color_tentacles(player, suit);
    }
    // Other figures of a scene must not unload the textures of the player.
    const bool prepared = (suit != nullptr || is_player) && prepare_look(suit);
    // While the files are being read the last look stays, if it belongs to this figure.
    const bool ready = prepared && g_look.suit->figure == entry.figure;

    // Peter's head and the backpack. Only the player decides what is loaded.
    const suit_t *own_model = is_player && entry.figure == FIGURE_COUNT && costume_worn() >= 0 ? equipped(SPIDER) : nullptr;
    const suit_t *seen = ready ? g_look.suit : own_model;
    const bool spider = entry.figure == SPIDER || own_model != nullptr;
    const bool split = is_player && !ready && entry.figure == SPIDER && battle_damage::enabled() && prepare_torn(mesh, entry, {}, false);
    const auto head = spider ? face_mesh(seen, !ready, split) : std::string{};
    bool with_face = false;
    bool with_pack = false;
    if (spider) {
        static const uint32_t s_original = collar_of("original", {});
        g_face.collar = seen != nullptr ? seen->collar : s_original;
    }
    if (is_player) {
        with_face = prepare_extra(g_face, head, head.empty() ? head : g_root + "_base\\face.dds");
        const auto pack = own_model != nullptr && own_model->adds && g_cfg.parts ? own_model->folder : std::string{};
        with_pack = prepare_extra(g_pack, pack.empty() ? pack : pack + "parts.mesh", pack.empty() ? pack : pack + "parts.dds");
    } else {
        with_face = !head.empty() && g_face.mesh_path == head && g_face.ready();
    }
    // Web shooters belong to Spider-Man in every costume, also in scenes. Only the player decides what is loaded.
    const auto *shooter = spider && webshooters::is_on() ? webshooters::worn_with(seen) : nullptr;
    const auto shooter_mesh = shooter != nullptr ? webshooters::mesh_of(*shooter, seen) : std::string{};
    const bool with_shooters = is_player ? prepare_extra(g_shooters, shooter_mesh, shooter != nullptr ? webshooters::texture_of(*shooter, seen) : std::string{})
                                         : !shooter_mesh.empty() && g_shooters.mesh_path == shooter_mesh && g_shooters.ready();
    // Battle damage: only the player. His figure is replaced as long as something is open
    bool torn = false;
    bool with_strained = false;
    bool with_strands = false;
    if (is_player) {
        const suit_t *damaged = ready ? g_look.suit : own_model;
        const bool living = damaged == nullptr && (entry.figure == VENOM || entry.figure == CARNAGE);
        battle_damage::wearer_t w;
        w.hero = player;
        w.kind = prepared != ready || with_pack ? battle_damage::NONE
                 : damaged != nullptr ? static_cast<battle_damage::kind_t>(damaged->damage)
                 : living ? battle_damage::SYMBIOTE
                          : (split ? battle_damage::CLOTH : battle_damage::NONE);
        w.set = damaged != nullptr && !damaged->damage_set.empty() ? damaged->damage_set
                                                                  : battle_damage::default_set(w.kind, entry.figure == VENOM, entry.figure == CARNAGE);
        w.folder = damaged != nullptr ? damaged->folder : std::string{};
        w.key = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(damaged != nullptr ? static_cast<const void *>(damaged) : mesh));
        w.scene = in_cutscene();
        w.face = damaged == nullptr || damaged->damage_face;
        w.color = damaged != nullptr ? damaged->tentacles[0] : 0;
        w.line = damaged != nullptr ? damaged->damage_line : 0;

        // Meshes that belong to it: the head below the mask, in the version that fits below this mask, and strands
        static const suit_t *s_suit = nullptr;
        static std::string s_set, s_mesh, s_texture, s_strands;
        static int s_kind = -1;
        const bool below = battle_damage::enabled() && head.empty() && w.face;
        const int now = !battle_damage::enabled() ? 0 : w.kind * 2 + (below ? 1 : 0);
        if (s_suit != damaged || s_kind != now || s_set != w.set) {
            s_suit = damaged;
            s_kind = now;
            s_set = w.set;
            s_mesh = below ? battle_damage::find_file(w, "face.mesh") : "";
            s_texture = s_mesh.empty() ? "" : battle_damage::find_file(w, "face.dds");
            s_mesh = s_texture.empty() ? "" : s_mesh;
            s_strands = now != 0 && w.kind == battle_damage::SYMBIOTE ? battle_damage::find_file(w, "strands.mesh") : "";
        }
        torn = battle_damage::follow(w);
        with_strained = prepare_extra(g_strained, s_mesh, s_texture);
        with_strands = prepare_extra(g_strands, s_strands, {});
        // Everything is made as soon as the files are there, not at the moment of the first hit
        const bool prepared_torn = battle_damage::enabled() && battle_damage::ready(w.kind) && prepare_torn(mesh, entry, own_model != nullptr ? w.folder + "damage\\body.atlas" : std::string{});
        torn = torn && prepared_torn;
        with_strained = with_strained && torn && battle_damage::face_open();
        with_strands = with_strands && torn && battle_damage::rules().strands && modern_look_get_style() > 0;
        if (prepared_torn || split) {
            battle_damage::begin_sections(g_picture);
            add_scraps(entry);
            prepare_metal(entry);
        }
    }
    const bool own_torn = torn && own_model != nullptr;
    const bool own_face = own_model != nullptr && !with_face && !in_cutscene();
    if (is_player) {
        face_expression::follow(player, in_cutscene());
        if (with_face) {
            face_expression::mark(reinterpret_cast<IDirect3DTexture9 *>(g_face.texture->DXTexture));
        }
    }
    if (is_player) {
        prepare_flames(ready ? g_look.suit : nullptr);
    }
    g_burning = ready && !with_face && g_look.suit->flame.on && suit_flame::is_installed() && !g_flames_missing;
    if (is_player) {
        // for a renderer of a mod that draws the figure itself
        auto &state = *usm_look_state();
        state.wearing = (with_face ? 1u : 0u) | (with_pack ? 2u : 0u) | (with_shooters ? 4u : 0u) | (g_burning ? 8u : 0u);
        std::snprintf(state.suit, sizeof(state.suit), "%s", seen != nullptr ? seen->key().c_str() : "");
        std::snprintf(state.shooters, sizeof(state.shooters), "%s", with_shooters && shooter != nullptr ? shooter->id.c_str() : "");
        const auto &who = battle_damage::wearer();
        state.torn = battle_damage::level(false);
        state.torn_head = battle_damage::level(true);
        state.torn_flags = (battle_damage::is_closing() ? 1u : 0u) | (who.scene || !who.face ? 2u : 0u) | (battle_damage::has_jumped() ? 4u : 0u) | (battle_symbiote::whips_out() ? 8u : 0u);
        face_expression::copy_moods(state.face, static_cast<int>(std::size(state.face)));
        state.face_marks = static_cast<uint32_t>(face_expression::marks_step());
    }
    if (g_burning && g_flames != nullptr && params != nullptr) {
        const auto from = reinterpret_cast<uint32_t>(params);  // nglMeshParams: flags, number of bones, bones
        suit_flame::show(g_look.suit->flame, entry.figure, mem<const float *>(from + 8), mem<int>(from + 4), (mem<uint32_t>(from) & 4) != 0, static_cast<const float *>(matrix),
                         reinterpret_cast<IDirect3DTexture9 *>(g_flames->DXTexture), matrix);
    }
    if (!ready && !with_face && !with_pack && !torn && !own_face && !with_shooters) {
        next(mesh, matrix, params, shader_params);
        return;
    }

    auto textured = textured_shader(mesh);
    if (textured == 0 && mem<uint32_t>(PLAIN_PERSON_SHADER) == PERSON_SHADER) {
        textured = PLAIN_PERSON_SHADER;  // the black suit of the game has only sections without texture
    }
    if (ready && with_face) {
        join_covers(g_face, g_look.parts.get());
    }
    list_entry_t *originals[MAX_LEVELS]{};
    uint32_t original_counts[MAX_LEVELS]{};
    uint32_t counts[MAX_LEVELS]{};
    for (uint32_t l = 0; l < entry.levels.size(); ++l) {
        auto *m = level_mesh(mesh, l);
        if (textured == 0) {
            break;
        }
        if (split || own_torn) {
            counts[l] = tear_original(m, l, entry.levels[l], with_face ? &g_face : nullptr, torn, with_strained, textured, own_torn);
        } else if (ready) {
            const bool face_fits = with_face && g_face.parts->highest_bone < mem<uint32_t>(reinterpret_cast<uint32_t>(m) + 0x10);
            counts[l] = entry.levels[l].usable ? dress(m, l, entry.levels[l], textured, entry.figure, *g_look.suit, face_fits ? &g_face : nullptr) : 0;
            if (torn && counts[l] != 0) {
                counts[l] = tear_suit(m, l, entry.levels[l], counts[l], face_fits, with_strained, textured);
            }
        } else if (torn) {
            counts[l] = tear_original(m, l, entry.levels[l], nullptr, torn, with_strained, textured, false);
        } else {
            counts[l] = with_face ? add_to_original(m, l, entry.levels[l], g_face, textured, 1) : with_pack ? add_to_original(m, l, entry.levels[l], g_pack, textured, 0.706f) : 0;
            if (own_face && l == 0) {
                counts[l] = animate_face(m, entry.levels[l], counts[l]);
            }
        }
        if (counts[l] != 0 && with_strands && g_strands.parts->highest_bone < mem<uint32_t>(reinterpret_cast<uint32_t>(m) + 0x10)) {
            counts[l] = add_strands(entry.levels[l], l, counts[l], section_count(m));
        }
        if (with_shooters) {
            counts[l] = add_shooters(m, entry.levels[l], l, counts[l], textured);
        }
        if (counts[l] != 0) {
            originals[l] = section_list(m);
            original_counts[l] = section_count(m);
        }
    }
    for (uint32_t l = 0; l < entry.levels.size() && ready && g_look.parts != nullptr; ++l) {
        for (uint32_t i = 0; i < counts[l]; ++i) {
            move_cloth(*const_cast<nglMeshSection *>(entry.levels[l].list[i].section), level_mesh(mesh, l));
        }
    }
    if (is_player && ready && g_look.parts != nullptr && hangs_loose(g_look.suit)) {
        auto &state = *usm_look_state();
        for (const auto &p : g_look.parts->pieces) {
            state.cloth = motion::cloth_corners(p.vertices, state.cloth_n);
            if (state.cloth != nullptr) {
                break;  // the first piece that moves
            }
        }
    }
    for (uint32_t l = 0; l < entry.levels.size(); ++l) {
        if (originals[l] != nullptr) {
            auto *m = level_mesh(mesh, l);
            section_list(m) = entry.levels[l].list.data();
            mem<uint32_t>(reinterpret_cast<uint32_t>(m) + 8) = counts[l];
        }
    }
    next(mesh, matrix, params, shader_params);
    for (uint32_t l = 0; l < entry.levels.size(); ++l) {
        if (originals[l] != nullptr) {
            auto *m = level_mesh(mesh, l);
            section_list(m) = originals[l];
            mem<uint32_t>(reinterpret_cast<uint32_t>(m) + 8) = original_counts[l];
        }
    }
}

void __cdecl add_mesh(nglMesh *mesh, const void *matrix, void *params, void *shader_params)
{
    draw(g_add_mesh, mesh, matrix, params, shader_params);
}

// ---------------------------------------------------------------------------------------------
// Every step of the running game

using method_t = int(__fastcall *)(void *, void *);
method_t g_update = nullptr;
method_t g_after_load = nullptr;
method_t g_after_save = nullptr;

bool g_loaded = false;
bool g_saved = false;
DWORD g_next_check = 0;
DWORD g_started = 0;

int __fastcall after_load(void *self, void *)
{
    g_loaded = true;
    return g_after_load(self, nullptr);
}

int __fastcall after_save(void *self, void *)
{
    g_saved = true;
    return g_after_save(self, nullptr);
}

void follow_slot()
{
    const auto manager = save_manager();
    if (manager == 0 || (!g_loaded && !g_saved)) {
        return;
    }
    const int slot = mem<int>(manager + 0x4B8);
    const bool loaded = g_loaded;
    const bool saved = g_saved && !arena::is_session();
    g_loaded = g_saved = false;
    if (slot < 0 || slot >= 100) {
        return;
    }
    if (loaded) {
        webshooters::slot_loaded(slot);
        g_slot = slot;
        if (!arena::is_session()) {
            g_shown_slot = UNSAVED;
        }
        g_records.erase(UNSAVED);
        if (playthrough_records::take(g_records, slot, mod_events::playthrough_of(slot), mod_events::first_playthrough_of(slot))) {
            log_line("slot %d belongs to playthrough %u now, its own progress", slot, static_cast<unsigned>(record().playthrough));
        }
        if (g_test_wallet) {
            record().cents = g_cfg.test_tokens * 100;
        }
        g_next_check = GetTickCount() + 2000;
        log_line("savegame loaded: slot %d, %.2f tokens", slot, record().cents / 100.0);
    } else if (saved) {
        webshooters::slot_saved(slot);
        if (slot != g_slot) {
            playthrough_records::put(g_records, slot, record_t{record()}, mod_events::playthrough_saved(slot), mod_events::first_playthrough_of(slot));
            log_line("saved in slot %d, progress taken from %d", slot, g_slot);
            g_slot = slot;
        }
        g_records.erase(UNSAVED);
        save_progress();
    }
}

void test_helpers()
{
    static bool s_down = false;
    const bool down = g_cfg.test_key != 0 && (GetAsyncKeyState(g_cfg.test_key) & 0x8000) != 0;
    if (down && !s_down && g_hero_figure != FIGURE_COUNT) {
        // Original (-2), then all suits of the current figure
        int next = g_test_index < 0 ? 0 : g_test_index + 1;
        while (next < static_cast<int>(g_suits.size()) && g_suits[static_cast<size_t>(next)].figure != g_hero_figure) {
            ++next;
        }
        g_test_index = next < static_cast<int>(g_suits.size()) ? next : -2;
        log_line("test key: %s", g_test_index >= 0 ? g_suits[static_cast<size_t>(g_test_index)].key().c_str() : "equipped");
    }
    s_down = down;

    static bool s_bought = false;
    if (!s_bought && !g_cfg.test_buy.empty() && GetTickCount() - g_started > 8000) {
        s_bought = true;
        const auto *suit = find_key(g_cfg.test_buy);
        if (suit == nullptr) {
            log_line("TestBuy: %s is not there", g_cfg.test_buy.c_str());
        } else {
            const int before = tokens();
            const bool bought = unlock(*suit);
            const bool dressed = equip(suit->figure, suit);
            log_line("TestBuy: %s for %d: %s, tokens %d -> %d, equipped %d", suit->key().c_str(), suit->price, bought ? "unlocked" : "refused",
                     before, tokens(), dressed);
        }
    }
}

int __fastcall update(void *self, void *)
{
    const int result = g_update(self, nullptr);
    if (hero() == 0) {
        return result;
    }
    battle_armor::step();
    const auto now = GetTickCount();
    if (g_started == 0) {
        g_started = now;
        g_next_check = now + 3000;
    }
    follow_slot();
    const auto manager = save_manager();
    if (static_cast<int>(now - g_next_check) >= 0) {
        g_next_check = now + 1000;
        if (manager != 0 && !mem<bool>(manager + 0x4C2) && !arena::is_session()) {
            check_counters();
        }
    }
    keep_costume();
    test_helpers();
    return result;
}

// ---------------------------------------------------------------------------------------------
// Costumes of the game (Pause > Unlockables > Costumes of the original)

const char *costume_pack(int number)
{
    return mem<const char *>(0x009377B0 + static_cast<uint32_t>(number) * 4);
}

const char *hero_name()
{
    const auto *name = world() != 0 ? mem<const char *>(world() + 0x3E8) : nullptr;
    return name != nullptr ? name : "";
}

// Number of the costume the player has on, -1 = none. The plain Spider-Man is in the list of the game as well.
int costume_worn()
{
    for (int i = 0; i < COSTUME_COUNT; ++i) {
        if (i != 3 && hero() != 0 && _stricmp(hero_name(), costume_pack(i)) == 0) {
            return i;
        }
    }
    return -1;
}

const suit_t *costume(int number)
{
    // Several entries can use the same model, they differ by what is added to it.
    if (const auto *chosen = find(SPIDER, record().equipped[SPIDER]); chosen != nullptr && chosen->costume == number && is_unlocked(*chosen)) {
        return chosen;
    }
    const auto it = std::find_if(g_suits.begin(), g_suits.end(), [&](const suit_t &suit) { return suit.costume == number && !suit.adds; });
    return it != g_suits.end() ? &*it : nullptr;
}

// swap_hero_costume of the scripts puts the new figure into the world. Venom comes in the version that was chosen, except
// for a mission of the story, which keeps its own.
using add_player_t = int(__fastcall *)(void *, void *, void *);
add_player_t g_add_hero = nullptr;

bool mission_runs();

int __fastcall add_hero(void *self, void *, void *name)
{
    const char *text = mem<const char *>(reinterpret_cast<uint32_t>(name) + 8);
    const auto shared = mem<uint32_t>(0x00965EF0);
    const auto block = shared != 0 ? mem<uint32_t>(shared + 4) : 0;
    const bool story = block == 0 || std::abs(mem<float>(block + 0x1E4)) > 0.5f;  // g_enable_story
    const bool venom = text != nullptr && (_stricmp(text, VENOM_PACK) == 0 || _stricmp(text, VENOM_SPIDER_PACK) == 0);
    const bool free_city = !story && !mission_runs() && !arena::is_session();
    const char *model = venom && free_city ? venom_model() : nullptr;
    // Back from Venom or Carnage: the script brings the plain Spider-Man, the chosen costume may have a model of its own.
    // The page of the costumes names the figure it wants by itself, then he is Spider-Man already.
    if (text != nullptr && free_city && _stricmp(text, costume_pack(3)) == 0 && (g_hero_figure == VENOM || g_hero_figure == CARNAGE)) {
        const auto *suit = find(SPIDER, record().equipped[SPIDER]);
        model = suit != nullptr && suit->costume >= 0 && is_unlocked(*suit) ? costume_pack(suit->costume) : nullptr;
    }
    if (model == nullptr || _stricmp(text, model) == 0) {
        return g_add_hero(self, nullptr, name);
    }
    log_line("%s comes as %s", text, model);
    uint32_t other[4]{};  // mString
    using constructor_t = void *(__fastcall *)(void *, void *, const char *);
    using destructor_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<constructor_t>(0x00421100)(other, nullptr, model);
    const int result = g_add_hero(self, nullptr, other);
    reinterpret_cast<destructor_t>(0x004015C0)(other, nullptr);
    return result;
}

constexpr uint32_t SWITCH_NAME = 0xD0;  // of the mission manager: figure that comes next, steps 0..3
constexpr uint32_t SWITCH_STEP = 0xF0;

bool mission_runs()
{
    const auto missions = mem<uint32_t>(0x00968518);
    return missions == 0 || mem<uint32_t>(missions + 0x3C) != 0 || mem<uint32_t>(missions + 0x40) != 0;
}

// The script of the city always brings back the plain Spider-Man, for example after Venom. Outside of missions the
// costume the player has chosen comes instead.
void keep_costume()
{
    const auto missions = mem<uint32_t>(0x00968518);
    if (missions == 0 || mem<int>(missions + SWITCH_STEP) < 0 || mission_runs() || arena::is_session()) {
        return;
    }
    auto *name = &mem<char>(missions + SWITCH_NAME);
    if (_stricmp(name, costume_pack(3)) != 0) {
        return;
    }
    const auto *suit = find(SPIDER, record().equipped[SPIDER]);
    if (suit != nullptr && suit->costume >= 0 && is_unlocked(*suit)) {
        std::strcpy(name, costume_pack(suit->costume));  // 32 characters, the longest name has 21
        log_line("Spider-Man returns in %s", name);
    }
}

// Script function bring_up_dialog_box_title(num, num, num, ...), here only for the message "costume unlocked" of
// handle_costume_unlocking: (22, 1, 175), then the number of arguments.
constexpr uint32_t DIALOG_SLOT = 0x0089BC34;
constexpr uint32_t DIALOG = 0x00673240;

bool __fastcall dialog_box(void *self, void *, uint32_t stack, int entry)
{
    auto &top = mem<float *>(stack + 0x184);
    const auto is = [&](int place, long number) { return std::lround(top[place]) == number; };
    if (entry == 0 && is(-1, 3) && is(-4, 22) && is(-3, 1) && is(-2, 175)) {
        top -= 4;
        *top++ = 0;  // answer of the player, the script drops it
        log_line("message about a costume left out");
        return true;
    }
    return reinterpret_cast<bool(__fastcall *)(void *, void *, uint32_t, int)>(DIALOG)(self, nullptr, stack, entry);
}

uint32_t call_target(uint32_t address)
{
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(address + 1), 4);
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + static_cast<uint32_t>(rel) : 0;
}

int parse_key(const std::string &text)
{
    if (text.size() >= 2 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 12 ? VK_F1 + number - 1 : 0;
    }
    return 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

std::string suit_t::key() const
{
    return std::string{FIGURE_NAMES[this->figure]} + "/" + this->id;
}

const std::vector<suit_t> &all()
{
    static const std::vector<suit_t> s_none;
    return g_installed ? g_suits : s_none;
}

const suit_t *find(figure_t figure, const std::string &id)
{
    for (const auto &suit : all()) {
        if (suit.figure == figure && suit.id == id) {
            return &suit;
        }
    }
    return nullptr;
}

bool is_spider_symbol(const suit_t *suit)
{
    return suit != nullptr && suit->costume == SPIDER_SYMBOL;
}

static const suit_t *spider_symbol()
{
    const auto it = std::find_if(g_suits.begin(), g_suits.end(), [](const suit_t &suit) { return is_spider_symbol(&suit); });
    return it != g_suits.end() ? &*it : nullptr;
}

const char *title(const suit_t *suit)
{
    if (is_spider_symbol(suit)) {
        return tr<"Spider Symbol", "Symbole d'araignée", "Original mit Spinne", "Símbolo de araña", "Simbolo del ragno">();
    }
    return suit != nullptr ? suit->name.c_str() : tr<"Original", "Original", "Original", "Original", "Originale">();
}

const char *venom_model()
{
    if (!g_installed || spider_symbol() == nullptr) {
        return nullptr;
    }
    const auto *suit = equipped(VENOM);
    return suit == nullptr ? VENOM_PACK : is_spider_symbol(suit) ? VENOM_SPIDER_PACK : nullptr;
}

int tokens()
{
    return record().cents / 100;
}

bool original_unlocks()
{
    return g_cfg.original_unlocks;
}

bool is_unlocked(const suit_t &suit)
{
    if (is_spider_symbol(&suit)) {
        return g_cfg.unlock_all || heroes::carnage_is_free();  // story finished
    }
    if (suit.costume >= 0 && g_cfg.original_unlocks) {
        return g_cfg.unlock_all || is_earned(suit);
    }
    return g_cfg.unlock_all || suit.price == 0 || record().unlocked.count(suit.key()) != 0;
}

bool pay(int price)
{
    auto &r = record();
    if (price < 0 || r.cents < price * 100) {
        return false;
    }
    r.cents -= price * 100;
    save_progress();
    return true;
}

bool unlock(const suit_t &suit)
{
    auto &r = record();
    if (is_unlocked(suit) || is_spider_symbol(&suit) || r.cents < suit.price * 100 || !rewards::feats_done(suit) || (suit.costume >= 0 && g_cfg.original_unlocks)) {
        return false;
    }
    r.cents -= suit.price * 100;
    r.unlocked.insert(suit.key());
    save_progress();
    log_line("unlocked %s for %d", suit.key().c_str(), suit.price);
    return true;
}

bool equip(figure_t figure, const suit_t *suit)
{
    if (figure < SPIDER || figure >= FIGURE_COUNT || (suit != nullptr && (suit->figure != figure || !is_unlocked(*suit)))) {
        return false;
    }
    record().equipped[figure] = suit != nullptr ? suit->id : figure == VENOM && spider_symbol() != nullptr ? "-" : "";
    save_progress();
    return true;
}

const suit_t *equipped(figure_t figure)
{
    if (figure < SPIDER || figure >= FIGURE_COUNT) {
        return nullptr;
    }
    if (figure == SPIDER) {
        if (const int number = costume_worn(); number >= 0) {
            return costume(number);
        }
    }
    const auto &id = record().equipped[figure];
    if (figure == VENOM && id.empty()) {
        return heroes::carnage_is_free() ? spider_symbol() : nullptr;  // as in the original
    }
    const auto *suit = id.empty() ? nullptr : find(figure, id);
    if (figure == SPIDER && suit != nullptr && suit->costume >= 0 && playing() == SPIDER) {
        return nullptr;  // not there yet, or the story has dressed him
    }
    return suit != nullptr && is_unlocked(*suit) ? suit : nullptr;
}

figure_t playing()
{
    // The mesh decides. A figure that is none of ours still has a name.
    if (is_visible()) {
        return g_hero_figure;
    }
    return carnage::is_active() ? CARNAGE : _strnicmp(hero_name(), "venom", 5) == 0 ? VENOM : SPIDER;
}

bool is_visible()
{
    return g_hero_figure != FIGURE_COUNT;
}

const wearing_t &wearing(figure_t figure)
{
    static wearing_t s_wearing[FIGURE_COUNT];
    auto &now = s_wearing[std::clamp(figure, SPIDER, CARNAGE)];
    const suit_t *suit = nullptr;
    // Clothes of the story: a figure of its own without an entry here
    if (g_installed && (figure != playing() || is_visible() || costume_worn() >= 0)) {
        suit = wanted(figure);
    }
    if (now.changes == 0 || now.id != (suit != nullptr ? suit->id : "")) {
        now.id = suit != nullptr ? suit->id : "";
        now.folder = suit != nullptr ? suit->folder : "";
        ++now.changes;
    }
    return now;
}

bool needs_other_model(figure_t figure, const suit_t *suit)
{
    if (figure == VENOM) {
        return playing() == VENOM && !arena::is_session() && spider_symbol() != nullptr && (suit == nullptr || is_spider_symbol(suit)) &&
               _stricmp(hero_name(), suit == nullptr ? VENOM_PACK : VENOM_SPIDER_PACK) != 0;
    }
    return figure == SPIDER && playing() == SPIDER && !arena::is_session() && (suit != nullptr ? suit->costume : -1) != costume_worn() &&
           (costume_worn() >= 0 || (suit != nullptr && suit->costume >= 0));
}

bool can_change_model()
{
    const auto missions = mem<uint32_t>(0x00968518);
    return !mission_runs() && mem<int>(missions + SWITCH_STEP) == -1 && !arena::is_session();
}

// The same as alternate_costumes at 0x00625FB0: set_hero_costume(str) of the city script brings the figure and keeps
// place and health. The name of the figure is part of the savegame.
bool change_model(const suit_t *suit)
{
    const auto script = mem<uint32_t>(0x0096BB50);
    if (!can_change_model() || script == 0) {
        return false;
    }
    using find_t = int(__cdecl *)(uint32_t, uint32_t, int);
    using prepare_t = void *(__cdecl *)(int, uint32_t);
    using text_t = bool(__cdecl *)(const char *);
    using start_t = bool(__cdecl *)(int);
    const bool venom = playing() == VENOM;
    // set_hero_costume also ends the wait for Venom's pursuit, which would never come back. Then only the figure is changed.
    const auto shared = mem<uint32_t>(0x00965EF0);
    const auto block = shared != 0 ? mem<uint32_t>(shared + 4) : 0;
    const bool pursuit = venom && block != 0 && std::abs(mem<float>(block + 0x214)) > 0.5f;  // g_enable_hot_pursuit
    const int function = reinterpret_cast<find_t>(0x0064E4F0)(to_hash(pursuit ? "set_hero(str)" : "set_hero_costume(str)"), mem<uint32_t>(script + 0x2C), 0);
    if (function < 0 || reinterpret_cast<prepare_t>(0x0064E520)(function, script) == nullptr) {
        log_line("set_hero_costume is not there");
        return false;
    }
    const auto *name = venom ? (is_spider_symbol(suit) ? VENOM_SPIDER_PACK : VENOM_PACK) : costume_pack(suit != nullptr && suit->costume >= 0 ? suit->costume : 3);
    reinterpret_cast<text_t>(0x0064E610)(name);
    log_line("figure changes to %s", name);
    return reinterpret_cast<start_t>(0x0064E740)(0);
}

void look_at_slot(int slot)
{
    g_shown_slot = slot >= 0 && slot < 100 ? slot : UNSAVED;
    webshooters::look_at_slot(g_shown_slot);
    if (g_shown_slot != UNSAVED) {
        playthrough_records::take(g_records, slot, mod_events::playthrough_of(slot), mod_events::first_playthrough_of(slot));
    }
}

bool take_reward(int &amount, bool &first)
{
    if (g_reward.cents < 100 || GetTickCount() - g_reward.last < 1500) {
        return false;
    }
    amount = g_reward.cents / 100;
    first = g_reward.first;
    g_reward.cents = first ? 0 : g_reward.cents % 100;
    return true;
}

std::vector<const suit_t *> unlocked(figure_t figure)
{
    // The photo mode cannot change the model: the original look is that of the Venom who is there
    const bool symbol = figure == VENOM && playing() == VENOM && _stricmp(hero_name(), VENOM_SPIDER_PACK) == 0;
    std::vector<const suit_t *> list{symbol ? spider_symbol() : nullptr};
    for (const auto &suit : all()) {
        if (suit.figure == figure && suit.costume < 0 && !suit.broken && is_unlocked(suit)) {
            list.push_back(&suit);
        }
    }
    return list;
}

const suit_t *neighbour(figure_t figure, const suit_t *from, int step)
{
    const auto list = unlocked(figure);
    const int count = static_cast<int>(list.size());
    const auto it = std::find(list.begin(), list.end(), from);
    const int at = it != list.end() ? static_cast<int>(it - list.begin()) : 0;
    return list[static_cast<size_t>(((at + step) % count + count) % count)];
}

void put_on(layer_t layer, figure_t figure, const suit_t *suit)
{
    if (suit == nullptr || is_spider_symbol(suit) || (suit->figure == figure && suit->costume < 0 && is_unlocked(*suit))) {
        g_layers[layer].active = true;
        g_layers[layer].figure = figure;
        g_layers[layer].suit = suit;
    }
}

void take_off(layer_t layer)
{
    if (layer == PHOTO) {
        battle_damage::set_photo_level(-1);
    }
    g_photo_mask = layer == PHOTO ? -1 : g_photo_mask;
    if (layer == PHOTO) {
        face_expression::set_photo_expression(face_expression::AUTO);
    }
    g_photo_arms = layer == PHOTO ? -1 : g_photo_arms;
    g_layers[layer].active = false;
}

const suit_t *worn(figure_t figure)
{
    return wanted(figure);
}

bool has_mask(figure_t figure, const suit_t *suit)
{
    static const bool s_files = exists(g_root + "_base\\unmasked.mesh") && exists(g_root + "_base\\unmasked_original.mesh") &&
                                exists(g_root + "_base\\unmasked_torn.mesh") && exists(g_root + "_base\\face.dds");
    return g_installed && g_cfg.masks && figure == SPIDER && s_files && (suit == nullptr || suit->mask);
}

bool is_unmasked(figure_t figure, const suit_t *suit)
{
    if (!has_mask(figure, suit)) {
        return false;
    }
    return g_photo_mask >= 0 ? g_photo_mask == 0 : record().unmasked.count(mask_key(suit)) != 0;
}

void set_unmasked(figure_t figure, const suit_t *suit, bool unmasked)
{
    if (!has_mask(figure, suit)) {
        return;
    }
    auto &list = record().unmasked;
    if (unmasked ? list.insert(mask_key(suit)).second : list.erase(mask_key(suit)) != 0) {
        save_progress();
    }
}

bool wears_mask_costume()
{
    return playing() == SPIDER && (is_visible() || costume_worn() >= 0) && has_mask(SPIDER, seen_suit());
}

const suit_t *seen_suit()
{
    const auto *suit = is_visible() ? wanted(SPIDER) : equipped(SPIDER);
    // In the arena a costume with a model of its own is not there, the original look is
    return suit != nullptr && ((is_visible() && suit->costume >= 0) || suit->broken) ? nullptr : suit;
}

void photo_mask(bool on)
{
    g_photo_mask = on ? 1 : 0;
}

bool has_arms(figure_t figure, const suit_t *suit)
{
    return g_installed && g_cfg.arms && g_cfg.parts && figure == SPIDER && suit != nullptr && suit->arms;
}

bool is_armless(figure_t figure, const suit_t *suit)
{
    if (!has_arms(figure, suit)) {
        return false;
    }
    return g_photo_arms >= 0 ? g_photo_arms == 0 : record().armless.count(suit->key()) != 0;
}

void set_armless(figure_t figure, const suit_t *suit, bool armless)
{
    if (!has_arms(figure, suit)) {
        return;
    }
    auto &list = record().armless;
    if (armless ? list.insert(suit->key()).second : list.erase(suit->key()) != 0) {
        save_progress();
    }
}

bool wears_arms_costume()
{
    return playing() == SPIDER && is_visible() && has_arms(SPIDER, seen_suit());
}

void photo_arms(bool on)
{
    g_photo_arms = on ? 1 : 0;
}

const suit_t *arena_suit(figure_t figure)
{
    if (figure < SPIDER || figure >= FIGURE_COUNT) {
        return nullptr;
    }
    const auto &id = record().arena[figure];
    const auto *suit = id.empty() ? equipped(figure) : find(figure, id);
    return suit != nullptr && suit->costume < 0 && is_unlocked(*suit) ? suit : nullptr;
}

bool choose_arena_suit(figure_t figure, const suit_t *suit)
{
    if (figure < SPIDER || figure >= FIGURE_COUNT || (suit != nullptr && (suit->figure != figure || suit->costume >= 0 || !is_unlocked(*suit)))) {
        return false;
    }
    record().arena[figure] = suit != nullptr ? suit->id : "-";
    save_progress();
    return true;
}

IDirect3DTexture9 *picture_of(icon_t &icon, const std::string &path, bool urgent)
{
    icon.used = mem<uint32_t>(0x00972904);
    if (icon.texture != nullptr) {
        return icon.texture->DXTexture;
    }
    AcquireSRWLockExclusive(&g_reader.lock);
    std::vector<uint8_t> data;
    const auto it = g_reader.icons.find(path);
    if (it != g_reader.icons.end()) {
        data = std::move(it->second);
        g_reader.icons.erase(it);
        icon.missing = data.empty();
    } else if (!icon.asked) {
        g_reader.icons_wanted.insert(urgent ? g_reader.icons_wanted.begin() : g_reader.icons_wanted.end(), path);
    }
    ReleaseSRWLockExclusive(&g_reader.lock);
    if (!icon.asked) {
        icon.asked = true;
        wake_reader();
    }
    if (!data.empty()) {
        // Place of a face in its preview, kept in the unused part of the header by previews.js
        if (data.size() > 128 && std::memcmp(data.data() + 32, "FACE", 4) == 0) {
            uint32_t place[4];
            std::memcpy(place, data.data() + 36, sizeof(place));
            for (int i = 0; i < 4; ++i) {
                icon.area[i] = static_cast<float>(std::min(place[i], 1024u)) / 1024;
            }
        }
        icon.texture = create_texture(path, std::move(data));
        icon.missing = icon.texture == nullptr;
    }
    return icon.texture != nullptr ? icon.texture->DXTexture : nullptr;
}

// Pictures of the original look lie in _base
std::string original_picture(const char *kind, figure_t figure)
{
    if (spider_symbol() != nullptr) {
        return g_root + "_base\\" + kind + "_" + FIGURE_NAMES[figure] + ".dds";
    }
    const auto holder = mem<uint32_t>(0x00965EEC);
    const auto block = holder != 0 ? mem<uint32_t>(holder + 4) : 0;
    const bool finished = block != 0 && mem<float>(block + 0x3C) > 0.5f;
    return g_root + "_base\\" + kind + "_" + (figure == VENOM && finished ? "venom_spider" : FIGURE_NAMES[figure]) + ".dds";
}

static std::string picture_path(const char *kind, figure_t figure, const suit_t *suit)
{
    return is_spider_symbol(suit) ? g_root + "_base\\" + kind + "_venom_spider.dds"
           : suit != nullptr      ? suit->folder + kind + ".dds"
                                  : original_picture(kind, figure);
}

// Without the mask: "icon_face" and "preview_face", made by work\wardrobe2\tools\previews.js
static std::string face_path(const char *kind, const suit_t *suit)
{
    return suit != nullptr ? suit->folder + kind + ".dds" : g_root + "_base\\" + kind + "_spider.dds";
}

// Without the extra arms: the same pictures once more with this ending, made by work\arms\tools\arms.js
constexpr const char *NO_ARMS = "_noarms";

IDirect3DTexture9 *icon_of(figure_t figure, const suit_t *suit)
{
    if (is_armless(figure, suit)) {
        const auto other = suit->folder + (is_unmasked(figure, suit) ? "icon_face" : "icon") + NO_ARMS + ".dds";
        if (auto *texture = picture_of(g_icons[other], other, true); texture != nullptr) {
            return texture;
        }
    }
    if (is_unmasked(figure, suit)) {
        const auto face = face_path("icon_face", suit);
        if (auto *texture = picture_of(g_icons[face], face, true); texture != nullptr) {
            return texture;
        }
    }
    const auto path = picture_path("icon", figure, suit);
    return picture_of(g_icons[path], path, false);
}

IDirect3DTexture9 *shape_of(const suit_t &suit)
{
    // The two kinds of Venom have the shape of the classic one
    const auto path = is_spider_symbol(&suit) ? g_root + "venom\\classic1988\\shape.dds" : suit.folder + "shape.dds";
    return picture_of(g_icons[path], path, false);
}

IDirect3DTexture9 *picture_at(const std::string &path, bool &missing, float (*area)[4])
{
    auto &icon = g_icons[path];
    auto *texture = picture_of(icon, path, true);
    missing = icon.missing;
    if (area != nullptr) {
        constexpr float WHOLE[4]{0, 0, 1, 1};
        const bool cut = icon.area[2] > 0 && icon.area[3] > 0;
        std::copy_n(cut ? icon.area : WHOLE, 4, *area);
    }
    return texture;
}

IDirect3DTexture9 *preview_of(figure_t figure, const suit_t *suit, bool &missing)
{
    auto path = picture_path("preview", figure, suit);
    if (has_arms(figure, suit)) {
        // The other picture is loaded as well, so the next press of the key shows it at once
        auto other = suit->folder + "preview" + NO_ARMS + ".dds";
        if (is_armless(figure, suit) && !g_previews[other].missing) {
            path.swap(other);
        }
        if (g_previews[path].texture != nullptr) {
            picture_of(g_previews[other], other, false);
        }
    }
    auto &preview = g_previews[path];
    auto *texture = picture_of(preview, path, true);
    missing = preview.missing;
    // 1.4 MB each: only the last ones stay
    constexpr size_t KEPT = 6;
    while (g_previews.size() > KEPT) {
        const auto oldest = std::min_element(g_previews.begin(), g_previews.end(), [](const auto &a, const auto &b) { return a.second.used < b.second.used; });
        if (oldest->first == path) {
            break;
        }
        AcquireSRWLockExclusive(&g_reader.lock);
        g_reader.icons.erase(oldest->first);
        ReleaseSRWLockExclusive(&g_reader.lock);
        throw_away(oldest->second.texture);
        g_previews.erase(oldest);
    }
    return texture;
}

const std::vector<web_piece_t> &preview_web_of(figure_t figure, const suit_t *suit)
{
    static std::map<std::string, std::vector<web_piece_t>> known;
    auto path = picture_path("preview", figure, suit);
    path.replace(path.size() - 4, 4, "_web.txt");
    const auto [it, fresh] = known.try_emplace(path);
    if (!fresh) {
        return it->second;
    }
    if (FILE *file = std::fopen(path.c_str(), "r")) {
        char line[256];
        while (it->second.size() < 16 && std::fgets(line, sizeof(line), file) != nullptr) {
            web_piece_t p{};
            if (std::sscanf(line, "%f %f %f %f %f %d %f", &p.ax, &p.ay, &p.bx, &p.by, &p.width, &p.front, &p.fade) != 7) {
                continue;  // remark or broken
            }
            const auto within = [](float v, float most) { return std::isfinite(v) && std::fabs(v) <= most; };
            if (within(p.ax, 4) && within(p.ay, 4) && within(p.bx, 4) && within(p.by, 4) && within(p.width, 0.1f) && p.width > 0 && within(p.fade, 1) && p.fade >= 0) {
                it->second.push_back(p);
            }
        }
        std::fclose(file);
    }
    return it->second;
}

IDirect3DTexture9 *preview_face_of(figure_t figure, const suit_t *suit, float (&area)[4])
{
    if (!has_mask(figure, suit)) {
        return nullptr;
    }
    // With extra arms there are both, the other one is loaded for the next press of the key
    if (has_arms(figure, suit)) {
        const bool armless = is_armless(figure, suit);
        for (const char *kind : {"icon", "icon_face"}) {
            const auto icon = suit->folder + kind + NO_ARMS + ".dds";
            picture_of(g_icons[icon], icon, false);
        }
        const auto with = face_path("preview_face", suit);
        const auto without = suit->folder + "preview_face" + NO_ARMS + ".dds";
        picture_of(g_icons[with], with, !armless);
        auto *texture = picture_of(g_icons[without], without, armless);
        if (armless && !g_icons[without].missing) {
            const auto &icon = g_icons[without];
            std::copy(std::begin(icon.area), std::end(icon.area), area);
            return area[2] > 0 && area[3] > 0 ? texture : nullptr;
        }
    }
    const auto small = face_path("icon_face", suit);
    picture_of(g_icons[small], small, false);  // the next press of the key shows it at once
    const auto path = face_path("preview_face", suit);
    auto &icon = g_icons[path];
    auto *texture = picture_of(icon, path, true);
    std::copy(std::begin(icon.area), std::end(icon.area), area);
    return area[2] > 0 && area[3] > 0 ? texture : nullptr;
}

void release_icons()
{
    for (auto *pictures : {&g_icons, &g_previews}) {
        for (auto &[path, icon] : *pictures) {
            throw_away(icon.texture);
        }
        pictures->clear();
    }
    AcquireSRWLockExclusive(&g_reader.lock);
    g_reader.icons_wanted.clear();
    g_reader.icons.clear();
    ReleaseSRWLockExclusive(&g_reader.lock);
}

IDirect3DBaseTexture9 *ink_map_for(const IDirect3DBaseTexture9 *body)
{
    const auto is = [&](const nglTexture *texture) {
        return texture != nullptr && reinterpret_cast<const IDirect3DBaseTexture9 *>(texture->DXTexture) == body;
    };
    const bool fits = body != nullptr && g_look.masked && g_ink != nullptr && (is(g_look.body) || is(g_look.cloth));
    const bool extra = body != nullptr && g_ink != nullptr && (is(g_face.texture) || is(g_pack.texture) || is(g_strained.texture) || is(g_shooters.texture));
    return fits || extra ? reinterpret_cast<IDirect3DBaseTexture9 *>(g_ink->DXTexture) : nullptr;
}

void crime_won(int bonus_goals, bool villain, bool spree)
{
    if (g_installed && !arena::is_session()) {
        // The event itself is counted by the script, see SOURCES
        add_tokens((bonus_goals >= 2 ? 1.0f : 0.0f) + (villain ? 3.0f : 0.0f) + (spree ? 5.0f : 0.0f), "crime, extra");
        save_progress();
    }
}

int arena_reward(int amount, const char *why)
{
    if (!g_installed || amount <= 0) {
        return 0;
    }
    const int before = tokens();
    add_tokens(static_cast<float>(amount), why);
    save_progress();
    return tokens() - before;
}

int job_done(int amount)
{
    return arena::is_session() ? 0 : arena_reward(amount, "side job");
}

int arena_won(int fights)
{
    return arena_reward(fights * 6, "arena, boss");
}

int arena_waves(int waves)
{
    return arena_reward(std::min(waves, 20), "arena, waves");
}

int looked_at_slot()
{
    return g_shown_slot;
}

bool is_test_balance()
{
    return g_test_wallet;
}

int owned(figure_t figure)
{
    const auto &unlocked = record().unlocked;
    return static_cast<int>(std::count_if(g_suits.begin(), g_suits.end(), [&](const suit_t &suit) {
        return suit.figure == figure && suit.price > 0 && unlocked.count(suit.key()) != 0;
    }));
}

bool is_bought(const suit_t &suit)
{
    return record().unlocked.count(suit.key()) != 0;
}

int story_step()
{
    const auto holder = mem<uint32_t>(0x00965EEC);
    const auto block = holder != 0 ? mem<uint32_t>(holder + 4) : 0;
    const float story = block != 0 ? mem<float>(block + 0x28) : -1;
    if (!(story >= 0 && story < 1000)) {
        return -1;
    }
    const int number = static_cast<int>(std::lround(story));
    const auto *entry = std::find_if(std::begin(STORY_STEPS), std::end(STORY_STEPS), [&](const auto &e) { return e[0] == number; });
    return entry != std::end(STORY_STEPS) ? (*entry)[1] : -1;
}

int feat(const char *key)
{
    const auto &feats = record().feats;
    const auto it = feats.find(key);
    return it != feats.end() ? it->second : 0;
}

void set_feat(const char *key, int value)
{
    record().feats[key] = value;
    save_progress();
}

int cheat_tokens(int amount)
{
    if (!g_installed || hero() == 0 || arena::is_session() || record().paid.empty()) {
        return 0;
    }
    auto &r = record();
    r.cents = std::min(r.cents + amount * 100, 99999900);
    save_progress();
    return amount;
}

void skip_payment(const char *source, float value)
{
    auto &paid = record().paid;
    if (const auto it = paid.find(source); it != paid.end() && value > it->second && value < it->second + 1.5f) {
        it->second = value;
    }
}

static std::vector<std::pair<std::string, std::string>> g_messages;

void tell(const std::string &title, const std::string &text)
{
    if (g_messages.size() < 8) {
        g_messages.emplace_back(title, text);
    }
}

bool take_message(std::string &title, std::string &text)
{
    if (g_messages.empty()) {
        return false;
    }
    title = g_messages.front().first;
    text = g_messages.front().second;
    g_messages.erase(g_messages.begin());
    return true;
}

int award_tokens(int tokens)
{
    return static_cast<int>(std::lround(static_cast<float>(tokens) * g_cfg.rate));
}

bool award_won(int tokens, const char *why)
{
    if (!g_installed) {
        return false;
    }
    add_tokens(static_cast<float>(tokens), why, false, true);
    save_progress();
    return true;
}

int torn_head(head_piece_t (&pieces)[8], uint32_t &version)
{
    int count = 0;
    version = 0;
    if (g_strained.ready()) {
        version = g_strained.parts->number;
        for (const auto &p : g_strained.parts->pieces) {
            if (count < 8) {
                pieces[count++] = {p.vertices, p.vertex_count};
            }
        }
    }
    return count;
}

void on_level_unload()
{
    if (!g_installed) {
        return;
    }
    // Until a savegame is loaded the next session is a new game.
    webshooters::forget_unsaved();
    g_records.erase(UNSAVED);
    g_slot = UNSAVED;
    g_loaded = g_saved = false;
    g_started = 0;
    g_reward = {};
    g_hero_figure = FIGURE_COUNT;
    for (auto &layer : g_layers) {
        layer.active = false;
    }
    battle_damage::set_photo_level(-1);
    g_photo_mask = -1;
    g_photo_arms = -1;
    face_expression::set_photo_expression(face_expression::AUTO);
    if (g_test_wallet) {
        record().cents = g_cfg.test_tokens * 100;
    }
}

}  // namespace suits

void suits_patch()
{
    using namespace suits;
    using namespace modern_ini;

    g_cfg.enabled = get_int("Suits", "Enabled", 1) != 0;
    if (!g_cfg.enabled) {
        return;
    }
    g_cfg.log = get_int("Suits", "Log", 0) != 0;
    g_cfg.unlock_all = get_int("Suits", "UnlockAll", 0) != 0;
    g_cfg.original_unlocks = get_int("Suits", "OriginalUnlocks", 0) != 0;
    g_cfg.tentacles = get_int("Suits", "Tentacles", 1) != 0;
    g_cfg.scenes = get_int("Suits", "Scenes", 1) != 0;
    g_cfg.parts = get_int("Suits", "Parts", 1) != 0;
    g_cfg.masks = get_int("Suits", "Masks", 1) != 0;
    g_cfg.arms = get_int("Suits", "Arms", 1) != 0;
    g_cfg.rate = std::clamp(get_float("Suits", "TokenRate", 100), 0.0f, 1000.0f) / 100;
    g_cfg.min_free_mb = get_int("Suits", "MinFreeMB", 500);
    g_cfg.test_suit = get_string("Suits", "TestSuit", "");
    g_cfg.test_buy = get_string("Suits", "TestBuy", "");
    g_cfg.test_tokens = get_int("Suits", "TestTokens", -1);
    g_cfg.test_key = parse_key(get_string("Suits", "TestKey", ""));

    g_root = mod_loader::find_file("suits\\_base");
    g_root = g_root.empty() ? exe_dir() + "mods\\suits\\" : g_root.substr(0, g_root.size() - 5);
    find_suits();
    if (g_suits.empty()) {
        log_line("no suits in %s, nothing installed", g_root.c_str());
        return;
    }

    // conglomerate::render. The only other call for figures (0x004F9EFB, called at 0x00593518) draws the coarsest mesh
    // of any figure into the picture of its shadow, there the suit does not matter.
    constexpr uint32_t ADD_MESH = 0x004F9BB3;
    constexpr uint32_t UPDATE = 0x005E1B32;
    constexpr uint32_t AFTER_LOAD = 0x0057F51C;
    constexpr uint32_t AFTER_SAVE = 0x0057D56F;
    constexpr uint32_t ADD_HERO = 0x00676CFB;
    // Other groups may have been here before, then their function is called.
    if (call_target(ADD_MESH) == 0 || call_target(UPDATE) == 0 ||
        call_target(AFTER_LOAD) != 0x00579A10 || call_target(AFTER_SAVE) != 0x00579BF0 || mem<uint8_t>(0x0077AB30) != 0x56 ||
        mem<uint8_t>(0x0077BB20) != 0x56) {
        g_cfg.log = true;
        log_line("unexpected bytes, not installed");
        return;
    }

    g_test_wallet = g_cfg.test_tokens >= 0;
    if (g_test_wallet) {
        record().cents = g_cfg.test_tokens * 100;
    }
    load_progress();
    webshooters::load(g_root);

    g_add_mesh = reinterpret_cast<add_mesh_t>(call_target(ADD_MESH));
    REDIRECT(ADD_MESH, add_mesh);
    g_update = reinterpret_cast<method_t>(call_target(UPDATE));
    REDIRECT(UPDATE, update);
    g_after_load = reinterpret_cast<method_t>(call_target(AFTER_LOAD));
    REDIRECT(AFTER_LOAD, after_load);
    g_after_save = reinterpret_cast<method_t>(call_target(AFTER_SAVE));
    REDIRECT(AFTER_SAVE, after_save);
    if (call_target(ADD_HERO) != 0) {
        g_add_hero = reinterpret_cast<add_player_t>(call_target(ADD_HERO));  // carnage.cpp
        REDIRECT(ADD_HERO, add_hero);
    } else {
        log_line("unexpected bytes at the change of the figure, Venom without a choice of the symbol");
        g_suits.erase(std::remove_if(g_suits.begin(), g_suits.end(), [](const suit_t &suit) { return is_spider_symbol(&suit); }), g_suits.end());
    }
    if (!g_cfg.original_unlocks && mem<uint32_t>(DIALOG_SLOT) == DIALOG) {
        set_vfunc(DIALOG_SLOT, reinterpret_cast<uint32_t>(&dialog_box));
    }
    if (get_int("Suits", "Flames", 1) != 0 && !suit_flame::install()) {
        log_line("unexpected bytes at the end of the picture, no flames");
    }
    g_installed = true;
    rewards_patch();
    wardrobe_patch();
    log_line("installed: %u suits, %u slots known", static_cast<unsigned>(g_suits.size()), static_cast<unsigned>(g_records.size()));
}

void reload::suits()
{
    if (!::suits::g_installed) {
        return;
    }
    auto &c = ::suits::g_cfg;
    c.unlock_all = modern_ini::get_int("Suits", "UnlockAll", 0) != 0;
    c.tentacles = modern_ini::get_int("Suits", "Tentacles", 1) != 0;
    c.scenes = modern_ini::get_int("Suits", "Scenes", 1) != 0;
    c.rate = std::clamp(modern_ini::get_float("Suits", "TokenRate", 100), 0.0f, 1000.0f) / 100;
}
