// Selectable picture style ("look") on top of the original renderer.
//
// Single entries of the device function table are replaced in place (a copy would be too short: d3d9 keeps
// internal functions behind the public ones), so calls can be watched and extended without touching the game code. F7 (only with LookTrace=1) writes the structure of one picture to usm_modern_frame.log.

#include "look.h"

#include "modapi/mod_loader.h"

#include "controller_ini.h"
#include "daytime.h"
#include "hidden.h"
#include "ini_store.h"
#include "look_menu.h"
#include "menu_city.h"
#include "look_scene.h"
#include "settings_reload.h"
#include "look_hdr.h"
#include "look_temporal.h"
#include "suit_flame.h"
#include "load_film.h"
#include "photo.h"
#include "render_choice.h"
#include "render_choice_api.h"
#include "menu_speed.h"
#include "speed_feel.h"
#include "profile.h"

#include "look_shader.h"
#include "look_shader_symbiote.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>
#include <d3dcommon.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>

namespace {

IDirect3DDevice9Vtbl g_original{};

struct trace_t {
    FILE *file = nullptr;
    uint32_t scene = 0;
    int draws = 0;
    int transparent = 0;
    int triangles = 0;
    DWORD z_enable = 0;
    DWORD z_write = 0;
    DWORD blend = 0;
    DWORD first_z = 0;
    bool wanted = false;
};

trace_t g_trace;
bool g_trace_allowed = false;
int g_time_of_day = -1;

// Fixed time of day: 0 day, 1 night, 2 rain, 3 sunset. Missions may switch it, so it is checked again.
void keep_time_of_day()
{
    if (g_time_of_day < 0 || g_time_of_day > 3 || var<uint32_t>(0x0095C770) == 0) {
        return;
    }

    // world exists and has a player
    if (*reinterpret_cast<const uint32_t *>(var<uint32_t>(0x0095C770) + 0x230) == 0) {
        return;
    }

    static int s_last = -1;
    if (s_last != g_time_of_day || var<int>(0x0091E000) != g_time_of_day) {
        s_last = g_time_of_day;
        reinterpret_cast<void(__cdecl *)(int)>(0x00408790)(g_time_of_day);
    }
}

std::string game_file(const char *name)
{
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    std::string result{path};
    const auto pos = result.find_last_of("\\/");
    return result.substr(0, pos == std::string::npos ? 0 : pos + 1) + name;
}

void flush_draws()
{
    if (g_trace.file != nullptr && g_trace.draws != 0) {
        const auto *scene = reinterpret_cast<const uint8_t *>(g_trace.scene);
        const auto f = [scene](int offset) { return static_cast<double>(*reinterpret_cast<const float *>(scene + offset)); };
        const auto u = [scene](int offset) { return *reinterpret_cast<const uint32_t *>(scene + offset); };
        std::fprintf(g_trace.file,
                     "  %4d draws (%d blended) %7d tris  scene %08X parent %08X  target %08X  type %u  fov %.2f near %.2f far "
                     "%.1f  z %lu write %lu  view %.0f,%.0f,%.0f,%.0f\n",
                     g_trace.draws, g_trace.transparent, g_trace.triangles, g_trace.scene, u(0x30C), u(0x334), u(0x33C),
                     f(0x3EC), f(0x3F0), f(0x3F4), g_trace.first_z, g_trace.z_write, f(0x364), f(0x368), f(0x36C),
                     f(0x370));
    }

    g_trace.draws = g_trace.transparent = g_trace.triangles = 0;
}

[[gnu::format(printf, 1, 2)]] void trace(const char *format, ...)
{
    if (g_trace.file == nullptr) {
        return;
    }

    flush_draws();
    va_list args;
    va_start(args, format);
    std::vfprintf(g_trace.file, format, args);
    va_end(args);
    std::fputc('\n', g_trace.file);
}

void watch_world();

void count_draw(UINT primitives)
{
    profile::count(profile::C_DRAWS);
    watch_world();
    if (g_trace.file == nullptr) {
        return;
    }

    const auto scene = var<uint32_t>(0x00971F00);
    if (scene != g_trace.scene || g_trace.z_enable != g_trace.first_z) {
        flush_draws();
        g_trace.scene = scene;
        g_trace.first_z = g_trace.z_enable;
    }

    ++g_trace.draws;
    g_trace.transparent += (g_trace.blend != 0);
    g_trace.triangles += static_cast<int>(primitives);
}

// ---------------------------------------------------------------------------------------------
// Picture style
//
// The game draws sky, city and figures, then clears the depth buffer and draws the HUD. The style is put on
// the picture right before that clear, while the depth of the world is still complete.

constexpr auto FOURCC_INTZ = static_cast<D3DFORMAT>(MAKEFOURCC('I', 'N', 'T', 'Z'));

enum pass_t { PASS_NORMAL, PASS_OCCLUSION, PASS_SHADOW, PASS_BRIGHT, PASS_BLUR, PASS_PROOF, PASS_AIR,
              PASS_MIRROR, PASS_WET, PASS_BEAMS, PASS_BEAM_BLUR, PASS_COMPOSE, PASS_SMOOTH, PASS_FOCUS, PASS_LIGHT, PASS_CITY, PASS_FILM, PASS_SPEED, PASS_COUNT };
constexpr const char *PASS_NAMES[PASS_COUNT] = {"ps_normal", "ps_occlusion", "ps_shadow", "ps_bright",
                                                "ps_blur",   "ps_proof", "ps_air", "ps_mirror", "ps_wet",
                                                "ps_beams",  "ps_beam_blur", "ps_compose", "ps_smooth", "ps_focus", "ps_light", "ps_city", "ps_film", "ps_speed"};

enum target_t { T_SCENE, T_NORMAL, T_OCCLUSION, T_SHADOW, T_GLOW_A, T_GLOW_B, T_WIDE_A, T_WIDE_B, T_FAR_A, T_FAR_B,
                T_PROOF, T_AIR, T_MIRROR, T_WET, T_BEAM_A, T_BEAM_B, T_RESULT, T_COUNT };

struct target {
    IDirect3DTexture9 *texture = nullptr;
    IDirect3DSurface9 *surface = nullptr;
    UINT width = 0;
    UINT height = 0;
};

struct look_t {
    int style = 0;  // 0 original, else render_choice::style_number
    float strength = 1;  // of Noir and Sixties
    bool failed = false;
    float amount[4] = {1, 1, 1, 1};
    float dots = 1;
    float offset = 1;
    IDirect3DTexture9 *depth_texture = nullptr;
    IDirect3DSurface9 *depth_surface = nullptr;
    IDirect3DSurface9 *world_target = nullptr;  // the game draws into a texture and copies it at the end
    bool full_size = false;
    IDirect3DSurface9 *current_target = nullptr;
    IDirect3DSurface9 *current_depth = nullptr;  // as the game knows it
    IDirect3DStateBlock9 *states = nullptr;
    IDirect3DVertexShader9 *vertex = nullptr;
    IDirect3DPixelShader9 *pixel[PASS_COUNT]{};
    target targets[T_COUNT];
    UINT width = 0;
    UINT height = 0;
    FILETIME shader_time{};
    int world_draws = 0;
    int world_parts = 0;       // the same without figures
    bool flat_before = false;  // something flat was drawn before the world: the page of a menu
    bool done = false;
    // Panels of the comic have cameras of their own in a part of the picture
    bool scene_full = false;   // the scene being drawn fills the picture
    int full_parts = 0;        // solid parts of such scenes, without figures
    float box[4] = {2, 2, -1, -1};  // around all smaller scenes drawn on top
    look_scene::camera full_camera;
    look_scene::camera camera;
    const uint8_t *camera_scene = nullptr;
    double air_time = 0;       // when the colour of the distance was measured last, 0: not yet
    float soft = 1;            // from the ini file: soft light, lit windows, light shafts, wet ground
    float lights = 1;
    float beams = 1;
    float reflections = 1;
    float wet = -1;            // 0 dry, 1 wet, below 0: not known yet
    double sky_time = 0;
    float rain = 0;            // in the last frame
    unsigned level_starts = 0; // see daytime::level_starts()
    int composed = 0;  // the last pictures got the style
};

look_t g_look;

void look_log(const char *format, const char *text = "", long value = 0)
{
    if (FILE *file = std::fopen(game_file("usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Look] ", GetTickCount());
        std::fprintf(file, format, text, value);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

void release_targets()
{
    for (auto &t : g_look.targets) {
        release(t.surface);
        release(t.texture);
    }

    release(g_look.depth_surface);
    release(g_look.depth_texture);
    release(g_look.states);
    look_scene::release_targets();
    look_temporal::release_targets();
    hidden::release();
    g_look.air_time = 0;
    g_look.current_target = nullptr;
    g_look.world_target = nullptr;
    g_look.current_depth = nullptr;
}

std::string shader_file()
{
    return mod_loader::find_file("look\\look.hlsl");
}

FILETIME shader_file_time()
{
    WIN32_FILE_ATTRIBUTE_DATA data{};
    GetFileAttributesExA(shader_file().c_str(), GetFileExInfoStandard, &data);
    return data.ftLastWriteTime;
}

// Compiling takes up to a few seconds on a busy machine, so it runs in the background.
constexpr int CODE_COUNT = 1 + PASS_COUNT + look_scene::S_COUNT;

struct shader_job {
    ID3DBlob *code[CODE_COUNT]{};  // vertex shader, picture passes, figures and shadow maps
    FILETIME time{};
    bool ok = false;
    HANDLE thread = nullptr;
};

shader_job g_job;

const char *shader_name(int i)
{
    return (i == 0 ? "vs_main" : i <= PASS_COUNT ? PASS_NAMES[i - 1] : look_scene::SHADER_NAMES[i - 1 - PASS_COUNT]);
}

DWORD WINAPI compile_thread(void *)
{
    using compile_t = HRESULT(WINAPI *)(const void *, SIZE_T, const char *, const void *, void *, const char *,
                                        const char *, UINT, UINT, ID3DBlob **, ID3DBlob **);
    static const auto module = LoadLibraryA("d3dcompiler_47.dll");
    static const auto compile =
        (module != nullptr ? reinterpret_cast<compile_t>(reinterpret_cast<void *>(GetProcAddress(module, "D3DCompile"))) : nullptr);
    if (compile == nullptr) {
        look_log("d3dcompiler_47.dll is missing%s");
        return 0;
    }

    std::string text{LOOK_HLSL};
    if (FILE *file = std::fopen(shader_file().c_str(), "rb")) {
        text.clear();
        char part[4096];
        for (size_t n = 0; (n = std::fread(part, 1, sizeof(part), file)) != 0;) {
            text.append(part, n);
        }
        std::fclose(file);
    }

    // An outdated or broken file must not switch the style off: the built-in text is the second try.
    const bool from_file = (text != LOOK_HLSL);
    for (int attempt = 0; attempt < (from_file ? 2 : 1); ++attempt) {
        if (attempt == 1) {
            look_log("mods\\look\\look.hlsl does not fit, using the built-in shaders%s");
            text = LOOK_HLSL;
        }

        const std::string all = text + SYMBIOTE_HLSL;
        g_job.ok = true;
        for (int i = 0; i < CODE_COUNT && g_job.ok; ++i) {
            ID3DBlob *errors = nullptr;
            const char *name = shader_name(i);
            g_job.ok = SUCCEEDED(compile(all.data(), all.size(), "look", nullptr, nullptr, name,
                                         (name[0] == 'v' ? "vs_3_0" : "ps_3_0"), 1u << 15, 0, &g_job.code[i], &errors));
            if (!g_job.ok) {
                look_log("shader: %s", errors != nullptr ? static_cast<const char *>(errors->lpVtbl->GetBufferPointer(errors)) : "?");
            }

            release(errors);
        }
        if (g_job.ok) {
            break;
        }

        for (auto &code : g_job.code) {
            release(code);
        }
    }

    return 0;
}

void start_compile()
{
    if (g_job.thread == nullptr) {
        g_job.time = shader_file_time();
        g_job.thread = CreateThread(nullptr, 0, compile_thread, nullptr, 0, nullptr);
    }
}

// Takes over a finished compile. The last working version stays if the new one has errors.
void finish_compile(IDirect3DDevice9 *dev)
{
    if (g_job.thread == nullptr || WaitForSingleObject(g_job.thread, 0) != WAIT_OBJECT_0) {
        return;
    }

    CloseHandle(g_job.thread);
    g_job.thread = nullptr;
    g_look.shader_time = g_job.time;

    IUnknown *shaders[CODE_COUNT]{};
    bool ok = g_job.ok;
    for (int i = 0; i < CODE_COUNT; ++i) {
        if (ok) {
            const auto *data = static_cast<const DWORD *>(g_job.code[i]->lpVtbl->GetBufferPointer(g_job.code[i]));
            ok = SUCCEEDED(shader_name(i)[0] == 'v'
                               ? g_original.CreateVertexShader(dev, data, reinterpret_cast<IDirect3DVertexShader9 **>(&shaders[i]))
                               : g_original.CreatePixelShader(dev, data, reinterpret_cast<IDirect3DPixelShader9 **>(&shaders[i])));
        }
        release(g_job.code[i]);
    }

    if (!ok) {
        for (auto &shader : shaders) {
            release(shader);
        }
        g_look.failed = g_look.vertex == nullptr;
        return;
    }

    release(g_look.vertex);
    g_look.vertex = reinterpret_cast<IDirect3DVertexShader9 *>(shaders[0]);
    for (int i = 0; i < PASS_COUNT; ++i) {
        release(g_look.pixel[i]);
        g_look.pixel[i] = reinterpret_cast<IDirect3DPixelShader9 *>(shaders[1 + i]);
    }
    for (int i = 0; i < look_scene::S_COUNT; ++i) {
        look_scene::set_shader(static_cast<look_scene::shader_t>(i), shaders[1 + PASS_COUNT + i]);
    }

    look_log("shaders ready%s");
}

bool create_target(IDirect3DDevice9 *dev, target_t index, UINT width, UINT height, D3DFORMAT format)
{
    auto &t = g_look.targets[index];
    t.width = std::max(width, 1u);
    t.height = std::max(height, 1u);
    return SUCCEEDED(g_original.CreateTexture(dev, t.width, t.height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT,
                                              &t.texture, nullptr)) &&
           SUCCEEDED(IDirect3DTexture9_GetSurfaceLevel(t.texture, 0, &t.surface));
}

// Depth buffer that shaders can read. Has to exist before the world is drawn.
bool prepare(IDirect3DDevice9 *dev)
{
    if (g_look.depth_surface != nullptr) {
        return true;
    }

    if (g_look.failed || g_look.vertex == nullptr) {
        return false;
    }

    D3DSURFACE_DESC desc{};
    IDirect3DSurface9 *back_buffer = nullptr;
    bool ok = SUCCEEDED(g_original.GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer)) &&
              SUCCEEDED(IDirect3DSurface9_GetDesc(back_buffer, &desc)) && desc.MultiSampleType == D3DMULTISAMPLE_NONE;
    release(back_buffer);
    const auto w = g_look.width = desc.Width;
    const auto h = g_look.height = desc.Height;
    ok = ok && create_target(dev, T_SCENE, w, h, D3DFMT_A8R8G8B8) && create_target(dev, T_RESULT, w, h, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_NORMAL, w, h, D3DFMT_A16B16G16R16F) &&
         create_target(dev, T_OCCLUSION, w / 2, h / 2, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_SHADOW, w, h, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_GLOW_A, w / 4, h / 4, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_GLOW_B, w / 4, h / 4, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_WIDE_A, w / 16, h / 16, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_WIDE_B, w / 16, h / 16, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_FAR_A, w / 64, h / 64, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_FAR_B, w / 64, h / 64, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_MIRROR, w / 2, h / 2, D3DFMT_A8R8G8B8) && create_target(dev, T_WET, w, h, D3DFMT_A8R8G8B8) &&
         create_target(dev, T_BEAM_A, w / 4, h / 4, D3DFMT_A16B16G16R16F) &&
         create_target(dev, T_BEAM_B, w / 4, h / 4, D3DFMT_A16B16G16R16F) &&
         create_target(dev, T_PROOF, 1, 1, D3DFMT_A8R8G8B8) && create_target(dev, T_AIR, 1, 1, D3DFMT_A16B16G16R16F) &&
         SUCCEEDED(g_original.CreateTexture(dev, w, h, 1, D3DUSAGE_DEPTHSTENCIL, FOURCC_INTZ, D3DPOOL_DEFAULT,
                                            &g_look.depth_texture, nullptr)) &&
         SUCCEEDED(IDirect3DTexture9_GetSurfaceLevel(g_look.depth_texture, 0, &g_look.depth_surface)) &&
         SUCCEEDED(g_original.CreateStateBlock(dev, D3DSBT_ALL, &g_look.states)) && look_scene::create_targets(dev, w, h) &&
         look_temporal::create_targets(dev, w, h);
    if (!ok) {
        look_log("not available on this device, original picture stays%s");
        release_targets();
        g_look.failed = true;
    }

    return ok;
}

void draw_pass(IDirect3DDevice9 *dev, pass_t pass, IDirect3DSurface9 *to, UINT width, UINT height,
               std::initializer_list<IDirect3DTexture9 *> inputs, unsigned linear_mask, UINT from_width, UINT from_height)
{
    DWORD slot = 0;
    for (auto *texture : inputs) {
        g_original.SetTexture(dev, slot, reinterpret_cast<IDirect3DBaseTexture9 *>(texture));
        const DWORD filter = ((linear_mask >> slot) & 1) != 0 ? D3DTEXF_LINEAR : D3DTEXF_POINT;
        g_original.SetSamplerState(dev, slot, D3DSAMP_MINFILTER, filter);
        g_original.SetSamplerState(dev, slot, D3DSAMP_MAGFILTER, filter);
        ++slot;
    }

    g_original.SetRenderTarget(dev, 0, to);
    const D3DVIEWPORT9 view{0, 0, width, height, 0.0f, 1.0f};
    g_original.SetViewport(dev, &view);
    const float size[4] = {1.0f / static_cast<float>(from_width), 1.0f / static_cast<float>(from_height),
                           static_cast<float>(from_width), static_cast<float>(from_height)};
    g_original.SetPixelShaderConstantF(dev, 0, size, 1);
    g_original.SetPixelShader(dev, g_look.pixel[pass]);

    // half a pixel to the left and up: texel centres of Direct3D 9
    const float x = -1.0f / static_cast<float>(width);
    const float y = 1.0f / static_cast<float>(height);
    const float quad[4][6] = {{-1 + x, 1 + y, 0, 1, 0, 0}, {1 + x, 1 + y, 0, 1, 1, 0}, {-1 + x, -1 + y, 0, 1, 0, 1}, {1 + x, -1 + y, 0, 1, 1, 1}};
    g_original.DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
}

void blur(IDirect3DDevice9 *dev, target_t a, target_t b)
{
    auto &ta = g_look.targets[a];
    auto &tb = g_look.targets[b];
    const float across[4] = {1.0f / static_cast<float>(ta.width), 0, 0, 0};
    g_original.SetPixelShaderConstantF(dev, 7, across, 1);
    draw_pass(dev, PASS_BLUR, tb.surface, tb.width, tb.height, {ta.texture}, 1, ta.width, ta.height);
    const float down[4] = {0, 1.0f / static_cast<float>(ta.height), 0, 0};
    g_original.SetPixelShaderConstantF(dev, 7, down, 1);
    draw_pass(dev, PASS_BLUR, ta.surface, ta.width, ta.height, {tb.texture}, 1, tb.width, tb.height);
}

// Colour of the sky and the far city as the game paints them. The haze follows it: a mission at night can have the
// time of day "rain". New values are blended in slowly, a look at a lamp must not change the picture.
void measure_air(IDirect3DDevice9 *dev)
{
    const auto now = static_cast<double>(GetTickCount());
    const bool first = g_look.air_time <= 0;
    const double rate = first ? 1.0 : 1.0 - std::exp(-(now - g_look.air_time) / 700.0);
    if (!first && now - g_look.air_time < 30) {
        return;  // small steps would get lost in the precision of the target
    }

    g_look.air_time = std::max(now, 1.0);
    const float speed[4] = {static_cast<float>(rate), first ? 1.0f : 0.0f, 0, 0};
    g_original.SetPixelShaderConstantF(dev, 7, speed, 1);
    g_original.SetRenderState(dev, D3DRS_ALPHABLENDENABLE, first ? FALSE : TRUE);
    g_original.SetRenderState(dev, D3DRS_BLENDOP, D3DBLENDOP_ADD);
    g_original.SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_original.SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_original.SetRenderState(dev, D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
    draw_pass(dev, PASS_AIR, g_look.targets[T_AIR].surface, 1, 1,
              {g_look.targets[T_SCENE].texture, g_look.targets[T_NORMAL].texture, g_look.targets[T_PROOF].texture}, 0, g_look.width, g_look.height);
    g_original.SetRenderState(dev, D3DRS_ALPHABLENDENABLE, FALSE);
}

// The ground gets wet in half a minute and dries in a minute and a half.
void follow_rain()
{
    const auto now = static_cast<double>(GetTickCount());
    const double gap = (g_look.sky_time > 0 ? now - g_look.sky_time : 1e9);
    const auto step = static_cast<float>(std::min(gap, 100.0));
    g_look.sky_time = std::max(now, 1.0);

    const float rain = std::clamp(daytime::now().rain * 1.6f, 0.0f, 1.0f);  // light rain makes everything wet as well
    const bool jump = std::fabs(rain - g_look.rain) > 0.5f;  // the weather of a mission or a cut scene
    const float rain_before = g_look.rain;
    const float wet_before = g_look.wet;
    const auto starts = daytime::level_starts();
    const bool fresh = starts != g_look.level_starts;
    if (fresh) {
        g_look.level_starts = starts;
        g_look.wet = -1;  // rain of the start menu or of the level before is no reason for puddles here
    }
    g_look.rain = rain;
    // Set by a mission, dry weather counts at once as well. Back in the city the puddles dry slowly, there may be no cut.
    if (g_look.wet < 0 || (jump && (rain > g_look.wet || daytime::now().frozen)) || (rain > g_look.wet && gap > 5000)) {
        g_look.wet = rain;
    } else if (rain > g_look.wet) {
        g_look.wet = std::min(rain, g_look.wet + step / 30000);
    } else {
        g_look.wet = std::max(rain, g_look.wet - step / 90000);
    }
    if (fresh) {
        char text[120];
        std::snprintf(text, sizeof(text), "rain %.2f, ground %.2f; now rain %.2f, ground %.2f", static_cast<double>(rain_before),
                      static_cast<double>(wet_before), static_cast<double>(rain), static_cast<double>(g_look.wet));
        look_log("new level or its first weather, before: %s", text);
    }
}

// The picture is a view of the city and not a page with panels
bool has_world()
{
    return g_look.full_parts >= 12;
}

void flat_states(IDirect3DDevice9 *dev)
{
    for (const auto &[state, value] : std::initializer_list<std::pair<D3DRENDERSTATETYPE, DWORD>>{
             {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ALPHABLENDENABLE, FALSE},
             {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE},
             {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE},
             {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_COLORWRITEENABLE, 15}}) {
        g_original.SetRenderState(dev, state, value);
    }

    for (DWORD i = 0; i < 10; ++i) {
        g_original.SetSamplerState(dev, i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_original.SetSamplerState(dev, i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        g_original.SetSamplerState(dev, i, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        g_original.SetSamplerState(dev, i, D3DSAMP_SRGBTEXTURE, FALSE);
    }

    g_original.SetFVF(dev, D3DFVF_XYZW | D3DFVF_TEX1);
    g_original.SetVertexShader(dev, g_look.vertex);
}

// Focus of the photo mode and the soft edge at high speed. The host lays its city over the picture when the states of the game are
// put back, so both have to come after that
void finish_blur(IDirect3DDevice9 *dev, bool world)
{
    float focus[4]{};
    const bool photo = photo_focus(focus);
    const float speed = world && !photo ? speed_feel::edge_blur() : 0.0f;
    if (!photo && speed <= 0.01f) {
        return;
    }
    auto *t = g_look.targets;
    IDirect3DStateBlock9_Capture(g_look.states);
    g_original.StretchRect(dev, g_look.world_target, nullptr, t[T_RESULT].surface, nullptr, D3DTEXF_NONE);
    g_original.SetRenderTarget(dev, 0, g_look.world_target);
    g_original.SetDepthStencilSurface(dev, nullptr);
    flat_states(dev);
    const float how[4] = {speed, 0, 0, 0};
    g_original.SetPixelShaderConstantF(dev, 7, photo ? focus : how, 1);
    draw_pass(dev, photo ? PASS_FOCUS : PASS_SPEED, g_look.world_target, g_look.width, g_look.height, {t[T_RESULT].texture, photo ? t[T_NORMAL].texture : nullptr}, 1, g_look.width,
              g_look.height);
    g_original.SetTexture(dev, 0, nullptr);
    g_original.SetTexture(dev, 1, nullptr);
    g_original.SetRenderTarget(dev, 0, g_look.current_target);
    g_original.SetDepthStencilSurface(dev, g_look.depth_surface);
    IDirect3DStateBlock9_Apply(g_look.states);
}

void apply_look(IDirect3DDevice9 *dev)
{
    const auto w = g_look.width;
    const auto h = g_look.height;
    auto *t = g_look.targets;
    const bool world = has_world();
    if (world) {
        g_look.camera = g_look.full_camera;
    }
    IDirect3DStateBlock9_Capture(g_look.states);
    g_original.StretchRect(dev, g_look.world_target, nullptr, t[T_SCENE].surface, nullptr, D3DTEXF_NONE);
    follow_rain();
    look_scene::update_shadows(dev, g_look.camera);
    if (world) {
        hidden::ask(dev, g_original, g_look.vertex, g_look.pixel[PASS_BLUR], g_look.camera, look_temporal::offset(), g_look.world_target, g_look.depth_surface);
    }
    const bool temporal = world && look_temporal::active();
    if (temporal) {
        look_temporal::draw_motion(dev, g_look.depth_surface);
    }
    g_original.SetRenderTarget(dev, 0, t[T_NORMAL].surface);  // same size as the depth buffer that follows
    g_original.SetDepthStencilSurface(dev, nullptr);

    flat_states(dev);
    const auto &cam = g_look.camera;
    const float constants[6][4] = {
        {cam.near_z, cam.tan_x, cam.tan_y, static_cast<float>(GetTickCount() % 100000) * 0.001f},
        {cam.rows[0][0], cam.rows[0][1], cam.rows[0][2], 0},
        {cam.rows[1][0], cam.rows[1][1], cam.rows[1][2], 0},
        {cam.rows[2][0], cam.rows[2][1], cam.rows[2][2], 0},
        {static_cast<float>(g_look.style), static_cast<float>(var<int>(0x0091E000)), look_temporal::offset()[0], look_temporal::offset()[1]},
        {g_look.amount[0], g_look.amount[1], g_look.amount[2], g_look.amount[3]}};
    g_original.SetPixelShaderConstantF(dev, 1, constants[0], 6);
    look_scene::set_constants(dev, cam, g_look.dots, g_look.offset);
    const auto &share = daytime::now().weights;
    // no shafts at night and in the rain
    const auto &city = *usm_city_frame();
    const bool new_city = city.city != 0 && city.depth != 0;  // without its depth nothing can be told apart: everything as always
    const float beams = (world && !new_city && look_scene::has_sun() ? g_look.beams * std::max(0.0f, 1 - share[1] - share[2]) : 0.0f);
    const float wet = (world && g_look.reflections > 0 && !look_scene::interior() ? g_look.wet : 0.0f);
    const float full = std::clamp((wet - 0.30f) / 0.70f, 0.0f, 1.0f);
    float eye[3];
    for (int axis = 0; axis < 3; ++axis) {
        eye[axis] = -(cam.rows[axis][0] * cam.rows[3][0] + cam.rows[axis][1] * cam.rows[3][1] + cam.rows[axis][2] * cam.rows[3][2]);
    }
    const auto &box = g_look.box;
    const float more[5][4] = {{share[0], share[1], share[2], share[3]},
                              {g_look.soft, g_look.lights, beams, temporal ? 1.0f : 0.0f},
                              {std::min(wet * 1.6f, 1.0f), full, std::min(g_look.reflections, 1.5f), constants[0][3]},
                              {eye[0], eye[1], eye[2], g_look.strength},
                              {box[0], box[1], box[2], box[3]}};
    g_original.SetPixelShaderConstantF(dev, 27, more[0], 5);
    auto *mask = look_scene::figure_mask();

    draw_pass(dev, PASS_NORMAL, t[T_NORMAL].surface, w, h, {g_look.depth_texture, mask}, 0, w, h);
    draw_pass(dev, PASS_OCCLUSION, t[T_OCCLUSION].surface, w / 2, h / 2, {t[T_NORMAL].texture}, 0, w, h);
    draw_pass(dev, PASS_SHADOW, t[T_SHADOW].surface, w, h,
              {g_look.depth_texture, t[T_NORMAL].texture, look_scene::shadow_map(0), look_scene::shadow_map(1), look_scene::shadow_map(2),
               look_scene::shadow_map(3), look_scene::shadow_map(4)}, 0, w, h);
    const float proof[4] = {world ? 1.0f : 0.0f, 0, 0, 0};
    g_original.SetPixelShaderConstantF(dev, 7, proof, 1);
    draw_pass(dev, PASS_PROOF, t[T_PROOF].surface, 1, 1, {t[T_NORMAL].texture, mask}, 0, w, h);
    measure_air(dev);
    auto *scene = t[T_SCENE].texture;
    if (wet > 0.001f) {
        draw_pass(dev, PASS_MIRROR, t[T_MIRROR].surface, t[T_MIRROR].width, t[T_MIRROR].height,
                  {t[T_NORMAL].texture, scene, t[T_AIR].texture}, 0b010, w, h);
        draw_pass(dev, PASS_WET, t[T_WET].surface, w, h, {scene, t[T_NORMAL].texture, t[T_MIRROR].texture, mask}, 0b0100, w, h);
        scene = t[T_WET].texture;
    }
    if (beams > 0) {
        const auto &a = t[T_BEAM_A];
        const auto &b = t[T_BEAM_B];
        draw_pass(dev, PASS_BEAMS, a.surface, a.width, a.height,
                  {t[T_NORMAL].texture, look_scene::shadow_map(0), look_scene::shadow_map(1)}, 0, w, h);
        const float across[4] = {1.0f / static_cast<float>(a.width), 0, 0, 0};
        g_original.SetPixelShaderConstantF(dev, 7, across, 1);
        draw_pass(dev, PASS_BEAM_BLUR, b.surface, b.width, b.height, {a.texture}, 0, a.width, a.height);
        const float down[4] = {0, 1.0f / static_cast<float>(a.height), 0, 0};
        g_original.SetPixelShaderConstantF(dev, 7, down, 1);
        draw_pass(dev, PASS_BEAM_BLUR, a.surface, a.width, a.height, {b.texture}, 0, b.width, b.height);
    }
    draw_pass(dev, PASS_BRIGHT, t[T_GLOW_A].surface, w / 4, h / 4, {scene, t[T_NORMAL].texture, t[T_AIR].texture, mask}, 1, w, h);
    blur(dev, T_GLOW_A, T_GLOW_B);
    g_original.StretchRect(dev, t[T_GLOW_A].surface, nullptr, t[T_WIDE_A].surface, nullptr, D3DTEXF_LINEAR);
    blur(dev, T_WIDE_A, T_WIDE_B);
    blur(dev, T_WIDE_A, T_WIDE_B);
    if (g_look.lights > 0) {
        g_original.StretchRect(dev, t[T_WIDE_A].surface, nullptr, t[T_FAR_A].surface, nullptr, D3DTEXF_LINEAR);
        blur(dev, T_FAR_A, T_FAR_B);
    }
    draw_pass(dev, PASS_COMPOSE, t[T_RESULT].surface, w, h,
              {scene, t[T_NORMAL].texture, t[T_OCCLUSION].texture, t[T_GLOW_A].texture, t[T_WIDE_A].texture, mask, t[T_SHADOW].texture,
               t[T_AIR].texture, t[T_FAR_A].texture, t[T_PROOF].texture},
              0b100011101, w, h);
    const auto keep_city = [&](IDirect3DSurface9 *to, float alpha) {
        if (new_city) {
            const float how[4] = {1, alpha, 0, 0};
            g_original.SetPixelShaderConstantF(dev, 7, how, 1);
            draw_pass(dev, PASS_CITY, to, w, h, {t[T_SCENE].texture, g_look.depth_texture, reinterpret_cast<IDirect3DTexture9 *>(city.depth)}, 0, w, h);
        }
    };
    if (temporal) {
        keep_city(t[T_RESULT].surface, 0);  // alpha 0: no printed dots
        auto *picture = t[T_RESULT].texture;
        if (beams > 0) {  // T_SCENE is not needed any more
            draw_pass(dev, PASS_SMOOTH, t[T_SCENE].surface, w, h, {t[T_RESULT].texture, t[T_NORMAL].texture, t[T_BEAM_A].texture, t[T_AIR].texture, t[T_PROOF].texture}, 1, w, h);
            picture = t[T_SCENE].texture;
        }
        look_temporal::resolve(dev, {picture, g_look.depth_texture, mask, t[T_GLOW_A].texture, t[T_WIDE_A].texture, g_look.style == render_choice::STYLE_VERSE || g_look.style == render_choice::STYLE_SIXTIES ? g_look.dots : 0.0f},
                               g_look.camera, g_look.world_target);
    } else draw_pass(dev, PASS_SMOOTH, g_look.world_target, w, h, {t[T_RESULT].texture, t[T_NORMAL].texture, t[T_BEAM_A].texture, t[T_AIR].texture, t[T_PROOF].texture}, 1, w, h);
    if (!temporal) {
        keep_city(g_look.world_target, 1);  // last, its edges are smooth already
    }
    if (auto *light = (world ? look_hdr::light_target(dev, w, h) : nullptr); light != nullptr) {
        g_original.StretchRect(dev, g_look.world_target, nullptr, t[T_RESULT].surface, nullptr, D3DTEXF_NONE);
        g_original.SetVertexShader(dev, g_look.vertex);
        g_original.SetPixelShaderConstantF(dev, 1, constants[0], 6);
        draw_pass(dev, PASS_LIGHT, light, w, h, {t[T_RESULT].texture, t[T_NORMAL].texture, t[T_AIR].texture, mask, t[T_GLOW_A].texture}, 0b10000, w, h);
        usm_look_state()->light = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(light));  // the host adds the light of its city
    }

    for (DWORD i = 0; i < 10; ++i) {
        g_original.SetTexture(dev, i, nullptr);
    }

    look_scene::end_frame(dev);
    g_look.composed = 2;
    g_original.SetRenderTarget(dev, 0, g_look.current_target);
    g_original.SetDepthStencilSurface(dev, g_look.depth_surface);
    IDirect3DStateBlock9_Apply(g_look.states);
    finish_blur(dev, world);
}

// Does a new scene fill the picture? View and scissor of the game go from -1 to 1, left to right and top to bottom.
void watch_view(const uint8_t *scene)
{
    const auto *view = reinterpret_cast<const float *>(scene + 0x364);
    float r[4];
    for (int i = 0; i < 4; ++i) {
        const float edge = (i < 2 ? std::max(view[i], view[i + 4]) : std::min(view[i], view[i + 4]));
        r[i] = std::clamp(edge * 0.5f + 0.5f, 0.0f, 1.0f);
    }
    const float area = std::max(r[2] - r[0], 0.0f) * std::max(r[3] - r[1], 0.0f);
    g_look.scene_full = area > 0.9f;
    if (g_look.scene_full) {
        g_look.box[0] = g_look.box[1] = 2;
        g_look.box[2] = g_look.box[3] = -1;
    } else if (area > 0) {
        for (int i = 0; i < 2; ++i) {
            g_look.box[i] = std::min(g_look.box[i], r[i]);
            g_look.box[i + 2] = std::max(g_look.box[i + 2], r[i + 2]);
        }
    }
}

// Camera of the world scene, called for every draw
void watch_world()
{
    if (g_look.style == 0 || g_look.done || !g_look.full_size) {
        return;
    }

    const auto *scene = reinterpret_cast<const uint8_t *>(var<uint32_t>(0x00971F00));
    if (scene != nullptr && g_look.world_draws == 0 && *reinterpret_cast<const int *>(scene + 0x33C) == 0) {
        g_look.flat_before = true;
    }
    if (g_trace.z_enable == 0 || scene == nullptr || *reinterpret_cast<const int *>(scene + 0x33C) != 1) {
        return;
    }

    g_look.world_target = g_look.current_target;
    ++g_look.world_draws;
    g_look.world_parts += !look_scene::is_figure();
    // every scene once: the sky has a camera of its own. Building shadows (0x77C500) do not count.
    const bool shadows = *reinterpret_cast<const uint32_t *>(scene + 0x32C) == 0x0077C500;
    if (!shadows && scene != g_look.camera_scene) {
        watch_view(scene);
    }
    if (!shadows && g_look.scene_full && g_trace.z_write != 0 && !look_scene::is_figure()) {
        ++g_look.full_parts;
    }
    if (scene == g_look.camera_scene || shadows) {
        return;
    }
    g_look.camera_scene = scene;

    const auto f = [scene](int offset) { return *reinterpret_cast<const float *>(scene + offset); };
    // Taken from the matrix world -> clip space itself (its columns are the axes of the camera divided by the
    // tangent). Every part is placed with it, and the smallest difference would let the parts of the city wander as
    // soon as the camera turns.
    const auto tangent = [&f](int column) {
        double square = 0;
        for (int row = 0; row < 3; ++row) {
            const double v = static_cast<double>(f(0x18C + (row * 4 + column) * 4));
            square += v * v;
        }
        return (square > 1e-6 && square < 1e6 ? static_cast<float>(1.0 / std::sqrt(square)) : 0.0f);
    };
    g_look.camera.near_z = f(0x3F0);
    g_look.camera.tan_x = tangent(0);
    g_look.camera.tan_y = tangent(1);
    if (g_look.camera.tan_x <= 0 || g_look.camera.tan_y <= 0) {
        // The field of view of the scene is the one from top to bottom.
        g_look.camera.tan_y = std::tan(f(0x3EC) * 0.5f * 3.14159265f / 180.0f);
        g_look.camera.tan_x = g_look.camera.tan_y * static_cast<float>(g_look.width) / static_cast<float>(g_look.height);
    }
    std::memcpy(g_look.camera.rows, scene + 0x14C, sizeof(g_look.camera.rows));
    double depth = 0;
    for (int row = 0; row < 3; ++row) {
        depth += static_cast<double>(f(0x18C + (row * 4 + 2) * 4)) * static_cast<double>(g_look.camera.rows[row][2]);
    }
    g_look.camera.depth = (depth > 1 && depth < 1.1 ? static_cast<float>(depth) : 1.0f);
    if (g_look.scene_full) {
        g_look.full_camera = g_look.camera;
    }
}

// The draw belongs to a view of the world that fills the picture
bool in_world()
{
    if (g_look.style == 0 || g_look.done || !g_look.full_size || g_look.depth_surface == nullptr) {
        return false;
    }
    const auto *scene = reinterpret_cast<const uint8_t *>(var<uint32_t>(0x00971F00));
    if (scene == nullptr || *reinterpret_cast<const int *>(scene + 0x33C) != 1) {
        return false;
    }
    const auto *view = reinterpret_cast<const float *>(scene + 0x364);
    return view[0] < -0.99f && view[1] < -0.99f && view[2] > 0.99f && view[3] > 0.99f;
}

// True if the draw was taken over by the style
bool replace_draw(IDirect3DDevice9 *dev, const look_scene::draw_call &call)
{
    if (g_look.style == 0 || g_look.composed == 0 || g_look.done || !g_look.full_size || g_trace.z_enable == 0 ||
        g_look.depth_surface == nullptr || g_look.current_target != g_look.world_target) {
        return false;
    }

    const auto *scene = reinterpret_cast<const uint8_t *>(var<uint32_t>(0x00971F00));
    return scene != nullptr && *reinterpret_cast<const int *>(scene + 0x33C) == 1 &&
           look_scene::draw(dev, call, g_look.camera, scene, g_look.style);
}

HRESULT WINAPI set_render_target(IDirect3DDevice9 *dev, DWORD index, IDirect3DSurface9 *surface)
{
    if (g_trace.file != nullptr) {
        D3DSURFACE_DESC desc{};
        if (surface != nullptr) {
            IDirect3DSurface9_GetDesc(surface, &desc);
        }
        trace("target %lu = %p %ux%u format %d", index, static_cast<void *>(surface), desc.Width, desc.Height,
              static_cast<int>(desc.Format));
    }

    if (index == 0) {
        g_look.current_target = surface;
        g_look.full_size = false;
        if (surface != nullptr && g_look.style != 0) {
            D3DSURFACE_DESC desc{};
            IDirect3DSurface9_GetDesc(surface, &desc);
            g_look.full_size = desc.Width == g_look.width && desc.Height == g_look.height;
        }
    }

    return g_original.SetRenderTarget(dev, index, surface);
}

HRESULT WINAPI set_depth_stencil(IDirect3DDevice9 *dev, IDirect3DSurface9 *surface)
{
    if (g_trace.file != nullptr) {
        D3DSURFACE_DESC desc{};
        if (surface != nullptr) {
            IDirect3DSurface9_GetDesc(surface, &desc);
        }
        trace("depth = %p %ux%u format %d", static_cast<void *>(surface), desc.Width, desc.Height,
              static_cast<int>(desc.Format));
    }

    g_look.current_depth = surface;
    if (surface != nullptr && g_look.style != 0 && g_look.depth_surface != nullptr) {
        D3DSURFACE_DESC desc{};
        IDirect3DSurface9_GetDesc(surface, &desc);
        if (desc.Width == g_look.width && desc.Height == g_look.height) {
            surface = g_look.depth_surface;
        }
    }

    return g_original.SetDepthStencilSurface(dev, surface);
}

// Enough of the world was drawn for the passes, and it is no figure on the page of a menu. When the renderer of the 64 bit version draws the city, only a few cars or people
// may be left to the game: they get their look all the same
bool is_world_picture()
{
    if (usm_city_frame()->city != 0) {
        return g_look.world_draws > 0;
    }
    return g_look.world_draws > 30 && !(g_look.flat_before && g_look.world_parts < 30);
}

HRESULT WINAPI clear(IDirect3DDevice9 *dev, DWORD count, const D3DRECT *rects, DWORD flags, D3DCOLOR color, float z,
                     DWORD stencil)
{
    trace("clear flags %lu color %08lX z %.2f", flags, color, static_cast<double>(z));
    if ((flags & D3DCLEAR_ZBUFFER) != 0 && g_look.style != 0 && !g_look.done && is_world_picture() &&
        g_look.current_target == g_look.world_target && g_look.depth_surface != nullptr) {
        g_look.done = true;
        trace("look, %d parts of the world, box %.2f %.2f %.2f %.2f", g_look.full_parts, static_cast<double>(g_look.box[0]),
              static_cast<double>(g_look.box[1]), static_cast<double>(g_look.box[2]), static_cast<double>(g_look.box[3]));
        const profile::scope time{profile::P_LOOK};
        apply_look(dev);
        suit_flame::after_look(dev);
    } else if ((flags & D3DCLEAR_ZBUFFER) != 0 && count == 0 && !g_look.done && g_look.current_target == g_look.world_target) {
        g_look.full_parts = 0;  // its depth is gone
    }

    return g_original.Clear(dev, count, rects, flags, color, z, stencil);
}

HRESULT WINAPI stretch_rect(IDirect3DDevice9 *dev, IDirect3DSurface9 *from, const RECT *a, IDirect3DSurface9 *to,
                            const RECT *b, D3DTEXTUREFILTERTYPE filter)
{
    trace("stretch %p -> %p", static_cast<void *>(from), static_cast<void *>(to));
    return g_original.StretchRect(dev, from, a, to, b, filter);
}

HRESULT WINAPI set_render_state(IDirect3DDevice9 *dev, D3DRENDERSTATETYPE state, DWORD value)
{
    switch (state) {
    case D3DRS_ZENABLE: g_trace.z_enable = value; break;
    case D3DRS_ZWRITEENABLE: g_trace.z_write = value; break;
    case D3DRS_ALPHABLENDENABLE: g_trace.blend = value; break;
    default: break;
    }

    profile::count(profile::C_STATES);
    look_scene::state_set(state, value);
    return g_original.SetRenderState(dev, state, value);
}

HRESULT WINAPI draw_primitive(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE type, UINT start, UINT count)
{
    count_draw(count);
    look_temporal::before_draw(dev, in_world());
    if (replace_draw(dev, {type, false, 0, 0, 0, start, count})) {
        return D3D_OK;
    }
    return g_original.DrawPrimitive(dev, type, start, count);
}

HRESULT WINAPI draw_indexed(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE type, INT base, UINT min, UINT vertices, UINT start,
                            UINT count)
{
    count_draw(count);
    look_temporal::before_draw(dev, in_world());
    if (replace_draw(dev, {type, true, base, min, vertices, start, count})) {
        return D3D_OK;
    }
    return g_original.DrawIndexedPrimitive(dev, type, base, min, vertices, start, count);
}

HRESULT WINAPI draw_up(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE type, UINT count, const void *data, UINT stride)
{
    count_draw(count);
    look_temporal::before_draw(dev, in_world());
    look_scene::stream_set(0, nullptr, 0, 0);  // Direct3D takes the buffer away as well
    return g_original.DrawPrimitiveUP(dev, type, count, data, stride);
}

HRESULT WINAPI draw_indexed_up(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE type, UINT min, UINT vertices, UINT count,
                               const void *index, D3DFORMAT format, const void *data, UINT stride)
{
    count_draw(count);
    look_temporal::before_draw(dev, in_world());
    look_scene::stream_set(0, nullptr, 0, 0);
    look_scene::indices_set(nullptr);
    return g_original.DrawIndexedPrimitiveUP(dev, type, min, vertices, count, index, format, data, stride);
}

HRESULT WINAPI create_vertex_shader(IDirect3DDevice9 *dev, const DWORD *code, IDirect3DVertexShader9 **shader)
{
    const auto result = g_original.CreateVertexShader(dev, code, shader);
    if (SUCCEEDED(result) && shader != nullptr && *shader != nullptr) {
        look_scene::vertex_shader_created(*shader, code);
        look_temporal::vertex_shader_created(*shader, code);
    }
    return result;
}

HRESULT WINAPI create_pixel_shader(IDirect3DDevice9 *dev, const DWORD *code, IDirect3DPixelShader9 **shader)
{
    const auto result = g_original.CreatePixelShader(dev, code, shader);
    if (SUCCEEDED(result) && shader != nullptr && *shader != nullptr) {
        look_scene::pixel_shader_created(*shader, code);
    }
    return result;
}

HRESULT WINAPI set_vertex_shader(IDirect3DDevice9 *dev, IDirect3DVertexShader9 *shader)
{
    look_scene::vertex_shader_set(shader);
    look_temporal::vertex_shader_set(shader);
    return g_original.SetVertexShader(dev, shader);
}

HRESULT WINAPI set_pixel_shader(IDirect3DDevice9 *dev, IDirect3DPixelShader9 *shader)
{
    look_scene::pixel_shader_set(shader);
    return g_original.SetPixelShader(dev, shader);
}

HRESULT WINAPI set_declaration(IDirect3DDevice9 *dev, IDirect3DVertexDeclaration9 *declaration)
{
    look_scene::declaration_set(declaration);
    return g_original.SetVertexDeclaration(dev, declaration);
}

HRESULT WINAPI set_fvf(IDirect3DDevice9 *dev, DWORD fvf)
{
    look_scene::declaration_set(nullptr);
    return g_original.SetFVF(dev, fvf);
}

HRESULT WINAPI set_vertex_constants(IDirect3DDevice9 *dev, UINT start, const float *data, UINT count)
{
    profile::count(profile::C_CONSTANTS);
    look_scene::constants_set(start, data, count);
    look_temporal::constants_set(start, data, count);
    return g_original.SetVertexShaderConstantF(dev, start, data, count);
}

HRESULT WINAPI set_stream(IDirect3DDevice9 *dev, UINT stream, IDirect3DVertexBuffer9 *buffer, UINT offset, UINT stride)
{
    look_scene::stream_set(stream, buffer, offset, stride);
    return g_original.SetStreamSource(dev, stream, buffer, offset, stride);
}

HRESULT WINAPI set_indices(IDirect3DDevice9 *dev, IDirect3DIndexBuffer9 *buffer)
{
    look_scene::indices_set(buffer);
    return g_original.SetIndices(dev, buffer);
}

HRESULT WINAPI set_texture(IDirect3DDevice9 *dev, DWORD stage, IDirect3DBaseTexture9 *texture)
{
    look_scene::texture_set(stage, texture);
    return g_original.SetTexture(dev, stage, texture);
}

// Films with the style Noir are shown in grey, or a scene would suddenly be in colour. The film player of the game (0x006299E0) copies every
// picture with BinkCopyToBuffer, its only use, and shows it right after. The films themselves stay as they are.
constexpr uint32_t COPY_TO_BUFFER = 0x0086F518;
using copy_film = int32_t(__stdcall *)(void *, void *, int32_t, uint32_t, uint32_t, uint32_t, uint32_t);
copy_film g_copy_film = nullptr;
bool g_film_picture = false;

int32_t __stdcall copy_film_picture(void *film, void *to, int32_t pitch, uint32_t height, uint32_t x, uint32_t y, uint32_t flags)
{
    g_film_picture = true;
    return g_copy_film(film, to, pitch, height, x, y, flags);
}

void watch_films()
{
    auto &entry = var<copy_film>(COPY_TO_BUFFER);
    DWORD old = 0;
    if (g_copy_film != nullptr || entry == nullptr || !VirtualProtect(&entry, sizeof(entry), PAGE_READWRITE, &old)) {
        return;
    }
    g_copy_film = entry;
    entry = copy_film_picture;
    VirtualProtect(&entry, sizeof(entry), old, &old);
}

void grey_film(IDirect3DDevice9 *dev)
{
    const bool film = std::exchange(g_film_picture, false);
    if (!film || g_look.style != render_choice::STYLE_NOIR || g_look.depth_surface == nullptr || g_look.pixel[PASS_FILM] == nullptr) {
        return;
    }
    IDirect3DSurface9 *back = nullptr;
    if (FAILED(g_original.GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }
    IDirect3DSurface9 *target = nullptr;
    IDirect3DSurface9 *depth = nullptr;
    IDirect3DDevice9_GetRenderTarget(dev, 0, &target);
    IDirect3DDevice9_GetDepthStencilSurface(dev, &depth);
    IDirect3DStateBlock9_Capture(g_look.states);
    const auto &copy = g_look.targets[T_RESULT];
    if (SUCCEEDED(g_original.StretchRect(dev, back, nullptr, copy.surface, nullptr, D3DTEXF_NONE)) && SUCCEEDED(g_original.BeginScene(dev))) {
        g_original.SetRenderTarget(dev, 0, back);
        g_original.SetDepthStencilSurface(dev, nullptr);
        flat_states(dev);
        draw_pass(dev, PASS_FILM, back, g_look.width, g_look.height, {copy.texture}, 0, g_look.width, g_look.height);
        g_original.SetTexture(dev, 0, nullptr);
        g_original.EndScene(dev);
    }
    g_original.SetRenderTarget(dev, 0, target);
    g_original.SetDepthStencilSurface(dev, depth);
    IDirect3DStateBlock9_Apply(g_look.states);
    release(target);
    release(depth);
    release(back);
}

HRESULT WINAPI present(IDirect3DDevice9 *dev, const RECT *a, const RECT *b, HWND window, const RGNDATA *dirty)
{
    if (g_trace.file != nullptr) {
        trace("present");
        std::fclose(g_trace.file);
        g_trace.file = nullptr;
    }

    menu_city::idle();
    keep_time_of_day();
    const bool world_shown = g_look.done && has_world();
    g_look.done = false;
    g_look.world_draws = 0;
    g_look.world_parts = 0;
    g_look.flat_before = false;
    g_look.full_parts = 0;
    g_look.scene_full = false;
    g_look.box[0] = g_look.box[1] = 2;
    g_look.box[2] = g_look.box[3] = -1;
    g_look.camera_scene = nullptr;
    g_look.composed = std::max(g_look.composed - 1, 0);
    look_temporal::frame(dev, g_look.style != 0 && g_look.composed > 0 && world_shown);
    auto &state = *usm_look_state();
    state.style = g_look.style;
    state.moved = std::fabs(look_temporal::offset()[0]) + std::fabs(look_temporal::offset()[1]) > 0 ? 1 : 0;
    state.offset_x = look_temporal::offset()[0];
    state.offset_y = look_temporal::offset()[1];
    state.hour = daytime::now().hour;
    state.rain = daytime::now().rain;
    state.hdr = look_hdr::wide() ? 1 : 0;
    state.light = 0;
    // the player's figure of the next picture fills these again, if it is drawn
    state.torn = state.torn_head = 0;
    state.torn_flags = 0;
    std::fill(std::begin(state.face), std::end(state.face), 0.0f);
    state.cloth = nullptr;
    state.cloth_n = 0;
    state.face_marks = 0;
    if (g_look.style == 0 || g_look.composed == 0) {
        g_look.air_time = 0;
        look_scene::rest();
    }

    const bool front = GetForegroundWindow() == var<HWND>(0x00971F98);
    static bool s_f8 = false;
    const bool f8 = front && (GetAsyncKeyState(VK_F8) & 0x8001) != 0;
    if (f8 && !s_f8) {
        modern_look_next_style(1);
    }
    s_f8 = f8;

    finish_compile(dev);
    if (g_look.depth_surface == nullptr && daytime::level_starts() != 0) {
        follow_rain();  // the shaders are not ready yet: the ground gets wet all the same
    }
    if (g_look.style != 0 && g_original.TestCooperativeLevel(dev) == D3D_OK && prepare(dev)) {
        static DWORD s_checked = 0;
        if (GetTickCount() - s_checked > 500) {
            s_checked = GetTickCount();
            const auto time = shader_file_time();
            if (CompareFileTime(&time, &g_look.shader_time) != 0) {
                start_compile();
            }
        }
    }


    static bool s_down = false;
    const bool down = g_trace_allowed && GetForegroundWindow() == var<HWND>(0x00971F98) &&
                      (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
    if (down && !s_down) {
        g_trace.file = std::fopen(game_file("usm_modern_frame.log").c_str(), "w");
        g_trace.scene = 0;
    }

    s_down = down;
    HRESULT result;
    {
        grey_film(dev);
        load_film_picture(dev);
        const profile::scope time{profile::P_PRESENT};
        if (!look_hdr::present(dev, result)) {
            result = g_original.Present(dev, a, b, window, dirty);
        }
    }
    profile::frame();
    menu_speed::frame();
    return result;
}

// True for functions of this DLL
bool is_ours(const void *function)
{
    static const auto module_of = [](const void *address) {
        HMODULE result = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<const char *>(address), &result);
        return result;
    };
    static const HMODULE s_own = module_of(&g_original);
    return module_of(function) == s_own;
}

HRESULT WINAPI reset(IDirect3DDevice9 *dev, D3DPRESENT_PARAMETERS *params)
{
    release_targets();
    look_hdr::release_targets();
    g_look.failed = false;

    // Direct3D writes its own functions back into parts of the table. Without this no figure would be recognised after
    // the first lost device, they would lose their style, their shadows and the battle damage. While the device is lost, the
    // table holds other functions of Direct3D than afterwards: only our own may be put back, and they have to call what
    // Direct3D wants to have there now. A function for the wrong state crashes.
    using entry_t = void *;
    constexpr size_t COUNT = sizeof(IDirect3DDevice9Vtbl) / sizeof(entry_t);
    auto *table = reinterpret_cast<entry_t *>(dev->lpVtbl);
    auto *original = reinterpret_cast<entry_t *>(&g_original);
    entry_t before[COUNT];
    std::memcpy(before, table, sizeof(before));
    const auto result = g_original.Reset(dev, params);
    long lost = 0;
    DWORD old = 0;
    if (std::memcmp(before, table, sizeof(before)) != 0 && VirtualProtect(table, sizeof(before), PAGE_EXECUTE_READWRITE, &old)) {
        for (size_t i = 0; i < COUNT; ++i) {
            if (table[i] != before[i] && is_ours(before[i]) && !is_ours(table[i])) {
                original[i] = table[i];
                table[i] = before[i];
                ++lost;
            }
        }
        VirtualProtect(table, sizeof(before), old, &old);
    }
    if (lost != 0) {
        look_log("%s%ld functions taken back after the reset", "", lost);
    }
    return result;
}

} // namespace

IDirect3DTexture9 *modern_look_distance()
{
    return g_look.style != 0 && g_look.done && g_look.composed > 0 ? g_look.targets[T_NORMAL].texture : nullptr;
}

bool modern_look_follows()
{
    // the same questions as in clear()
    return g_look.style != 0 && !g_look.done && is_world_picture() &&
           g_look.current_target == g_look.world_target && g_look.depth_surface != nullptr;
}

void modern_look_more_parts(int parts)
{
    if (g_look.world_draws > 0 && !g_look.done) {
        g_look.world_draws += parts;
        g_look.world_parts += parts;
        g_look.full_parts += g_look.scene_full ? parts : 0;
    }
}

static look_scene::settings read_look()
{
    using modern_ini::get_int;
    g_look.style = render_choice::shown_style();
    const char *names[4] = {"Ink", "Light", "Glow", "Haze"};
    for (int i = 0; i < 4; ++i) {
        g_look.amount[i] = static_cast<float>(get_int("Look", names[i], 100)) * 0.01f;
    }

    const auto percent = [](const char *name) {
        return std::clamp(static_cast<float>(get_int("Look", name, 100)) * 0.01f, 0.0f, 2.0f);
    };
    g_look.dots = percent("Dots");
    g_look.strength = std::min(percent("Strength"), 1.0f);
    g_look.offset = percent("Offset");
    g_look.soft = percent("SoftLight");
    g_look.lights = percent("NightLights");
    g_look.beams = percent("LightShafts");
    g_look.reflections = percent("WetStreets");

    look_scene::settings settings;
    settings.cel = percent("CelShading");
    settings.shadows = percent("Shadows");
    settings.game_sun = get_int("Look", "GameSun", 1) != 0;
    settings.log = g_trace_allowed;
    return settings;
}

void reload::look()
{
    look_scene::change(read_look());
}

void modern_look_attach(IDirect3DDevice9 *dev)
{
    g_trace_allowed = modern_ini::get_int("Look", "Trace", 0) != 0;
    g_time_of_day = modern_ini::get_int("Look", "TimeOfDay", -1);
    const auto settings = read_look();
    start_compile();
    if (dev == nullptr) {
        return;
    }

    g_original = *dev->lpVtbl;
    watch_films();
    look_scene::attach(g_original, settings);
    look_temporal::attach(g_original);
    auto &table = *dev->lpVtbl;
    DWORD old = 0;
    if (!VirtualProtect(&table, sizeof(table), PAGE_EXECUTE_READWRITE, &old)) {
        return;
    }

    table.SetRenderTarget = set_render_target;
    table.SetDepthStencilSurface = set_depth_stencil;
    table.Clear = clear;
    table.StretchRect = stretch_rect;
    table.SetRenderState = set_render_state;
    table.DrawPrimitive = draw_primitive;
    table.DrawIndexedPrimitive = draw_indexed;
    table.DrawPrimitiveUP = draw_up;
    table.DrawIndexedPrimitiveUP = draw_indexed_up;
    table.CreateVertexShader = create_vertex_shader;
    table.CreatePixelShader = create_pixel_shader;
    table.SetVertexShader = set_vertex_shader;
    table.SetPixelShader = set_pixel_shader;
    table.SetVertexDeclaration = set_declaration;
    table.SetFVF = set_fvf;
    table.SetVertexShaderConstantF = set_vertex_constants;
    table.SetStreamSource = set_stream;
    table.SetIndices = set_indices;
    table.SetTexture = set_texture;
    table.Present = present;
    table.Reset = reset;
    VirtualProtect(&table, sizeof(table), old, &old);
    look_hdr::attach(dev, g_original);
}

int modern_look_get_style()
{
    return g_look.style;
}

void modern_look_set_style(int style)
{
    g_look.style = std::clamp(style, 0, static_cast<int>(render_choice::STYLE_LAST));
    // With Original another style is only for the moment (gallery): the choice of the player stays
    if (g_look.style != 0 && render_choice::shown_style() != 0) {
        render_choice::choose_style(g_look.style);
        render_choice::refresh();
    }
}

int modern_look_get_strength()
{
    return std::clamp(modern_ini::get_int("Look", "Strength", 100), 0, 100);
}

void modern_look_set_strength(int percent)
{
    percent = std::clamp(percent, 0, 100);
    ini_store::set("Look", "Strength", std::to_string(percent));
    g_look.strength = static_cast<float>(percent) * 0.01f;
    render_choice::refresh();
}

void modern_look_next_style(int direction)
{
    // All styles in turns. Remastered and Original are changed in the settings only
    if (render_choice::shown_style() != 0 && direction != 0) {
        constexpr int COUNT = render_choice::STYLE_LAST;
        modern_look_set_style((std::max(g_look.style, 1) - 1 + (direction > 0 ? 1 : COUNT - 1)) % COUNT + 1);
    }
}
