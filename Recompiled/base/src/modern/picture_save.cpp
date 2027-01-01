// Saves the picture on the screen as a PNG below photos\\, in a thread. For the test help of the base. Written by tools/switch.js from
// photo.cpp, which keeps its own copy until it uses this one.

#include "photo.h"

#include <windows.h>
#include <d3d9.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct picture {
    int width = 0;
    int height = 0;
    int stride = 0;
    std::vector<uint8_t> pixels;  // blue, green, red
    std::wstring path;            // empty = name with date and time
};

enum save_state { SAVE_NONE, SAVE_BUSY, SAVE_DONE, SAVE_FAILED };
std::atomic<int> g_save{SAVE_NONE};

bool write_png(const picture &image, const std::wstring &path)
{
    struct startup {
        UINT32 version;
        void *callback;
        BOOL no_thread;
        BOOL no_codecs;
    };
    const auto module = LoadLibraryA("gdiplus.dll");
    if (module == nullptr) {
        return false;
    }
    const auto find = [module](const char *name) { return reinterpret_cast<void *>(GetProcAddress(module, name)); };
    const auto start = reinterpret_cast<int(WINAPI *)(ULONG_PTR *, const startup *, void *)>(find("GdiplusStartup"));
    const auto stop = reinterpret_cast<void(WINAPI *)(ULONG_PTR)>(find("GdiplusShutdown"));
    const auto create =
        reinterpret_cast<int(WINAPI *)(int, int, int, int, const uint8_t *, void **)>(find("GdipCreateBitmapFromScan0"));
    const auto save =
        reinterpret_cast<int(WINAPI *)(void *, const wchar_t *, const CLSID *, const void *)>(find("GdipSaveImageToFile"));
    const auto dispose = reinterpret_cast<int(WINAPI *)(void *)>(find("GdipDisposeImage"));

    bool ok = false;
    ULONG_PTR token = 0;
    const startup options{1, nullptr, FALSE, FALSE};
    if (start != nullptr && stop != nullptr && create != nullptr && save != nullptr && dispose != nullptr &&
        start(&token, &options, nullptr) == 0) {
        constexpr CLSID PNG{0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}};
        constexpr int RGB24 = 0x00021808;
        void *bitmap = nullptr;
        if (create(image.width, image.height, image.stride, RGB24, image.pixels.data(), &bitmap) == 0) {
            // Only a complete file gets the final name
            const auto part = path + L".tmp";
            ok = save(bitmap, part.c_str(), &PNG, nullptr) == 0 && MoveFileExW(part.c_str(), path.c_str(), image.path.empty() ? 0 : MOVEFILE_REPLACE_EXISTING) != 0;
            dispose(bitmap);
            if (!ok) {
                DeleteFileW(part.c_str());
            }
        }
        stop(token);
    }
    FreeLibrary(module);
    return ok;
}

std::wstring photo_folder()
{
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH - 1);
    std::wstring folder{exe};
    folder.erase(folder.find_last_of(L"\\/") + 1);
    folder += L"photos";
    CreateDirectoryW(folder.c_str(), nullptr);
    return folder;
}

DWORD WINAPI save_thread(void *data)
{
    auto *image = static_cast<picture *>(data);
    const bool ok = write_png(*image, image->path);
    delete image;
    g_save = ok ? SAVE_DONE : SAVE_FAILED;
    return 0;
}

bool copy_pixels(IDirect3DSurface9 *surface, D3DFORMAT format, picture &image)
{
    D3DLOCKED_RECT lock{};
    if (FAILED(IDirect3DSurface9_LockRect(surface, &lock, nullptr, D3DLOCK_READONLY))) {
        return false;
    }

    image.stride = (image.width * 3 + 3) & ~3;
    image.pixels.resize(static_cast<size_t>(image.stride) * static_cast<size_t>(image.height));
    for (int y = 0; y < image.height; ++y) {
        const auto *from = static_cast<const uint8_t *>(lock.pBits) + y * lock.Pitch;
        auto *to = image.pixels.data() + y * image.stride;
        for (int x = 0; x < image.width; ++x, to += 3) {
            if (format == D3DFMT_R5G6B5) {
                const unsigned v = from[x * 2] | static_cast<unsigned>(from[x * 2 + 1]) << 8;
                to[0] = static_cast<uint8_t>((v & 31) * 255 / 31);
                to[1] = static_cast<uint8_t>((v >> 5 & 63) * 255 / 63);
                to[2] = static_cast<uint8_t>((v >> 11) * 255 / 31);
            } else {
                std::memcpy(to, from + x * 4, 3);
            }
        }
    }
    IDirect3DSurface9_UnlockRect(surface);
    return true;
}

bool take_photo(IDirect3DDevice9 *dev, IDirect3DSurface9 *back, const std::wstring &path)
{
    D3DSURFACE_DESC desc{};
    IDirect3DSurface9_GetDesc(back, &desc);
    if (desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_R5G6B5) {
        return false;
    }

    IDirect3DSurface9 *plain = nullptr;
    IDirect3DSurface9 *memory = nullptr;
    auto *source = back;
    if (desc.MultiSampleType != D3DMULTISAMPLE_NONE) {
        if (SUCCEEDED(IDirect3DDevice9_CreateRenderTarget(dev, desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &plain, nullptr)) &&
            SUCCEEDED(IDirect3DDevice9_StretchRect(dev, back, nullptr, plain, nullptr, D3DTEXF_NONE))) {
            source = plain;
        }
    }

    auto *image = new picture;
    image->path = path;
    image->width = static_cast<int>(desc.Width);
    image->height = static_cast<int>(desc.Height);
    bool ok = SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &memory, nullptr)) &&
              SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(dev, source, memory)) && copy_pixels(memory, desc.Format, *image);
    if (memory != nullptr) {
        IDirect3DSurface9_Release(memory);
    }
    if (plain != nullptr) {
        IDirect3DSurface9_Release(plain);
    }

    if (ok) {
        g_save = SAVE_BUSY;
        const auto thread = CreateThread(nullptr, 0, save_thread, image, 0, nullptr);
        ok = thread != nullptr;
        if (ok) {
            CloseHandle(thread);
            image = nullptr;
        }
    }
    delete image;
    return ok;
}

}  // namespace

void photo_save_picture(IDirect3DDevice9 *dev, const wchar_t *name)
{
    IDirect3DSurface9 *back = nullptr;
    const bool ok = SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && back != nullptr &&
                    take_photo(dev, back, photo_folder() + L"\\" + name + L".png");
    if (back != nullptr) {
        IDirect3DSurface9_Release(back);
    }
    if (!ok) {
        g_save = SAVE_FAILED;
    }
}

photo_save photo_save_result()
{
    switch (g_save) {
    case SAVE_BUSY: return photo_save::busy;
    case SAVE_DONE: g_save = SAVE_NONE; return photo_save::done;
    case SAVE_FAILED: g_save = SAVE_NONE; return photo_save::failed;
    default: return photo_save::none;
    }
}

