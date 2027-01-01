// See city_shots.h. usm_city_shots.txt, one picture per line, # = comment:
//   name  hero x y z  camera x y z  yaw pitch roll (degrees)  zoom  hours (13,19.4,23.5)
// The hero is put on the ground below his point. Yaw 180 looks north (-z), 90 west (+x). Result: folder photos\city,
// name-hour.bmp and name-hour.dis (distance in metres, half floats, same size, 65504 = sky).
// The list starts by itself some seconds after a game was loaded.

#include "city_shots.h"

#include "controller_ini.h"
#include "daytime.h"
#include "func_wrapper.h"
#include "look.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr float DEGREE = 3.14159265f / 180;
constexpr float HERO_HEIGHT = 1.0f;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [CityShots] ", GetTickCount());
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

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    using func_t = R(__cdecl *)(Args...);
    return reinterpret_cast<func_t>(address)(args...);
}

struct vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

struct shot {
    std::string name;
    vec3 hero, camera;
    float yaw = 0, pitch = 0, roll = 0, zoom = 1;
    std::vector<float> hours;
};

enum class phase { waiting, loading, settling, posing, finished };

struct shots_t {
    std::vector<shot> list;
    size_t next = 0;
    size_t hour = 0;
    phase now = phase::waiting;
    float time = 0;
    int calm = 0;
    bool placed = false;
    bool ready = false;  // the next complete picture is saved
    int saved = 0;
    // Put back after every picture
    uint8_t matrix[64]{};
    float fov = 1;
};

shots_t g;
uint32_t g_original_step = 0;
uint32_t g_original_picture = 0;

uint32_t game()
{
    return var<uint32_t>(0x009682E0);
}

uint32_t hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x230) : 0;
}

uint32_t chase_camera()
{
    return var<uint32_t>(0x00959A70);
}

uint32_t terrain()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x1AC) : 0;
}

uint32_t matrix_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    return mem<uint32_t>(entity + 0x14);
}

bool is_playing()
{
    const auto g_ptr = game();
    if (g_ptr == 0 || !mem<bool>(g_ptr + 0x168) || mem<bool>(g_ptr + 0x16C) || mem<bool>(g_ptr + 0x16D) || mem<bool>(g_ptr + 0x172)) {
        return false;
    }
    const auto camera = chase_camera();
    return hero() != 0 && mem<uint32_t>(hero() + 0x14) != 0 && terrain() != 0 && camera != 0 &&
           mem<uint32_t>(camera + 0x14) != 0 && tcall<uint32_t>(0x00514A50, g_ptr, 0) == camera;
}

bool ray_down(vec3 from, float depth, vec3 &point)
{
    if (var<uint32_t>(0x00960070) == 0 || var<uint32_t>(0x00960064) == 0) {
        return false;
    }
    const vec3 to{from.x, from.y - depth, from.z};
    vec3 normal;
    uint32_t region = 0;
    uint32_t entity = 0;
    uint32_t box = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &point, &normal, &region,
                       &entity, &box, false);
}

bool is_loaded(vec3 position)
{
    const auto region = tcall<uint32_t>(0x0052DFF0, terrain(), &position, 0u);
    return region != 0 && (mem<uint32_t>(region + 0x50) & 0x10) != 0;
}

void change(phase to)
{
    g.now = to;
    g.time = 0;
}

void set_fov(uint32_t camera, float fov)
{
    using set_t = void(__fastcall *)(uint32_t, uint32_t, float);
    reinterpret_cast<set_t>(mem<uint32_t>(mem<uint32_t>(camera) + 0x29C))(camera, 0, fov);
    ccall<void>(0x0053FFF0, fov);
}

void refresh_view(uint32_t camera)
{
    using adjust_t = void(__fastcall *)(uint32_t, uint32_t, bool);
    reinterpret_cast<adjust_t>(mem<uint32_t>(mem<uint32_t>(camera) + 0x298))(camera, 0, false);
}

void place_camera(const shot &s)
{
    const float cy = std::cos(s.yaw * DEGREE), sy = std::sin(s.yaw * DEGREE);
    const float cp = std::cos(s.pitch * DEGREE), sp = std::sin(s.pitch * DEGREE);
    const float cr = std::cos(s.roll * DEGREE), sr = std::sin(s.roll * DEGREE);
    const vec3 right{cy, 0, -sy};
    const vec3 up{-sy * sp, cp, -cy * sp};

    const auto camera = chase_camera();
    const auto matrix = matrix_of(camera);
    mem<vec3>(matrix) = {right.x * cr + up.x * sr, right.y * cr + up.y * sr, right.z * cr + up.z * sr};
    mem<vec3>(matrix + 0x10) = {up.x * cr - right.x * sr, up.y * cr - right.y * sr, up.z * cr - right.z * sr};
    mem<vec3>(matrix + 0x20) = {sy * cp, sp, cy * cp};
    mem<vec3>(matrix + 0x30) = s.camera;
    set_fov(camera, 2 * std::atan(std::tan(g.fov * 0.5f) * s.zoom));
    refresh_view(camera);
}

