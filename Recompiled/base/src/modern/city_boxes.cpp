// The simplified city behind the loaded districts consists of plain boxes. The game adds each of them as a mesh of its
// own (0x00535450 -> nglListAddMesh), sorts them and draws the walls and the roof separately: several thousand boxes make
// up more than half of all draws of a picture. Here they are collected instead and drawn 49 at a time with a shader that
// takes place, size and color of each box from the constants. Everything else is taken over from the original: the test
// against the view, the limit of 167 m below which real buildings stand (0x00407F80), colors, brightness by height.
// Boxes are never transparent: the original sets the blend mode by alpha and takes it back right away (0x004081F4).
// Tilted boxes, should there be any, still go the old way.
//
// Large and special buildings have a stand-in of their own instead of boxes, a plain-coloured mesh per building (JH_LOD
// and so on, 0x00540250). The game draws them from 147 m on, no matter whether the real building is there: with a larger
// DrawDistanceScale they enclosed it, the Baxter Building and others were blue boxes. With BoxFade they follow the same
// rule as the boxes now. FarFacades gives both simple windows, see city_facades.h.

#include "city_boxes.h"

#include "city_facades.h"
#include "daytime.h"

#include "controller_ini.h"
#include "look.h"
#include "ngl_mesh.h"
#include "popin.h"

#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>
#include <d3dcommon.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

constexpr uint32_t CALL = 0x00535754;
constexpr uint32_t ADD_MESH = 0x00770360;

constexpr UINT BOXES_PER_DRAW = 49;
constexpr UINT FIRST_CONSTANT = 96;  // the game uses c0-c91
constexpr UINT BOX_CONSTANT = 107;
constexpr int CORNERS = 12;          // 4 of the roof, 8 of the walls
constexpr int TRIANGLES = 10;

// Source: see the comments
//   p     = (box[0].xyz + scale and turn of the corner, 1)          relative to the camera
//   oPos  = p * clip                                                c96-c99
//   level = floor(clamp((height + c104.y) * c104.x * c104.z, 0, c104.w))  as in the shader 0x008ADA08
//   oD0   = roof ? c106 : c[100 + level] * c105 * tint of the box
constexpr DWORD SHADER[] = {
    0xFFFE0200, 0x05000051, 0xA00F0000, 0x3F800000, 0x00000000, 0x3F000000, 0x00000000, 0x0200001F,
    0x80000000, 0x900F0000, 0x0200001F, 0x80000005, 0x900F0001, 0x0300000C, 0x80010000, 0x90000001,
    0x91000001, 0x02000013, 0x80020000, 0x90000001, 0x03000002, 0x80040000, 0x81550000, 0x90000001,
    0x0300000C, 0x80020000, 0x81550000, 0x80550000, 0x04000004, 0x80010000, 0x80000000, 0x80550000,
    0x80AA0000, 0x0200002E, 0xB0010000, 0x80000000, 0x04000005, 0x800F0000, 0x90880000, 0xA0D8206C,
    0xB0000000, 0x03000002, 0x80030000, 0x80ED0000, 0x80E80000, 0x04000002, 0x80050000, 0x80D40000,
    0xA0E4206B, 0xB0000000, 0x03000001, 0x80010001, 0xA000206D, 0xB0000000, 0x05000004, 0x80020000,
    0x80000001, 0x90550000, 0xA055206B, 0xB0000000, 0x02000001, 0x80080000, 0xA0000000, 0x03000009,
    0xC0010000, 0x80E40000, 0xA0E40060, 0x03000009, 0xC0020000, 0x80E40000, 0xA0E40061, 0x03000009,
    0xC0040000, 0x80E40000, 0xA0E40062, 0x03000009, 0xC0080000, 0x80E40000, 0xA0E40063, 0x06000004,
    0x80010000, 0xA000206D, 0xB0000000, 0x90550000, 0xA0FF206D, 0xB0000000, 0x03000002, 0x80010000,
    0x80000000, 0xA0550068, 0x03000005, 0x80010000, 0x80000000, 0xA0000068, 0x03000005, 0x80010000,
    0x80000000, 0xA0AA0068, 0x0300000A, 0x80010000, 0x80000000, 0xA0FF0068, 0x0300000B, 0x80010000,
    0x80000000, 0xA0550000, 0x02000013, 0x80020000, 0x80000000, 0x03000002, 0x80010000, 0x81550000,
    0x80000000, 0x0200002E, 0xB0020000, 0x80000000, 0x03000001, 0x800F0000, 0xA0E42064, 0xB0550000,
    0x03000005, 0x800F0000, 0x80E40000, 0xA0E40069, 0x04000005, 0x80010000, 0x80000000, 0xA0FF206B,
    0xB0000000, 0x04000005, 0x80060000, 0x80E40000, 0xA0E4206D, 0xB0000000, 0x03000002, 0x800F0001,
    0x81E40000, 0xA0E4006A, 0x0300000C, 0x80010002, 0xA0AA0000, 0x90550001, 0x04000004, 0xD00F0000,
    0x80000002, 0x80E40001, 0x80E40000, 0x0000FFFF,
};

