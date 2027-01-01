#include "city_voices.h"

#include "controller_ini.h"

#include "../resource_manager.h"
#include "../resource_pack_slot.h"
#include "../resource_partition.h"
#include "../string_hash.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>

namespace {

city_voices::settings g_cfg;
bool g_ready = false;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_cfg.log) {
        return;
    }
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [People] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename Result, typename... Args>
Result tcall(uint32_t address, uint32_t self, Args... args)
{
    return reinterpret_cast<Result(__fastcall *)(uint32_t, uint32_t, Args...)>(address)(self, 0, args...);
}

float random_in(float low, float high)
{
    return low + (high - low) * static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
}

template <size_t N>
const char *pick(const char *const (&list)[N])
{
    static size_t s_last = N;
    size_t i = static_cast<size_t>(std::rand()) % N;
    if (i == s_last && N > 1) {
        i = (i + 1) % N;
    }
    s_last = i;
    return list[i];
}

// ---------------------------------------------------------------------------------------------
// Voices. The same way as entity.say in the scripts (0x0066D1F0): the voice node of the AI takes the line, plays it at
// the figure and moves its mouth.

constexpr uint32_t GET_NODE = 0x006A3390;
constexpr uint32_t SAY = 0x006CD6C0;
constexpr uint32_t VOICE_NODE = 0x0096CD1C;

bool say(uint32_t entity, const char *line)
{
    // Without a part for sounds (+0x38) the original crashes (0x006D1504)
    if (!g_ready || entity == 0 || mem<uint32_t>(entity + 0x38) == 0 ||
        !tcall<bool>(mem<uint32_t>(mem<uint32_t>(entity) + 0x64), entity)) {
        return false;
    }
    const auto core = tcall<uint32_t>(mem<uint32_t>(mem<uint32_t>(entity) + 0x48), entity);
    const auto node = core != 0 ? tcall<uint32_t>(GET_NODE, core, mem<uint32_t>(VOICE_NODE), 0) : 0;
    if (node == 0) {
        return false;
    }
    const string_hash name{line};
    const bool said = tcall<bool>(SAY, node, static_cast<uint32_t>(name.source_hash_code), 0, 2, 0);
    log_line("voice %s: %s", line, said ? "ok" : "not now");
    return said;
}

// What they say is only known from the names of the files. The voices of the lines CIT_CIV are not marked as male or
// female, here are those with a clear pitch.
constexpr const char *MAN_SEES[] = {"CIT_MB1_SEES01_OhMyGod",     "CIT_MB1_SEES04_Greet",      "CIT_MB1_SEES07_Greet",
                                    "CIT_MB1_SEES10_OhItIsOn",    "CIT_MB1_SEES13_Greet",      "CIT_CIV_SEES06_NowThisIsW",
                                    "CIT_CIV_SEES08_ThatCostum",  "CIT_CIV_SEES10_OhItIsOn",   "CIT_CIV_SEES14_IHaveClear"};
constexpr const char *WOMAN_SEES[] = {"CIT_FC1_SEES02_Yikes",      "CIT_FC1_SEES06_NowThisIsW", "CIT_FC1_SEES08_ThatCostum",
                                      "CIT_FC1_SEES10_OhItIsOn",   "CIT_FC1_SEES12_OyVey",      "CIT_FC1_SEES14_IHaveClear",
                                      "CIT_FW2_SEES02_Yikes",      "CIT_FW2_SEES06_NowThisIsW", "CIT_FW2_SEES08_ThatCostum",
                                      "CIT_FW2_SEES10_OhItIsOn",   "CIT_FW2_SEES12_OyVey",      "CIT_FW2_SEES14_IHaveClear"};