void pose()
{
    std::memcpy(g.matrix, &mem<uint8_t>(matrix_of(chase_camera())), sizeof(g.matrix));
    g.fov = var<float>(0x0095FC5C);
    var<bool>(0x0095C879) = true;  // no HUD
    change(phase::posing);
}

void unpose()
{
    std::memcpy(&mem<uint8_t>(matrix_of(chase_camera())), g.matrix, sizeof(g.matrix));
    set_fov(chase_camera(), g.fov);
    refresh_view(chase_camera());
    var<bool>(0x0095C879) = false;
}

void start_hour()
{
    const auto &s = g.list[g.next];
    daytime::clear_rain();  // the save game may be in the rain, which looks like night at any hour
    if (!daytime::set_hour(s.hours[g.hour])) {
        log_line("%s: the hour cannot be set, is [DayTime] on?", s.name.c_str());
    }
    change(phase::settling);
}

void next_shot()
{
    ++g.next;
    g.hour = 0;
    g.placed = false;
    g.calm = 0;
    if (g.next >= g.list.size()) {
        log_line("finished, %d pictures", g.saved);
        change(phase::finished);
        return;
    }
    auto point = g.list[g.next].hero;
    ccall<void>(0x0064D280, &point, 1);
    change(phase::loading);
}

void run(uint32_t self, float dt)
{
    using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
    reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
}

void load(const shot &s, float dt)
{
    tcall<void>(0x00556FF0, terrain(), dt);
    g.calm = is_loaded(s.hero) && tcall<bool>(0x0053A850, terrain()) ? g.calm + 1 : 0;
    if (g.calm < 10 && g.time < 25) {
        return;
    }

    if (!g.placed) {
        vec3 ground;
        if (!ray_down({s.hero.x, s.hero.y + 2, s.hero.z}, 200, ground)) {
            if (g.time < 28) {
                return;
            }
            log_line("%s: no ground, left out", s.name.c_str());
            next_shot();
            return;
        }
        ground.y += HERO_HEIGHT;
        ccall<void>(0x0064D280, &ground, 1);
        g.placed = true;
        g.calm = 0;
        return;
    }
    start_hour();
}

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    const float passed = std::clamp(dt, 0.0f, 0.1f);
    g.time += passed;
    if (g.now == phase::finished || !is_playing()) {
        if (g.now == phase::waiting) {
            g.time = 0;
        }
        run(self, dt);
        return;
    }

    switch (g.now) {
    case phase::waiting:
        run(self, dt);
        if (g.time > 6) {
            log_line("%d places", static_cast<int>(g.list.size()));
            g.next = static_cast<size_t>(-1);
            next_shot();
        }
        break;

    case phase::loading: load(g.list[g.next], passed); break;

    case phase::settling:
        run(self, dt);
        // The first time more has to come: neighbours, cars, people
        if (g.time > (g.hour == 0 ? 6.0f : 2.5f)) {
            pose();
        }
        break;

    case phase::posing:
        place_camera(g.list[g.next]);
        // Exposure and shadows of the picture style need a moment.
        if (g.time > 3.0f && g.time < 90) {
            g.ready = true;
            g.time = 100;
        } else if (g.time > 101) {
            unpose();
            if (++g.hour < g.list[g.next].hours.size()) {
                start_hour();
            } else {
                next_shot();
            }
        }
        break;

    case phase::finished: break;
    }
}

// ---------------------------------------------------------------------------------------------

IDirect3DSurface9 *read_back(IDirect3DDevice9 *dev, IDirect3DSurface9 *from, D3DSURFACE_DESC &desc)
{
    IDirect3DSurface9 *memory = nullptr;
    IDirect3DSurface9_GetDesc(from, &desc);
    if (SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM,
                                                               &memory, nullptr)) &&
        FAILED(IDirect3DDevice9_GetRenderTargetData(dev, from, memory))) {
        IDirect3DSurface9_Release(memory);
        memory = nullptr;
    }
    return memory;
}

bool save_picture(IDirect3DDevice9 *dev, const std::string &path)
{
    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) {
        return false;
    }

    D3DSURFACE_DESC desc{};
    auto *memory = read_back(dev, back, desc);
    IDirect3DSurface9_Release(back);
    D3DLOCKED_RECT lock{};
    bool ok = memory != nullptr && (desc.Format == D3DFMT_X8R8G8B8 || desc.Format == D3DFMT_A8R8G8B8) &&
              SUCCEEDED(IDirect3DSurface9_LockRect(memory, &lock, nullptr, D3DLOCK_READONLY));
    if (ok) {
        FILE *file = std::fopen(path.c_str(), "wb");
        ok = file != nullptr;
        if (ok) {
            BITMAPFILEHEADER head{};
            head.bfType = 0x4D42;
            head.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
            head.bfSize = head.bfOffBits + desc.Width * desc.Height * 4;
            BITMAPINFOHEADER info{};
            info.biSize = sizeof(info);
            info.biWidth = static_cast<LONG>(desc.Width);
            info.biHeight = -static_cast<LONG>(desc.Height);
            info.biPlanes = 1;
            info.biBitCount = 32;
            std::fwrite(&head, sizeof(head), 1, file);
            std::fwrite(&info, sizeof(info), 1, file);
            for (UINT y = 0; y < desc.Height; ++y) {
                std::fwrite(static_cast<const uint8_t *>(lock.pBits) + y * static_cast<UINT>(lock.Pitch), 4, desc.Width, file);
            }
            ok = std::fclose(file) == 0;
        }
        IDirect3DSurface9_UnlockRect(memory);
    }
    if (memory != nullptr) {
        IDirect3DSurface9_Release(memory);
    }
    return ok;
}