// The same with a fourth register per box and the place on the screen for the dots (halftone, as in the picture style):
//   oT0 = (position in dots * w, w, squared radius of the dots)
constexpr UINT DOTS_PER_DRAW = 36;
constexpr UINT DOTS_CONSTANT = 107;
constexpr UINT DOTS_BOX_CONSTANT = 108;
constexpr DWORD DOTS_SHADER[] = {
    0xFFFE0200, 0x05000051, 0xA00F0000, 0x3FAAAAAB, 0x3F000000, 0x3F800000, 0x00000000, 0x0200001F,
    0x80000000, 0x900F0000, 0x0200001F, 0x80000005, 0x900F0001, 0x04000004, 0x80010000, 0x90000001,
    0xA0000000, 0xA0550000, 0x02000013, 0x80020000, 0x80000000, 0x03000002, 0x80010000, 0x81550000,
    0x80000000, 0x0200002E, 0xB0010000, 0x80000000, 0x04000005, 0x800F0000, 0x90880000, 0xA0D8206D,
    0xB0000000, 0x03000002, 0x80030000, 0x80ED0000, 0x80E80000, 0x04000002, 0x80050000, 0x80D40000,
    0xA0E4206C, 0xB0000000, 0x03000001, 0x80010001, 0xA000206E, 0xB0000000, 0x05000004, 0x80020000,
    0x80000001, 0x90550000, 0xA055206C, 0xB0000000, 0x02000001, 0x80080000, 0xA0AA0000, 0x03000009,
    0xC0040000, 0x80E40000, 0xA0E40062, 0x06000004, 0x80010001, 0xA000206E, 0xB0000000, 0x90550000,
    0xA0FF206E, 0xB0000000, 0x03000002, 0x80010001, 0x80000001, 0xA0550068, 0x03000005, 0x80010001,
    0x80000001, 0xA0000068, 0x03000005, 0x80010001, 0x80000001, 0xA0AA0068, 0x0300000A, 0x80010001,
    0x80000001, 0xA0FF0068, 0x0300000B, 0x80010001, 0x80000001, 0xA0FF0000, 0x02000013, 0x80020001,
    0x80000001, 0x03000002, 0x80010001, 0x81550001, 0x80000001, 0x0200002E, 0xB0020000, 0x80000001,
    0x03000001, 0x800F0001, 0xA0E42064, 0xB0550000, 0x03000005, 0x800F0001, 0x80E40001, 0xA0E40069,
    0x04000005, 0x80010001, 0x80000001, 0xA0FF206C, 0xB0000000, 0x04000005, 0x80060001, 0x80E40001,
    0xA0E4206E, 0xB0000000, 0x03000001, 0xE0080000, 0xA000206F, 0xB0000000, 0x03000002, 0x800F0002,
    0x81E40001, 0xA0E4006A, 0x0300000C, 0x80010003, 0xA0550000, 0x90550001, 0x04000004, 0xD00F0000,
    0x80000003, 0x80E40002, 0x80E40001, 0x03000009, 0x80010001, 0x80E40000, 0xA0E40060, 0x03000009,
    0x80020001, 0x80E40000, 0xA0E40061, 0x03000009, 0x80080001, 0x80E40000, 0xA0E40063, 0x03000005,
    0x800F0000, 0x80500001, 0xA0D8006B, 0x02000001, 0xC00B0000, 0x80E40001, 0x02000001, 0xE0040000,
    0x80FF0001, 0x03000002, 0xE0030000, 0x80EE0000, 0x80E40000, 0x0000FFFF,
};

//   p = frac(oT0.xy / w) - 0.5, only where dot(p, p) <= squared radius
constexpr DWORD DOTS_PIXEL_SHADER[] = {
    0xFFFF0200, 0x05000051, 0xA00F0000, 0xBF000000, 0x00000000, 0x00000000, 0x00000000, 0x0200001F,
    0x80000000, 0x900F0000, 0x0200001F, 0x80000000, 0xB00F0000, 0x02000006, 0x80080000, 0xB0AA0000,
    0x03000005, 0x80030000, 0x80FF0000, 0xB0E40000, 0x02000013, 0x80030000, 0x80E40000, 0x03000002,
    0x80030000, 0x80E40000, 0xA0000000, 0x0400005A, 0x800F0000, 0x80E40000, 0x81E40000, 0xB0FF0000,
    0x01000041, 0x800F0000, 0x02000001, 0x800F0800, 0x90E40000, 0x0000FFFF,
};

struct box {
    float place[3];  // relative to the camera
    float red;
    float turn[4];  // x and z of the scaled axes X and Z
    float height;
    float green;
    float blue;
    float ground;  // y of the place in the world
};
static_assert(sizeof(box) == 3 * 4 * sizeof(float));

struct dotted_box {
    box what;
    float limit;  // squared radius of the dots
    float unused[3];
};
static_assert(sizeof(dotted_box) == 4 * 4 * sizeof(float));

// A stand-in of a building
struct part {
    const nglMesh *mesh;
    float number;  // of the building, negative = no windows
    float limit;   // squared radius of the dots, 1 = all of it
};

struct batch {
    const uint8_t *scene = nullptr;
    uint32_t frame = 0;
    bool open = false;
    float eye[3]{};
    std::vector<box> boxes;
    std::vector<dotted_box> dotted;
    std::vector<part> parts;
};

struct corner {
    float place[3];
    float index;
    float roof;
};

