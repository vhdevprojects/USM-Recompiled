// Quality presets and the detection of the hardware.
//
// The values are needed while the patches are installed, that is inside of DllMain. Direct3D and DXGI must not be used
// there, so the first look at the hardware takes the registry only (name and memory of the graphics card, processor),
// plus a short timing of the processor. When the game creates its device, the card is looked at again with Direct3D and
// DXGI. If that leads to another preset, it counts from the next start.
// Only then it is known as well whether the new renderer runs. Its settings [Remastered] have a level of their own with
// its own rule for the card (quality_city.h). All other settings keep the level they have without it.

#include "quality.h"

#include "controller_ini.h"
#include "ini_store.h"
#include "quality_city.h"
#include "render_choice.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>
#include <dxgi.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

using namespace quality;

constexpr const char *SECTION = "Quality";

constexpr const char *NAMES[LEVELS] = {"low", "medium", "high", "ultra"};

// The Steam Deck: medium, except for these. Four slow processor cores and a small card (1.6 TFlops) for 1280x800, 60 pictures
// a second are wanted. Traffic costs the processor most and simpler shadows are hardly seen on the small screen.
constexpr const char *DECK = "deck";
constexpr struct {
    const char *section;
    const char *key;
    const char *value;
} DECK_VALUES[] = {
    {"Remastered", "Shadows", "0"},       {"Crowd", "PedestrianScale", "1.25"},      {"Crowd", "TrafficScale", "1.25"},
    {"Crowd", "PedestrianRadius", "60"},  {"Crowd", "TrafficRadius", "100"},         {"Crowd", "MaxPedestrians", "20"},
    {"Crowd", "MaxCars", "45"},           {"Crowd", "FarCarDistance", "250"},        {"Crowd", "FarPedestrianDistance", "100"},
    {"Crowd", "MaxFarCars", "250"},       {"Crowd", "MaxFarPedestrians", "80"},      {"Crowd", "MaxFarDrawn", "100"},
};
constexpr int DECK_LIMIT = 60;


// The table. The game is limited by the processor and its draw calls: distance and traffic cost there, the look mostly
// costs the graphics card.
constexpr entry TABLE[] = {
    //                                  low     medium  high    ultra
    {"Render", "DrawDistanceScale",    {"1.0",  "2.0",  "3.0",  "4.0"},  true},   // buildings
    {"Render", "LodScale",             {"1.0",  "2.0",  "4.0",  "8.0"},  true},   // details, fading of figures and cars
    {"Render", "EntityDistanceScale",  {"1.0",  "1.25", "1.5",  "2.0"},  true},   // figures and objects, 140 m
    {"Render", "DistrictSlots",        {"12",   "20",   "20",   "20"},   true},   // loaded districts: memory
    {"Render", "StreamLookAhead",      {"0",    "1.0",  "1.0",  "1.0"},  true},
    {"Render", "Anisotropy",           {"4",    "16",   "16",   "16"},   true},
    {"Textures", "MaxSize",            {"1024", "2048", "2048", "2048"}, true},
};

std::vector<entry> g_table{std::begin(TABLE), std::end(TABLE)};
std::vector<void (*)()> g_reload;

const entry *find(const char *section, const char *key)
{
    if (section == nullptr || key == nullptr) {
        return nullptr;
    }
    for (const auto &e : g_table) {
        if (_stricmp(e.key, key) == 0 && _stricmp(e.section, section) == 0) {
            return &e;
        }
    }
    return nullptr;
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Quality] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

bool contains(const std::string &text, const char *part)
{
    return text.find(part) != std::string::npos;
}

std::string lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// ---------------------------------------------------------------------------------------------
// Hardware

constexpr DWORD NVIDIA = 0x10DE;
constexpr DWORD AMD = 0x1002;
constexpr DWORD INTEL = 0x8086;

struct card_t {
    std::string name;
    DWORD vendor = 0;
    uint32_t memory = 0;  // MB of its own, 0 = unknown
};

struct computer {
    card_t card;
    std::string processor;
    int cores = 0;  // real ones, 0 = unknown
    int mhz = 0;
    int score = 0;  // speed of one core, see measure_processor
    int ram = 0;    // MB, 0 = unknown
    int width = 0;
    int height = 0;
};

std::string read_text(HKEY root, const char *path, const char *name)
{
    HKEY key = nullptr;
    if (RegOpenKeyExA(root, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return {};
    }
    char buffer[256]{};
    DWORD size = sizeof(buffer) - 1;
    DWORD type = 0;
    const bool ok = RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE *>(buffer), &size) == ERROR_SUCCESS && type == REG_SZ;
    RegCloseKey(key);
    if (!ok) {
        return {};
    }
    std::string text{buffer};
    std::replace(text.begin(), text.end(), ';', ',');  // would begin a comment in the ini
    const auto from = text.find_first_not_of(' ');
    return from == std::string::npos ? std::string{} : text.substr(from, text.find_last_not_of(' ') - from + 1);
}

