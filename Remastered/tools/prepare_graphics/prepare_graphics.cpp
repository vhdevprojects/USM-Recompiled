// prepare_graphics.exe: lets the renderer of the mod build its shader pipelines once, without a window and without the game, so that the first start of the game is quick.
// It uses remaster64.dll itself (part_open), so it is always the renderer that is played with. Runs in the folder of the mod: short paths, whatever the game folder is called.
//   prepare_graphics write OUT PACKS MB    OUT = built/cache/pipelines.bin, written by the renderer. MB: graphics memory it needs. Says "progress N". 0 = done
//   prepare_graphics fresh OUT             quick, 0 = nothing to do: done for this card, driver and renderer, or tried twice without success
// It may fail at any time: the game then builds them itself. Beside OUT lies OUT.state: what it was made for (card, driver, version, shaders, DLL) and how it ended.
#define NOMINMAX
#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#define VK_NO_PROTOTYPES
#include "vulkan/vulkan.h"
#include <d3d9.h>
#include "dxvk_interop.h"
#include "entry.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {
constexpr int LONGEST = 240;  // seconds
struct mark { char magic[8]; uint8_t driver[16]; uint32_t vendor, card, version, state; uint64_t shaders, dll; };  // state: 0 done, 1 and 2 begun so many times
uint64_t sum(const void *p, size_t n, uint64_t h = 14695981039346656037ull) { auto *b = static_cast<const uint8_t *>(p); for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull; return h; }
bool read(const std::string &f, std::vector<uint8_t> &v) { FILE *h = fopen(f.c_str(), "rb"); if (!h) return false; fseek(h, 0, SEEK_END); v.resize(std::max(ftell(h), 0L)); fseek(h, 0, SEEK_SET); const bool ok = fread(v.data(), 1, v.size(), h) == v.size(); fclose(h); return ok; }
uint64_t sum_of(const std::string &f, uint64_t h) { std::vector<uint8_t> b; return read(f, b) ? sum(b.data(), b.size(), h) : h; }
[[noreturn]] void leave(int code) { fflush(stdout); TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code)); for (;;) Sleep(1000); }  // no tidying up: nothing of the driver may still go wrong

// as remaster64.dll exports them (city.inc of the bridge): device, paths and levels by address
using part_open = city *(*)(const city_device *, const city_paths *, uint32_t, uint32_t, const city_levels *, void (*)(const char *));
using part_error = const char *(*)(city *);
using part_progress = void (*)(uint32_t *, uint32_t *, char *, size_t);  // not in every version

PFN_vkGetInstanceProcAddr get;
VkInstance instance;
VkPhysicalDevice card;
double memory_mb;
#define F(name) const auto name = reinterpret_cast<PFN_##name>(get(instance, #name))

// The same card as the renderer takes: the first real one
bool find_card(mark &m)
{
    const HMODULE l = LoadLibraryExW(L"vulkan-1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    get = l ? reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(l, "vkGetInstanceProcAddr")) : nullptr;
    if (!get) return false;
    F(vkCreateInstance);
    VkApplicationInfo a{VK_STRUCTURE_TYPE_APPLICATION_INFO}; a.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo c{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; c.pApplicationInfo = &a;
    if (!vkCreateInstance || vkCreateInstance(&c, nullptr, &instance) != VK_SUCCESS) return false;
    F(vkEnumeratePhysicalDevices); F(vkGetPhysicalDeviceProperties2); F(vkGetPhysicalDeviceMemoryProperties);
    uint32_t n = 0; vkEnumeratePhysicalDevices(instance, &n, nullptr); if (!n) return false;
    std::vector<VkPhysicalDevice> all(n); vkEnumeratePhysicalDevices(instance, &n, all.data()); card = all[0];
    const auto look = [&](VkPhysicalDevice d, VkPhysicalDeviceIDProperties &id) { id = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES}; VkPhysicalDeviceProperties2 p{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &id}; vkGetPhysicalDeviceProperties2(d, &p); return p.properties; };
    VkPhysicalDeviceIDProperties id;
    for (auto d : all) if (look(d, id).deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) { card = d; break; }
    const auto p = look(card, id); if (p.apiVersion < VK_API_VERSION_1_3) return false;
    memcpy(m.driver, id.driverUUID, 16); m.vendor = p.vendorID; m.card = p.deviceID; m.version = p.driverVersion;
    VkPhysicalDeviceMemoryProperties h; vkGetPhysicalDeviceMemoryProperties(card, &h);
    for (uint32_t i = 0; i < h.memoryHeapCount; ++i) if (p.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU || h.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) memory_mb = std::max(memory_mb, h.memoryHeaps[i].size / 1048576.);
    return true;
}

mark now_()
{
    mark m{}; memcpy(m.magic, "PREP0002", 8); if (!find_card(m)) card = nullptr;  // also an answer: the same until a driver comes
    std::vector<std::string> names; WIN32_FIND_DATAA f; const HANDLE q = FindFirstFileA("world/spv/*.spv", &f);
    if (q != INVALID_HANDLE_VALUE) { do names.emplace_back(f.cFileName); while (FindNextFileA(q, &f)); FindClose(q); }
    std::sort(names.begin(), names.end()); m.shaders = sum("", 0); for (const auto &n : names) m.shaders = sum_of("world/spv/" + n, sum(n.data(), n.size(), m.shaders));
    m.dll = sum_of("../../dxvk/d3d9.dll", sum_of("remaster64.dll", sum("", 0))); return m;
}
bool same(const mark &a, const mark &b) { mark x = a, y = b; x.state = y.state = 0; return !memcmp(&x, &y, sizeof x); }
bool save(const std::string &file, const mark &m) { const auto t = file + ".new"; FILE *f = fopen(t.c_str(), "wb"); if (!f) return false; const bool ok = fwrite(&m, sizeof m, 1, f) == 1; return !fclose(f) && ok && MoveFileExA(t.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING); }

// The device comes from the DXVK of the game, opened as the game does it. An own device is no use: DXVK switches on robustBufferAccess and more, the driver then makes
// other code, and the game would find nothing of ours in the file (measured on 28 Dec: 0 of 18). The window is never shown.
ID3D9VkInteropDevice *interop;
bool open_device(city_device &d)
{
    wchar_t file[1200]; const DWORD k = GetFullPathNameW(L"..\\..\\dxvk\\d3d9.dll", 1200, file, nullptr); if (!k || k >= 1200) return false;
    SetEnvironmentVariableW(L"DXVK_LOG_LEVEL", L"none");
    const HMODULE l = LoadLibraryExW(file, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH); const auto create = l ? reinterpret_cast<IDirect3D9 *(WINAPI *)(UINT)>(GetProcAddress(l, "Direct3DCreate9")) : nullptr;
    IDirect3D9 *const nine = create ? create(D3D_SDK_VERSION) : nullptr; if (!nine || !nine->GetAdapterCount()) return false;
    const HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr); if (!w) return false;
    D3DPRESENT_PARAMETERS p{}; p.BackBufferWidth = p.BackBufferHeight = 64; p.BackBufferFormat = D3DFMT_X8R8G8B8; p.BackBufferCount = 1; p.SwapEffect = D3DSWAPEFFECT_DISCARD; p.hDeviceWindow = w; p.Windowed = TRUE;
    IDirect3DDevice9 *dev = nullptr; if (FAILED(nine->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED | D3DCREATE_FPU_PRESERVE, &p, &dev))) return false;
    if (FAILED(dev->QueryInterface(IID_InteropDevice, reinterpret_cast<void **>(&interop))) || !interop) return false;
    uint32_t index = 0; d = {}; interop->GetVulkanHandles(&d.instance, &d.physical, &d.device); interop->GetSubmissionQueue(&d.queue, &index, &d.family);
    d.lock = [](void *, int on) { on ? interop->LockSubmissionQueue() : interop->ReleaseSubmissionQueue(); }; return true;
}
}  // namespace

