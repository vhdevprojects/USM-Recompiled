// Smooth edges over time, see look_temporal.h.
//
// Offset: every vertex shader of the world ends with four dp4 of the position and a clip matrix (USM.exe holds 63
// programs, the matrix starts at c0 or c11). Right before a draw the first two rows get a part of the fourth one added,
// which shifts the draw by a part of a pixel. The game's own matrices never change, so culling, markers of the HUD and
// the list of shadow casters notice nothing.

#include "look_temporal.h"

#include "controller_ini.h"
#include "look_temporal_shader.h"

#include <d3dcommon.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

namespace look_temporal {

namespace {

IDirect3DDevice9Vtbl g_original{};

struct settings_t {
    bool enabled = false;
    float share = 0.12f;      // of the new picture
    float sharpness = 0.75f;
    float mip_bias = -0.5f;
    float tune[4] = {0.45f, 0.80f, 6, 0.85f};
};

settings_t g_settings;

std::string game_file(const char *name)
{
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    std::string result{path};
    const auto pos = result.find_last_of("\\/");
    return result.substr(0, pos == std::string::npos ? 0 : pos + 1) + name;
}

void log_line(const char *text)
{
    if (FILE *file = std::fopen(game_file("usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Temporal] %s\n", GetTickCount(), text);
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

// ---------------------------------------------------------------------------------------------
// Shaders

enum pass_t { P_VERTEX, P_SUM, P_PRINT, P_COUNT };
constexpr const char *NAMES[P_COUNT] = {"vs_main", "ps_sum", "ps_print"};

struct job_t {
    ID3DBlob *code[P_COUNT]{};
    bool ok = false;
    HANDLE thread = nullptr;
};

job_t g_job;
IDirect3DVertexShader9 *g_vertex = nullptr;
IDirect3DPixelShader9 *g_pixel[P_COUNT]{};

DWORD WINAPI compile_thread(void *)
{
    using compile_t = HRESULT(WINAPI *)(const void *, SIZE_T, const char *, const void *, void *, const char *, const char *,
                                        UINT, UINT, ID3DBlob **, ID3DBlob **);
    const auto module = LoadLibraryA("d3dcompiler_47.dll");
    const auto compile = (module != nullptr ? reinterpret_cast<compile_t>(reinterpret_cast<void *>(GetProcAddress(module, "D3DCompile"))) : nullptr);
    if (compile == nullptr) {
        return 0;
    }

    g_job.ok = true;
    for (int i = 0; i < P_COUNT && g_job.ok; ++i) {
        ID3DBlob *errors = nullptr;
        g_job.ok = SUCCEEDED(compile(TEMPORAL_HLSL, sizeof(TEMPORAL_HLSL) - 1, "temporal", nullptr, nullptr, NAMES[i],
                                     i == P_VERTEX ? "vs_3_0" : "ps_3_0", 1u << 15, 0, &g_job.code[i], &errors));
        if (!g_job.ok) {
            log_line(errors != nullptr ? static_cast<const char *>(errors->lpVtbl->GetBufferPointer(errors)) : "shader does not compile");
        }
        release(errors);
    }
    return 0;
}

void finish_compile(IDirect3DDevice9 *dev)
{
    if (g_job.thread == nullptr || WaitForSingleObject(g_job.thread, 0) != WAIT_OBJECT_0) {
        return;
    }

    CloseHandle(g_job.thread);
    g_job.thread = nullptr;
    bool ok = g_job.ok;
    for (int i = 0; i < P_COUNT; ++i) {
        if (ok) {
            const auto *data = static_cast<const DWORD *>(g_job.code[i]->lpVtbl->GetBufferPointer(g_job.code[i]));
            ok = SUCCEEDED(i == P_VERTEX ? g_original.CreateVertexShader(dev, data, &g_vertex) : g_original.CreatePixelShader(dev, data, &g_pixel[i]));
        }
        release(g_job.code[i]);
    }
    if (!ok) {
        release(g_vertex);
        for (auto &shader : g_pixel) {
            release(shader);
        }
        log_line("not available, the edges are smoothed picture by picture");
        return;
    }
    log_line("shaders ready");
}

// First register of the clip matrix, -1 if the shader is of another kind
int find_clip_matrix(const DWORD *code)
{
    if (code == nullptr || (code[0] >> 16) != 0xFFFE || (code[0] & 0xFFFF) < 0x0101) {
        return -1;
    }

    int first = -1;
    int rows = 0;
    for (size_t i = 1; i < 20000 && code[i] != 0x0000FFFF;) {
        const DWORD op = code[i] & 0xFFFF;
        if (op == 0xFFFE) {
            i += 1 + ((code[i] >> 16) & 0x7FFF);
            continue;
        }

        const DWORD *p = code + i + 1;
        size_t n = 0;
        if (op == 81) {  // def: four plain numbers
            n = 5;
        } else {
            while ((p[n] & 0x80000000u) != 0) {
                ++n;
            }
        }
        const auto type_of = [](DWORD v) { return ((v >> 28) & 7) | ((v >> 8) & 0x18); };
        if (op != 81 && op != 31 && n > 0 && type_of(p[0]) == D3DSPR_RASTOUT && (p[0] & 0x7FF) == 0) {
            const auto mask = (p[0] >> 16) & 0xF;
            const int row = (mask == 1 ? 0 : mask == 2 ? 1 : mask == 4 ? 2 : mask == 8 ? 3 : -1);
            if (op != 9 || n != 3 || row < 0) {
                return -1;
            }
            // position and matrix may come in either order
            int start = -1;
            for (int k = 1; k <= 2; ++k) {
                if (type_of(p[k]) == D3DSPR_CONST && (p[k] & 0x2000) == 0 && (p[k] & 0x0F000000) == 0) {
                    start = static_cast<int>(p[k] & 0x7FF) - row;
                }
            }
            if (start < 0 || (first >= 0 && start != first)) {
                return -1;
            }
            first = start;
            rows |= 1 << row;
        }
        i += 1 + n;
    }
    return rows == 15 && first + 4 <= 92 ? first : -1;
}

// ---------------------------------------------------------------------------------------------
// Offset

std::unordered_map<const void *, int> g_matrices;
int g_matrix = -1;               // of the shader that is set
float g_registers[92][4]{};      // as the game has set them
int g_moved = -1;                // rows g_moved and g_moved + 1 of the device hold the offset
bool g_stale = false;            // one of them was set again by the game
float g_offset[2]{};
uint32_t g_number = 0;
bool g_moving = false;           // this picture is drawn with an offset
DWORD g_old_bias[4]{};
bool g_biased = false;

float halton(uint32_t i, uint32_t base)
{
    float f = 1;
    float r = 0;
    for (; i > 0; i /= base) {
        f /= static_cast<float>(base);
        r += f * static_cast<float>(i % base);
    }
    return r;
}

void set_bias(IDirect3DDevice9 *dev, bool on)
{
    if (g_biased == on || (on && g_settings.mip_bias > -0.001f)) {
        return;
    }
    DWORD bits = 0;
    std::memcpy(&bits, &g_settings.mip_bias, sizeof(bits));
    for (DWORD i = 0; i < 4; ++i) {
        if (on) {
            g_original.GetSamplerState(dev, i, D3DSAMP_MIPMAPLODBIAS, &g_old_bias[i]);
        }
        g_original.SetSamplerState(dev, i, D3DSAMP_MIPMAPLODBIAS, on ? bits : g_old_bias[i]);
    }
    g_biased = on;
}

// ---------------------------------------------------------------------------------------------

struct target {
    IDirect3DTexture9 *texture = nullptr;
    IDirect3DSurface9 *surface = nullptr;
};

target g_sums[2];
target g_near[2];
target g_motion;
UINT g_width = 0;
UINT g_height = 0;
int g_turn = 0;
bool g_past = false;   // there is a last picture
bool g_drawn = false;  // resolve was called for this picture
look_scene::camera g_last;

bool ready()
{
    return g_settings.enabled && g_vertex != nullptr && g_motion.surface != nullptr;
}

void pass(IDirect3DDevice9 *dev, pass_t which, std::initializer_list<IDirect3DTexture9 *> inputs, unsigned linear_mask)
{
    DWORD slot = 0;
    for (auto *texture : inputs) {
        g_original.SetTexture(dev, slot, reinterpret_cast<IDirect3DBaseTexture9 *>(texture));
        const DWORD filter = ((linear_mask >> slot) & 1) != 0 ? D3DTEXF_LINEAR : D3DTEXF_POINT;
        g_original.SetSamplerState(dev, slot, D3DSAMP_MINFILTER, filter);
        g_original.SetSamplerState(dev, slot, D3DSAMP_MAGFILTER, filter);
        ++slot;
    }

    const D3DVIEWPORT9 view{0, 0, g_width, g_height, 0.0f, 1.0f};
    g_original.SetViewport(dev, &view);
    g_original.SetPixelShader(dev, g_pixel[which]);
    const float x = -1.0f / static_cast<float>(g_width);
    const float y = 1.0f / static_cast<float>(g_height);
    const float quad[4][6] = {{-1 + x, 1 + y, 0, 1, 0, 0}, {1 + x, 1 + y, 0, 1, 1, 0}, {-1 + x, -1 + y, 0, 1, 0, 1}, {1 + x, -1 + y, 0, 1, 1, 1}};
    g_original.DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
}

// View space now -> view space of the last picture. False after a jump of the camera
bool camera_motion(const look_scene::camera &cam, float (&out)[3][4])
{
    float change = 0;
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 3; ++k) {
            change = std::max(change, std::fabs(cam.rows[i][k] - g_last.rows[i][k]));
        }
    }
    if (change < 1e-6f) {  // rounding would let a resting picture creep
        for (int k = 0; k < 3; ++k) {
            for (int j = 0; j < 4; ++j) {
                out[k][j] = (k == j ? 1.0f : 0.0f);
            }
        }
        return true;
    }

    double way = 0;
    for (int k = 0; k < 3; ++k) {
        double t = static_cast<double>(g_last.rows[3][k]);
        for (int j = 0; j < 3; ++j) {
            double m = 0;
            for (int axis = 0; axis < 3; ++axis) {
                m += static_cast<double>(g_last.rows[axis][k]) * static_cast<double>(cam.rows[axis][j]);
            }
            out[k][j] = static_cast<float>(m);
            t -= m * static_cast<double>(cam.rows[3][j]);
        }
        out[k][3] = static_cast<float>(t);
        way += t * t;
    }
    return way < 64 && out[2][2] > 0.80f;
}

}  // namespace

void attach(const IDirect3DDevice9Vtbl &original)
{
    g_original = original;
    const auto number = [](const char *name, int fallback) { return modern_ini::get_int("Look", name, fallback); };
    g_settings.enabled = number("Temporal", 1) != 0;
    g_settings.sharpness = static_cast<float>(std::clamp(number("Sharpness", 75), 0, 200)) * 0.01f;
    g_settings.mip_bias = static_cast<float>(std::clamp(number("TextureSharpness", 50), 0, 100)) * -0.01f;
    look_scene::track_motion(g_settings.enabled);
    if (g_settings.enabled) {
        g_job.thread = CreateThread(nullptr, 0, compile_thread, nullptr, 0, nullptr);
    }
}

void vertex_shader_created(IDirect3DVertexShader9 *shader, const DWORD *code)
{
    g_matrices.insert_or_assign(shader, find_clip_matrix(code));
}

void vertex_shader_set(IDirect3DVertexShader9 *shader)
{
    const auto it = g_matrices.find(shader);
    g_matrix = (it != g_matrices.end() ? it->second : -1);
}

void constants_set(UINT start, const float *data, UINT count)
{
    if (start >= 92 || data == nullptr) {
        return;
    }
    std::memcpy(g_registers[start], data, std::min<UINT>(count, 92 - start) * sizeof(float) * 4);
    if (g_moved >= 0) {
        const auto first = static_cast<UINT>(g_moved);
        if (start <= first && start + count >= first + 2) {
            g_moved = -1;
        } else if (start < first + 4 && start + count > first) {
            g_stale = true;  // the fourth row counts as well
        }
    }
}

void before_draw(IDirect3DDevice9 *dev, bool world)
{
    const int wanted = (world && g_moving ? g_matrix : -1);
    set_bias(dev, world && g_moving);
    if (g_moved == wanted && !g_stale) {
        return;
    }
    if (g_moved >= 0 && g_moved != wanted) {
        g_original.SetVertexShaderConstantF(dev, static_cast<UINT>(g_moved), g_registers[g_moved], 2);
    }
    if (wanted >= 0) {
        const auto *m = g_registers[wanted];
        float rows[2][4];
        for (int i = 0; i < 4; ++i) {
            rows[0][i] = m[i] + g_offset[0] * m[12 + i];
            rows[1][i] = m[4 + i] + g_offset[1] * m[12 + i];
        }
        g_original.SetVertexShaderConstantF(dev, static_cast<UINT>(wanted), rows[0], 2);
    }
    g_moved = wanted;
    g_stale = false;
}

const float *offset()
{
    static constexpr float NONE[2]{};
    return g_moving ? g_offset : NONE;
}

bool active()
{
    return ready();
}

bool create_targets(IDirect3DDevice9 *dev, UINT width, UINT height)
{
    if (!g_settings.enabled) {
        return true;
    }

    g_width = width;
    g_height = height;
    const auto create = [&](target &t, D3DFORMAT format) {
        return SUCCEEDED(g_original.CreateTexture(dev, width, height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &t.texture, nullptr)) &&
               SUCCEEDED(IDirect3DTexture9_GetSurfaceLevel(t.texture, 0, &t.surface));
    };
    const bool ok = create(g_sums[0], D3DFMT_A16B16G16R16F) && create(g_sums[1], D3DFMT_A16B16G16R16F) &&
                    create(g_near[0], D3DFMT_G16R16F) && create(g_near[1], D3DFMT_G16R16F) && create(g_motion, D3DFMT_A16B16G16R16F);
    if (!ok) {
        log_line("no room on the graphics card, the edges are smoothed picture by picture");
        release_targets();
    }
    return true;  // the style works without it as well
}

void release_targets()
{
    for (auto *t : {&g_sums[0], &g_sums[1], &g_near[0], &g_near[1], &g_motion}) {
        release(t->surface);
        release(t->texture);
    }
    g_past = false;
    g_moving = false;
}

void draw_motion(IDirect3DDevice9 *dev, IDirect3DSurface9 *depth)
{
    if (!ready()) {
        return;
    }
    g_original.SetRenderTarget(dev, 0, g_motion.surface);
    g_original.SetDepthStencilSurface(dev, depth);
    g_original.Clear(dev, 0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);  // 0: no motion of its own
    look_scene::draw_motion(dev, offset());
}

void resolve(IDirect3DDevice9 *dev, const inputs &in, const look_scene::camera &cam, IDirect3DSurface9 *to)
{
    float move[3][4]{};
    const bool past = g_past && camera_motion(cam, move);
    const auto &sum = g_sums[g_turn];
    const auto &before = g_sums[g_turn ^ 1];
    const auto *shift = offset();
    const float constants[7][4] = {
        {1.0f / static_cast<float>(g_width), 1.0f / static_cast<float>(g_height), static_cast<float>(g_width), static_cast<float>(g_height)},
        {cam.tan_x, cam.tan_y, g_last.tan_x, g_last.tan_y},
        {move[0][0], move[0][1], move[0][2], move[0][3]},
        {move[1][0], move[1][1], move[1][2], move[1][3]},
        {move[2][0], move[2][1], move[2][2], move[2][3]},
        {shift[0] * 0.5f, shift[1] * -0.5f, past ? 0.0f : 1.0f, g_settings.share},
        {g_settings.sharpness, in.dots, cam.near_z * cam.depth, cam.depth - 1.0f}};
    g_original.SetPixelShaderConstantF(dev, 0, constants[0], 7);
    g_original.SetPixelShaderConstantF(dev, 7, g_settings.tune, 1);
    g_original.SetVertexShader(dev, g_vertex);
    g_original.SetRenderTarget(dev, 0, sum.surface);
    g_original.SetRenderTarget(dev, 1, g_near[g_turn].surface);
    pass(dev, P_SUM, {in.picture, in.depth, g_motion.texture, before.texture, g_near[g_turn ^ 1].texture, in.figures}, 0b1001);
    g_original.SetRenderTarget(dev, 1, nullptr);
    g_original.SetRenderTarget(dev, 0, to);
    pass(dev, P_PRINT, {sum.texture, in.glow, in.wide_glow}, 0b110);

    g_last = cam;
    g_turn ^= 1;
    g_past = true;
    g_drawn = true;
}

void frame(IDirect3DDevice9 *dev, bool world)
{
    if (!g_settings.enabled) {
        return;
    }

    finish_compile(dev);
    before_draw(dev, false);
    set_bias(dev, false);
    if (!g_drawn) {
        g_past = false;
    }
    g_drawn = false;
    g_moving = world && ready();
    if (g_moving) {
        ++g_number;
        const auto i = g_number % 8 + 1;  // the mean of the eight offsets has to be 0, otherwise the picture lies beside its place
        g_offset[0] = (halton(i, 2) - 0.4453125f) * 2.0f / static_cast<float>(g_width);
        g_offset[1] = (halton(i, 3) - 0.5f) * 2.0f / static_cast<float>(g_height);
    }
}

}  // namespace look_temporal
