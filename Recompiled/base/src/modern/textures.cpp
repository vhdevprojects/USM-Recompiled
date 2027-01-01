#include "textures.h"

#include "controller_ini.h"
#include "modapi/mod_loader.h"

#include "carnage_pack.h"
#include "fixedstring.h"
#include "func_wrapper.h"
#include "ngl.h"
#include "profile.h"
#include "string_hash.h"
#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

// Every DDS the game loads ends up in nglConstructTexture (0x0077AB30), which has exactly three callers:
//   0x0056BBF5 texture_resource_handler (all textures of the PCPACK files)
//   0x00773322 nglLoadTextureInPlace, 0x00773900 built-in default texture
// The first two are redirected here (the default texture stays as it is). A replacement is handed to the original loader instead of the pack data,
// so creation, reference counting and destruction stay entirely in the original code.
// Afterwards the original width/height are written back into nglTexture: the font code divides pixel
// coordinates by them (UV = pixel / width), everything else uses normalised UVs.

namespace {

constexpr uint32_t FOURCC_DDS = 0x20534444;
constexpr uint32_t DDSD_LINEARSIZE_ = 0x80000;
constexpr size_t HEADER_SIZE = 128;

struct dds_header {
    uint32_t magic;
    uint32_t size;
    uint32_t flags;
    uint32_t height;
    uint32_t width;
    uint32_t linear_size;
    uint32_t depth;
    uint32_t mips;
    uint32_t reserved[11];
    uint32_t pf_size;
    uint32_t pf_flags;
    uint32_t fourcc;
    uint32_t bits;
    uint32_t masks[4];
    uint32_t caps[4];
    uint32_t reserved2;
};
static_assert(sizeof(dds_header) == HEADER_SIZE);

struct settings_t {
    bool enabled;
    bool dump_names;
    bool read_ahead;
    uint32_t max_size;
    uint32_t min_free_mb;
    char path[MAX_PATH];
    char log_file[MAX_PATH];
};

settings_t settings{};

std::map<uint32_t, std::string> *replacements = nullptr;

void index_folder(const std::string &folder)
{

    // First files named by hash, then files named by texture name, so that a hand-made NAME.dds wins.
    for (int pass = 0; pass < 2; ++pass) {
        WIN32_FIND_DATAA data;
        auto find = FindFirstFileA((folder + "*.dds").c_str(), &data);
        if (find == INVALID_HANDLE_VALUE) {
            return;
        }

        do {
            std::string stem{data.cFileName};
            auto dot = stem.rfind('.');
            if (dot == std::string::npos) {
                continue;
            }
            stem.resize(dot);

            const bool is_hash =
                stem.size() == 8 && stem.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
            if (is_hash == (pass == 0)) {
                const uint32_t hash = is_hash ? strtoul(stem.c_str(), nullptr, 16) : to_hash(stem.c_str());
                (*replacements)[hash] = folder + data.cFileName;
            }
        } while (FindNextFileA(find, &data));

        FindClose(find);
    }
}

void build_index()
{
    replacements = new std::map<uint32_t, std::string>{};
    if (settings.path[0] != '\0') {  // Path in the ini
        index_folder(std::string{settings.path} + "\\");
        return;
    }
    // The most important folder last, so that it wins
    const auto folders = mod_loader::folders("textures");
    for (auto folder = folders.rbegin(); folder != folders.rend(); ++folder) {
        index_folder(*folder);
    }
}

// Reads all replacements once, so that Windows has them in memory when a district needs them. The list does not change
// any more once it is complete.
DWORD WINAPI read_ahead(void *)
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    static char buffer[256 * 1024];
    for (const auto &[hash, name] : *replacements) {
        auto file = CreateFileA(name.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD done = 0;
            while (ReadFile(file, buffer, sizeof(buffer), &done, nullptr) != 0 && done != 0) {
            }
            CloseHandle(file);
        }
    }
    return 0;
}

uint32_t free_address_space_mb()
{
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    return static_cast<uint32_t>(status.ullAvailVirtual >> 20);
}

// Size of one mip level in bytes, 0 for formats that are not accepted as replacement.
size_t level_size(const dds_header &h, uint32_t w, uint32_t height)
{
    if ((h.pf_flags & 4) != 0) {
        const size_t blocks = static_cast<size_t>((w + 3) / 4) * ((height + 3) / 4);
        switch (h.fourcc) {
        case D3DFMT_DXT1:
            return blocks * 8;
        case D3DFMT_DXT3:
        case D3DFMT_DXT5:
            return blocks * 16;
        default:
            return 0;
        }
    }

    // Same test as the loader at 0x0077A6C3 uses for A8R8G8B8
    if (h.pf_flags == 0x41 && h.bits == 32 && h.masks[3] == 0xFF000000) {
        return static_cast<size_t>(w) * height * 4;
    }

    return 0;
}

