#include "hud_portrait.h"

#include "modapi/mod_loader.h"

#include "suits.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace hud_portrait {
namespace {

// Folder with _base in it
std::string root()
{
    auto base = mod_loader::find_file("suits\\_base");
    return base.empty() ? base : base.substr(0, base.size() - 5);
}

struct file_t {
    std::string path;
    std::vector<uint8_t> data;  // empty = missing or unusable
};

// Read by a thread of its own: opening a file can take long enough to be seen.
struct {
    SRWLOCK lock{};
    HANDLE wake = nullptr;
    std::vector<std::string> wanted;  // paths
    std::vector<file_t> read;
} g_reader;

constexpr size_t LARGEST = 2 * 1024 * 1024;

std::vector<uint8_t> read_file(const std::string &path)
{
    std::vector<uint8_t> data;
    if (FILE *file = std::fopen(path.c_str(), "rb")) {
        std::fseek(file, 0, SEEK_END);
        const long size = std::ftell(file);
        std::fseek(file, 0, SEEK_SET);
        if (size > 0 && static_cast<size_t>(size) <= LARGEST) {
            data.resize(static_cast<size_t>(size));
            if (std::fread(data.data(), 1, data.size(), file) != data.size()) {
                data.clear();
            }
        }
        std::fclose(file);
    }
    return data;
}

DWORD WINAPI read_thread(void *)
{
    while (WaitForSingleObject(g_reader.wake, INFINITE) == WAIT_OBJECT_0) {
        for (;;) {
            AcquireSRWLockExclusive(&g_reader.lock);
            std::string path;
            if (!g_reader.wanted.empty()) {
                path = std::move(g_reader.wanted.front());
                g_reader.wanted.erase(g_reader.wanted.begin());
            }
            ReleaseSRWLockExclusive(&g_reader.lock);
            if (path.empty()) {
                break;
            }
            auto data = read_file(path);
            AcquireSRWLockExclusive(&g_reader.lock);
            g_reader.read.push_back({path, std::move(data)});
            ReleaseSRWLockExclusive(&g_reader.lock);
        }
    }
    return 0;
}

bool request(const std::string &path)
{
    if (g_reader.wake == nullptr) {
        g_reader.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        const HANDLE thread = g_reader.wake != nullptr ? CreateThread(nullptr, 0, read_thread, nullptr, 0, nullptr) : nullptr;
        if (thread == nullptr) {
            return false;
        }
        CloseHandle(thread);
    }
    AcquireSRWLockExclusive(&g_reader.lock);
    g_reader.wanted.push_back(path);
    ReleaseSRWLockExclusive(&g_reader.lock);
    SetEvent(g_reader.wake);
    return true;
}

// DXT1 or DXT5 with all levels, as portrait.js writes them. MANAGED, so a Reset of the device needs nothing.
IDirect3DTexture9 *create(IDirect3DDevice9 *dev, const std::vector<uint8_t> &data)
{
    constexpr size_t HEADER = 128;
    const auto u32 = [&data](size_t at) {
        uint32_t value = 0;
        std::memcpy(&value, data.data() + at, 4);
        return value;
    };
    if (dev == nullptr || data.size() <= HEADER || std::memcmp(data.data(), "DDS ", 4) != 0) {
        return nullptr;
    }
    const uint32_t height = u32(12);
    const uint32_t width = u32(16);
    const uint32_t levels = std::max(u32(28), 1u);
    const uint32_t format = u32(84);
    const uint32_t block = format == D3DFMT_DXT1 ? 8 : (format == D3DFMT_DXT5 ? 16 : 0);
    if (block == 0 || width < 4 || height < 4 || width > 1024 || height > 1024 || (width & (width - 1)) != 0 ||
        (height & (height - 1)) != 0 || levels > 11 || (std::max(width, height) >> (levels - 1)) == 0) {
        return nullptr;
    }

    IDirect3DTexture9 *texture = nullptr;
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, width, height, levels, 0, static_cast<D3DFORMAT>(format), D3DPOOL_MANAGED,
                                              &texture, nullptr))) {
        return nullptr;
    }
    size_t at = HEADER;
    for (uint32_t i = 0; i < levels; ++i) {
        const size_t line = size_t{(std::max(width >> i, 1u) + 3) / 4} * block;
        const uint32_t lines = (std::max(height >> i, 1u) + 3) / 4;
        D3DLOCKED_RECT area{};
        if (at + line * lines > data.size() || FAILED(IDirect3DTexture9_LockRect(texture, i, &area, nullptr, 0))) {
            IDirect3DTexture9_Release(texture);
            return nullptr;
        }
        for (uint32_t y = 0; y < lines; ++y) {
            std::memcpy(static_cast<uint8_t *>(area.pBits) + y * static_cast<size_t>(area.Pitch), data.data() + at, line);
            at += line;
        }
        IDirect3DTexture9_UnlockRect(texture, i);
    }
    return texture;
}

