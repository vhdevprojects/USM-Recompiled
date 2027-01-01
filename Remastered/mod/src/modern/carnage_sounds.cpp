// The sounds CAR_... (voice, claws, tentacles) stand in one bank only, V12_VENVSCAR.WBK, which the game loads for the
// mission against Carnage. The played Carnage has the banks of Venom, there every CAR_ name is refused. This file loads
// that bank with the game's own functions into a slot of its own, beside the twelve of the game, as long as Carnage is
// the figure of the player. Nothing is changed on disk and no slot of the game is touched.
//
// All banks and stream buffers of the game share one block of 4.5 MB. With one more bank the next one of the city found no
// room there and its sounds (IMP_...) were gone, so the block gets larger as well. It is filled from both ends and each end
// only shrinks from its last piece: the banks of heroes and missions lie at one end, this one goes to the other, behind
// the stream buffers, which stay for good. So it never keeps the game from getting its memory back.

#include "carnage_sounds.h"

#include "carnage.h"
#include "controller_ini.h"
#include "string_hash.h"
#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

constexpr char BANK[] = "V12_VENVSCAR";
constexpr DWORD KEEP_MS = 3000;  // a hero change takes a moment, and his last sound may still run

// As sound_bank_slot.h
struct slot_t {
    char name[0x20];
    int state;  // 0 empty, 1 loading, 2 loaded
    int type;   // 1 = memory from the end of the stream buffers, all others from the end of the banks
    int voice_bank;
    int bank;
    int file, voice_file;
};
static_assert(sizeof(slot_t) == 0x38);

constexpr uint32_t SLOTS = 0x009601A8;
constexpr int COMMON = 8, HERO = 9, MISSION = 11;
constexpr uint32_t ADVANCE_CALL = 0x00551C53;  // sound_manager::frame_advance, once for each slot
constexpr uint32_t ADVANCE = 0x00520200, LOAD = 0x0054CC30, UNLOAD = 0x00520160, CLOSE_FILE = 0x0079F3F0;
constexpr uint32_t POOL_SIZE = 0x0079CEA3, POOL_ALLOC = 0x0079CEB1;  // push 0x480000, both in the start of the sound
constexpr uint32_t POOL_FREE = 0x00982448;
constexpr uint32_t POOL_BYTES = 0x00480000, POOL_MORE = 0x00100000;
constexpr uint32_t LEVEL_FOLDER = 0x0050F010, BANK_STATE = 0x007984D0;

// Every figure has groups of sounds in its pack, a signal of the animation names a group and one of its sounds is picked at
// random. Carnage's groups are missing in the pack of Venom, which he uses, so they stand here.
constexpr uint32_t PICK = 0x004C8A00;  // sound group by name -> sound_t, nullptr if there is no such group
constexpr uint32_t PICK_CALLS[]{0x004CE7BC, 0x004DE38C, 0x0050495E, 0x00556DB4, 0x0064DAF5};

struct sound_t {  // as in the packs
    uint32_t name;
    float volume, pitch, spread;
    int chance;
};
struct group_t {
    uint32_t name;
    uint32_t venom;  // the group of Venom that sounds instead while the bank is not there
    std::array<sound_t, 3> sounds;
};

constexpr std::array<sound_t, 3> three(const char *a, const char *b, const char *c)
{
    return {{{static_cast<uint32_t>(to_hash(a)), 1, 1, 0.1f, 1},
             {static_cast<uint32_t>(to_hash(b)), 1, 1, 0.1f, 1},
             {static_cast<uint32_t>(to_hash(c)), 1, 1, 0.1f, 1}}};
}

constexpr uint32_t QUICK = to_hash("tentacle_quick"), LARGE = to_hash("tentacle_large"), EXERT = to_hash("exert_a");
constexpr group_t GROUPS[]{
    {to_hash("tent_long"), QUICK, three("CAR_TentLong_1", "CAR_TentLong_2", "CAR_TentLong_3")},
    {to_hash("tent_med"), LARGE, three("CAR_TentMed_1", "CAR_TentMed_2", "CAR_TentMed_3")},
    {to_hash("tent_short"), QUICK, three("CAR_TentShort_1", "CAR_TentShort_2", "CAR_TentShort_3")},
    // His animations ask for it, but the game never had such a group
    {to_hash("tent_small"), QUICK, three("CAR_TentShort_1", "CAR_TentShort_2", "CAR_TentShort_3")},
    {to_hash("exert_attack"), EXERT, three("CAR_Exert_Attack_1", "CAR_Exert_Attack_2", "CAR_Exert_Attack_3")},
};
static_assert(GROUPS[0].name == 0x276CECAA && GROUPS[1].name == 0x758EF2D0 && GROUPS[2].name == 0x15855CEA &&
              GROUPS[3].name == 0x1587DE73 && GROUPS[4].name == 0xD47828FF);  // those of carnage_pack.cpp