struct resources {
    bool tried = false;
    bool ready = false;
    IDirect3DVertexShader9 *shader = nullptr;
    IDirect3DVertexShader9 *dots_shader = nullptr;
    IDirect3DPixelShader9 *dots_pixels = nullptr;
    IDirect3DVertexDeclaration9 *declaration = nullptr;
    IDirect3DVertexBuffer9 *corners = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    const nglMesh *mesh = nullptr;
    const uint8_t *walls = nullptr;  // materials
    const uint8_t *roof = nullptr;
};

// With windows, see city_facades.h. Every vertex and pixel shader once with and once without dots.
enum facade_shader { F_BOX_VS, F_BOX_DOTS_VS, F_PART_VS, F_PART_DOTS_VS, F_BOX_PS, F_BOX_DOTS_PS, F_PART_PS, F_PART_DOTS_PS, F_COUNT };

struct facades {
    bool wanted = false;
    bool ready = false;
    float strength = 1;
    HANDLE thread = nullptr;
    ID3DBlob *code[F_COUNT]{};
    IDirect3DVertexShader9 *vertex[4]{};
    IDirect3DPixelShader9 *pixel[4]{};
    IDirect3DVertexDeclaration9 *part = nullptr;
};
facades g_facades{};

constexpr UINT FACADE_DOTS_CONSTANT = 107;
constexpr UINT FACADE_CONSTANT = 108;  // boxes or one part
constexpr UINT FACADE_PIXEL_CONSTANT = 210;

std::vector<std::unique_ptr<batch>> g_batches;
batch *g_current = nullptr;
resources g_res{};
int g_count = 0;

using add_mesh_t = void(__cdecl *)(nglMesh *, const float (*)[4], nglMeshParams *, uint8_t *);

IDirect3DDevice9 *device()
{
    return var<IDirect3DDevice9 *>(0x00971F94);
}

bool same(float a, float b)
{
    return std::fabs(a - b) < 1e-6f;
}

const float *material_color(const uint8_t *material)
{
    return daytime::material_color(material);
}

// Corners and triangles of the box as the game has them, as a list instead of two strips
bool read_mesh(const nglMesh &mesh, corner (&corners)[CORNERS], uint16_t (&indices)[TRIANGLES * 3])
{
    if (mesh.NSections != 2 || mesh.NLODs != 0 || !same(mesh.SphereCenter[0], 0) ||
        !same(mesh.SphereCenter[1], 0) || !same(mesh.SphereCenter[2], 0)) {
        return false;
    }

    int corner_count = 0;
    int index_count = 0;
    for (uint32_t s = 0; s < 2; ++s) {
        const auto *section = reinterpret_cast<const uint8_t *>(mesh.Sections[s].Section);
        const auto word = [section](int offset) { return *reinterpret_cast<const uint32_t *>(section + offset); };
        const auto *material = reinterpret_cast<const uint8_t *>(word(0x04));
        const bool roof = material == var<const uint8_t *>(0x00956358);
        (roof ? g_res.roof : g_res.walls) = material;

        auto *vertices = reinterpret_cast<IDirect3DVertexBuffer9 *>(word(0x44));
        const auto count = static_cast<int>(word(0x2C));
        const int own = (roof ? 4 : 8);
        const auto size = own * 12u;
        const auto offset = word(0x4C);
        if (word(0x28) != D3DPT_TRIANGLESTRIP || vertices == nullptr || word(0x48) != 12 ||
            word(0x38) != static_cast<uint32_t>(own) || offset % 12 != 0 || count > 16 || count < 3 ||
            index_count + (count - 2) * 3 > TRIANGLES * 3 || corner_count + own > CORNERS) {
            return false;
        }
        const auto first = static_cast<int>(offset / 12);

        uint16_t strip[16];
        void *data = nullptr;
        auto *buffer = reinterpret_cast<IDirect3DIndexBuffer9 *>(word(0x34));
        if (buffer == nullptr ||
            FAILED(IDirect3DIndexBuffer9_Lock(buffer, word(0x58) * 2, count * 2, &data, D3DLOCK_READONLY))) {
            return false;
        }
        std::memcpy(strip, data, count * 2u);
        IDirect3DIndexBuffer9_Unlock(buffer);

        if (FAILED(IDirect3DVertexBuffer9_Lock(vertices, offset, size, &data, D3DLOCK_READONLY))) {
            return false;
        }
        for (int i = 0; i < own; ++i) {
            auto &c = corners[corner_count + i];
            std::memcpy(c.place, static_cast<const float *>(data) + i * 3, sizeof(c.place));
            c.index = 0;
            c.roof = (roof ? 1.0f : 0.0f);
        }
        IDirect3DVertexBuffer9_Unlock(vertices);
        for (int i = 0; i < own; ++i) {
            for (const float v : corners[corner_count + i].place) {
                if (!(std::fabs(v) > 0.5f && std::fabs(v) < 1.5f)) {
                    return false;  // buffer without readable contents
                }
            }
        }

        for (int i = 0; i + 2 < count; ++i) {
            const int odd = i & 1;
            for (const int k : {i + odd, i + 1 - odd, i + 2}) {
                const int index = strip[k] - first;
                if (index < 0 || index >= own) {
                    return false;
                }
                indices[index_count++] = static_cast<uint16_t>(corner_count + index);
            }
        }
        corner_count += own;
    }

    return corner_count == CORNERS && index_count == TRIANGLES * 3 && g_res.roof != nullptr && g_res.walls != nullptr;
}

