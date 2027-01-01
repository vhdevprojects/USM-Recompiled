#include "load_film.h"

#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

struct film_t {
    std::string folder;
    UINT width = 480;
    UINT height = 0;
    IDirect3DSurface9 *memory = nullptr;
    std::vector<uint8_t> last;
    DWORD last_time = 0;
    int number = 0;
    int pictures = 0;
};

film_t &film()
{
    static film_t s_film = [] {
        film_t f;
        char text[MAX_PATH]{};
        if (GetEnvironmentVariableA("USM_LOAD_FILM", text, sizeof(text)) > 0) {
            f.folder = std::string{text} + "/";
        }
        if (GetEnvironmentVariableA("USM_LOAD_FILM_WIDTH", text, sizeof(text)) > 0) {
            f.width = static_cast<UINT>(std::clamp(std::atoi(text), 64, 3840)) & ~3u;
        }
        return f;
    }();
    return s_film;
}

DWORD run_time()
{
    static const uint64_t start = [] {
        FILETIME created{}, other[3]{};
        GetProcessTimes(GetCurrentProcess(), &created, &other[0], &other[1], &other[2]);
        return static_cast<uint64_t>(created.dwHighDateTime) << 32 | created.dwLowDateTime;
    }();
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    return static_cast<DWORD>(((static_cast<uint64_t>(now.dwHighDateTime) << 32 | now.dwLowDateTime) - start) / 10000);
}

void write_picture(film_t &f, const std::vector<uint8_t> &pixels, DWORD time, double change)
{
    char name[64];
    std::snprintf(name, sizeof(name), "%04d_%06lu.bmp", f.number++, time);
    BITMAPFILEHEADER file{};
    BITMAPINFOHEADER info{};
    file.bfType = 0x4D42;
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = file.bfOffBits + pixels.size();
    info.biSize = sizeof(info);
    info.biWidth = static_cast<LONG>(f.width);
    info.biHeight = -static_cast<LONG>(f.height);
    info.biPlanes = 1;
    info.biBitCount = 24;
    if (FILE *out = std::fopen((f.folder + name).c_str(), "wb")) {
        std::fwrite(&file, sizeof(file), 1, out);
        std::fwrite(&info, sizeof(info), 1, out);
        std::fwrite(pixels.data(), 1, pixels.size(), out);
        std::fclose(out);
    }
    if (FILE *out = std::fopen((f.folder + "film.txt").c_str(), "a")) {
        const auto menu = var<const uint8_t *>(0x00937B20);
        const auto game = var<const uint8_t *>(0x009682E0);
        std::fprintf(out, "%s picture %d change %.1f menu %d state %d level complete %d\n", name, f.pictures, change,
                     menu != nullptr ? *reinterpret_cast<const int *>(menu + 0x0C) : -9,
                     menu != nullptr ? *reinterpret_cast<const int *>(menu + 0x30) : -9, game != nullptr ? game[0x4D] : -1);
        std::fclose(out);
    }
}

}  // namespace

void load_film_picture(IDirect3DDevice9 *dev)
{
    auto &f = film();
    if (f.folder.empty() || dev == nullptr) {
        return;
    }
    ++f.pictures;

    // The fade of the mission manager: 0 none, 1 to black, 2 from black, 3 waiting in black, 4 comic cover
    static int s_fade = 0;
    const auto missions = *reinterpret_cast<const uint32_t *>(0x00968518);
    const int fade = missions != 0 ? *reinterpret_cast<const int *>(missions + 0xFC) : 0;
    if (fade != s_fade) {
        s_fade = fade;
        if (FILE *file = std::fopen((f.folder + "/fade.txt").c_str(), "a")) {
            std::fprintf(file, "%lu fade %d\n", static_cast<unsigned long>(run_time()), fade);
            std::fclose(file);
        }
    }

    IDirect3DSurface9 *back = nullptr;
    IDirect3DSurface9 *small = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }
    D3DSURFACE_DESC desc{};
    IDirect3DSurface9_GetDesc(back, &desc);
    f.height = f.width * desc.Height / std::max(desc.Width, 1u);
    if (f.memory == nullptr) {
        IDirect3DDevice9_CreateOffscreenPlainSurface(dev, f.width, f.height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &f.memory, nullptr);
    }
    D3DLOCKED_RECT lock{};
    std::vector<uint8_t> pixels;
    if (f.memory != nullptr &&
        SUCCEEDED(IDirect3DDevice9_CreateRenderTarget(dev, f.width, f.height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &small, nullptr)) &&
        SUCCEEDED(IDirect3DDevice9_StretchRect(dev, back, nullptr, small, nullptr, D3DTEXF_LINEAR)) &&
        SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(dev, small, f.memory)) &&
        SUCCEEDED(IDirect3DSurface9_LockRect(f.memory, &lock, nullptr, D3DLOCK_READONLY))) {
        pixels.reserve(f.width * f.height * 3);
        for (UINT y = 0; y < f.height; ++y) {
            const auto *line = static_cast<const uint8_t *>(lock.pBits) + static_cast<size_t>(lock.Pitch) * y;
            for (UINT x = 0; x < f.width; ++x) {
                pixels.insert(pixels.end(), line + x * 4, line + x * 4 + 3);
            }
        }
        IDirect3DSurface9_UnlockRect(f.memory);
    }
    if (small != nullptr) {
        IDirect3DSurface9_Release(small);
    }
    IDirect3DSurface9_Release(back);
    if (pixels.empty()) {
        return;
    }

    double change = 255;
    if (f.last.size() == pixels.size()) {
        uint64_t sum = 0;
        for (size_t i = 0; i < pixels.size(); ++i) {
            sum += static_cast<uint64_t>(std::abs(static_cast<int>(pixels[i]) - f.last[i]));
        }
        change = static_cast<double>(sum) / static_cast<double>(pixels.size());
    }
    const DWORD now = run_time();
    if (change > 8 || (change > 0.05 && now - f.last_time > 500)) {
        write_picture(f, pixels, now, change);
        f.last = pixels;
        f.last_time = now;
    }
}