static_assert(QUICK == 0x24A66ECC && LARGE == 0x2441237A && EXERT == 0x7E092BC8);

bool g_installed = false;

slot_t g_slot{{}, 0, 1, -1, -1, -1, -1};
bool g_failed = false;  // no second try before the next level
bool g_log = false;
DWORD g_seen = 0;  // when Carnage was there last

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Carnage] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

slot_t &slot_of_game(int index)
{
    return reinterpret_cast<slot_t *>(SLOTS)[index];
}

// In the mission against him the sounds are there already
bool mission_has_bank()
{
    return _strnicmp(slot_of_game(MISSION).name, BANK, sizeof(BANK) - 1) == 0;
}

void advance(slot_t *slot, float dt)
{
    reinterpret_cast<void(__fastcall *)(slot_t *, void *, float)>(ADVANCE)(slot, nullptr, dt);
}

void unload(const char *why)
{
    reinterpret_cast<void(__fastcall *)(slot_t *, void *)>(UNLOAD)(&g_slot, nullptr);
    // The game leaves files open that it read beside its packs
    for (int *file : {&g_slot.file, &g_slot.voice_file}) {
        if (*file != -1) {
            reinterpret_cast<int(__cdecl *)(int)>(CLOSE_FILE)(*file);
            *file = -1;
        }
    }
    log_line("own sounds unloaded: %s", why);
}

void load()
{
    const char *folder = reinterpret_cast<const char *(__cdecl *)()>(LEVEL_FOLDER)();
    using load_t = void(__fastcall *)(slot_t *, void *, const char *, const char *, bool, int);
    reinterpret_cast<load_t>(LOAD)(&g_slot, nullptr, folder, BANK, false, 0);  // false: does not wait for the file
    if (g_slot.bank == -1 && g_slot.voice_bank == -1) {
        g_failed = true;
        unload("bank not found");
    }
}

// For the log: which banks the game has
void log_slots()
{
    static int s_state[12];
    for (int i = 0; g_log && i < 12; ++i) {
        const slot_t &slot = slot_of_game(i);
        if (slot.state != s_state[i]) {
            s_state[i] = slot.state;
            const int id = slot.voice_bank != -1 ? slot.voice_bank : slot.bank;
            log_line("bank slot %d: %.31s, state %d, bank %d, free %d KB", i, slot.name, slot.state,
                     slot.state == 0 ? 0 : reinterpret_cast<int(__cdecl *)(int)>(BANK_STATE)(id),
                     *reinterpret_cast<int *>(POOL_FREE) / 1024);
        }
    }
}

void step(float dt)
{
    log_slots();
    if (slot_of_game(COMMON).state != 2) {  // the level goes
        if (g_slot.state != 0) {
            unload("level ends");
        }
        g_failed = false;
        return;
    }

    const DWORD now = GetTickCount();
    if (carnage::is_active()) {
        g_seen = now;
        // The banks of the game go first
        if (g_slot.state == 0 && !g_failed && slot_of_game(HERO).state == 2 && slot_of_game(MISSION).state != 1 &&
            !mission_has_bank()) {
            load();
        }
    } else if (g_slot.state != 0 && (slot_of_game(HERO).state == 0 || now - g_seen > KEEP_MS)) {
        unload("another hero");
    }

    if (g_slot.state == 1) {
        advance(&g_slot, dt);
        if (g_slot.state == 2) {
            // the first of the two is what the game calls voice, here it is the only one
            const int id = g_slot.voice_bank != -1 ? g_slot.voice_bank : g_slot.bank;
            log_line("own sounds loaded, state %d, %d KB of the sound memory free",
                     reinterpret_cast<int(__cdecl *)(int)>(BANK_STATE)(id), *reinterpret_cast<int *>(POOL_FREE) / 1024);
        }
    }
}

bool own_bank_ready()
{
    constexpr int READY = 0;
    const slot_t &slot = mission_has_bank() ? slot_of_game(MISSION) : g_slot;
    const int id = slot.voice_bank != -1 ? slot.voice_bank : slot.bank;
    return slot.state == 2 && id != -1 && reinterpret_cast<int(__cdecl *)(int)>(BANK_STATE)(id) == READY;
}