constexpr const char *MAN_CHATS[] = {"CIT_CIV_PEDA04_WellThatsW", "CIT_CIV_PEDA07_ThatsSoHot", "CIT_CIV_PEDA11_IDontCare",
                                     "CIT_CIV_PEDA14_IWasntEven", "CIT_CIV_PEDA15_IBringMyWo", "CIT_CIV_PEDA16_IThinkTheH",
                                     "CIT_CIV_PEDA26_TellYouWha", "CIT_CIV_PEDA29_WhyWouldYo", "CIT_CIV_PEDA31_ThisGuyWon"};
constexpr const char *WOMAN_CHATS[] = {"CIT_CIV_PEDA02_IWantMyMon", "CIT_CIV_PEDA13_WhatKindOf", "CIT_CIV_PEDA17_DidITellYo",
                                       "CIT_CIV_PEDA18_IWantToBeT", "CIT_CIV_PEDA20_SheShowedU", "CIT_CIV_PEDA23_ItWasAnAll",
                                       "CIT_CIV_PEDA24_CanYouImag", "CIT_CIV_PEDA25_SeeIWouldn", "CIT_CIV_PEDA32_WheresMyFr"};
constexpr const char *BALLOONS[] = {
    "CIT_BLN_VEND01_Balloons",   "CIT_BLN_VEND02_GetYourBal", "CIT_BLN_VEND03_AnyColor",   "CIT_BLN_VEND04_AnyShape",
    "CIT_BLN_VEND05_WhatAmIDoi", "CIT_BLN_VEND06_AGrownManS", "CIT_BLN_VEND07_IHaveMadeA", "CIT_BLN_VEND08_HeyLadiesY",
    "CIT_BLN_VEND10_ImJustDoin", "CIT_BLN_VEND13_MakeYourKi", "CIT_BLN_VEND14_BuyABalloo", "CIT_BLN_VEND15_BalloonsOn",
    "CIT_BLN_VEND16_WeGotARain"};
constexpr const char *HOTDOGS[] = {
    "CIT_HTD_VEND01_IGotYourHo", "CIT_HTD_VEND02_2ForThreeD", "CIT_HTD_VEND03_DogAndACok", "CIT_HTD_VEND04_HeyYouGotS",
    "CIT_HTD_VEND05_WhatKindOf", "CIT_HTD_VEND06_GetYourDog", "CIT_HTD_VEND07_ThatPretze", "CIT_HTD_VEND09_TellYouWha",
    "CIT_HTD_VEND10_DoesThisLo", "CIT_HTD_VEND11_CourseThey"};

float g_next_voice = 5;
float g_next_chat = 20;
float g_now = 0;

// ---------------------------------------------------------------------------------------------
// Street vendors. Every second the city script (shenanigan_manager) opens the small street scenes for one frame. The
// vendors have the same condition with a variable of their own, but nothing ever sets it.

constexpr int MISSION_STATUS = 0x84;     // g_mission_status
constexpr int FORCE_CIVILIANS = 0x298;   // g_force_can_moving_civs
constexpr int FORCE_VEHICLES = 0x2A0;    // g_force_can_vehicles
constexpr int FORCE_VENDORS = 0x2A8;     // g_force_can_venders

float *variables()
{
    const auto owner = mem<uint32_t>(0x00965EF0);
    return owner != 0 ? mem<float *>(owner + 4) : nullptr;
}

float &variable(float *block, int offset) { return block[offset / 4]; }

const char *script_name(bool &loading)
{
    const auto missions = mem<uint32_t>(0x00968518);
    loading = missions != 0 && mem<uint32_t>(missions + 0x3C) != 0;
    const auto script = missions != 0 ? mem<uint32_t>(missions + 0x40) : 0;
    const auto *name = script != 0 ? mem<const char *>(script + 8) : nullptr;
    return name != nullptr ? name : "";
}

int g_open = 0;  // steps the vendors are still allowed