// Number of 4 or 8 bytes, also when it is stored as binary data
uint64_t read_number(HKEY root, const char *path, const char *name)
{
    HKEY key = nullptr;
    if (RegOpenKeyExA(root, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return 0;
    }
    uint64_t value = 0;
    DWORD size = sizeof(value);
    DWORD type = 0;
    const bool ok = RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE *>(&value), &size) == ERROR_SUCCESS &&
                    (type == REG_DWORD || type == REG_QWORD || type == REG_BINARY) && (size == 4 || size == 8);
    RegCloseKey(key);
    return ok ? value : 0;
}

// name empty = the card of the main screen. DXGI cannot tell a 32 bit program about more than 4 GB, the registry can.
card_t card_from_registry(const std::string &name)
{
    card_t card;
    DISPLAY_DEVICEA device{};
    device.cb = sizeof(device);
    for (DWORD i = 0; EnumDisplayDevicesA(nullptr, i, &device, 0) != 0; ++i) {
        const bool wanted = name.empty() ? (device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0 : name == device.DeviceString;
        if (wanted) {
            card.name = device.DeviceString;
            std::replace(card.name.begin(), card.name.end(), ';', ',');
            if (const char *vendor = std::strstr(device.DeviceID, "VEN_"); vendor != nullptr) {
                card.vendor = std::strtoul(vendor + 4, nullptr, 16);
            }
            constexpr const char *ROOT = "\\Registry\\Machine\\";
            if (_strnicmp(device.DeviceKey, ROOT, std::strlen(ROOT)) == 0) {
                const char *path = device.DeviceKey + std::strlen(ROOT);
                uint64_t bytes = read_number(HKEY_LOCAL_MACHINE, path, "HardwareInformation.qwMemorySize");
                if (bytes == 0) {
                    bytes = read_number(HKEY_LOCAL_MACHINE, path, "HardwareInformation.MemorySize") & 0xFFFFFFFFu;
                }
                card.memory = static_cast<uint32_t>(bytes >> 20);
            }
            return card;
        }
        device.cb = sizeof(device);
    }
    return card;
}

// Memory of the card with this number, 0 = unknown. Not inside of DllMain.
uint32_t memory_from_dxgi(DWORD vendor, DWORD id)
{
    char path[MAX_PATH]{};
    const UINT length = GetSystemDirectoryA(path, MAX_PATH - 16);
    if (length == 0 || length >= MAX_PATH - 16) {
        return 0;
    }
    std::strcat(path, "\\dxgi.dll");  // not one that lies beside the game
    const HMODULE library = LoadLibraryA(path);
    if (library == nullptr) {
        return 0;
    }

    uint32_t memory = 0;
    static constexpr GUID FACTORY = {0x7b7166ec, 0x21c7, 0x44ae, {0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69}};
    using create_t = HRESULT(WINAPI *)(REFIID, void **);
    const auto create = reinterpret_cast<create_t>(reinterpret_cast<void *>(GetProcAddress(library, "CreateDXGIFactory")));
    void *object = nullptr;
    if (create != nullptr && SUCCEEDED(create(FACTORY, &object)) && object != nullptr) {
        auto *factory = static_cast<IDXGIFactory *>(object);
        IDXGIAdapter *adapter = nullptr;
        for (UINT i = 0; SUCCEEDED(factory->lpVtbl->EnumAdapters(factory, i, &adapter)) && adapter != nullptr; ++i) {
            DXGI_ADAPTER_DESC description{};
            if (SUCCEEDED(adapter->lpVtbl->GetDesc(adapter, &description)) && description.VendorId == vendor && description.DeviceId == id) {
                memory = std::max(memory, static_cast<uint32_t>(description.DedicatedVideoMemory >> 20));
            }
            adapter->lpVtbl->Release(adapter);
            adapter = nullptr;
        }
        factory->lpVtbl->Release(factory);
    }
    FreeLibrary(library);
    return memory;
}

int real_cores()
{
    DWORD size = 0;
    GetLogicalProcessorInformation(nullptr, &size);
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> list(size / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
    if (list.empty() || GetLogicalProcessorInformation(list.data(), &size) == 0) {
        return 0;
    }
    return static_cast<int>(std::count_if(list.begin(), list.end(), [](const auto &e) { return e.Relationship == RelationProcessorCore; }));
}

// Speed of one core, 100 = Ryzen 7 9800X3D. The work is like that of the game: jumping through memory, comparing and
// multiplying matrices. Small pieces for 30 ms, the fastest one counts, so that other programs disturb little.
constexpr double REFERENCE_US = 200.0;

[[gnu::noinline]] uint32_t piece_of_work(std::vector<uint32_t> &chain, uint32_t at)
{
    float m[16];
    for (int i = 0; i < 16; ++i) {
        m[i] = (i % 5 == 0) ? 1.0f : 0.001f * static_cast<float>(i);
    }
    uint32_t sum = 0;
    for (int i = 0; i < 12000; ++i) {
        at = chain[at];
        sum = (at & 0x55) > 40 ? sum * 31 + at : sum ^ (at >> 3);
        float r[4];
        for (int k = 0; k < 4; ++k) {
            r[k] = m[k] * m[0] + m[4 + k] * m[1] + m[8 + k] * m[2] + m[12 + k] * 0.5f;
        }
        const float scale = 1.0f / (1.0f + std::fabs(r[0]) + std::fabs(r[3]));
        for (int k = 0; k < 4; ++k) {
            m[(i + k) & 15] = r[k] * scale + 0.01f;
        }
    }
    return sum + at + static_cast<uint32_t>(std::fabs(m[5]) * 1000.0f);
}

int measure_processor()
{
    std::vector<uint32_t> chain(32768);  // 128 KB, one long ring: an odd step visits every place
    for (uint32_t i = 0; i < chain.size(); ++i) {
        chain[i] = (i * 5 + 12345) & 32767;
    }
    LARGE_INTEGER frequency, start, before, now;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    before = start;
    int64_t best = 0;
    static volatile uint32_t s_keep = 0;  // the work must not be optimized away
    do {
        s_keep = piece_of_work(chain, s_keep & 32767);
        QueryPerformanceCounter(&now);
        const int64_t time = now.QuadPart - before.QuadPart;
        best = best == 0 ? time : std::min(best, time);
        before = now;
    } while ((now.QuadPart - start.QuadPart) * 1000 < frequency.QuadPart * 30);
    const double us = static_cast<double>(best) * 1000000.0 / static_cast<double>(frequency.QuadPart);
    return us > 0 ? static_cast<int>(std::lround(100.0 * REFERENCE_US / us)) : 0;
}

computer look_around()
{
    computer c;
    c.card = card_from_registry({});
    constexpr const char *CORE = "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    c.processor = read_text(HKEY_LOCAL_MACHINE, CORE, "ProcessorNameString");
    c.mhz = static_cast<int>(read_number(HKEY_LOCAL_MACHINE, CORE, "~MHz"));
    c.cores = real_cores();
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory) != 0) {
        c.ram = static_cast<int>(memory.ullTotalPhys >> 20);
    }

    c.width = modern_ini::get_int("Render", "Width", 0);
    c.height = modern_ini::get_int("Render", "Height", 0);
    DEVMODEA mode{};
    mode.dmSize = sizeof(mode);
    if ((c.width <= 0 || c.height <= 0) && EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode) != 0) {
        c.width = static_cast<int>(mode.dmPelsWidth);
        c.height = static_cast<int>(mode.dmPelsHeight);
    }
    return c;
}