// The groups of the figure of the player: entity -> sound interface -> what is shared by all with that pack
const void *groups_of_hero()
{
    const auto at = [](uint32_t address) { return *reinterpret_cast<const uint32_t *>(address); };
    const uint32_t world = at(0x0095C770);
    const uint32_t hero = world == 0 ? 0 : at(world + 0x230);
    const uint32_t sounds = hero == 0 ? 0 : at(hero + 0x38);
    return reinterpret_cast<const void *>(sounds == 0 ? 0 : at(sounds + 0x10));
}

const sound_t *__fastcall pick(const void *groups, void *, uint32_t name)
{
    using pick_t = const sound_t *(__fastcall *)(const void *, void *, uint32_t);
    const auto original = reinterpret_cast<pick_t>(PICK);
    const sound_t *found = original(groups, nullptr, name);  // the enemy Carnage and others with such a group
    if (found != nullptr || !carnage::is_active() || groups != groups_of_hero()) {
        return found;
    }
    for (const group_t &group : GROUPS) {
        if (group.name == name) {
            if (!own_bank_ready()) {
                return original(groups, nullptr, group.venom);
            }
            static size_t s_last = 0;  // never the same twice
            s_last = (s_last + 1 + static_cast<size_t>(std::rand()) % 2) % group.sounds.size();
            return &group.sounds[s_last];
        }
    }
    return nullptr;
}

void __fastcall advance_slot(slot_t *slot, void *, float dt)
{
    advance(slot, dt);
    if (slot == &slot_of_game(MISSION)) {
        step(dt);
    }
}

}  // namespace

void carnage_sounds_patch()
{
    using namespace modern_ini;
    if (get_int("Carnage", "Enabled", 1) == 0 || get_int("Carnage", "OwnSounds", 1) == 0) {
        return;
    }
    g_log = get_int("Carnage", "Log", 0) != 0;

    constexpr uint8_t CALL[]{0xE8, 0xA8, 0xE5, 0xFC, 0xFF};
    constexpr uint8_t LOAD_CODE[]{0x6A, 0xFF, 0x68, 0x49, 0x11, 0x83, 0x00};
    constexpr uint8_t STATE_CODE[]{0x8B, 0x4C, 0x24, 0x04, 0x8B, 0xC1};
    constexpr uint8_t FOLDER_CODE[]{0xB8, 0x08, 0xC3, 0x95, 0x00};
    constexpr uint8_t POOL_CODE[]{0x68, 0x00, 0x00, 0x48, 0x00};
    if (!bytes_match(POOL_SIZE, POOL_CODE, sizeof(POOL_CODE)) || !bytes_match(POOL_ALLOC, POOL_CODE, sizeof(POOL_CODE)) ||
        !bytes_match(ADVANCE_CALL, CALL, sizeof(CALL)) || !bytes_match(LOAD, LOAD_CODE, sizeof(LOAD_CODE)) ||
        !bytes_match(BANK_STATE, STATE_CODE, sizeof(STATE_CODE)) ||
        !bytes_match(LEVEL_FOLDER, FOLDER_CODE, sizeof(FOLDER_CODE))) {
        g_log = true;
        log_line("unexpected bytes, no own sounds");
        return;
    }
    for (const uint32_t at : PICK_CALLS) {
        if (*reinterpret_cast<const uint8_t *>(at) != 0xE8 || at + 5 + *reinterpret_cast<const uint32_t *>(at + 1) != PICK) {
            g_log = true;
            log_line("unexpected bytes at %08X, no own sounds", static_cast<unsigned>(at));
            return;
        }
    }
    for (const uint32_t at : {POOL_SIZE + 1, POOL_ALLOC + 1}) {
        DWORD old = 0;
        VirtualProtect(reinterpret_cast<void *>(at), 4, PAGE_EXECUTE_READWRITE, &old);
        *reinterpret_cast<uint32_t *>(at) = POOL_BYTES + POOL_MORE;
        VirtualProtect(reinterpret_cast<void *>(at), 4, old, &old);
    }
    REDIRECT(ADVANCE_CALL, advance_slot);
    for (const uint32_t at : PICK_CALLS) {
        REDIRECT(at, pick);
    }
    g_installed = true;
}

bool carnage_sounds_installed()
{
    return g_installed;
}