bool create(IDirect3DDevice9 *dev, const nglMesh &mesh)
{
    corner corners[CORNERS];
    uint16_t indices[TRIANGLES * 3];
    D3DCAPS9 caps{};
    if (!read_mesh(mesh, corners, indices) || FAILED(IDirect3DDevice9_GetDeviceCaps(dev, &caps)) ||
        caps.VertexShaderVersion < D3DVS_VERSION(2, 0) || caps.MaxVertexShaderConst < 256) {
        return false;
    }

    static constexpr D3DVERTEXELEMENT9 ELEMENTS[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        D3DDECL_END()};
    if (FAILED(IDirect3DDevice9_CreateVertexShader(dev, SHADER, &g_res.shader)) ||
        FAILED(IDirect3DDevice9_CreateVertexDeclaration(dev, ELEMENTS, &g_res.declaration)) ||
        FAILED(IDirect3DDevice9_CreateVertexBuffer(dev, BOXES_PER_DRAW * sizeof(corners), D3DUSAGE_WRITEONLY, 0,
                                                   D3DPOOL_MANAGED, &g_res.corners, nullptr)) ||
        FAILED(IDirect3DDevice9_CreateIndexBuffer(dev, BOXES_PER_DRAW * sizeof(indices), D3DUSAGE_WRITEONLY,
                                                  D3DFMT_INDEX16, D3DPOOL_MANAGED, &g_res.indices, nullptr))) {
        return false;
    }

    void *data = nullptr;
    if (FAILED(IDirect3DVertexBuffer9_Lock(g_res.corners, 0, 0, &data, 0))) {
        return false;
    }
    auto *corner_out = static_cast<corner *>(data);
    for (UINT i = 0; i < BOXES_PER_DRAW; ++i) {
        for (auto c : corners) {
            c.index = static_cast<float>(i * 3);
            *corner_out++ = c;
        }
    }
    IDirect3DVertexBuffer9_Unlock(g_res.corners);

    if (FAILED(IDirect3DIndexBuffer9_Lock(g_res.indices, 0, 0, &data, 0))) {
        return false;
    }
    auto *index_out = static_cast<uint16_t *>(data);
    for (UINT i = 0; i < BOXES_PER_DRAW; ++i) {
        for (const auto index : indices) {
            *index_out++ = static_cast<uint16_t>(i * CORNERS + index);
        }
    }
    IDirect3DIndexBuffer9_Unlock(g_res.indices);

    // Without them the boxes come and go in one step.
    if (FAILED(IDirect3DDevice9_CreateVertexShader(dev, DOTS_SHADER, &g_res.dots_shader)) ||
        FAILED(IDirect3DDevice9_CreatePixelShader(dev, DOTS_PIXEL_SHADER, &g_res.dots_pixels))) {
        g_res.dots_pixels = nullptr;
    }

    g_res.mesh = &mesh;
    return true;
}

void write_log(const char *text)
{
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Render] %s\n", GetTickCount(), text);
        std::fclose(file);
    }
}

DWORD WINAPI compile_facades(void *)
{
    using compile_t = HRESULT(WINAPI *)(const void *, SIZE_T, const char *, const D3D_SHADER_MACRO *, void *, const char *,
                                        const char *, UINT, UINT, ID3DBlob **, ID3DBlob **);
    auto *module = LoadLibraryA("d3dcompiler_47.dll");
    const auto compile =
        module != nullptr ? reinterpret_cast<compile_t>(reinterpret_cast<void *>(GetProcAddress(module, "D3DCompile"))) : nullptr;
    if (compile == nullptr) {
        write_log("FarFacades: d3dcompiler_47.dll is missing, plain boxes used");
        return 1;
    }
    static constexpr D3D_SHADER_MACRO DOTS[] = {{"DOTS", "1"}, {nullptr, nullptr}};
    static constexpr const char *NAMES[] = {"vs_box", "vs_part", "ps_box", "ps_part"};
    for (int i = 0; i < F_COUNT; ++i) {
        ID3DBlob *errors = nullptr;
        const HRESULT result = compile(CITY_FACADES_HLSL, std::strlen(CITY_FACADES_HLSL), "facades", (i & 1) != 0 ? DOTS : nullptr, nullptr,
                                       NAMES[i / 2], i < F_BOX_PS ? "vs_3_0" : "ps_3_0", 1u << 15, 0, &g_facades.code[i], &errors);
        if (FAILED(result)) {
            write_log("FarFacades: the shaders do not compile, plain boxes used");
            if (errors != nullptr) {
                write_log(static_cast<const char *>(errors->lpVtbl->GetBufferPointer(errors)));
            }
        }
        if (errors != nullptr) {
            errors->lpVtbl->Release(errors);
        }
        if (FAILED(result)) {
            return 1;
        }
    }
    return 0;
}