bool is_pow2(uint32_t v)
{
    return v != 0 && (v & (v - 1)) == 0;
}

struct mapped_file {
    uint8_t *view = nullptr;
    size_t size = 0;

    explicit mapped_file(const char *path)
    {
        auto file =
            CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            return;
        }

        this->size = GetFileSize(file, nullptr);
        if (this->size != INVALID_FILE_SIZE && this->size > HEADER_SIZE) {
            // Private copy: the loader writes a marker into the header, the file itself stays untouched.
            auto mapping = CreateFileMappingA(file, nullptr, PAGE_WRITECOPY, 0, 0, nullptr);
            if (mapping != nullptr) {
                this->view = static_cast<uint8_t *>(MapViewOfFile(mapping, FILE_MAP_COPY, 0, 0, 0));
                CloseHandle(mapping);
            }
        }

        CloseHandle(file);
    }

    mapped_file(const mapped_file &) = delete;
    mapped_file &operator=(const mapped_file &) = delete;

    ~mapped_file()
    {
        if (this->view != nullptr) {
            UnmapViewOfFile(this->view);
        }
    }

    // Returns a complete DDS inside the view (possibly without its largest mip levels) or nullptr.
    dds_header *prepare()
    {
        if (this->view == nullptr) {
            return nullptr;
        }

        auto h = *reinterpret_cast<dds_header *>(this->view);
        if (h.magic != FOURCC_DDS || h.size != 124 || !is_pow2(h.width) || !is_pow2(h.height) || h.width > 8192 ||
            h.height > 8192 || h.width < 4 || h.height < 4 || h.mips > 14 || (h.caps[1] & 0xFE00) != 0) {
            return nullptr;
        }

        if (h.mips == 0) {
            h.mips = 1;
        }

        size_t total = HEADER_SIZE;
        for (auto i = 0u; i < h.mips; ++i) {
            const auto bytes = level_size(h, std::max<uint32_t>(1u, h.width >> i), std::max<uint32_t>(1u, h.height >> i));
            if (bytes == 0) {
                return nullptr;
            }
            total += bytes;
        }
        if (total > this->size) {
            return nullptr;
        }

        size_t skip = 0;
        // Direct3D refuses block compressed textures whose top level is smaller than 4x4.
        while (std::max<uint32_t>(h.width, h.height) > settings.max_size && h.mips > 1 &&
               std::min<uint32_t>(h.width, h.height) >= 8) {
            skip += level_size(h, h.width, h.height);
            h.width = std::max<uint32_t>(1u, h.width / 2);
            h.height = std::max<uint32_t>(1u, h.height / 2);
            --h.mips;
        }

        // The loader never evaluates the size field, it is only kept consistent.
        h.linear_size = level_size(h, h.width, h.height);
        h.flags = (h.flags & ~0x800008u) | DDSD_LINEARSIZE_;  // no DEPTH / PITCH

        auto *result = reinterpret_cast<dds_header *>(this->view + skip);
        *result = h;
        return result;
    }
};

void log_texture(uint32_t hash, const char *name, const dds_header &orig, const char *result, const nglTexture *tex)
{
    if (auto *file = fopen(settings.log_file, "a"); file != nullptr) {
        char fourcc[5]{};
        memcpy(fourcc, &orig.fourcc, 4);
        fprintf(file,
                "%08x %-28s %ux%u %s mips=%u -> %s levels=%u freeMB=%u\n",
                static_cast<unsigned>(hash),
                name,
                static_cast<unsigned>(orig.width),
                static_cast<unsigned>(orig.height),
                (orig.pf_flags & 4) != 0 ? fourcc : "raw",
                static_cast<unsigned>(orig.mips),
                result,
                tex != nullptr ? static_cast<unsigned>(tex->m_numLevel) : 0u,
                static_cast<unsigned>(free_address_space_mb()));
        fclose(file);
    }
}

nglTexture *original(const tlFixedString &name, nglTextureFileFormat format, void *data, unsigned int size)
{
    return (nglTexture *)CDECL_CALL(0x0077AB30, &name, format, data, size);
}