void open_vendors()
{
    auto *block = variables();
    if (block == nullptr || g_cfg.vendors <= 0) {
        g_open = 0;
        return;
    }
    bool loading = false;
    const bool busy = *script_name(loading) != '\0' || loading || variable(block, MISSION_STATUS) > 0.5f;
    if (g_open > 0) {
        if (busy || --g_open == 0) {
            g_open = 0;
            variable(block, FORCE_VENDORS) = 0;
        }
    } else if (!busy && variable(block, FORCE_CIVILIANS) > 0.5f && random_in(0, 1) < g_cfg.vendors) {
        variable(block, FORCE_CIVILIANS) = 0;
        variable(block, FORCE_VEHICLES) = 0;
        variable(block, FORCE_VENDORS) = 1;
        g_open = 2;
    }
}

bool is_loaded(const char *pack)
{
    auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
    if (partition == nullptr) {
        return false;
    }
    const string_hash wanted{pack};
    for (auto *slot : partition->get_pack_slots()) {
        if (slot != nullptr && slot->get_name_key().m_hash == wanted) {
            return true;
        }
    }
    return false;
}

uint32_t find_entity(const char *name)
{
    const string_hash hash{name};
    // The last argument keeps it from complaining
    return reinterpret_cast<uint32_t(__cdecl *)(const string_hash *, int, bool)>(0x004DC300)(&hash, 29 /* any kind */, true);
}

uint32_t find_vendor()
{
    // The script counts its figures
    char name[40];
    for (int i = 0; i < 12; ++i) {
        std::snprintf(name, sizeof(name), "GMU_street_vender_%d", i);
        if (const auto entity = find_entity(name); entity != 0) {
            return entity;
        }
    }
    return 0;
}

void vendor_calls(const city_voices::moment &now, float dt)
{
    static float s_wait = 3;
    static bool s_known = false;
    bool loading = false;
    const bool there = _stricmp(script_name(loading), "ca05_venders") == 0;
    if (there != s_known) {
        s_known = there;
        s_wait = 3;
        log_line("street vendor: %s", there ? "opens" : "closed");
    }
    if (!there || !g_cfg.voices || (s_wait -= dt) > 0) {
        return;
    }
    s_wait = 1;
    const auto vendor = find_vendor();
    const auto *m = vendor != 0 ? mem<const float *>(vendor + 0x14) : nullptr;
    if (m == nullptr || std::hypot(m[12] - now.at[0], m[13] - now.at[1], m[14] - now.at[2]) > 25) {
        return;
    }
    if (say(vendor, is_loaded("city_item_balloon_stand") ? pick(BALLOONS) : pick(HOTDOGS))) {
        s_wait = random_in(9, 20);
        g_next_voice = std::max(g_next_voice, g_now + 5);
    } else {
        s_wait = 5;
    }
}

// ---------------------------------------------------------------------------------------------
// Landmarks: one train of thought, line after line. Positions as in the quick travel (travel.cpp).

constexpr const char *BAXTER[] = {"CIT_SPI_BXTR01_TheBaxterB", "CIT_SPI_BXTR02_SeeIfIWent", "CIT_SPI_BXTR03_ButTheyAre",
                                  "CIT_SPI_BXTR04_ReedRichar", "CIT_SPI_BXTR05_JustBigOlG", "CIT_SPI_BXTR06_AndHerBrot",
                                  "CIT_SPI_BXTR07_ButHeDoesS", "CIT_SPI_BXTR08_AndThenThe", "CIT_SPI_BXTR09_IWonderIfH",
                                  "CIT_SPI_BXTR10_IWonderWhy"};
constexpr const char *BUGLE[] = {"CIT_SPI_DAIL01_AhTheDaily", "CIT_SPI_DAIL02_ThePieceOf", "CIT_SPI_DAIL03_ButAJobsAJ",
                                 "CIT_SPI_DAIL04_IGotToPutI", "CIT_SPI_DAIL05_IHaveNoMon", "CIT_SPI_DAIL06_WebFluidCo",
                                 "CIT_SPI_DAIL07_AndIWasteS", "CIT_SPI_DAIL08_IWishICoul", "CIT_SPI_DAIL09_ButManIsJJ",
                                 "CIT_SPI_DAIL10_HeWouldDre"};