// Takes over the shaders once they are compiled; plain boxes until then.
void finish_facades(IDirect3DDevice9 *dev)
{
    if (g_facades.thread == nullptr || WaitForSingleObject(g_facades.thread, 0) != WAIT_OBJECT_0) {
        return;
    }
    DWORD result = 1;
    GetExitCodeThread(g_facades.thread, &result);
    CloseHandle(g_facades.thread);
    g_facades.thread = nullptr;

    D3DCAPS9 caps{};
    bool ok = result == 0 && SUCCEEDED(IDirect3DDevice9_GetDeviceCaps(dev, &caps)) && caps.VertexShaderVersion >= D3DVS_VERSION(3, 0) &&
              caps.PixelShaderVersion >= D3DPS_VERSION(3, 0);
    for (int i = 0; i < F_COUNT && ok; ++i) {
        const auto *code = static_cast<const DWORD *>(g_facades.code[i]->lpVtbl->GetBufferPointer(g_facades.code[i]));
        ok = SUCCEEDED(i < F_BOX_PS ? IDirect3DDevice9_CreateVertexShader(dev, code, &g_facades.vertex[i])
                                    : IDirect3DDevice9_CreatePixelShader(dev, code, &g_facades.pixel[i - F_BOX_PS]));
    }
    static constexpr D3DVERTEXELEMENT9 ELEMENTS[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0}, D3DDECL_END()};
    g_facades.ready = ok && SUCCEEDED(IDirect3DDevice9_CreateVertexDeclaration(dev, ELEMENTS, &g_facades.part));
    for (auto *&code : g_facades.code) {
        if (code != nullptr) {
            code->lpVtbl->Release(code);
            code = nullptr;
        }
    }
    write_log(g_facades.ready ? "FarFacades: on" : "FarFacades: not possible, plain boxes used");
}

bool prepare(const nglMesh *mesh)
{
    auto *dev = device();
    if (dev == nullptr || mesh == nullptr || var<uint8_t>(0x00972AB0) == 0) {  // no vertex shaders
        return false;
    }

    if (!g_res.tried) {
        g_res.tried = true;
        g_res.ready = create(dev, *mesh);
        if (!g_res.ready) {
            // Everything stays as it was, the few objects created so far are kept until the end.
            write_log("BatchCityBoxes: not possible, original used");
        }
    }

    finish_facades(dev);
    return g_res.ready && g_res.mesh == mesh;
}

// The stand-ins of buildings, one draw each as in the original. View and brightness are set already.
void draw_parts(IDirect3DDevice9 *dev, const batch &b, const float (&dots)[4])
{
    IDirect3DDevice9_SetVertexDeclaration(dev, g_facades.part);
    for (const auto &p : b.parts) {
        const int dotted = p.limit < 1 ? 1 : 0;
        const float *center = &p.mesh->SphereCenter[0];
        const float constants[4][4] = {{center[0] - b.eye[0], center[1] - b.eye[1], center[2] - b.eye[2], 0},
                                       {center[0], center[1], center[2], p.number},
                                       {dots[0], dots[1], dots[2], dots[3]},
                                       {p.limit, 0, 0, 0}};
        IDirect3DDevice9_SetVertexShader(dev, g_facades.vertex[F_PART_VS + dotted]);
        IDirect3DDevice9_SetPixelShader(dev, g_facades.pixel[F_PART_PS - F_BOX_PS + dotted]);
        IDirect3DDevice9_SetVertexShaderConstantF(dev, FACADE_CONSTANT, constants[0], 4);
        for (uint32_t i = 0; i < p.mesh->NSections; ++i) {
            const auto *section = reinterpret_cast<const uint8_t *>(p.mesh->Sections[i].Section);
            const auto word = [section](int offset) { return *reinterpret_cast<const uint32_t *>(section + offset); };
            IDirect3DDevice9_SetVertexShaderConstantF(dev, 105, material_color(reinterpret_cast<const uint8_t *>(word(0x04))), 1);
            auto *vertices = reinterpret_cast<IDirect3DVertexBuffer9 *>(word(0x44));
            auto *indices = reinterpret_cast<IDirect3DIndexBuffer9 *>(word(0x34));
            IDirect3DDevice9_SetStreamSource(dev, 0, vertices, 0, 12);
            IDirect3DDevice9_SetIndices(dev, indices);
            var<const void *>(0x00972964) = vertices;
            var<const void *>(0x00972968) = indices;
            IDirect3DDevice9_DrawIndexedPrimitive(dev, D3DPT_TRIANGLESTRIP, 0, word(0x4C) / 12, word(0x38), word(0x58), word(0x2C) - 2);
        }
    }
}

// Lit windows: all of them at night, some in the rain and in the evening
void set_facade_light(IDirect3DDevice9 *dev)
{
    const auto &w = daytime::now().weights;
    const float dark = std::clamp(w[1] + 0.45f * w[2] + 0.35f * w[3], 0.0f, 1.0f);
    const float light[4] = {dark, 0.34f * dark, 0.30f + 0.45f * w[1], g_facades.strength};
    IDirect3DDevice9_SetPixelShaderConstantF(dev, FACADE_PIXEL_CONSTANT, light, 1);
}

