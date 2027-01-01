#include "world_map.h"

#include "modapi/mod_loader.h"

#include "controller_ini.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

struct source {
    std::string name;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    std::vector<uint8_t> dds;
};

std::vector<source> g_sources;       // belongs to the thread until g_read reaches the entry
std::atomic<size_t> g_read{0};
size_t g_created = 0;
bool g_started = false;
std::vector<world_map::tile> g_tiles;

struct vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

uint32_t name_hash(const std::string &name)
{
    uint32_t hash = 0;
    for (const char c : name) {
        hash = hash * 33 + static_cast<uint32_t>(std::tolower(static_cast<unsigned char>(c)));
    }
    return hash;
}

constexpr uint32_t MAGIC = 0x20534444;  // "DDS "
constexpr uint32_t DXT1 = 0x31545844;

uint32_t word(const std::vector<uint8_t> &data, size_t at)
{
    uint32_t value = 0;
    if (at + 4 <= data.size()) {
        std::memcpy(&value, data.data() + at, 4);
    }
    return value;
}

bool is_picture(const std::vector<uint8_t> &dds)
{
    const auto height = word(dds, 12);
    const auto width = word(dds, 16);
    return dds.size() > 128 && word(dds, 0) == MAGIC && word(dds, 84) == DXT1 && width >= 4 && width <= 1024 && height >= 4 &&
           height <= 1024 && (width & (width - 1)) == 0 && (height & (height - 1)) == 0 &&
           dds.size() >= 128 + width * height / 2;
}

bool read_part(FILE *file, uint32_t offset, size_t size, std::vector<uint8_t> &out)
{
    out.assign(size, 0);
    if (std::fseek(file, static_cast<long>(offset), SEEK_SET) != 0) {
        return false;
    }
    out.resize(std::fread(out.data(), 1, size, file));
    return !out.empty();
}

// Directory of a pack: 13 lists, the third one names the textures. See work\carnage\tools\pk.js
bool find_in_pack(FILE *file, uint32_t hash, std::vector<uint8_t> &dds)
{
    std::vector<uint8_t> head;
    if (!read_part(file, 0, 0x20, head) || head.size() < 0x20) {
        return false;
    }
    const auto directory = word(head, 0x18);
    const auto base = word(head, 0x1C);
    std::vector<uint8_t> list;
    if (directory == 0 || base <= directory || base - directory > 0x400000 || !read_part(file, directory, base - directory, list)) {
        return false;
    }

    const auto align = [](uint32_t at, uint32_t to) { return (at + to - 1) / to * to; };
    const auto count = [&list](uint32_t i) { return word(list, 16 + i * 8 + 4) & 0xFFFF; };
    uint32_t at = align(16 + 0x2BC, 8);
    at = align(align(align(at, 4) + 4 * count(0), 4), 8);
    at = align(at + 16 * count(1), 4);
    at = align(at, 8);
    for (uint32_t i = 0; i < count(2); ++i, at += 12) {
        const auto size = word(list, at + 4) >> 8;
        if (word(list, at) == hash && size > 128 && size < 0x100000) {
            return read_part(file, base + word(list, at + 8), size, dds) && is_picture(dds);
        }
    }
    return false;
}

DWORD WINAPI read_thread(void *)
{
    using namespace modern_ini;
    std::string folder = get_string("Textures", "Path", "mods\\textures");
    const bool own_path = _stricmp(folder.c_str(), "mods\\textures") != 0;
    if (own_path && folder.find(':') == std::string::npos) {
        folder = exe_dir() + folder;
    }
    const bool replaced = get_int("Textures", "Enabled", 1) != 0;
    const auto packs = exe_dir() + "data\\packs\\pc\\";

    for (auto &s : g_sources) {
        const auto hash = name_hash(s.name);
        char file_name[24];
        std::snprintf(file_name, sizeof(file_name), "\\%08x.dds", static_cast<unsigned>(hash));
        bool ok = false;
        if (replaced) {
            if (FILE *file = std::fopen((own_path ? folder + file_name : mod_loader::find_file(std::string{"textures"} + file_name)).c_str(), "rb")) {
                ok = read_part(file, 0, 0x100000, s.dds) && is_picture(s.dds);
                std::fclose(file);
            }
        }
        if (!ok) {
            if (FILE *file = std::fopen((packs + s.name + ".PCPACK").c_str(), "rb")) {
                ok = find_in_pack(file, hash, s.dds);
                std::fclose(file);
            }
        }
        if (!ok) {
            s.dds.clear();
        }
        ++g_read;
    }
    return 0;
}