bool save_distance(IDirect3DDevice9 *dev, const std::string &path)
{
    auto *texture = modern_look_distance();
    IDirect3DSurface9 *surface = nullptr;
    if (texture == nullptr || FAILED(IDirect3DTexture9_GetSurfaceLevel(texture, 0, &surface))) {
        return false;
    }

    D3DSURFACE_DESC desc{};
    auto *memory = read_back(dev, surface, desc);
    IDirect3DSurface9_Release(surface);
    D3DLOCKED_RECT lock{};
    bool ok = memory != nullptr && desc.Format == D3DFMT_A16B16G16R16F &&
              SUCCEEDED(IDirect3DSurface9_LockRect(memory, &lock, nullptr, D3DLOCK_READONLY));
    if (ok) {
        FILE *file = std::fopen(path.c_str(), "wb");
        ok = file != nullptr;
        if (ok) {
            std::vector<uint16_t> line(desc.Width);
            for (UINT y = 0; y < desc.Height; ++y) {
                const auto *from = static_cast<const uint8_t *>(lock.pBits) + y * static_cast<UINT>(lock.Pitch);
                for (UINT x = 0; x < desc.Width; ++x) {
                    std::memcpy(&line[x], from + x * 8 + 6, 2);
                }
                std::fwrite(line.data(), 2, line.size(), file);
            }
            ok = std::fclose(file) == 0;
        }
        IDirect3DSurface9_UnlockRect(memory);
    }
    if (memory != nullptr) {
        IDirect3DSurface9_Release(memory);
    }
    return ok;
}

// Between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_original_picture)();
    auto *dev = var<IDirect3DDevice9 *>(0x00971F94);
    if (!g.ready || dev == nullptr) {
        return;
    }

    g.ready = false;
    const auto &s = g.list[g.next];
    char hour[16];
    std::snprintf(hour, sizeof(hour), "-%04.1f", static_cast<double>(s.hours[g.hour]));
    const auto path = modern_ini::exe_dir() + "photos\\city\\" + s.name + hour;
    const bool picture = save_picture(dev, path + ".bmp");
    const bool distance = save_distance(dev, path + ".dis");
    g.saved += picture;
    log_line("%s%s: picture %s, distance %s, camera %.1f %.1f %.1f, look %d night %.2f", s.name.c_str(), hour, picture ? "ok" : "FAILED",
             distance ? "ok" : "FAILED (picture style off?)", static_cast<double>(s.camera.x), static_cast<double>(s.camera.y),
             static_cast<double>(s.camera.z), daytime::now().level, static_cast<double>(daytime::now().night));
}

void read_list(const std::string &path)
{
    std::ifstream file{path};
    for (std::string line; std::getline(file, line);) {
        std::istringstream in{line.substr(0, line.find('#'))};
        shot s;
        std::string hours;
        if (!(in >> s.name)) {
            continue;
        }
        if (!(in >> s.hero.x >> s.hero.y >> s.hero.z >> s.camera.x >> s.camera.y >> s.camera.z >> s.yaw >> s.pitch >> s.roll >> s.zoom >> hours)) {
            log_line("not understood: %s", line.c_str());
            continue;
        }
        std::istringstream parts{hours};
        for (std::string part; std::getline(parts, part, ',');) {
            s.hours.push_back(static_cast<float>(std::atof(part.c_str())));
        }
        if (!s.hours.empty()) {
            g.list.push_back(s);
        }
    }
}

uint32_t call_target(uint32_t address)
{
    int32_t offset = 0;
    std::memcpy(&offset, reinterpret_cast<const void *>(address + 1), 4);
    return address + 5 + static_cast<uint32_t>(offset);
}

}  // namespace

void city_shots_patch()
{
    const auto path = modern_ini::exe_dir() + "usm_city_shots.txt";
    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return;
    }

    read_list(path);
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t TELEPORT[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    if (g.list.empty() || !modern_ini::bytes_match(0x005D70B1, STEP, sizeof(STEP)) || mem<uint8_t>(0x0076E999) != 0xE8 ||
        !modern_ini::bytes_match(0x0064D280, TELEPORT, sizeof(TELEPORT))) {
        log_line("nothing to do or unexpected code");
        return;
    }

    CreateDirectoryA((modern_ini::exe_dir() + "photos").c_str(), nullptr);
    CreateDirectoryA((modern_ini::exe_dir() + "photos\\city").c_str(), nullptr);
    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    log_line("test help is on, %d places", static_cast<int>(g.list.size()));
}