// Computers for tests, [Quality] TestHardware
bool test_computer(const std::string &name, computer &c)
{
    struct sample {
        const char *name;
        computer pc;
    };
    const sample SAMPLES[] = {
        {"weak", {{"Intel(R) HD Graphics 4000", INTEL, 1024}, "test: Core i3-3217U", 2, 1800, 20, 4096, 1366, 768}},
        {"laptop", {{"Intel(R) Iris(R) Xe Graphics", INTEL, 128}, "test: Core i5-1135G7", 4, 2400, 60, 16384, 1920, 1080}},
        {"medium", {{"NVIDIA GeForce GTX 1050", NVIDIA, 2048}, "test: Core i5-6500", 4, 3200, 45, 8192, 1920, 1080}},
        {"high", {{"NVIDIA GeForce GTX 1650", NVIDIA, 4096}, "test: Ryzen 5 3600", 6, 3600, 55, 16384, 1920, 1080}},
        {"strong", {{"NVIDIA GeForce RTX 4070", NVIDIA, 12282}, "test: Ryzen 7 7700X", 8, 4500, 88, 32768, 2560, 1440}},
        {"unknown", {{"", 0, 0}, "", 0, 0, 0, 0, 0, 0}},
        {"deck", {{"AMD Custom GPU 0405 (RADV VANGOGH)", AMD, 1024}, "AMD Custom APU 0405", 4, 2800, 42, 14800, 1280, 800}},
    };
    for (const auto &s : SAMPLES) {
        if (name == s.name) {
            c = s.pc;
            return true;
        }
    }
    return false;
}