int main(int n, char **a)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    if (n < 3) return 9;
    const std::string out = a[2], state = out + ".state"; mark now = now_(); std::vector<uint8_t> b; mark was{}; const bool known = read(state, b) && b.size() == sizeof was && (memcpy(&was, b.data(), sizeof was), same(was, now));
    if (!strcmp(a[1], "fresh")) leave(known && (was.state == 2 || (was.state == 0 && GetFileAttributesA(out.c_str()) != INVALID_FILE_ATTRIBUTES)) ? 0 : 1);
    if (strcmp(a[1], "write") || n < 5) return 9;
    for (size_t i = 0; (i = out.find('/', i)) != std::string::npos; ++i) CreateDirectoryA(out.substr(0, i).c_str(), nullptr);
    if (GetFileAttributesA("built/city.bin") == INVALID_FILE_ATTRIBUTES) { puts("no city data"); leave(2); }  // comes together with it the next time
    now.state = known && was.state == 1 ? 2 : 1; save(state, now);  // a driver that takes this program down gets a second chance, not a third
    const auto give_up = [&](const char *why) { puts(why); now.state = 2; save(state, now); leave(3); };
    if (!card) give_up("no card with Vulkan 1.3"); if (memory_mb < atof(a[4])) give_up("not enough graphics memory");
    city_device d{}; if (!open_device(d)) give_up("the card has not what the renderer needs");
    wchar_t here[1024]; const DWORD k = GetCurrentDirectoryW(1000, here); if (!k || k > 1000) give_up("folder"); wcscat(here, L"\\remaster64.dll");
    const HMODULE l = LoadLibraryExW(here, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH); if (!l) give_up("remaster64.dll does not load");
#define P(name) reinterpret_cast<part_##name>(GetProcAddress(l, "part_" #name))
    const auto open = P(open); const auto error = P(error); const auto progress = P(progress);
    const auto sizes = reinterpret_cast<uint32_t (*)()>(GetProcAddress(l, "part_sizes")); const auto levels = reinterpret_cast<void (*)(int, city_levels *)>(GetProcAddress(l, "part_levels"));
    if (!open || !error || !sizes || !levels || sizes() != (static_cast<uint32_t>(sizeof(city_in)) ^ static_cast<uint32_t>(sizeof(CastIn)) << 12)) give_up("another version of the renderer");
    std::thread([progress, begin = std::chrono::steady_clock::now()] { for (int was_ = -1;; Sleep(100)) {
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(); if (s > LONGEST) { puts("takes too long"); leave(4); }
        uint32_t done = 0, all = 0; if (progress) progress(&done, &all, nullptr, 0); const int p = std::min(all ? static_cast<int>(100. * done / all) : static_cast<int>(100 * s / (s + 12)), 99); if (p > was_) printf("progress %d\n", was_ = p), fflush(stdout); } }).detach();
    city_levels v; levels(3, &v); v.smoothing = 2; v.people = v.cars = 0;  // full level: with smoothing 2 there is one shader more, the others are the same
    const city_paths p{"world/", "../../", "built/city.bin", "characters/", "built/cache/", {"textures/"}};
    city *c = open(&d, &p, 640, 360, &v, [](const char *t) { printf("%s\n", t); fflush(stdout); });
    if (!c || *error(c)) give_up(c ? error(c) : "nothing came back");
    now.state = GetFileAttributesA(out.c_str()) != INVALID_FILE_ATTRIBUTES ? 0 : 2; if (now.state) puts("the renderer wrote no file"); save(state, now); puts("progress 100"); leave(now.state ? 5 : 0);
}