constexpr const char *UNIVERSITY[] = {"CIT_SPI_ESU01_EmpireStat", "CIT_SPI_ESU02_IfIAceMyPs", "CIT_SPI_ESU03_Psats",
                                      "CIT_SPI_ESU04_ManLikeIDo", "CIT_SPI_ESU05_APracticeT", "CIT_SPI_ESU06_SoICanGetI",
                                      "CIT_SPI_ESU07_ButIDontTh", "CIT_SPI_ESU08_ShouldntAl", "CIT_SPI_ESU09_NotToBeSno",
                                      "CIT_SPI_ESU11_Considerin"};
constexpr const char *SCHOOL[] = {"CIT_SPI_MIDT01_AhAndThere", "CIT_SPI_MIDT02_OrAsILikeT", "CIT_SPI_MIDT04_UghIHateIt",
                                  "CIT_SPI_MIDT05_CollegeCan", "CIT_SPI_MIDT06_WhyIsEvery", "CIT_SPI_MIDT07_WhoCaresJu",
                                  "CIT_SPI_MIDT08_TryToBeNic", "CIT_SPI_MIDT09_YouKnowLet", "CIT_SPI_MIDT11_ButNoEvery"};
constexpr const char *HOME[] = {"CIT_SPI_HOME01_Home",       "CIT_SPI_HOME02_HomeSweetH", "CIT_SPI_HOME03_ICantBelie",
                                "CIT_SPI_HOME04_ButIGuessW", "CIT_SPI_HOME05_IDoLikeMyB", "CIT_SPI_HOME06_GetToSneak",
                                "CIT_SPI_HOME07_ButPoorAun", "CIT_SPI_HOME08_WithHerNep"};
// Lengths of the lines in seconds, measured
constexpr float BAXTER_TIME[] = {2.72f, 4.12f, 1.59f, 2.65f, 5.72f, 6.68f, 1.33f, 5.03f, 2.23f, 1.47f};
constexpr float BUGLE_TIME[] = {1.62f, 2.96f, 3.63f, 2.47f, 3.47f, 2.22f, 7.05f, 5.17f, 2.76f, 3.95f};
constexpr float UNIVERSITY_TIME[] = {2.97f, 1.51f, 1.4f, 5.34f, 1.88f, 5.23f, 5.58f, 3.88f, 6.05f, 9.48f};
constexpr float SCHOOL_TIME[] = {1.94f, 2.4f, 3.02f, 5.12f, 4.86f, 2.25f, 1.9f, 2.46f, 3.01f};
constexpr float HOME_TIME[] = {4, 3.68f, 4.43f, 1.7f, 1.08f, 6.41f, 3.49f, 2.96f};
static_assert(std::size(BAXTER) == std::size(BAXTER_TIME) && std::size(BUGLE) == std::size(BUGLE_TIME) &&
              std::size(UNIVERSITY) == std::size(UNIVERSITY_TIME) && std::size(SCHOOL) == std::size(SCHOOL_TIME) &&
              std::size(HOME) == std::size(HOME_TIME));

struct landmark {
    const char *const *lines;
    const float *lengths;
    int count;
    float x, z, radius;
};

constexpr landmark LANDMARKS[] = {
    {BAXTER, BAXTER_TIME, static_cast<int>(std::size(BAXTER)), -211, 10, 60},
    {BUGLE, BUGLE_TIME, static_cast<int>(std::size(BUGLE)), 128, 353, 60},
    {UNIVERSITY, UNIVERSITY_TIME, static_cast<int>(std::size(UNIVERSITY)), 237, -1222.5f, 60},
    {SCHOOL, SCHOOL_TIME, static_cast<int>(std::size(SCHOOL)), -1003, -838, 60},
    {HOME, HOME_TIME, static_cast<int>(std::size(HOME)), -1280, -788, 35},
};