// Called by the game when the scene is drawn. All states go through the copies the game keeps of them.
void __cdecl draw_batch(batch *b)
{
    b->open = false;
    if ((b->boxes.empty() && b->dotted.empty() && b->parts.empty()) || var<int>(0x00956D58) != 0) {
        return;
    }

    auto *dev = device();
    const auto state = [dev](uint32_t copy, D3DRENDERSTATETYPE which, DWORD value) {
        if (var<DWORD>(copy) != value) {
            IDirect3DDevice9_SetRenderState(dev, which, value);
            var<DWORD>(copy) = value;
        }
    };
    using blend_t = void(__fastcall *)(void *, void *, int, int, int);
    reinterpret_cast<blend_t>(0x00774A90)(reinterpret_cast<void *>(0x009739A0), nullptr, 0, 0, 0);
    state(0x00973A48, D3DRS_COLORWRITEENABLE, 7);
    state(0x00973A4C, D3DRS_CULLMODE, D3DCULL_CW);

    // World -> clip space with the camera as origin: large coordinates cancel each other here, not in the shader.
    float constants[BOX_CONSTANT - FIRST_CONSTANT][4];
    const auto *clip = reinterpret_cast<const float *>(b->scene + 0x18C);
    for (int column = 0; column < 4; ++column) {
        double origin = static_cast<double>(clip[12 + column]);
        for (int row = 0; row < 3; ++row) {
            constants[column][row] = clip[row * 4 + column];
            origin += static_cast<double>(clip[row * 4 + column]) * static_cast<double>(b->eye[row]);
        }
        constants[column][3] = static_cast<float>(origin);
    }
    const int time = var<int>(0x0091E000);
    std::memcpy(constants[4], reinterpret_cast<const uint8_t *>(0x00956448) + time * 64, 64);
    std::memcpy(constants[8], reinterpret_cast<const void *>(0x0091E3C0), 16);
    std::memcpy(constants[9], material_color(g_res.walls), 16);
    std::memcpy(constants[10], material_color(g_res.roof), 16);

    IDirect3DDevice9_SetVertexDeclaration(dev, g_res.declaration);
    const bool windows = g_facades.ready;
    const UINT box_constant = windows ? FACADE_CONSTANT : BOX_CONSTANT;
    if (windows) {
        set_facade_light(dev);
    }
    IDirect3DDevice9_SetVertexShader(dev, windows ? g_facades.vertex[F_BOX_VS] : g_res.shader);
    IDirect3DDevice9_SetPixelShader(dev, windows ? g_facades.pixel[0] : var<IDirect3DPixelShader9 *>(0x009706C4));
    IDirect3DDevice9_SetStreamSource(dev, 0, g_res.corners, 0, sizeof(corner));
    IDirect3DDevice9_SetIndices(dev, g_res.indices);
    var<const void *>(0x00972964) = g_res.corners;
    var<const void *>(0x00972968) = g_res.indices;
    IDirect3DDevice9_SetVertexShaderConstantF(dev, FIRST_CONSTANT, constants[0], BOX_CONSTANT - FIRST_CONSTANT);

    const auto total = static_cast<UINT>(b->boxes.size());
    for (UINT i = 0; i < total; i += BOXES_PER_DRAW) {
        const UINT n = std::min(total - i, BOXES_PER_DRAW);
        IDirect3DDevice9_SetVertexShaderConstantF(dev, box_constant, b->boxes[i].place, n * 3);
        IDirect3DDevice9_DrawIndexedPrimitive(dev, D3DPT_TRIANGLELIST, 0, 0, n * CORNERS, 0, n * TRIANGLES);
    }

    const auto dotted = static_cast<UINT>(b->dotted.size());
    if (dotted > 0 || !b->parts.empty()) {
        D3DVIEWPORT9 view{};
        IDirect3DDevice9_GetViewport(dev, &view);
        // About 7 pixels at 1440 lines, turned by 45 degrees
        const float size = std::max(static_cast<float>(view.Height) / 200.0f, 3.0f);
        const float x = static_cast<float>(view.Width) * 0.5f / size * 0.7071f;
        const float y = static_cast<float>(view.Height) * 0.5f / size * 0.7071f;
        const float dots[4] = {x, -y, x, y};
        static_assert(FACADE_DOTS_CONSTANT == DOTS_CONSTANT && FACADE_CONSTANT == DOTS_BOX_CONSTANT);
        IDirect3DDevice9_SetVertexShader(dev, windows ? g_facades.vertex[F_BOX_DOTS_VS] : g_res.dots_shader);
        IDirect3DDevice9_SetPixelShader(dev, windows ? g_facades.pixel[F_BOX_DOTS_PS - F_BOX_PS] : g_res.dots_pixels);
        IDirect3DDevice9_SetVertexShaderConstantF(dev, DOTS_CONSTANT, dots, 1);
        for (UINT i = 0; i < dotted; i += DOTS_PER_DRAW) {
            const UINT n = std::min(dotted - i, DOTS_PER_DRAW);
            IDirect3DDevice9_SetVertexShaderConstantF(dev, DOTS_BOX_CONSTANT, b->dotted[i].what.place, n * 4);
            IDirect3DDevice9_DrawIndexedPrimitive(dev, D3DPT_TRIANGLELIST, 0, 0, n * CORNERS, 0, n * TRIANGLES);
        }
        if (windows) {
            draw_parts(dev, *b, dots);
        }
    }
    if (windows || dotted > 0) {
        IDirect3DDevice9_SetPixelShader(dev, var<IDirect3DPixelShader9 *>(0x009706C4));
    }

    // The picture style recognizes the world by the number of its parts.
    modern_look_more_parts(static_cast<int>(total + dotted));
}