// Graphics inside of the processor, without memory of its own. What the drivers call their memory is no help there.
bool is_integrated(const card_t &card)
{
    const auto name = lower(card.name);
    if (card.vendor == INTEL) {
        // Cards are "Arc(TM) A770 Graphics" or "Arc(TM) B580 Graphics", the others "Arc(TM) Graphics" or "Arc(TM) 140V GPU".
        // The small A350M and A370M do not matter: they have 4 GB.
        const auto arc = name.find("arc");
        for (size_t i = arc; arc != std::string::npos && i + 3 < name.size(); ++i) {
            if (name[i] == ' ' && (name[i + 1] == 'a' || name[i + 1] == 'b') && std::isdigit(static_cast<unsigned char>(name[i + 2])) != 0) {
                return false;
            }
        }
        return true;
    }
    if (card.vendor == AMD) {
        if (contains(name, "vega") && contains(name, "graphics")) {
            return true;
        }
        if (contains(name, " rx ") || contains(name, " pro w")) {
            return false;
        }
        if (contains(name, "graphics")) {
            return true;
        }
        for (size_t i = 3; i < name.size(); ++i) {  // Radeon 780M
            if (name[i] == 'm' && std::isdigit(static_cast<unsigned char>(name[i - 1])) != 0 && !contains(name, " hd ") &&
                (i + 1 == name.size() || name[i + 1] == ' ')) {
                return true;
            }
        }
    }
    return false;
}

// LCD and OLED. The first look sees the number of the card only, Direct3D and Vulkan its name
bool is_deck(const computer &c)
{
    const auto card = lower(c.card.name);
    const auto processor = lower(c.processor);
    return contains(card, "vangogh") || contains(card, "graphics 163f") || contains(card, "graphics 1435") || contains(processor, "custom apu 0405") ||
           contains(processor, "custom apu 0932");
}

struct verdict {
    int card = LOW;
    int processor = LOW;
    int ram = LOW;
    int all() const { return std::min({card, processor, ram}); }
};

verdict judge(const computer &c, bool city)
{
    if (is_deck(c)) {
        return {MEDIUM, MEDIUM, MEDIUM};
    }
    verdict v;
    const auto name = lower(c.card.name);
    const double pixels = static_cast<double>(c.width) * c.height / 1000000.0;
    if (c.card.vendor != NVIDIA && c.card.vendor != AMD && c.card.vendor != INTEL) {
        // Not known at all: careful. Virtual cards and the basic driver of Windows: as little as possible.
        const bool software = contains(name, "basic") || contains(name, "virtual") || contains(name, "vmware") || contains(name, "remote");
        v.card = software ? LOW : MEDIUM;
    } else if (is_integrated(c.card)) {
        const bool newer = contains(name, "iris(r) xe") || contains(name, "arc") || contains(name, "radeon(tm) graphics") ||
                           contains(name, "660m") || contains(name, "680m") || contains(name, "740m") || contains(name, "760m") ||
                           contains(name, "780m") || contains(name, "840m") || contains(name, "860m") || contains(name, "880m") ||
                           contains(name, "890m") || contains(name, "8050s") || contains(name, "8060s");
        v.card = newer && pixels > 0 && pixels < 2.5 ? MEDIUM : LOW;
    } else {
        const auto mb = c.card.memory;
        v.card = mb == 0 ? MEDIUM : mb < 1000 ? LOW : mb < 3000 ? MEDIUM : mb < 5500 ? HIGH : ULTRA;
        // The picture style works on every pixel several times
        if ((pixels > 7.5 && mb < 11000) || (pixels > 4.5 && mb < 7500)) {
            v.card = std::max(v.card - 1, static_cast<int>(LOW));
        }
    }

    if (city) {
        v.card = quality_city::level(name, c.card.memory, is_integrated(c.card), pixels);
    }

    v.processor = c.score == 0 ? MEDIUM : c.score < 28 ? LOW : c.score < 42 ? MEDIUM : c.score < 60 ? HIGH : ULTRA;
    if (c.cores == 1) {
        v.processor = LOW;
    } else if (c.cores == 2) {
        v.processor = std::min(v.processor, static_cast<int>(MEDIUM));
    }
    // The game itself never needs more than 2 GB, the rest is for Windows and other programs
    v.ram = c.ram == 0 ? HIGH : c.ram < 3500 ? LOW : c.ram < 7000 ? MEDIUM : ULTRA;
    return v;
}