void think_of_landmarks(const city_voices::moment &now, float dt)
{
    static bool s_told[std::size(LANDMARKS)];  // once per session
    static int s_place = -1;
    static int s_line = 0;
    static float s_wait = 0;
    static float s_near = 0;

    int place = -1;
    float distance = 0;
    for (int i = 0; i < static_cast<int>(std::size(LANDMARKS)); ++i) {
        const float d = std::hypot(now.at[0] - LANDMARKS[i].x, now.at[2] - LANDMARKS[i].z);
        if (d < LANDMARKS[i].radius * (i == s_place ? 2.5f : 1)) {
            place = i;
            distance = d;
        }
    }
    if (s_place >= 0) {
        const auto &l = LANDMARKS[s_place];
        if (now.mission || !now.spider || place != s_place) {
            s_place = -1;  // something else is more important, or he is far away
            return;
        }
        if ((s_wait -= dt) > 0) {
            return;
        }
        if (s_line >= l.count || !say(now.hero, l.lines[s_line])) {
            s_place = -1;
            return;
        }
        s_wait = l.lengths[s_line] + 0.35f;
        g_next_voice = std::max(g_next_voice, g_now + s_wait + 3);
        ++s_line;
        return;
    }
    // He takes a moment there
    s_near = place >= 0 && !s_told[place] && now.spider && now.standing && !now.mission ? s_near + dt : 0;
    if (s_near > 2) {
        s_near = 0;
        s_told[place] = true;
        s_place = place;
        s_line = 0;
        s_wait = 0;
        log_line("landmark %d, %.0f m", place, static_cast<double>(distance));
    }
}

}  // namespace

namespace city_voices {

bool is_street_scene(const char *script)
{
    return _strnicmp(script, "ca01_", 5) == 0 || _strnicmp(script, "ca03_", 5) == 0 || _strnicmp(script, "ca05_", 5) == 0;
}

bool install(const settings &wanted)
{
    g_cfg = wanted;
    constexpr uint8_t SAY_CODE[] = {0x8B, 0x44, 0x24, 0x10, 0x85, 0xC0, 0x53, 0x55, 0x56, 0x8B, 0xD9, 0x57};
    constexpr uint8_t NODE_CODE[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF, 0x68, 0x7C, 0xED, 0x83, 0x00};
    g_ready = modern_ini::bytes_match(SAY, SAY_CODE, sizeof(SAY_CODE)) && modern_ini::bytes_match(GET_NODE, NODE_CODE, sizeof(NODE_CODE));
    if (!g_ready) {
        log_line("voices: unexpected code, they stay silent");
    }
    std::srand(GetTickCount());
    return g_ready;
}

void step(const moment &now, float dt)
{
    g_now += dt;
    open_vendors();
    vendor_calls(now, dt);
    if (g_cfg.landmarks) {
        think_of_landmarks(now, dt);
    }
}

bool sees_hero(uint32_t actor, bool woman, float distance)
{
    if (!g_cfg.voices || g_now < g_next_voice || distance > 18) {
        return false;
    }
    g_next_voice = g_now + 2;
    if (!say(actor, woman ? pick(WOMAN_SEES) : pick(MAN_SEES))) {
        return false;
    }
    g_next_voice = g_now + g_cfg.pause * random_in(0.7f, 1.6f);
    return true;
}

bool chats(uint32_t actor, bool woman, float distance)
{
    if (!g_cfg.voices || g_now < g_next_voice || g_now < g_next_chat || distance > 9) {
        return false;
    }
    g_next_chat = g_now + 5;
    if (!say(actor, woman ? pick(WOMAN_CHATS) : pick(MAN_CHATS))) {
        return false;
    }
    g_next_voice = g_now + g_cfg.pause * random_in(0.7f, 1.6f);
    g_next_chat = g_now + g_cfg.pause * random_in(2.5f, 5);
    return true;
}

}  // namespace city_voices