// The batch of the current scene, a new one if necessary
batch &batch_of(const uint8_t *scene)
{
    const uint32_t frame = var<uint32_t>(0x00972904);
    if (g_current != nullptr && g_current->open && g_current->scene == scene && g_current->frame == frame) {
        return *g_current;
    }

    g_current = nullptr;
    for (auto &b : g_batches) {
        // Collected but never drawn: the game dropped the scene.
        if (!b->open || b->frame != frame) {
            g_current = b.get();
            break;
        }
    }
    if (g_current == nullptr) {
        g_current = g_batches.emplace_back(std::make_unique<batch>()).get();
    }

    auto &b = *g_current;
    b.scene = scene;
    b.frame = frame;
    b.open = true;
    std::memcpy(b.eye, scene + 0x28C, sizeof(b.eye));
    b.boxes.clear();
    b.dotted.clear();
    b.parts.clear();
    const float order[2] = {0, 0};
    using add_node_t = void(__cdecl *)(void(__cdecl *)(batch *), batch *, const float *);
    reinterpret_cast<add_node_t>(0x0076C3A0)(draw_batch, &b, order);
    return b;
}

// Same six planes as 0x00755520, only never stricter
bool in_view(const uint8_t *scene, const float *place, float radius)
{
    const auto *plane = reinterpret_cast<const float *>(scene + 0x2AC);
    for (int i = 0; i < 6; ++i, plane += 4) {
        if (place[0] * plane[0] + place[1] * plane[1] + place[2] * plane[2] - plane[3] + radius < 0) {
            return false;
        }
    }
    return true;
}

// Share of the area -> squared radius: circles up to a radius of half the distance, then the gaps between them
float dot_limit(float opacity)
{
    return opacity < 0.785f ? opacity / 3.1416f : 0.25f + (opacity - 0.785f) / 0.215f * 0.25f;
}

// A number 0-255 for the facade: parts of one building that stand on top of each other mostly get the same.
float building_number(const float *place, const float *tint)
{
    const auto x = static_cast<int32_t>(std::floor(place[0] / 24));
    const auto z = static_cast<int32_t>(std::floor(place[2] / 24));
    uint32_t hash = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(z) * 19349663u;
    if (tint != nullptr) {
        hash ^= static_cast<uint32_t>(tint[0] * 512 + tint[1] * 8192) * 83492791u;
    }
    return static_cast<float>((hash * 2654435761u) >> 24);
}

// In place of nglListAddMesh for one box. params: scale at 0x10, colors: see 0x00413850
void __cdecl add_box(nglMesh *mesh, const float (*m)[4], nglMeshParams *params, uint8_t *colors)
{
    const auto original = reinterpret_cast<add_mesh_t>(ADD_MESH);
    const auto *scene = var<const uint8_t *>(0x00971F00);
    if (scene == nullptr || !prepare(mesh) || params->Flags != 2 || !same(m[0][1], 0) ||
        !same(m[1][0], 0) || !same(m[1][1], 1) || !same(m[1][2], 0) || !same(m[2][1], 0)) {
        original(mesh, m, params, colors);
        return;
    }

    const int index = var<int>(0x00971E94);
    // colors is the address of the pointer to the set (0x00535713), as 0x004138B4 reads it
    const auto *set = *reinterpret_cast<const uint8_t *const *>(colors);
    const auto *tint = ((*reinterpret_cast<const uint32_t *>(set) >> index) & 1) != 0
                           ? *reinterpret_cast<const float *const *>(set + 8 + index * 4)
                           : nullptr;
    if (tint == nullptr) {
        original(mesh, m, params, colors);
        return;
    }

    ++g_count;
    const auto *view = reinterpret_cast<const float *>(scene + 0x28C);
    const float *place = m[3];
    const float relative[3] = {place[0] - view[0], place[1] - view[1], place[2] - view[2]};
    const float distance_sq = relative[0] * relative[0] + relative[2] * relative[2];
    float opacity = 1.0f;
    if (popin::g_boxes) {
        opacity = popin::box_opacity(place, distance_sq);
        if (g_res.dots_pixels == nullptr) {
            opacity = opacity < 0.5f ? 0.0f : 1.0f;
        }
    } else if (distance_sq < 27889.0f && view[1] < 300.0f) {
        opacity = 0.0f;
    }
    if (opacity <= 0.0f && !popin::logging()) {
        return;
    }

    const float *scale = &params->Scale[0];
    const float radius =
        mesh->SphereRadius * std::max({std::fabs(scale[0]), std::fabs(scale[1]), std::fabs(scale[2])}) * 1.001f + 0.01f;
    if (!in_view(scene, place, radius)) {
        return;
    }

    if (popin::logging()) {
        popin::count_box(place, distance_sq, opacity);
        if (opacity <= 0.0f) {
            return;
        }
    }

    const box what{{relative[0], relative[1], relative[2]},
                                     // red and the number of the building in one, city_facades.h takes them apart
                                     g_facades.ready ? std::clamp(tint[0], 0.0f, 3.99f) + 4 * building_number(place, tint) : tint[0],
                                     {m[0][0] * scale[0], m[0][2] * scale[0], m[2][0] * scale[2], m[2][2] * scale[2]},
                                     scale[1],
                                     tint[1],
                                     tint[2],
                                     place[1]};
    if (opacity >= 1.0f) {
        batch_of(scene).boxes.push_back(what);
        return;
    }
    batch_of(scene).dotted.push_back({what, dot_limit(opacity), {}});
}

// Can a stand-in be drawn with our shader, and does it get windows? Kept per mesh: they are loaded once.
struct part_kind {
    bool ours;
    float number;
};