IDirect3DTexture9 *create(IDirect3DDevice9 *dev, const std::vector<uint8_t> &dds)
{
    const auto height = word(dds, 12);
    const auto width = word(dds, 16);
    // Only levels that are really there
    UINT levels = 0;
    size_t size = 128;
    for (UINT i = 0; i < std::max<UINT>(word(dds, 28), 1); ++i) {
        const auto w = std::max<uint32_t>(width >> i, 1);
        const auto h = std::max<uint32_t>(height >> i, 1);
        size += static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4) * 8;
        if (size > dds.size() || (i > 0 && (width >> i) == 0 && (height >> i) == 0)) {
            break;
        }
        ++levels;
    }

    IDirect3DTexture9 *texture = nullptr;
    if (levels == 0 || FAILED(IDirect3DDevice9_CreateTexture(dev, width, height, levels, 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &texture, nullptr))) {
        return nullptr;
    }

    const auto *from = dds.data() + 128;
    for (UINT i = 0; i < levels; ++i) {
        const auto row = static_cast<size_t>((std::max<uint32_t>(width >> i, 1) + 3) / 4) * 8;
        const auto rows = (std::max<uint32_t>(height >> i, 1) + 3) / 4;
        D3DLOCKED_RECT lock{};
        if (FAILED(IDirect3DTexture9_LockRect(texture, i, &lock, nullptr, 0))) {
            IDirect3DTexture9_Release(texture);
            return nullptr;
        }
        for (uint32_t y = 0; y < rows; ++y, from += row) {
            std::memcpy(static_cast<uint8_t *>(lock.pBits) + static_cast<size_t>(y) * static_cast<size_t>(lock.Pitch), from, row);
        }
        IDirect3DTexture9_UnlockRect(texture, i);
    }
    return texture;
}

}  // namespace

void world_map::prepare()
{
    const auto world = var<uint32_t>(0x0095C770);
    const auto terrain = world != 0 ? mem<uint32_t>(world + 0x1AC) : 0;
    if (g_started || terrain == 0 || mem<uint32_t>(terrain) == 0) {
        return;
    }

    const auto regions = mem<uint32_t>(terrain);
    const int count = mem<int>(terrain + 0x0C);
    for (int i = 0; i < count && i < 1000; ++i) {
        const auto region = mem<uint32_t>(regions + static_cast<uint32_t>(i) * 4);
        if (region == 0 || (mem<uint32_t>(region + 0x50) & 0x40100u) != 0 || mem<uint32_t>(region + 0x64) == 0) {
            continue;
        }
        const char *name = mem<const char *>(region + 0x78 + 8);
        // Districts of the city have two letters, buildings longer names
        if (name == nullptr || std::strlen(name) != 2) {
            continue;
        }

        vec3 low{};
        vec3 high{};
        using extents_t = void(__fastcall *)(uint32_t, uint32_t, vec3 *, vec3 *);
        reinterpret_cast<extents_t>(0x0052E770)(region, 0, &low, &high);
        g_sources.push_back({name, std::min(low.x, high.x), std::min(low.z, high.z), std::max(low.x, high.x), std::max(low.z, high.z), {}});
    }
    if (g_sources.empty()) {
        return;  // not the city yet
    }

    g_started = true;
    if (const auto thread = CreateThread(nullptr, 0, read_thread, nullptr, 0, nullptr)) {
        SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(thread);
    }
}

float world_map::update(IDirect3DDevice9 *dev)
{
    for (int i = 0; i < 12 && g_created < g_read; ++i, ++g_created) {
        auto &s = g_sources[g_created];
        if (s.dds.empty()) {
            continue;
        }
        if (auto *texture = create(dev, s.dds)) {
            g_tiles.push_back({texture, s.x0, s.z0, s.x1, s.z1});
        }
        std::vector<uint8_t>{}.swap(s.dds);
    }
    return g_sources.empty() ? 0.0f : static_cast<float>(g_created) / static_cast<float>(g_sources.size());
}

const std::vector<world_map::tile> &world_map::tiles()
{
    return g_tiles;
}