// What decides whether an older result still counts. Without everything that changes from start to start.
std::string signature(const computer &c)
{
    char text[400];
    std::snprintf(text, sizeof(text), "%s, %u MB | %s, %d cores | %d GB | %dx%d", c.card.name.empty() ? "unknown card" : c.card.name.c_str(),
                  static_cast<unsigned>(c.card.memory), c.processor.empty() ? "unknown processor" : c.processor.c_str(), c.cores,
                  (c.ram + 512) / 1024, c.width, c.height);
    return text;
}

// ---------------------------------------------------------------------------------------------
// State

struct {
    bool started = false;
    bool in_use = false;     // the ini has [Quality] Preset
    std::string preset;      // auto, low, medium, high, ultra, custom
    int level = HIGH;        // counts now
    int city_level = HIGH;   // the same for [Remastered]
    int automatic = -1;      // result of the detection, -1 = not looked at yet
    int city_automatic = -1; // the same for [Remastered]
    int processor = -1;      // level of the processor alone, only known with the new renderer
    bool known = false;      // the result was in the ini
    bool city = false;       // the new renderer runs. Before Direct3D exists: it ran the last time
    bool deck = false;       // the values of the Steam Deck count
    bool on_deck = false;    // this computer is one
    bool test = false;
    bool log = false;
    computer pc;
    std::string hardware;
    std::vector<std::string> at_start;
    std::vector<std::string> own;  // values of the player before he chose a preset in this session
} g;

struct {
    int seconds = 0;  // good seconds wanted, 0 = off
    int goal = 0;
    bool done = false;
    std::vector<float> rates;
    int64_t second_start = 0;
    int pictures = 0;
    int steps = 0;
    int warm_up = 0;
} g_measure;

// Straight from the ini, without the presets
std::string raw(const char *section, const char *key)
{
    std::string value;
    if (ini_store::find(section, key, value)) {
        return value;
    }
    char buffer[512]{};
    GetPrivateProfileStringA(section, key, "", buffer, sizeof(buffer), modern_ini::ini_path().c_str());
    value = buffer;
    if (const auto comment = value.find(';'); comment != std::string::npos) {
        value.erase(comment);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
        value.pop_back();
    }
    return value;
}

bool follows(const std::string &value)
{
    return value.empty() || _stricmp(value.c_str(), "auto") == 0;
}

bool same_number(const std::string &a, const std::string &b)
{
    return std::fabs(std::atof(a.c_str()) - std::atof(b.c_str())) < 0.0001;
}

int level_of(const std::string &name)
{
    for (int i = 0; i < LEVELS; ++i) {
        if (_stricmp(name.c_str(), NAMES[i]) == 0) {
            return i;
        }
    }
    return _stricmp(name.c_str(), DECK) == 0 ? MEDIUM : -1;
}

// Name of a result of the detection
const char *result_name(int level)
{
    return g.on_deck && level == MEDIUM ? DECK : NAMES[level];
}

bool is_automatic()
{
    return level_of(g.preset) < 0;
}

// After every change of the preset, of the results or of the renderer
void set_levels()
{
    const int chosen = level_of(g.preset);
    g.deck = g.preset == DECK || (chosen < 0 && g.on_deck);
    g.level = chosen >= 0 ? chosen : g.automatic;
    g.city_level = chosen >= 0 ? chosen : g.city && g.city_automatic >= 0 ? g.city_automatic : g.automatic;
    // "high" is as much as the new renderer needs from the card. Figures and distances cost the processor: a fast one keeps them
    if (chosen == HIGH && g.city && g.processor == ULTRA) {
        g.level = ULTRA;
    }
}

const char *preset_value(const entry &e)
{
    if (g.deck) {
        for (const auto &d : DECK_VALUES) {
            if (_stricmp(d.key, e.key) == 0 && _stricmp(d.section, e.section) == 0) {
                return d.value;
            }
        }
    }
    return e.values[_stricmp(e.section, "Remastered") == 0 ? g.city_level : g.level];
}

int own_values()
{
    return static_cast<int>(std::count_if(g_table.begin(), g_table.end(), [](const entry &e) {
        const auto value = raw(e.section, e.key);
        return !follows(value) && !same_number(value, preset_value(e));
    }));
}

std::string value_now(const entry &e)
{
    const auto value = raw(e.section, e.key);
    return follows(value) ? (g.in_use ? preset_value(e) : "") : value;
}