part_kind kind_of(const nglMesh &mesh)
{
    static std::unordered_map<const nglMesh *, part_kind> s_known;
    if (const auto found = s_known.find(&mesh); found != s_known.end()) {
        return found->second;
    }

    part_kind kind{mesh.NSections > 0 && mesh.NLODs == 0, 0};
    std::string names = mesh.Name != nullptr ? reinterpret_cast<const char *>(mesh.Name) + 4 : "";
    bool glass = false;
    for (uint32_t i = 0; i < mesh.NSections && kind.ours; ++i) {
        const auto *section = reinterpret_cast<const uint8_t *>(mesh.Sections[i].Section);
        const auto word = [section](int offset) { return *reinterpret_cast<const uint32_t *>(section + offset); };
        const auto *material = reinterpret_cast<const uint8_t *>(word(0x04));
        // the same shader as the walls of the boxes (offset 4 of a material)
        kind.ours = material != nullptr && std::memcmp(material + 4, g_res.walls + 4, 4) == 0 && word(0x28) == D3DPT_TRIANGLESTRIP &&
                    word(0x44) != 0 && word(0x34) != 0 && word(0x48) == 12 && word(0x4C) % 12 == 0 && word(0x2C) >= 3;
        if (const auto *name = material != nullptr ? *reinterpret_cast<const char *const *>(material) : nullptr; name != nullptr) {
            names += std::string(" ") + (name + 4);
        }
    }
    for (auto &c : names) {
        c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    const auto has = [&names](std::initializer_list<const char *> words) {
        return std::any_of(words.begin(), words.end(), [&names](const char *word) { return names.find(word) != std::string::npos; });
    };
    glass = has({"baxter", "glasswall", "window"});
    // Statue, bridges, tunnels, docks, tanks and the like
    const bool plain = names.rfind("sf_", 0) == 0 || has({"bridge", "tunnel", "tank", "dock", "highway", "coast", "archway", "grass",
                                                         "penthouse", "warehouse", "shingle", "roofs", "strangehouse", "_jew", "le_lod"});
    kind.number = building_number(&mesh.SphereCenter[0], nullptr);
    if (glass) {
        kind.number = 3;  // glass front, see kind in city_facades.h
    }
    if (plain) {
        kind.number = -1 - kind.number;
    }
    s_known.emplace(&mesh, kind);
    return kind;
}

// In place of 0x00540250: the stand-ins of large buildings. list: meshes at 0x10, their number at 0x14
void __fastcall add_parts(const uint8_t *list)
{
    const auto *scene = var<const uint8_t *>(0x00971F00);
    auto *const *meshes = *reinterpret_cast<nglMesh *const *const *>(list + 0x10);
    const int count = *reinterpret_cast<const uint16_t *>(list + 0x14);
    if (scene == nullptr || !popin::g_boxes) {
        reinterpret_cast<void(__fastcall *)(const void *)>(0x00540250)(list);
        return;
    }

    const bool ours = g_res.ready && g_facades.ready && prepare(g_res.mesh);
    const auto *eye = reinterpret_cast<const float *>(scene + 0x28C);
    for (int i = 0; i < count; ++i) {
        auto *mesh = meshes[i];
        const float *center = &mesh->SphereCenter[0];
        const float x = center[0] - eye[0];
        const float z = center[2] - eye[2];
        const float opacity = popin::part_opacity(center, std::sqrt(x * x + z * z));
        if (opacity <= 0 || !in_view(scene, center, mesh->SphereRadius * 1.001f + 0.01f)) {
            continue;
        }
        if (const auto kind = ours ? kind_of(*mesh) : part_kind{}; kind.ours) {
            batch_of(scene).parts.push_back({mesh, kind.number, opacity >= 1 ? 1.0f : dot_limit(opacity)});
        } else if (opacity >= 0.5f) {
            static constexpr float IDENTITY[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
            reinterpret_cast<add_mesh_t>(ADD_MESH)(mesh, IDENTITY, nullptr, nullptr);
        }
    }
}

}  // namespace

int city_boxes_count()
{
    const int count = g_count;
    g_count = 0;
    return count;
}

void city_boxes_patch()
{
    if (modern_ini::get_int("Render", "BatchCityBoxes", 1) == 0) {
        return;
    }

    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(CALL + 1), 4);
    if (*reinterpret_cast<const uint8_t *>(CALL) == 0xE8 && CALL + 5 + static_cast<uint32_t>(distance) == ADD_MESH) {
        REDIRECT(CALL, add_box);

        constexpr uint32_t PARTS_CALL = 0x0054059A;
        std::memcpy(&distance, reinterpret_cast<const void *>(PARTS_CALL + 1), 4);
        if (*reinterpret_cast<const uint8_t *>(PARTS_CALL) == 0xE8 && PARTS_CALL + 5 + static_cast<uint32_t>(distance) == 0x00540250) {
            REDIRECT(PARTS_CALL, add_parts);
        } else {
            write_log("stand-ins of large buildings: unexpected code, original used");
        }

        g_facades.wanted = modern_ini::get_int("Render", "FarFacades", 1) != 0;
        g_facades.strength = std::clamp(modern_ini::get_float("Render", "FarFacadeStrength", 1), 0.0f, 1.5f);
        if (g_facades.wanted) {
            g_facades.thread = CreateThread(nullptr, 0, compile_facades, nullptr, 0, nullptr);
        }
    }
}