nglTexture *construct_texture(const tlFixedString &name, nglTextureFileFormat format, void *data, unsigned int size)
{
    auto *orig = static_cast<dds_header *>(data);
    // Only plain DDS files; IFL animation lists (3) refer to textures that come through here one by one.
    if (static_cast<int>(format) != 0 || orig == nullptr || orig->magic != FOURCC_DDS ||
        (orig->caps[1] & 0xFE00) != 0) {
        return original(name, format, data, size);
    }

    if (replacements == nullptr) {
        build_index();
        if (settings.read_ahead) {
            if (auto thread = CreateThread(nullptr, 64 * 1024, read_ahead, nullptr, 0, nullptr); thread != nullptr) {
                CloseHandle(thread);
            }
        }
    }

    const profile::scope time{profile::P_TEXTURE};
    profile::count(profile::C_TEXTURES);

    // The game passes "0x%08x" as name when its string dictionary does not know the hash.
    const char *text = name.field_4;
    uint32_t hash = static_cast<uint32_t>(name.m_hash);
    if (text[0] == '0' && text[1] == 'x') {
        hash = strtoul(text, nullptr, 16);
    }

    // Carnage uses Venom's pack with a few pictures changed; the replacements have to follow.
    const auto change = carnage_pack::find_change(data);
    if (change.other_hash != 0) {
        hash = change.other_hash;
    }

    const char *result = "original";
    nglTexture *tex = nullptr;

    if (auto it = replacements->find(hash); it != replacements->end()) {
        if (free_address_space_mb() < settings.min_free_mb) {
            result = "original (address space low)";
        } else {
            mapped_file file{it->second.c_str()};
            auto *dds = file.prepare();
            if (dds == nullptr) {
                result = "original (replacement invalid)";
            } else {
                // These words control flags in nglTexture (0x0077A5FF), keep them as they were.
                memcpy(dds->reserved, orig->reserved, sizeof(dds->reserved));
                if (change.red) {
                    auto *bytes = reinterpret_cast<uint8_t *>(dds);
                    carnage_pack::make_red(bytes, file.size - static_cast<size_t>(bytes - file.view));
                }

                const auto width = orig->width;
                const auto height = orig->height;
                tex = original(name, format, dds, size);
                if (tex != nullptr) {
                    tex->m_width = width;
                    tex->m_height = height;
                    reinterpret_cast<uint8_t *>(data)[0x7F] = 0x4D;  // "consumed" marker, as 0x0077A814 does
                    result = it->second.c_str();
                } else {
                    result = "original (replacement rejected)";
                }
            }
        }
    }

    if (tex == nullptr) {
        tex = original(name, format, data, size);
    }

    if (settings.dump_names) {
        log_texture(hash, text, *orig, result, tex);
    }
    if (time.start != 0) {
        profile::add_note(text, time.start);
    }

    return tex;
}

}  // namespace

void modern_textures_patch()
{
    char dir[MAX_PATH]{};
    GetModuleFileNameA(nullptr, dir, MAX_PATH - 1);
    if (auto *slash = strrchr(dir, '\\'); slash != nullptr) {
        slash[1] = '\0';
    }

    const auto ini = std::string{dir} + "usm_modern.ini";
    settings.enabled = GetPrivateProfileIntA("Textures", "Enabled", 1, ini.c_str()) != 0;
    if (!settings.enabled) {
        return;
    }

    settings.dump_names = GetPrivateProfileIntA("Textures", "DumpNames", 0, ini.c_str()) != 0;
    settings.read_ahead = GetPrivateProfileIntA("Textures", "ReadAhead", 0, ini.c_str()) != 0;
    settings.max_size = static_cast<uint32_t>(std::max(modern_ini::get_int("Textures", "MaxSize", 2048), 16));
    settings.min_free_mb = GetPrivateProfileIntA("Textures", "MinFreeMB", 400, ini.c_str());

    char path[MAX_PATH]{};
    GetPrivateProfileStringA("Textures", "Path", "mods\\textures", path, MAX_PATH, ini.c_str());
    const bool absolute = path[0] != '\0' && (path[1] == ':' || path[0] == '\\');
    if (_stricmp(path, "mods\\textures") != 0) {
        snprintf(settings.path, MAX_PATH, "%s%s", absolute ? "" : dir, path);
    }
    snprintf(settings.log_file, MAX_PATH, "%susm_textures.log", dir);
    if (settings.dump_names) {
        DeleteFileA(settings.log_file);
    }

    REDIRECT(0x0056BBF5, construct_texture);
    REDIRECT(0x00773322, construct_texture);
}