void detect()
{
    if (g.automatic >= 0) {
        return;
    }
    if (const auto test = lower(raw(SECTION, "TestHardware")); !test.empty()) {
        g.test = test_computer(test, g.pc);
        if (!g.test) {
            log_line("TestHardware: \"%s\" is not known, looking at the real hardware", test.c_str());
        }
    }
    if (!g.test) {
        g.pc = look_around();
    }
    g.hardware = signature(g.pc);
    g.on_deck = is_deck(g.pc);

    const auto result = lower(raw(SECTION, "Detected"));
    const int before = level_of(result);
    if (!g.test && before >= 0 && g.hardware == raw(SECTION, "Hardware") && g.on_deck == (result == DECK)) {
        g.automatic = before;
        g.city_automatic = level_of(raw(SECTION, "DetectedCity"));
        g.processor = level_of(raw(SECTION, "DetectedProcessor"));
        g.known = true;
        return;
    }
    if (!g.test) {
        g.pc.score = measure_processor();
    }
    const auto v = judge(g.pc, false);
    g.automatic = v.all();
    log_line("%s%s, %d MHz, speed of a core %d | card: %s, processor: %s, memory: %s -> %s", g.test ? "TEST " : "", g.hardware.c_str(),
             g.pc.mhz, g.pc.score, NAMES[v.card], NAMES[v.processor], NAMES[v.ram], result_name(g.automatic));
}

void write_values()
{
    for (const auto &e : g_table) {
        const auto value = raw(e.section, e.key);
        const bool own = !follows(value) && !same_number(value, preset_value(e));
        log_line("  [%s] %s = %s%s", e.section, e.key, value_now(e).c_str(), own ? " (own value)" : "");
    }
}

void start()
{
    if (g.started) {
        return;
    }
    g.started = true;
    g.preset = lower(raw(SECTION, "Preset"));
    g.in_use = !g.preset.empty();
    g.log = std::atoi(raw(SECTION, "Log").c_str()) != 0;
    if (g.in_use) {
        if (is_automatic() && g.preset != "auto" && g.preset != "custom") {
            log_line("Preset: \"%s\" is not known, auto is used", g.preset.c_str());
            g.preset = "auto";
        }
        g.city = level_of(raw(SECTION, "DetectedCity")) >= 0;
        if (is_automatic() || g.city) {
            detect();
        }
        set_levels();
        const auto seconds = raw(SECTION, "MeasureSeconds");
        g_measure.seconds = seconds.empty() ? 60 : std::clamp(std::atoi(seconds.c_str()), 0, 600);
        g_measure.goal = std::clamp(std::atoi(raw(SECTION, "MeasureGoal").c_str()), 0, 1000);
        g_measure.done = !g.test && g.known && !raw(SECTION, "Measured").empty();
        log_line("preset %s: %s, %d own values", g.preset.c_str(), g.deck ? DECK : NAMES[g.level], own_values());
    } else if (g.log) {
        log_line("no Preset in the ini, all values stay as they are");
    }
    if (g.log) {
        write_values();
    }
    for (size_t i = 0; i < g_table.size(); ++i) {
        g.at_start.push_back(value_now(g_table[i]));
    }
}

void apply_now()
{
    for (const auto &reload : g_reload) {
        reload();
    }
}

bool in_the_city()
{
    const auto world = var<uint32_t>(0x0095C770);
    const auto window = var<HWND>(0x00971F98);
    return world != 0 && *reinterpret_cast<const int *>(world + 0x238) > 0 && *reinterpret_cast<const uint32_t *>(world + 0x230) != 0 &&
           window != nullptr && GetForegroundWindow() == window;
}