struct {
    figure who = SPIDER;
    std::string path;     // wanted
    bool waiting = false;
    IDirect3DTexture9 *texture = nullptr;
    IDirect3DTexture9 *last = nullptr;  // released one change later, no list uses it any more by then
} g_shown;

void show(IDirect3DTexture9 *texture)
{
    if (g_shown.last != nullptr) {
        IDirect3DTexture9_Release(g_shown.last);
    }
    g_shown.last = g_shown.texture;
    g_shown.texture = texture;
}

// The other persons. An address stays valid: textures are never released.
struct person_t {
    std::string name;
    std::string path;
    face_t face;
};
std::vector<person_t> g_persons;

// Hands out what the thread has read: to the player's picture and to all persons with the same file
void collect(IDirect3DDevice9 *dev)
{
    if (TryAcquireSRWLockExclusive(&g_reader.lock) == FALSE) {
        return;
    }
    const auto files = std::move(g_reader.read);
    g_reader.read.clear();
    ReleaseSRWLockExclusive(&g_reader.lock);
    for (const auto &file : files) {
        if (g_shown.waiting && file.path == g_shown.path) {
            g_shown.waiting = false;
            show(create(dev, file.data));
        }
        for (auto &person : g_persons) {
            if (person.face.waiting && file.path == person.path) {
                person.face = {create(dev, file.data), false};
            }
        }
    }
}

// Name of a costume of the game, empty = the usual figure
std::string costume_of(const char *hero_name)
{
    std::string name;
    for (const char *c = hero_name != nullptr ? hero_name : ""; *c != '\0' && name.size() < 40; ++c) {
        const auto letter = static_cast<unsigned char>(*c);
        if (std::isalnum(letter) == 0 && *c != '_') {
            return {};
        }
        name += static_cast<char>(std::tolower(letter));
    }
    constexpr const char ENDING[] = "_costume";
    constexpr size_t LENGTH = sizeof(ENDING) - 1;
    if (name.size() > LENGTH && name.compare(name.size() - LENGTH, LENGTH, ENDING) == 0) {
        name.resize(name.size() - LENGTH);
    }
    return name == "ultimate_spiderman" || name == "venom" ? std::string{} : name;
}

std::string path_for(figure who, const char *hero_name)
{
    static const std::string s_root = root();
    const auto base = [](const std::string &name) { return s_root + "_base\\portrait_" + name + ".dds"; };
    if (who == SPIDER && suits::wears_mask_costume() && suits::is_unmasked(suits::SPIDER, suits::seen_suit())) {
        return base("peter_parker");
    }
    // Carnage lives in the figure of Venom, and our costumes lie on both kinds of Venom
    const auto *over_venom = who == VENOM && !suits::all().empty() ? suits::worn(suits::VENOM) : nullptr;
    if (who != CARNAGE && (over_venom == nullptr || over_venom->costume >= 0 || over_venom->broken)) {
        if (const auto costume = costume_of(hero_name); !costume.empty()) {
            return base(costume);
        }
    }
    if (who == PETER) {
        return base("peter_parker");
    }
    const auto figure = who == VENOM ? suits::VENOM : (who == CARNAGE ? suits::CARNAGE : suits::SPIDER);
    const auto *suit = suits::all().empty() ? nullptr : suits::worn(figure);
    // A costume with a model of its own is not worn yet or not here (arena), otherwise its name was found above.
    if (suit != nullptr && !suit->broken && suit->costume < 0) {
        return suit->folder + "portrait.dds";
    }
    return base(who == VENOM ? "venom" : (who == CARNAGE ? "carnage" : "spider"));
}

}  // namespace

IDirect3DTexture9 *get(IDirect3DDevice9 *dev, figure who, const char *hero_name)
{
    auto path = path_for(who, hero_name);
    if (path != g_shown.path) {
        if (who != g_shown.who) {
            show(nullptr);
        }
        g_shown.who = who;
        g_shown.path = std::move(path);
        g_shown.waiting = request(g_shown.path);
        if (!g_shown.waiting) {
            show(nullptr);
        }
    }
    if (g_shown.waiting) {
        collect(dev);
    }
    return g_shown.texture;
}

face_t face(IDirect3DDevice9 *dev, const char *name)
{
    if (name == nullptr || *name == '\0') {
        return {};
    }
    const auto find = [name] { return std::find_if(g_persons.begin(), g_persons.end(), [name](const person_t &p) { return p.name == name; }); };
    auto it = find();
    if (it == g_persons.end()) {
        static const std::string s_folder = root() + "_base\\portrait_";
        g_persons.push_back({name, s_folder + name + ".dds", {}});
        it = std::prev(g_persons.end());
        it->face.waiting = request(it->path);
    }
    if (it->face.waiting) {
        collect(dev);
    }
    return it->face;
}

}  // namespace hud_portrait