void judge_rates()
{
    g_measure.done = true;
    auto &rates = g_measure.rates;
    const auto middle = rates.begin() + static_cast<std::ptrdiff_t>(rates.size() / 2);
    std::nth_element(rates.begin(), middle, rates.end());
    const float rate = *middle;
    if (g.deck) {  // made for it: only told, never lowered
        std::sort(rates.begin(), rates.end());
        char told[120];
        std::snprintf(told, sizeof(told), "%.0f fps in the city, slowest seconds %.0f, preset of the Steam Deck", static_cast<double>(rate),
                      static_cast<double>(rates[rates.size() / 20]));
        log_line("measured %s", told);
        if (!g.test && is_automatic()) {
            ini_store::set(SECTION, "Measured", told);
        }
        return;
    }

    // Nobody can be faster than the limit or the screen
    int goal = g_measure.goal > 0 ? g_measure.goal : 60;
    if (g_measure.goal == 0) {
        if (const int limit = modern_ini::get_int("Render", "FpsLimit", 120); limit > 0) {
            goal = std::min(goal, limit);
        }
        DEVMODEA mode{};
        mode.dmSize = sizeof(mode);
        if (modern_ini::get_int("Render", "VSync", 1) != 0 && EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode) != 0 &&
            mode.dmDisplayFrequency > 1) {
            goal = std::min(goal, static_cast<int>(mode.dmDisplayFrequency));
        }
    }

    const bool slow = rate < static_cast<float>(goal) * 0.75f;
    const bool lowered = slow && g.automatic > LOW;
    const int next = lowered ? g.automatic - 1 : g.automatic;
    const bool city_lowered = slow && g.city && g.city_automatic > LOW;
    char text[120];
    std::snprintf(text, sizeof(text), "%.0f fps of %d in the city, %s %s", static_cast<double>(rate), goal,
                  lowered || city_lowered ? "lowered to" : "stays", NAMES[g.city && g.city_automatic >= 0 ? g.city_automatic - (city_lowered ? 1 : 0) : next]);
    log_line("measured %s%s", text, lowered || city_lowered ? " from the next start on" : "");
    if (!g.test) {
        ini_store::set(SECTION, "Measured", text);
        if (lowered) {
            ini_store::set(SECTION, "Detected", NAMES[next]);
        }
        if (city_lowered) {
            ini_store::set(SECTION, "DetectedCity", NAMES[g.city_automatic - 1]);
        }
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace quality {

void add(const entry *entries, size_t count, void (*reload)())
{
    for (size_t i = 0; i < count; ++i) {
        g_table.push_back(entries[i]);
        if (g.started) {
            g.at_start.push_back(value_now(entries[i]));
        }
    }
    g_reload.push_back(reload);
}

bool knows(const char *section, const char *key)
{
    if (find(section, key) == nullptr) {
        return false;
    }
    start();
    return g.in_use;
}

void fill(const char *section, const char *key, std::string &value)
{
    if (!follows(value)) {
        return;
    }
    if (const auto *e = find(section, key); e != nullptr) {
        start();
        if (g.in_use) {
            value = preset_value(*e);
        }
    }
}

std::string to_store(const char *section, const char *key, const std::string &value)
{
    const auto *e = find(section, key);
    return e != nullptr && knows(section, key) && same_number(value, preset_value(*e)) ? "auto" : value;
}

bool standard(const char *section, const char *key, std::string &value)
{
    if (!knows(section, key)) {
        return false;
    }
    value = preset_value(*find(section, key));
    return true;
}

std::string chosen()
{
    start();
    return !g.in_use || g.preset == "custom" || own_values() > 0 ? "custom" : g.preset;
}

bool can_be_custom()
{
    return !g.own.empty() || chosen() == "custom";
}

void choose(const std::string &preset)
{
    const auto before = chosen();
    if (preset == before) {
        return;
    }
    if (preset == "custom") {
        if (g.own.empty()) {
            return;
        }
        for (size_t i = 0; i < g_table.size(); ++i) {
            ini_store::set(g_table[i].section, g_table[i].key, g.own[i]);
        }
    } else {
        if (before == "custom") {
            // Left and right run through all presets, so the player's own values have to come back
            g.own.clear();
            for (const auto &e : g_table) {
                const auto value = value_now(e);
                g.own.push_back(value.empty() ? "auto" : value);
            }
        }
        for (const auto &e : g_table) {
            ini_store::set(e.section, e.key, "auto");
        }
    }
    g.in_use = true;
    g.preset = preset;
    if (is_automatic()) {
        detect();
    }
    set_levels();
    ini_store::set(SECTION, "Preset", preset);
    if (preset == "auto" && !g.test && !g.known) {
        ini_store::set(SECTION, "Detected", result_name(g.automatic));
        ini_store::set(SECTION, "Hardware", g.hardware);
        ini_store::set(SECTION, "Measured", "");
        g.known = true;
    }
    if (g.log) {
        log_line("chosen in the menu: %s (%s)", preset.c_str(), NAMES[g.level]);
        write_values();
    }
    apply_now();
}

const char *automatic_level()
{
    start();
    detect();
    return result_name(g.city && g.city_automatic >= 0 ? g.city_automatic : g.automatic);
}

bool deck_offered()
{
    automatic_level();
    return g.on_deck || g.preset == DECK;
}

bool waits_for_restart()
{
    start();
    for (size_t i = 0; i < g_table.size(); ++i) {
        if (g_table[i].restart && !g.at_start[i].empty() && !same_number(g.at_start[i], value_now(g_table[i]))) {
            return true;
        }
    }
    return false;
}

void confirm(IDirect3D9 *d3d)
{
    start();
    if (!g.in_use) {
        return;
    }
    const bool city = render_choice::state() == render_choice::renderer::ready;
    const bool complete = g.known && (!city || g.city_automatic >= 0);
    if (g.city && !city && !g.test) {
        ini_store::set(SECTION, "DetectedCity", "");  // the next start is without it as well
    }
    g.city = city;
    if (complete || (!city && (!is_automatic() || g.test))) {
        set_levels();
        return;
    }
    detect();

    // The card the game really draws with. On laptops with two of them it is not always that of the main screen.
    D3DADAPTER_IDENTIFIER9 id{};
    if (!g.test && d3d != nullptr && SUCCEEDED(IDirect3D9_GetAdapterIdentifier(d3d, D3DADAPTER_DEFAULT, 0, &id))) {
        auto card = card_from_registry(id.Description);
        const auto dxgi = memory_from_dxgi(id.VendorId, id.DeviceId);
        if (g.log) {
            log_line("Direct3D: %s, vendor %04lX, registry %u MB, DXGI %u MB", id.Description, id.VendorId, static_cast<unsigned>(card.memory),
                     static_cast<unsigned>(dxgi));
        }
        card.name = id.Description;
        std::replace(card.name.begin(), card.name.end(), ';', ',');
        card.vendor = id.VendorId;
        card.memory = std::max(card.memory, dxgi);
        g.pc.card = card;
        g.on_deck = is_deck(g.pc);
    }
    if (!g.test) {
        g.pc.score = std::max(g.pc.score, measure_processor());  // the processor was perhaps still asleep the first time
    }
    const int level = g.known ? g.automatic : judge(g.pc, false).all();  // known: it may have been lowered after measuring
    g_measure.done = false;
    if (level != g.automatic) {
        log_line("second look: %s, %u MB, speed of a core %d -> %s from the next start on", g.pc.card.name.c_str(),
                 static_cast<unsigned>(g.pc.card.memory), g.pc.score, NAMES[level]);
        g_measure.done = true;  // the other preset is measured then
    }
    if (city) {
        const auto v = judge(g.pc, true);
        g.city_automatic = v.all();
        g.processor = v.processor;
        set_levels();
        log_line("new renderer, %dx%d, card: %s, processor: %s, memory: %s -> %s, all other settings: %s", g.pc.width, g.pc.height, NAMES[v.card],
                 NAMES[v.processor], NAMES[v.ram], NAMES[g.city_level], NAMES[g.level]);
        render_choice::refresh();  // its settings follow at once
    }
    g.known = true;  // the device may be made again
    if (g.test) {
        return;
    }
    // The signature is that of the first look: the next start compares it with the registry again.
    ini_store::hold(true);
    if (g.on_deck && raw(SECTION, "Detected") != DECK && std::atoi(raw("Render", "FpsLimit").c_str()) == 120) {
        ini_store::set("Render", "FpsLimit", std::to_string(DECK_LIMIT));  // once, from the next start on: steady instead of up and down
    }
    ini_store::set(SECTION, "Detected", result_name(level));
    ini_store::set(SECTION, "Hardware", g.hardware);
    ini_store::set(SECTION, "Measured", "");
    if (city) {
        ini_store::set(SECTION, "DetectedCity", result_name(g.city_automatic));
        ini_store::set(SECTION, "DetectedProcessor", NAMES[g.processor]);
    }
    ini_store::hold(false);
}

bool measuring()
{
    start();
    return g.in_use && !g_measure.done && g_measure.seconds > 0;
}

void picture_shown(int steps)
{
    if (!measuring()) {
        return;
    }
    auto &m = g_measure;
    ++m.pictures;
    m.steps += steps;
    static const int64_t s_frequency = [] {
        LARGE_INTEGER value;
        QueryPerformanceFrequency(&value);
        return value.QuadPart;
    }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const int64_t passed = now.QuadPart - m.second_start;
    if (m.second_start != 0 && passed < s_frequency) {
        return;
    }
    const float seconds = static_cast<float>(passed) / static_cast<float>(s_frequency);
    const float rate = static_cast<float>(m.pictures) / seconds;
    // Seconds with loading, menus or another window in front do not count. Without steps the game stands still.
    const bool good = m.second_start != 0 && seconds < 1.6f && m.steps >= 10 && in_the_city();
    m.second_start = now.QuadPart;
    m.pictures = 0;
    m.steps = 0;
    if (!good) {
        m.warm_up = std::max(m.warm_up, 3);
        return;
    }
    static bool s_first = true;
    if (s_first) {
        s_first = false;
        m.warm_up = 20;  // the districts are still being loaded
    }
    if (m.warm_up > 0) {
        --m.warm_up;
        return;
    }
    // Only the detected preset is judged, not what the player set himself
    if (chosen() != "auto" && chosen() != DECK) {
        m.done = true;
        return;
    }
    if (chosen() == "auto" && g.level != g.automatic) {
        m.done = true;
        return;
    }
    for (size_t i = 0; i < g_table.size(); ++i) {
        if (!same_number(g.at_start[i], value_now(g_table[i]))) {  // changed in this session
            m.done = true;
            return;
        }
    }
    m.rates.push_back(rate);
    if (static_cast<int>(m.rates.size()) >= m.seconds) {
        judge_rates();
    }
}

}  // namespace quality
