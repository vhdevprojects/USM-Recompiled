// Liberty Island and the ships on the way to it
//
// The game has the statue only as scenery for the distance: one mesh of 700 triangles without collision. Here it is
// replaced by an own model (made by work/liberty/tools/scene.js), which is handed to the renderer of the game like any
// other mesh, so that light, shadows and picture style treat it like the buildings. The collision are boxes of the kind
// the city has. They are not put into the tree of the city, but added to the results of its two queries; all others
// (walking, crawling, web lines, camera) are built on these.

#include "liberty.h"

#include "modapi/mod_loader.h"

#include "arena.h"
#include "controller_ini.h"
#include "daytime.h"
#include "func_wrapper.h"
#include "hud.h"
#include "language.h"
#include "look_scene.h"
#include "ngl_mesh.h"
#include "settings_reload.h"
#include "utility.h"
#include "variable.h"
#include "../modapi/mod_events.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>
#include <vector>

namespace {

constexpr const char *SECTION = "Liberty";

// ---------------------------------------------------------------------------------------------
// Data

struct vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

struct section_t {
    int material;
    uint32_t vertices;  // index into DATA, four words each
    uint32_t vertex_count;
    uint32_t indices;  // two in each word
    uint32_t index_count;
};

struct object_t {
    const char *name;
    vec3 origin;
    float scale;
    vec3 center;
    float radius;
    int first;
    int count;
};

struct box_t {
    int object;
    vec3 center;
    vec3 axes[3];  // with the half lengths
    uint16_t flags;
    uint32_t terrain;
    bool fine;  // one of the many flat boxes on the surface of the figure
};

struct exit_t {
    vec3 at;
    float x;  // direction to the land
    float z;
};

struct test_point_t {
    const char *name;
    vec3 at;
};

#include "liberty_data.inc"
#include "liberty_picture.inc"

constexpr int OBJECT_COUNT = static_cast<int>(std::size(OBJECTS));
constexpr int SECTION_COUNT = static_cast<int>(std::size(SECTIONS));
constexpr int MATERIAL_COUNT = static_cast<int>(std::size(MATERIAL_NAMES));
constexpr int BOX_COUNT = static_cast<int>(std::size(BOXES));
constexpr int TEST_COUNT = static_cast<int>(std::size(TEST_POINTS));
constexpr int FIRST_SHIP = 2;  // objects: island, statue, ships

struct settings {
    bool log = false;
    bool ships = true;
    bool landmark = true;
    bool lights = true;
    bool smooth = true;
    bool swing = true;
    float distance = 1800;
    int test_key = 0;
};

settings g_cfg;

// ---------------------------------------------------------------------------------------------
// Helpers

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Liberty] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double precise(float f)
{
    return static_cast<double>(f);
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

template <typename T>
uint32_t address_of(T *pointer)
{
    return reinterpret_cast<uint32_t>(pointer);
}

int parse_key(const std::string &text)
{
    if (text.empty()) {
        return 0;
    }
    if ((text[0] == 'F' || text[0] == 'f') && text.size() > 1) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    if (text.size() == 1 && std::isalpha(static_cast<unsigned char>(text[0])) != 0) {
        return std::toupper(static_cast<unsigned char>(text[0]));
    }
    const int number = std::atoi(text.c_str());
    return number > 0 && number < 256 ? number : 0;
}

uint32_t world()
{
    return var<uint32_t>(0x0095C770);
}

uint32_t terrain()
{
    return world() != 0 ? mem<uint32_t>(world() + 0x1AC) : 0;
}

uint32_t hero()
{
    return world() != 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

uint32_t matrix_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    return mem<uint32_t>(entity + 0x14);
}

bool hero_exists()
{
    return hero() != 0 && mem<uint32_t>(hero() + 0x14) != 0 && terrain() != 0;
}

vec3 hero_position()
{
    return mem<vec3>(matrix_of(hero()) + 0x30);
}

uint32_t region_at(vec3 position)
{
    return tcall<uint32_t>(0x0052DFF0, terrain(), &position, 0u);
}

bool is_ship(int object)
{
    return object >= FIRST_SHIP;
}

// ---------------------------------------------------------------------------------------------
// Textures: drawn once by the program, 256 x 256 with all smaller sizes. They repeat, so all patterns do, too.

constexpr int SIZE = 512;

struct color {
    float r = 0;
    float g = 0;
    float b = 0;
};

uint32_t hash(uint32_t x, uint32_t y, uint32_t seed)
{
    uint32_t h = x * 374761393u + y * 668265263u + seed * 2147483647u + 144665u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

float random01(int x, int y, uint32_t seed)
{
    return static_cast<float>(hash(static_cast<uint32_t>(x), static_cast<uint32_t>(y), seed) & 0xFFFF) / 65535.0f;
}

// Smooth noise with nx by ny cells over the texture
float noise(float u, float v, int nx, int ny, uint32_t seed)
{
    const float x = u * static_cast<float>(nx);
    const float y = v * static_cast<float>(ny);
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    float fx = x - static_cast<float>(x0);
    float fy = y - static_cast<float>(y0);
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    const auto at = [&](int i, int j) { return random01((x0 + i) % nx, (y0 + j) % ny, seed); };
    const float top = at(0, 0) + (at(1, 0) - at(0, 0)) * fx;
    const float bottom = at(0, 1) + (at(1, 1) - at(0, 1)) * fx;
    return top + (bottom - top) * fy;
}

// Distance to the joints of a wall of blocks in parts of the texture, id = block
float joints(float u, float v, int columns, int rows, int &id)
{
    const float y = v * static_cast<float>(rows);
    const int row = static_cast<int>(std::floor(y));
    float x = u * static_cast<float>(columns) + ((row & 1) != 0 ? 0.5f : 0.0f);
    const int column = static_cast<int>(std::floor(x)) % columns;
    x -= std::floor(x);
    const float fy = y - static_cast<float>(row);
    id = row * 64 + column;
    return std::min(std::min(x, 1 - x) / static_cast<float>(columns), std::min(fy, 1 - fy) / static_cast<float>(rows));
}

color scaled(color c, float f)
{
    return {c.r * f, c.g * f, c.b * f};
}

color mixed(color a, color b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

// Flat colours with a few clear marks, like the textures of the city; the ink lines come from the picture style.
color paint(const std::string &name, float u, float v)
{
    constexpr float JOINT = 1.3f / 256;
    const auto is = [&name](const char *other) { return name == other; };
    int id = 0;

    if (is("patina")) {
        const float streaks = noise(u, v, 44, 3, 1) * 0.6f + noise(u, v, 90, 5, 2) * 0.4f;
        const float clouds = noise(u, v, 5, 4, 3);
        color c = mixed({104, 158, 138}, {150, 198, 178}, clouds * 0.55f + streaks * 0.45f);
        if (streaks > 0.68f) {
            c = mixed(c, {184, 218, 200}, (streaks - 0.68f) * 3.0f);  // pale runs
        }
        if (streaks < 0.3f) {
            c = mixed(c, {74, 112, 98}, (0.3f - streaks) * 2.4f);  // dark runs
        }
        const float d = joints(u, v, 4, 5, id);
        c = scaled(c, 0.965f + 0.07f * random01(id, 0, 4));
        return d < JOINT ? scaled(c, 0.86f) : c;
    }
    if (is("gold")) {
        return mixed({255, 178, 46}, {255, 206, 84}, noise(u, v, 8, 3, 5));
    }
    if (is("granite") || is("fort")) {
        const bool fort = is("fort");
        const float d = joints(u, v, fort ? 5 : 4, fort ? 10 : 8, id);
        const float rough = noise(u, v, 60, 60, 7) * 0.5f + noise(u, v, 14, 10, 8) * 0.5f;
        color c = fort ? mixed({120, 111, 100}, {158, 148, 134}, rough) : mixed({164, 152, 134}, {198, 187, 168}, rough);
        c = scaled(c, 0.9f + 0.17f * random01(id, 1, 9));
        if (noise(u, v, 30, 2, 10) > 0.8f) {
            c = scaled(c, 0.93f);
        }
        // Chisel marks and a bright edge around every block, like drawn with a pen
        if (noise(u, v, 150, 44, 23) > 0.86f) {
            c = scaled(c, 0.87f);
        }
        const float joint = JOINT * (fort ? 1.2f : 0.8f);
        return d < joint ? scaled(c, 0.55f) : d < joint * 2.4f ? scaled(c, 1.12f) : c;
    }
    if (is("trim")) {
        const float d = joints(u, v, 3, 3, id);
        const color c = mixed({192, 183, 165}, {218, 210, 194}, noise(u, v, 20, 16, 11) * 0.6f + noise(u, v, 70, 70, 12) * 0.4f);
        return d < JOINT * 0.7f ? scaled(c, 0.72f) : d < JOINT * 1.7f ? scaled(c, 1.08f) : c;
    }
    if (is("bronze")) {
        const float runs = noise(u, v, 60, 4, 24) * 0.6f + noise(u, v, 130, 120, 25) * 0.4f;
        const color c = mixed({116, 78, 42}, {164, 116, 62}, runs);
        return runs > 0.7f ? mixed(c, {104, 142, 118}, (runs - 0.7f) * 2.6f) : c;  // a little verdigris
    }
    if (is("wood")) {
        const float grain = noise(u, v, 6, 150, 26) * 0.55f + noise(u, v, 14, 70, 27) * 0.45f;
        const color c = mixed({132, 78, 42}, {196, 132, 76}, grain);
        return grain < 0.3f ? scaled(c, 0.8f) : c;
    }
    if (is("leaves")) {
        const float n = noise(u, v, 26, 26, 13) * 0.6f + noise(u, v, 60, 60, 14) * 0.4f;
        return n > 0.6f ? color{112, 158, 66} : n > 0.42f ? color{76, 124, 48} : color{46, 84, 38};
    }
    if (is("bark")) {
        return mixed({78, 58, 42}, {124, 96, 70}, noise(u, v, 50, 6, 15));
    }
    if (is("deck")) {
        const float x = u * 24;
        const float f = x - std::floor(x);
        const color c = scaled(mixed({88, 79, 70}, {110, 99, 88}, noise(u, v, 48, 5, 16)), 0.93f + 0.12f * random01(static_cast<int>(x), 0, 17));
        return f < 0.09f ? scaled(c, 0.68f) : c;
    }
    if (is("glass")) {
        const float f = u * 2 + v - std::floor(u * 2 + v);
        const color c = mixed({44, 66, 84}, {74, 104, 124}, 1 - v);
        return f > 0.62f && f < 0.8f ? color{128, 164, 182} : c;
    }
    if (is("lantern")) {
        return {255, 232, 168};
    }
    if (is("window")) {  // lit, by day these have the texture "dark"
        return mixed({255, 196, 96}, {255, 226, 150}, noise(u, v, 6, 6, 22));
    }
    if (is("dark")) {
        return mixed({44, 47, 54}, {54, 57, 64}, noise(u, v, 90, 90, 18));
    }

    color base{170, 170, 170};
    if (is("white")) {
        base = {226, 226, 218};
    } else if (is("orange")) {
        base = {232, 122, 40};
    } else if (is("navy")) {
        base = {38, 54, 98};
    } else if (is("red")) {
        base = {182, 48, 42};
    } else if (is("green")) {
        base = {50, 112, 82};
    } else if (is("yellow")) {
        base = {240, 192, 64};
    } else if (is("steel")) {
        base = {132, 142, 150};
    } else if (is("blue")) {
        base = {56, 98, 158};
    } else if (is("rust")) {
        base = {146, 74, 50};
    }
    // Painted steel: plates, runs of rust below some of the seams
    const float d = joints(u, v, 3, 3, id);
    color c = scaled(base, 0.95f + 0.05f * random01(id, 2, 19) + 0.05f * noise(u, v, 30, 4, 20));
    const float run = noise(u, v, 70, 2, 21);
    if (run > 0.86f) {
        c = mixed(c, {134, 84, 56}, (run - 0.86f) * 3.2f);
    }
    return d < JOINT * 0.8f ? scaled(c, 0.88f) : c;
}

// All sizes of a picture, the largest first. Touches nothing of the game, so it can run in any thread.
using levels_t = std::vector<std::vector<uint32_t>>;

levels_t paint_levels(const char *name)
{
    std::vector<color> pixels(SIZE * SIZE);
    const std::string text = name;
    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            pixels[static_cast<size_t>(y * SIZE + x)] =
                paint(text, (static_cast<float>(x) + 0.5f) / SIZE, (static_cast<float>(y) + 0.5f) / SIZE);
        }
    }

    levels_t levels;
    for (int size = SIZE; size > 0; size /= 2) {
        std::vector<uint32_t> level(pixels.size());
        for (size_t i = 0; i < pixels.size(); ++i) {
            const auto &c = pixels[i];
            const auto byte = [](float f) { return static_cast<uint32_t>(std::clamp(f, 0.0f, 255.0f)); };
            level[i] = 0xFF000000u | byte(c.r) << 16 | byte(c.g) << 8 | byte(c.b);
        }
        levels.push_back(std::move(level));

        const int half = size / 2;
        std::vector<color> smaller(static_cast<size_t>(half * half));
        for (int y = 0; y < half; ++y) {
            for (int x = 0; x < half; ++x) {
                color sum;
                for (int k = 0; k < 4; ++k) {
                    const auto &c = pixels[static_cast<size_t>((y * 2 + k / 2) * size + x * 2 + k % 2)];
                    sum = {sum.r + c.r / 4, sum.g + c.g / 4, sum.b + c.b / 4};
                }
                smaller[static_cast<size_t>(y * half + x)] = sum;
            }
        }
        pixels.swap(smaller);
    }
    return levels;
}

// Painting takes more than half a second. It is done while the game starts, not in the first picture of the city.
const char *game_material(int index);

levels_t g_painted[MATERIAL_COUNT];
HANDLE g_painter = nullptr;

DWORD WINAPI paint_thread(void *)
{
    for (int i = 0; i < MATERIAL_COUNT; ++i) {
        if (game_material(i) == nullptr) {
            g_painted[i] = paint_levels(MATERIAL_NAMES[i]);
        }
    }
    return 0;
}

IDirect3DTexture9 *create_texture(IDirect3DDevice9 *dev, int material)
{
    auto &levels = g_painted[material];
    if (levels.empty()) {
        levels = paint_levels(MATERIAL_NAMES[material]);
    }

    IDirect3DTexture9 *texture = nullptr;
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, SIZE, SIZE, static_cast<UINT>(levels.size()), 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                              &texture, nullptr))) {
        return nullptr;
    }
    for (size_t level = 0; level < levels.size(); ++level) {
        const auto size = static_cast<size_t>(SIZE >> level);
        D3DLOCKED_RECT rect{};
        if (FAILED(IDirect3DTexture9_LockRect(texture, static_cast<UINT>(level), &rect, nullptr, 0))) {
            IDirect3DTexture9_Release(texture);
            return nullptr;
        }
        for (size_t y = 0; y < size; ++y) {
            std::memcpy(static_cast<uint8_t *>(rect.pBits) + y * static_cast<size_t>(rect.Pitch), levels[level].data() + y * size, size * 4);
        }
        IDirect3DTexture9_UnlockRect(texture, static_cast<UINT>(level));
    }
    levels_t{}.swap(levels);
    return texture;
}

// ---------------------------------------------------------------------------------------------
// Meshes

constexpr uint32_t SECTION_SIZE = 0x60;
constexpr uint32_t MATERIAL_SIZE = 0x90;
constexpr uint32_t TEXTURE_SIZE = 0x80;
constexpr uint32_t STRIDE = 24;
constexpr uint32_t SHADER = 0x008715F4;  // table of the plain city shader: vertex grey * light of the hour * texture

struct vertex {
    float x, y, z;
    float u, v;
    uint32_t shade;
};
static_assert(sizeof(vertex) == STRIDE);

struct link_t {
    int index;
    uint8_t *section;
};

struct model_t {
    alignas(16) uint8_t sections[SECTION_COUNT][SECTION_SIZE];
    alignas(16) uint8_t materials[MATERIAL_COUNT][MATERIAL_SIZE];
    alignas(16) uint8_t textures[MATERIAL_COUNT][TEXTURE_SIZE];
    alignas(16) nglMesh meshes[OBJECT_COUNT];
    link_t links[SECTION_COUNT];
    IDirect3DTexture9 *pictures[MATERIAL_COUNT];
    bool tried;
    bool ready;
};

model_t g_model{};

IDirect3DDevice9 *device()
{
    return var<IDirect3DDevice9 *>(0x00971F94);
}

const char *game_material(int index)
{
    const char *name = MATERIAL_NAMES[index];
    return std::strncmp(name, "game:", 5) == 0 ? name + 5 : nullptr;
}

// Mesh of the game: section with this material, 0 = none
uint32_t find_section(uint32_t mesh, uint32_t count, const char *name)
{
    for (uint32_t i = 0; i < count; ++i) {
        const auto section = mem<uint32_t>(mem<uint32_t>(mesh + 0x0C) + i * 8 + 4);
        const auto text = mem<uint32_t>(section);  // hash, then 28 characters
        if (text != 0 && std::strncmp(&mem<char>(text + 4), name, 28) == 0) {
            return section;
        }
    }
    return 0;
}

// The section of the statue, if everything about it is as known
uint32_t template_section(uint32_t mesh, uint32_t count)
{
    const auto section = find_section(mesh, count, "city_liberty");
    if (section == 0 || mem<uint32_t>(section + 0x48) != STRIDE || mem<uint32_t>(section + 0x54) == 0) {
        return 0;
    }
    const auto material = mem<uint32_t>(section + 4);
    if (material == 0 || mem<uint32_t>(material + 0x64) == 0 || mem<uint32_t>(material + 4) == 0 ||
        mem<uint32_t>(mem<uint32_t>(material + 4)) != SHADER) {
        return 0;
    }
    return section;
}

bool create_section(IDirect3DDevice9 *dev, const object_t &object, int index)
{
    const auto &source = SECTIONS[index];
    IDirect3DVertexBuffer9 *vertices = nullptr;
    IDirect3DVertexBuffer9 *normals = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    const auto vertex_bytes = static_cast<UINT>(source.vertex_count * STRIDE);
    const auto index_bytes = static_cast<UINT>(source.index_count * 2);
    void *data = nullptr;
    // Readable buffers, so that the shadows can take them for things that never move
    if (FAILED(IDirect3DDevice9_CreateVertexBuffer(dev, vertex_bytes, 0, 0, D3DPOOL_MANAGED, &vertices, nullptr)) ||
        FAILED(IDirect3DDevice9_CreateIndexBuffer(dev, index_bytes, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &indices, nullptr)) ||
        FAILED(IDirect3DVertexBuffer9_Lock(vertices, 0, 0, &data, 0))) {
        return false;
    }
    auto *out = static_cast<vertex *>(data);
    for (uint32_t i = 0; i < source.vertex_count; ++i) {
        const auto *words = DATA + source.vertices + i * 4;
        const auto low = [](uint32_t w) { return static_cast<float>(static_cast<int16_t>(w & 0xFFFF)); };
        const auto high = [](uint32_t w) { return static_cast<float>(static_cast<int16_t>(w >> 16)); };
        const uint32_t shade = words[2] >> 16 & 0xFF;
        out[i] = {low(words[0]) * object.scale, high(words[0]) * object.scale, low(words[1]) * object.scale,
                  high(words[1]) / 256, low(words[2]) / 256, 0xFF000000u | shade * 0x010101u};
    }
    IDirect3DVertexBuffer9_Unlock(vertices);
    if (FAILED(IDirect3DIndexBuffer9_Lock(indices, 0, 0, &data, 0))) {
        return false;
    }
    std::memcpy(data, DATA + source.indices, index_bytes);
    IDirect3DIndexBuffer9_Unlock(indices);

    // The shader of the city has no normals. The picture style gets them in a buffer of their own, see look_scene.h
    if (g_cfg.smooth && SUCCEEDED(IDirect3DDevice9_CreateVertexBuffer(dev, source.vertex_count * sizeof(vec3), D3DUSAGE_WRITEONLY, 0,
                                                                      D3DPOOL_MANAGED, &normals, nullptr))) {
        if (SUCCEEDED(IDirect3DVertexBuffer9_Lock(normals, 0, 0, &data, 0))) {
            auto *normal = static_cast<vec3 *>(data);
            for (uint32_t i = 0; i < source.vertex_count; ++i) {
                const auto word = DATA[source.vertices + i * 4 + 3];
                const auto part = [word](int shift) { return static_cast<float>(static_cast<int32_t>(word << (22 - shift)) >> 22) / 511; };
                normal[i] = {part(0), part(10), part(20)};
            }
            IDirect3DVertexBuffer9_Unlock(normals);
            const bool flame = std::strcmp(object.name, "statue") == 0 && std::strcmp(MATERIAL_NAMES[source.material], "gold") == 0;
            look_scene::add_smooth_mesh(vertices, normals, flame);
        }
        IDirect3DVertexBuffer9_Release(normals);
    }

    const auto section = address_of(g_model.sections[index]);
    mem<uint32_t>(section + 0x04) = address_of(g_model.materials[source.material]);
    const float sphere[5] = {object.center.x, object.center.y, object.center.z, 1, object.radius};
    std::memcpy(&mem<float>(section + 0x10), sphere, sizeof(sphere));
    mem<uint32_t>(section + 0x28) = D3DPT_TRIANGLELIST;
    mem<uint32_t>(section + 0x2C) = source.index_count;
    mem<uint32_t>(section + 0x30) = address_of(DATA + source.indices);
    mem<uint32_t>(section + 0x34) = address_of(indices);
    mem<uint32_t>(section + 0x38) = source.vertex_count;
    mem<uint32_t>(section + 0x3C) = 0;
    mem<uint32_t>(section + 0x40) = vertex_bytes;
    mem<uint32_t>(section + 0x44) = address_of(vertices);
    mem<uint32_t>(section + 0x48) = STRIDE;
    mem<uint32_t>(section + 0x4C) = 0;
    mem<uint32_t>(section + 0x58) = 0;
    return true;
}

bool create_model(uint32_t mesh, uint32_t count)
{
    auto *dev = device();
    const auto known = template_section(mesh, count);
    if (dev == nullptr || known == 0) {
        log_line("the statue of the game is not as expected, own model is off");
        return false;
    }
    const auto start = GetTickCount();
    if (g_painter != nullptr) {
        WaitForSingleObject(g_painter, INFINITE);  // normally finished long ago
        CloseHandle(g_painter);
        g_painter = nullptr;
    }
    const auto material = mem<uint32_t>(known + 4);
    for (int i = 0; i < MATERIAL_COUNT; ++i) {
        if (const char *name = game_material(i); name != nullptr) {
            if (find_section(mesh, count, name) == 0) {
                log_line("material '%s' of the game is missing", name);
                return false;
            }
            continue;
        }
        g_model.pictures[i] = create_texture(dev, i);
        if (g_model.pictures[i] == nullptr) {
            log_line("texture '%s' could not be created", MATERIAL_NAMES[i]);
            return false;
        }
        std::memcpy(g_model.textures[i], &mem<uint8_t>(mem<uint32_t>(material + 0x64)), TEXTURE_SIZE);
        std::memcpy(g_model.textures[i] + 0x3C, &g_model.pictures[i], 4);
    }

    for (int i = 0; i < OBJECT_COUNT; ++i) {
        const auto &object = OBJECTS[i];
        for (int k = object.first; k < object.first + object.count; ++k) {
            std::memcpy(g_model.sections[k], &mem<uint8_t>(known), SECTION_SIZE);
            if (!create_section(dev, object, k)) {
                log_line("buffers of '%s' could not be created", object.name);
                return false;
            }
            g_model.links[k] = {0, g_model.sections[k]};
        }

        const auto own = address_of(&g_model.meshes[i]);
        std::memcpy(&mem<uint8_t>(own), &mem<uint8_t>(mesh), sizeof(nglMesh));
        mem<uint32_t>(own + 0x08) = static_cast<uint32_t>(object.count);
        mem<uint32_t>(own + 0x0C) = address_of(g_model.links + object.first);
        mem<uint32_t>(own + 0x10) = 0;
        mem<uint32_t>(own + 0x14) = 0;
        mem<uint32_t>(own + 0x18) = 0;
        mem<uint32_t>(own + 0x1C) = 0;
        const float sphere[5] = {object.center.x, object.center.y, object.center.z, 1, object.radius};
        std::memcpy(&mem<float>(own + 0x20), sphere, sizeof(sphere));
        mem<uint32_t>(own + 0x34) = 0;
        mem<uint32_t>(own + 0x38) = 0;
    }
    log_line("model created in %lu ms: %d meshes, %d sections, %d boxes", GetTickCount() - start, OBJECT_COUNT, SECTION_COUNT, BOX_COUNT);
    return true;
}

int material_index(const char *name)
{
    for (int i = 0; i < MATERIAL_COUNT; ++i) {
        if (std::strcmp(MATERIAL_NAMES[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

// A material has one colour for each look of the game: day, night, rain, sunset. Lamps and the flame stay bright, the
// statue and its pedestal stand in floodlight. Windows change their picture.
void light_material(int index, uint32_t own)
{
    static const int s_lit = material_index("window");
    static const int s_dark = material_index("dark");
    static const int s_glass = material_index("glass");
    const char *name = MATERIAL_NAMES[index];
    const auto is = [name](const char *other) { return std::strcmp(name, other) == 0; };
    const auto color = [own](int look) { return &mem<float>(own + 0x1C + static_cast<uint32_t>(look) * 16); };
    const auto raise = [&color](int look, float factor, float least) {
        for (int k = 0; k < 3; ++k) {
            color(look)[k] = std::clamp(color(look)[k] * factor, least, 1.0f);
        }
    };

    if (is("window") || is("glass")) {
        const auto &time = daytime::now();
        const bool lit = g_cfg.lights && std::max(time.night, time.weights[1]) > 0.45f && s_lit >= 0;
        const int picture = lit ? s_lit : is("window") ? s_dark : s_glass;
        if (picture >= 0) {
            mem<uint32_t>(own + 0x64) = address_of(g_model.textures[picture]);
        }
        if (lit) {
            raise(1, 1, 0.95f);
            raise(2, 1, 0.8f);
            raise(3, 1, 0.9f);
        }
    } else if (!g_cfg.lights) {
        return;
    } else if (is("lantern") || is("gold")) {
        raise(1, 1, 1);
        raise(2, 1, 0.9f);
        raise(3, 1, 1);
    } else if (is("patina")) {
        raise(1, 1.7f, 0);
    } else if (is("granite") || is("trim")) {
        raise(1, 1.3f, 0);
    }
}

// The materials follow those of the game: their pack may be loaded again to another place
bool update_materials(uint32_t mesh, uint32_t count)
{
    const auto known = template_section(mesh, count);
    if (known == 0) {
        return false;
    }
    for (int i = 0; i < MATERIAL_COUNT; ++i) {
        const char *name = game_material(i);
        const auto section = name != nullptr ? find_section(mesh, count, name) : known;
        if (section == 0 || mem<uint32_t>(section + 4) == 0) {
            return false;
        }
        const auto own = address_of(g_model.materials[i]);
        std::memcpy(&mem<uint8_t>(own), &mem<uint8_t>(mem<uint32_t>(section + 4)), MATERIAL_SIZE);
        if (name == nullptr) {
            mem<uint32_t>(own + 0x64) = address_of(g_model.textures[i]);
            light_material(i, own);
        }
    }
    const auto definition = mem<uint32_t>(known + 0x54);
    const auto text = mem<uint32_t>(known);
    for (auto &section : g_model.sections) {
        std::memcpy(section + 0x54, &definition, 4);
        std::memcpy(section, &text, 4);
    }
    return true;
}

struct original_t {
    uint32_t mesh = 0;
    uint32_t count = 0;  // number of its sections; 0 in the mesh itself while it is hidden
};

original_t g_original;

// The mesh is part of a pack that stays loaded, but it may be loaded anew
bool find_original()
{
    // The name is compared by its hash and its text
    alignas(8) static uint32_t s_name[8]{};
    if (s_name[0] == 0) {
        s_name[0] = 0x67453143;
        std::memcpy(s_name + 1, "city_liberty000", 16);
    }
    const auto mesh = var<uint32_t>(0x00972810) != 0 ? ccall<uint32_t>(0x0076EFF0, s_name, 0u) : 0u;
    if (mesh == 0) {
        g_original = {};
        return false;
    }
    if (const auto count = mem<uint32_t>(mesh + 8); count != 0 || mesh != g_original.mesh) {
        g_original = {mesh, count};
    }
    return g_original.count != 0 && g_original.count < 32;
}

void show_original(bool show)
{
    if (g_original.mesh != 0 && g_original.count != 0) {
        mem<uint32_t>(g_original.mesh + 8) = show ? g_original.count : 0;
    }
}

// ---------------------------------------------------------------------------------------------
// Collision

struct node_t {  // subdivision_node_large_obb
    uint8_t type;
    uint8_t terrain[3];
    vec3 center;
    uint32_t visited;
    uint16_t flags;
    uint16_t pad;
    vec3 axes[3];
    float half[3];
};
static_assert(sizeof(node_t) == 0x48);

struct bounds_t {
    vec3 low{1e9f, 1e9f, 1e9f};
    vec3 high{-1e9f, -1e9f, -1e9f};
};

node_t g_nodes[BOX_COUNT];
bounds_t g_bounds[BOX_COUNT];
bool g_fine[BOX_COUNT];
bounds_t g_all;
int g_node_count = 0;

float dot(vec3 a, vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

vec3 minus(vec3 a, vec3 b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

void build_nodes()
{
    for (const auto &box : BOXES) {
        if (is_ship(box.object) && !g_cfg.ships) {
            continue;
        }
        auto &node = g_nodes[g_node_count];
        g_fine[g_node_count] = box.fine;
        auto &bounds = g_bounds[g_node_count++];
        node = {};
        node.type = 7;
        node.terrain[0] = static_cast<uint8_t>(box.terrain);
        node.terrain[1] = static_cast<uint8_t>(box.terrain >> 8);
        node.terrain[2] = static_cast<uint8_t>(box.terrain >> 16);
        node.center = box.center;
        node.flags = box.flags;
        vec3 reach;
        for (int i = 0; i < 3; ++i) {
            const auto axis = box.axes[i];
            const float length = std::sqrt(dot(axis, axis));
            node.half[i] = length;
            node.axes[i] = {axis.x / length, axis.y / length, axis.z / length};
            reach = {reach.x + std::fabs(axis.x), reach.y + std::fabs(axis.y), reach.z + std::fabs(axis.z)};
        }
        bounds.low = minus(box.center, reach);
        bounds.high = {box.center.x + reach.x, box.center.y + reach.y, box.center.z + reach.z};
        g_all.low = {std::min(g_all.low.x, bounds.low.x), std::min(g_all.low.y, bounds.low.y), std::min(g_all.low.z, bounds.low.z)};
        g_all.high = {std::max(g_all.high.x, bounds.high.x), std::max(g_all.high.y, bounds.high.y), std::max(g_all.high.z, bounds.high.z)};
    }
}

bool overlap(const bounds_t &a, const bounds_t &b)
{
    return a.low.x <= b.high.x && a.high.x >= b.low.x && a.low.z <= b.high.z && a.high.z >= b.low.z && a.low.y <= b.high.y &&
           a.high.y >= b.low.y;
}

bool line_hits(const node_t &node, vec3 from, vec3 to)
{
    constexpr float MARGIN = 0.1f;
    const auto start = minus(from, node.center);
    const auto way = minus(to, from);
    float first = 0;
    float last = 1;
    for (int i = 0; i < 3; ++i) {
        const float s = dot(start, node.axes[i]);
        const float d = dot(way, node.axes[i]);
        const float h = node.half[i] + MARGIN;
        if (std::fabs(d) < 1e-6f) {
            if (std::fabs(s) > h) {
                return false;
            }
            continue;
        }
        const float a = (-h - s) / d;
        const float b = (h - s) / d;
        first = std::max(first, std::min(a, b));
        last = std::min(last, std::max(a, b));
        if (first > last) {
            return false;
        }
    }
    return true;
}

bool sphere_hits(const node_t &node, vec3 center, float radius)
{
    const auto offset = minus(center, node.center);
    float distance = 0;
    for (int i = 0; i < 3; ++i) {
        const float d = std::max(std::fabs(dot(offset, node.axes[i])) - node.half[i], 0.0f);
        distance += d * d;
    }
    return distance <= radius * radius;
}

struct query_t {
    uint32_t flags;
    vec3 from;
    vec3 center;
    vec3 to;
    float radius;
    uint32_t rest[2];
};
static_assert(sizeof(query_t) == 0x34);

struct entry_t {  // result of a query
    entry_t *next;
    void *node;
    uint32_t unknown;
    uint8_t is_entity;
    uint8_t pad[3];
    uint32_t more;
};

using line_t = entry_t *(__cdecl *)(const vec3 *, const vec3 *, uint32_t, uint32_t, query_t);
using sphere_t = entry_t *(__cdecl *)(const vec3 *, float, uint32_t, uint32_t, query_t);
using exit_function_t = void(__fastcall *)(uint32_t, uint32_t);

line_t g_line = nullptr;
sphere_t g_sphere = nullptr;
exit_function_t g_exit = nullptr;

// filter: the one for boxes. The entry is made like in 0x0055FBD0
void add_entry(entry_t *&list, node_t &node, uint32_t filter, query_t &query)
{
    if (!tcall<bool>(mem<uint32_t>(mem<uint32_t>(filter)), filter, &node, &query)) {
        return;
    }
    if (auto *entry = tcall<entry_t *>(0x00436930, 0x00922174); entry != nullptr) {
        entry->next = list;
        entry->node = &node;
        entry->unknown = 0;
        entry->is_entity = 0;
        entry->more = 0;
        list = entry;
    }
}

// The game walks its tree with the box around both points and leaves the rest to the filter. Only the filter for rays asks
// for the line itself. The search for swing points passes two corners of a cube: their diagonal means nothing there.
bool wants_line(uint32_t filter)
{
    return filter == var<uint32_t>(0x00960064);
}

bool wants_boxes(uint32_t filter)
{
    return filter != 0 && filter != var<uint32_t>(0x0096006C);
}

entry_t *__cdecl query_line(const vec3 *from, const vec3 *to, uint32_t entities, uint32_t boxes, query_t query)
{
    auto *list = g_line(from, to, entities, boxes, query);
    const bounds_t line{{std::min(from->x, to->x), std::min(from->y, to->y), std::min(from->z, to->z)},
                        {std::max(from->x, to->x), std::max(from->y, to->y), std::max(from->z, to->z)}};
    if (!overlap(line, g_all) || !wants_boxes(boxes)) {
        return list;
    }
    query.flags |= 3;
    query.from = *from;
    query.to = *to;
    const bool exact = wants_line(boxes);
    // Large cubes (search for swing points) get along with the coarse boxes inside the figure
    const bool coarse = !exact && std::max(line.high.x - line.low.x, line.high.z - line.low.z) > 16;
    for (int i = 0; i < g_node_count; ++i) {
        if (!(coarse && g_fine[i]) && overlap(line, g_bounds[i]) && (!exact || line_hits(g_nodes[i], *from, *to))) {
            add_entry(list, g_nodes[i], boxes, query);
        }
    }
    return list;
}

entry_t *__cdecl query_sphere(const vec3 *center, float radius, uint32_t entities, uint32_t boxes, query_t query)
{
    auto *list = g_sphere(center, radius, entities, boxes, query);
    const bounds_t sphere{{center->x - radius, center->y - radius, center->z - radius},
                          {center->x + radius, center->y + radius, center->z + radius}};
    if (!overlap(sphere, g_all) || !wants_boxes(boxes)) {
        return list;
    }
    query.flags |= 0xC;
    query.center = *center;
    query.radius = radius;
    const bool coarse = radius > 8;
    for (int i = 0; i < g_node_count; ++i) {
        if (!(coarse && g_fine[i]) && overlap(sphere, g_bounds[i]) && sphere_hits(g_nodes[i], *center, radius)) {
            add_entry(list, g_nodes[i], boxes, query);
        }
    }
    return list;
}

// ---------------------------------------------------------------------------------------------
// Edge of the world and water

// The city is surrounded by an invisible wall ("glass house"), here the harbour is added to the inside
uint32_t __cdecl find_glass_house(const vec3 *at)
{
    if (at->x > -130 && at->x < 430 && at->z > 1600 && at->z < 1880 && at->y > -30 && at->y < 400) {
        return 1;  // both callers only ask whether there is one
    }
    return ccall<uint32_t>(0x00532FF0, at);
}

// The script has chosen the nearest place to climb out of the water, all of them in the city. If the island or the barge
// is nearer, the hero comes out there: the place is moved for the time of the call, in which it is read.
void __fastcall engage_water_exit(uint32_t self, uint32_t)
{
    const auto marker = tcall<uint32_t>(0x00601580, self + 0x23C);
    if (marker == 0 || mem<uint32_t>(marker + 0x14) == 0 || !hero_exists()) {
        g_exit(self, 0);
        return;
    }
    const auto at = hero_position();
    auto *matrix = &mem<float>(matrix_of(marker));
    const auto distance = [at](float x, float z) { return std::hypot(x - at.x, z - at.z); };
    const exit_t *best = nullptr;
    float nearest = distance(matrix[12], matrix[14]);
    for (const auto &exit : EXITS) {
        const bool on_ship = exit.at.x < 165;
        if (const float d = distance(exit.at.x, exit.at.z); d < nearest && (!on_ship || g_cfg.ships)) {
            nearest = d;
            best = &exit;
        }
    }
    if (g_cfg.log) {
        log_line("out of the water: hero %.1f %.1f %.1f, %s, %.1f m", precise(at.x), precise(at.y), precise(at.z),
                 best != nullptr ? "own place" : "place of the game", precise(nearest));
    }
    if (best == nullptr) {
        g_exit(self, 0);
        return;
    }
    float saved[16];
    std::memcpy(saved, matrix, sizeof(saved));
    const float own[16] = {best->z, 0, -best->x, 0, 0, 1, 0, 0, best->x, 0, best->z, 0, best->at.x, best->at.y, best->at.z, 1};
    std::memcpy(matrix, own, sizeof(own));
    g_exit(self, 0);
    std::memcpy(matrix, saved, sizeof(saved));
}

// ---------------------------------------------------------------------------------------------
// Rays

struct hit_t {
    vec3 point;
    vec3 normal;
    uint32_t box = 0;
};

bool ray(vec3 from, vec3 to, hit_t &hit)
{
    if (var<uint32_t>(0x00960070) == 0 || var<uint32_t>(0x00960064) == 0) {
        return false;
    }
    uint32_t region = 0;
    uint32_t entity = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &hit.point, &hit.normal,
                       &region, &entity, &hit.box, false);
}

bool is_own(uint32_t box)
{
    return box >= address_of(g_nodes) && box < address_of(g_nodes + g_node_count);
}

// ---------------------------------------------------------------------------------------------
// Swinging over the harbour

// The search of the game (0x00486280) is made for streets with high houses: a point must lie within 25 m of the ideal place,
// inside a narrow cone, and the web may be shortened by 10 m at most. Masts, a crane and a statue often miss that by a little.
// So if the game finds nothing, the own boxes are searched once more with wider limits. The rest stays as in the game: free
// line of sight, enough height above the ground, and the web ends at the surface of a box, which is always inside a visible part.

struct swing_finder_t {
    float forward;
    float up;
    float length;
    float least_squared;
    float most_squared;
    float least_height;
    float most_length;
    float cone;
    float pull;
};
static_assert(sizeof(swing_finder_t) == 0x24);

struct swing_result_t {
    vec3 point;
    vec3 normal;
    vec3 visual_point;
    uint32_t entity;
    float best_distance_squared;
    float target_length;
    uint32_t valid;
};
static_assert(sizeof(swing_result_t) == 0x34);

struct swing_spot_t {
    vec3 point;   // where the hero swings around, in front of walls
    vec3 visual;  // where the web ends
    vec3 normal;
    float weight;
    int node;
};

struct swing_count_t {
    int boxes, cone, length, low, ground, pull, hidden;
};

using find_swing_t = bool(__fastcall *)(const swing_finder_t *, uint32_t, uint32_t, const vec3 *, const vec3 *, swing_result_t *);
find_swing_t g_find_swing = nullptr;

vec3 along(vec3 a, vec3 way, float k)
{
    return {a.x + way.x * k, a.y + way.y * k, a.z + way.z * k};
}

// Up to three sides of a box can be seen from the hero, on each the point nearest to the ideal place (like 0x005391F0)
void add_swing_spots(std::vector<swing_spot_t> &spots, int index, vec3 hero, vec3 ideal, vec3 way)
{
    const auto &node = g_nodes[index];
    const auto to_ideal = minus(ideal, node.center);
    const auto to_hero = minus(hero, node.center);
    for (int side = 0; side < 3; ++side) {
        const float seen = dot(to_hero, node.axes[side]);
        if (std::fabs(seen) <= node.half[side]) {
            continue;
        }
        const float sign = seen < 0 ? -1.0f : 1.0f;
        swing_spot_t spot;
        spot.visual = node.center;
        for (int i = 0; i < 3; ++i) {
            const float k = i == side ? sign * node.half[i] : std::clamp(dot(to_ideal, node.axes[i]), -node.half[i], node.half[i]);
            spot.visual = along(spot.visual, node.axes[i], k);
        }
        spot.normal = along({}, node.axes[side], sign);
        spot.point = std::fabs(spot.normal.y) < 0.5f ? along(spot.visual, spot.normal, 5) : spot.visual;
        const auto error = minus(spot.visual, ideal);
        const float distance = std::max(std::sqrt(dot(error, error)), 0.01f);
        spot.weight = distance * distance * (2 - dot(way, error) / distance);
        spot.node = index;
        spots.push_back(spot);
    }
}

bool find_own_swing(const swing_finder_t &finder, vec3 hero, vec3 direction, swing_result_t &result, swing_count_t &count)
{
    constexpr float REACH = 45;
    constexpr float CONE = 0.7071f;
    constexpr float PULL = 22;
    constexpr float WATER = 0;
    constexpr int MOST_RAYS = 24;

    const float flat = std::hypot(direction.x, direction.z);
    if (flat < 0.01f) {
        return false;
    }
    const vec3 way{direction.x / flat * finder.forward, finder.up, direction.z / flat * finder.forward};
    const auto ideal = along(hero, way, finder.length);
    const bounds_t space{{ideal.x - REACH, hero.y + 5, ideal.z - REACH}, {ideal.x + REACH, ideal.y + REACH, ideal.z + REACH}};
    if (!overlap(space, g_all)) {
        return false;
    }

    static std::vector<swing_spot_t> s_spots;
    s_spots.clear();
    for (int i = 0; i < g_node_count; ++i) {
        if (overlap(space, g_bounds[i]) && sphere_hits(g_nodes[i], ideal, REACH)) {
            ++count.boxes;
            add_swing_spots(s_spots, i, hero, ideal, way);
        }
    }
    if (s_spots.empty()) {
        return false;
    }
    std::sort(s_spots.begin(), s_spots.end(), [](const swing_spot_t &a, const swing_spot_t &b) { return a.weight < b.weight; });

    hit_t hit;
    float ground = hero.y - 15;
    if (ray(hero, {hero.x, ground, hero.z}, hit)) {
        ground = hit.point.y;
    }
    ground = std::max(ground + 1, WATER);

    int rays = 0;
    for (const auto &spot : s_spots) {
        const auto web = minus(spot.point, hero);
        const float squared = dot(web, web);
        const float length = std::sqrt(squared);
        if (squared <= finder.least_squared || squared >= finder.most_squared) {
            ++count.length;
            continue;
        }
        if (dot(web, way) <= CONE * length) {
            ++count.cone;
            continue;
        }
        if (spot.point.y <= ground + finder.least_height) {
            ++count.low;
            continue;
        }
        if (++rays > MOST_RAYS) {
            break;
        }
        const auto start = along(spot.point, spot.normal, 0.2f);
        const float below = ray(start, {start.x, ground, start.z}, hit) ? hit.point.y : ground;
        const float height = spot.point.y - below;
        if (height < finder.least_height) {
            ++count.ground;
            continue;
        }
        if (length - height > PULL) {
            ++count.pull;
            continue;
        }
        if (ray(hero, along(hero, web, 0.99f), hit)) {
            ++count.hidden;
            continue;
        }
        result.point = spot.point;
        result.normal = spot.normal;
        result.visual_point = spot.visual;
        result.entity = 0;
        result.best_distance_squared = spot.weight;
        result.target_length = height;
        result.valid = 0x3F;
        return true;
    }
    return false;
}

bool __fastcall find_swing(const swing_finder_t *finder, uint32_t, uint32_t entity, const vec3 *direction, const vec3 *offset, swing_result_t *result)
{
    const bool found = g_find_swing(finder, 0, entity, direction, offset, result);
    if (entity == 0 || !var<bool>(0x0091F4D0)) {
        return found;
    }
    const auto hero = mem<vec3>(matrix_of(entity) + 0x30);
    constexpr float FAR_AWAY = 120;
    if (hero.x < g_all.low.x - FAR_AWAY || hero.x > g_all.high.x + FAR_AWAY || hero.z < g_all.low.z - FAR_AWAY ||
        hero.z > g_all.high.z + FAR_AWAY) {
        return found;
    }
    swing_count_t count{};
    const bool own = !found && g_cfg.swing && find_own_swing(*finder, hero, *direction, *result, count);
    if (g_cfg.log) {
        static DWORD s_last = 0;
        if (const DWORD now = GetTickCount(); now - s_last > 400) {
            s_last = now;
            if (found || own) {
                const auto web = minus(result->point, hero);
                log_line("swing: hero %.1f %.1f %.1f, %s point %.1f %.1f %.1f, %.1f m away, height %.1f m", precise(hero.x), precise(hero.y),
                         precise(hero.z), found ? "the game's" : "additional", precise(result->visual_point.x), precise(result->visual_point.y),
                         precise(result->visual_point.z), precise(std::sqrt(dot(web, web))), precise(result->target_length));
            } else {
                log_line("swing: hero %.1f %.1f %.1f, nothing. %d boxes in reach, sides rejected: angle %d, distance %d, too low %d, "
                         "ground below %d, web too long %d, hidden %d",
                         precise(hero.x), precise(hero.y), precise(hero.z), count.boxes, count.cone, count.length, count.low, count.ground,
                         count.pull, count.hidden);
            }
        }
    }
    return found || own;
}

// ---------------------------------------------------------------------------------------------
// Progress of each savegame, in an own file next to the game. The savegames themselves stay as they are.

bool g_saves = false;     // progress of the savegames is connected
bool g_landmark = false;  // token is connected

constexpr int SLOT_COUNT = 3;
constexpr size_t ENTRIES_PER_SLOT = 6;  // older ones stay for a savegame that could not be written or was put back

using mark_t = std::array<uint32_t, 4>;  // date and time of saving, play time: tells which savegame an entry belongs to

struct progress_t {
    bool found = false;    // the landmark
    bool visited = false;  // the island
};

struct save_entry_t {
    int slot = 0;
    progress_t progress;
    mark_t mark{};
    uint32_t playthrough = 0;  // 0 = from before there were numbers
};

std::vector<save_entry_t> g_entries;  // the newest ones at the end
progress_t g_progress;                // of the running game

std::string list_path()
{
    return modern_ini::exe_dir() + "usm_liberty.txt";
}

bool read_mark(int slot, mark_t &mark)
{
    const auto game = var<uint32_t>(0x009682E0);
    const auto saves = game != 0 ? mem<uint32_t>(game + 0xC0) : 0;
    if (saves == 0 || slot < 0 || slot >= SLOT_COUNT || !mem<bool>(saves + 0x4BC + static_cast<uint32_t>(slot))) {
        return false;
    }
    std::memcpy(mark.data(), &mem<uint8_t>(saves + 0x28C + static_cast<uint32_t>(slot) * 0x3C), sizeof(mark));
    return true;
}

void load_entries()
{
    FILE *file = std::fopen(list_path().c_str(), "r");
    if (file == nullptr) {
        return;
    }
    char line[160];
    while (std::fgets(line, sizeof(line), file) != nullptr && g_entries.size() < 100) {
        save_entry_t e;
        int found = 0;
        int visited = 0;
        unsigned m[4]{};
        unsigned run = 0;
        if (std::sscanf(line, "%d|landmark=%d|visited=%d|%x-%x-%x-%x|%u", &e.slot, &found, &visited, &m[0], &m[1], &m[2], &m[3], &run) >= 7 &&
            e.slot >= 0 && e.slot < SLOT_COUNT) {
            e.progress = {found != 0, visited != 0};
            e.playthrough = run;
            std::copy(std::begin(m), std::end(m), e.mark.begin());
            g_entries.push_back(e);
        }
    }
    std::fclose(file);
}

void write_entries()
{
    const auto part = list_path() + ".tmp";
    FILE *file = std::fopen(part.c_str(), "w");
    bool ok = file != nullptr;
    if (file != nullptr) {
        for (const auto &e : g_entries) {
            ok = std::fprintf(file, "%d|landmark=%d|visited=%d|%x-%x-%x-%x|%u\n", e.slot, e.progress.found ? 1 : 0, e.progress.visited ? 1 : 0,
                              static_cast<unsigned>(e.mark[0]), static_cast<unsigned>(e.mark[1]), static_cast<unsigned>(e.mark[2]),
                              static_cast<unsigned>(e.mark[3]), static_cast<unsigned>(e.playthrough)) > 0 && ok;
        }
        ok = std::fclose(file) == 0 && ok;
    }
    if (!ok || MoveFileExA(part.c_str(), list_path().c_str(), MOVEFILE_REPLACE_EXISTING) == 0) {
        DeleteFileA(part.c_str());
        log_line("usm_liberty.txt could not be written");
    }
}

extern "C" [[gnu::used]] void __cdecl liberty_on_loaded(int slot)
{
    if (arena::is_session()) {
        return;
    }
    g_progress = {};
    mark_t mark;
    if (read_mark(slot, mark)) {
        const auto take = [&](const auto &fits) {
            const auto e = std::find_if(g_entries.rbegin(), g_entries.rend(), [&](const save_entry_t &x) { return x.slot == slot && fits(x); });
            if (e != g_entries.rend()) {
                g_progress = e->progress;
            }
            return e != g_entries.rend();
        };
        const auto run = mod_events::playthrough_of(slot);
        if (!take([&](const save_entry_t &x) { return x.mark == mark; }) && run != 0) {
            // Played on without this module: the newest entry of the same playthrough
            take([&](const save_entry_t &x) { return (x.playthrough != 0 ? x.playthrough : mod_events::first_playthrough_of(slot)) == run; });
        }
    }
    log_line("savegame %d loaded: landmark %d, visited %d", slot, g_progress.found, g_progress.visited);
}

extern "C" [[gnu::used]] void __cdecl liberty_on_saved(int slot)
{
    mark_t mark;
    if (arena::is_session() || !read_mark(slot, mark)) {
        return;
    }
    const auto same = [&](const save_entry_t &e) { return e.slot == slot && e.mark == mark; };
    g_entries.erase(std::remove_if(g_entries.begin(), g_entries.end(), same), g_entries.end());
    g_entries.push_back({slot, g_progress, mark, mod_events::playthrough_saved(slot)});
    const auto of_slot = [slot](const save_entry_t &e) { return e.slot == slot; };
    while (static_cast<size_t>(std::count_if(g_entries.begin(), g_entries.end(), of_slot)) > ENTRIES_PER_SLOT) {
        g_entries.erase(std::find_if(g_entries.begin(), g_entries.end(), of_slot));
    }
    write_entries();
    log_line("savegame %d saved: landmark %d, visited %d", slot, g_progress.found, g_progress.visited);
}

[[gnu::used]] uint32_t g_after_load asm("_liberty_after_load") = 0x00579A60;  // the name is for loaded_hook
uint32_t g_after_menu = 0x00582A30;  // what the redirected calls led to
uint32_t g_tokens = 0x00555B50;

// Near the end of loading, in the place of a call without arguments: ecx = savegames, ebx = slot
[[gnu::naked, gnu::noipa]] void loaded_hook()
{
    asm("pushad\n\t"
        "cld\n\t"
        "push ebx\n\t"
        "call _liberty_on_loaded\n\t"
        "add esp, 4\n\t"
        "popad\n\t"
        "push dword ptr [_liberty_after_load]\n\t"
        "ret");
}

// At the end of saving, in the place of "mov ecx, [esp + 0x2C]; pop edi". ebx = slot
[[gnu::naked, gnu::noipa]] void saved_hook()
{
    asm("pushad\n\t"
        "cld\n\t"
        "push ebx\n\t"
        "call _liberty_on_saved\n\t"
        "add esp, 4\n\t"
        "popad\n\t"
        "mov ecx, dword ptr [esp + 0x30]\n\t"
        "mov edi, dword ptr [esp + 4]\n\t"
        "ret 4");
}

// "Continue" or "new game" in the main menu. A savegame that is loaded then brings its own progress.
void __cdecl leave_main_menu()
{
    g_progress = {};
    ccall<void>(g_after_menu);
}

// ---------------------------------------------------------------------------------------------
// Landmark on the torch: a token like the fifteen of the game. The game shows, turns and collects it and calls its script,
// which plays the sound and shows the text. Nothing of it stays in the variables that are saved.

struct token_t {  // token_def
    uint32_t name[4]{};
    vec3 at;
    int type = 0;  // landmark
    int number = -1;
    int16_t id = 0;
    int16_t pad = 0;
    uint32_t region = 0;
    uint32_t dot = 0;
};
static_assert(sizeof(token_t) == 0x30);

// The game has 280 tokens and room for 300 marks in gv_token_collected
constexpr int TOKEN_ID = 295;
constexpr int LANDMARKS_OF_GAME = 15;
constexpr float COLLECTED = 1;
char g_token_name[] = "MV_TOKEN_16";  // the script knows 01 to 15 and unlocks nothing for others
token_t g_token;

uint32_t find_token(uint32_t manager)
{
    const auto head = mem<uint32_t>(manager + 0x1C);
    int limit = 1000;
    for (auto node = head != 0 ? mem<uint32_t>(head) : 0; node != 0 && node != head && limit > 0; node = mem<uint32_t>(node), --limit) {
        if (mem<uint32_t>(node + 8) == address_of(&g_token)) {
            return node;
        }
    }
    return 0;
}

// The token appears near the island and only while the game shows its own ones
void update_token(uint32_t manager)
{
    const auto at = hero_position();
    const float distance = std::hypot(at.x - g_token.at.x, at.z - g_token.at.z);
    const auto node = find_token(manager);
    const auto region = region_at(g_token.at);
    const bool possible = !g_progress.found && !arena::is_session() && !mem<bool>(manager + 5) && var<bool>(0x00936C60);
    if (node == 0 && possible && distance < 350 && region != 0 && (mem<uint32_t>(region + 0x50) & 0x10) != 0) {
        g_token.region = region;  // removes the token together with its district
        tcall<void>(0x0054BE20, manager, &g_token);
        log_line("landmark appears, %.0f m away", precise(distance));
    } else if (node != 0 && (!possible || distance > 450)) {
        uint32_t next = 0;
        tcall<void *>(0x00550B20, manager, &next, node, 1, 1);
    }
}

// The script shows its text for one and a half seconds and "all found" instead of a number for the last one. The new HUD
// shows this one in the same box and in its place.
constexpr float TEXT_SECONDS = 5;

struct text_watch_t {
    float left = 0;
    float shown = 0;
};
text_watch_t g_text;

void show_message(int found, int all)
{
    char text[160];
    std::snprintf(text, sizeof(text), tr<"STATUE OF LIBERTY\nLANDMARK TOKEN %d OF %d FOUND!", "STATUE DE LA LIBERTÉ\nJETON MONUMENT %d SUR %d TROUVÉ !",
                                                   "FREIHEITSSTATUE\nWAHRZEICHEN %d VON %d GEFUNDEN!", "ESTATUA DE LA LIBERTAD\n¡LUGAR EMBLEMÁTICO %d DE %d ENCONTRADO!",
                                                   "STATUA DELLA LIBERTÀ\nMONUMENTO %d DI %d TROVATO!">(), found, all);
    log_line("message: landmark %d of %d", found, all);
    hud_show_message(text, TEXT_SECONDS);
}

// For the log: was the text of the game on the screen as well?
void watch_text(float dt)
{
    if (g_text.left <= 0) {
        return;
    }
    const auto front_end = var<uint32_t>(0x00937B18);
    const auto box = front_end != 0 ? mem<uint32_t>(front_end + 0x20) : 0;
    if (box != 0 && mem<uint8_t>(box + 0xB4) != 0) {
        g_text.shown += dt;
    }
    g_text.left -= dt;
    if (g_text.left <= 0) {
        log_line("text of the game was on for %.1f s, own message for %.0f s", precise(g_text.shown), precise(TEXT_SECONDS));
    }
}

using tokens_t = void(__fastcall *)(uint32_t, uint32_t, float);

void __fastcall advance_tokens(uint32_t manager, uint32_t, float dt)
{
    const auto original = reinterpret_cast<tokens_t>(g_tokens);
    const auto list = mem<uint32_t>(manager);
    const auto tally = mem<uint32_t>(manager + 0x0C);
    const auto collected = mem<uint32_t>(manager + 0x10);
    if (list == 0 || tally == 0 || collected == 0 || !hero_exists()) {
        original(manager, 0, dt);
        return;
    }
    const auto at = hero_position();
    if (!arena::is_session() && !g_progress.visited && at.x > 195 && at.x < 345 && at.z > 1675 && at.z < 1830 && at.y > 1.5f && at.y < 200) {
        hit_t hit;
        if (ray({at.x, at.y + 0.5f, at.z}, {at.x, at.y - 3, at.z}, hit) && is_own(hit.box)) {
            g_progress.visited = true;
            log_line("island visited");
        }
    }

    auto &total = mem<int>(list + 0x14);
    if (!g_landmark || !g_cfg.landmark || total != LANDMARKS_OF_GAME) {
        original(manager, 0, dt);
        return;
    }
    update_token(manager);

    // The script gets "found" and "all" from here. They count one more for the time of the call.
    auto &found = mem<float>(tally);
    auto &mark = mem<float>(collected + TOKEN_ID * 4);
    const float own = g_progress.found ? 1.0f : 0.0f;
    const float mark_before = mark;
    mark = 0;
    total += 1;
    found += own;
    original(manager, 0, dt);
    total -= 1;
    found -= own;
    if (mark >= COLLECTED) {
        found -= 1;
        g_progress.found = true;
        log_line("landmark collected, %.0f of %d of the game", precise(found), total);
        show_message(static_cast<int>(found) + 1, total + 1);
        g_text = {TEXT_SECONDS, 0};
    }
    watch_text(dt);
    mark = mark_before;
}

// ---------------------------------------------------------------------------------------------
// Island and ships for the city map and the minimap: one more picture like those of the districts, drawn from the outlines
// seen from above. The shader of the map (ui_shader.h) turns the grey levels into its colours, blue is water.

constexpr liberty::map_picture_t MAP_AREA{nullptr, -80, 1634, 384, 1842};
constexpr int MAP_WIDTH = 1024;
constexpr int MAP_HEIGHT = 512;

IDirect3DTexture9 *create_map()
{
    constexpr int FINE = 4;  // lines and steps in each pixel
    constexpr uint32_t WATER_TEXEL = 0xFF102040;
    auto *dev = device();
    IDirect3DTexture9 *texture = nullptr;
    if (dev == nullptr ||
        FAILED(IDirect3DDevice9_CreateTexture(dev, MAP_WIDTH, MAP_HEIGHT, 5, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr))) {
        return nullptr;
    }

    const auto channel = [](uint32_t c, int shift) { return static_cast<float>(c >> shift & 0xFF); };
    std::vector<color> pixels(static_cast<size_t>(MAP_WIDTH) * MAP_HEIGHT, color{channel(WATER_TEXEL, 16), channel(WATER_TEXEL, 8), channel(WATER_TEXEL, 0)});
    std::vector<float> cover(MAP_WIDTH);
    std::vector<float> cuts;
    const float px = static_cast<float>(MAP_WIDTH) / (MAP_AREA.x1 - MAP_AREA.x0);
    const float py = static_cast<float>(MAP_HEIGHT) / (MAP_AREA.z1 - MAP_AREA.z0);
    for (const auto &shape : MAP_SHAPES) {
        if (shape.ship && !g_cfg.ships) {
            continue;
        }
        const auto *points = MAP_POINTS + shape.first;
        // u runs from the highest x to the lowest, v from the lowest z to the highest
        const auto x_of = [&](int i) { return (MAP_AREA.x1 - points[i].x) * px; };
        const auto y_of = [&](int i) { return (points[i].z - MAP_AREA.z0) * py; };
        float low = 1e9f;
        float high = -1e9f;
        for (int i = 0; i < shape.count; ++i) {
            low = std::min(low, y_of(i));
            high = std::max(high, y_of(i));
        }
        const auto grey = static_cast<float>(shape.level);
        for (int y = std::max(static_cast<int>(low), 0); y <= std::min(static_cast<int>(high), MAP_HEIGHT - 1); ++y) {
            std::fill(cover.begin(), cover.end(), 0.0f);
            for (int line = 0; line < FINE; ++line) {
                const float at = static_cast<float>(y) + (static_cast<float>(line) + 0.5f) / FINE;
                cuts.clear();
                for (int i = 0, k = shape.count - 1; i < shape.count; k = i++) {
                    if ((y_of(i) > at) != (y_of(k) > at)) {
                        cuts.push_back(x_of(i) + (x_of(k) - x_of(i)) * (at - y_of(i)) / (y_of(k) - y_of(i)));
                    }
                }
                std::sort(cuts.begin(), cuts.end());
                for (size_t c = 0; c + 1 < cuts.size(); c += 2) {
                    const int first = std::max(static_cast<int>(cuts[c]), 0);
                    const int last = std::min(static_cast<int>(cuts[c + 1]), MAP_WIDTH - 1);
                    for (int x = first; x <= last; ++x) {
                        const auto left = static_cast<float>(x);
                        cover[static_cast<size_t>(x)] += std::clamp(std::min(cuts[c + 1], left + 1) - std::max(cuts[c], left), 0.0f, 1.0f) / FINE;
                    }
                }
            }
            for (int x = 0; x < MAP_WIDTH; ++x) {
                auto &p = pixels[static_cast<size_t>(y) * MAP_WIDTH + static_cast<size_t>(x)];
                p = mixed(p, {grey, grey, grey}, cover[static_cast<size_t>(x)]);
            }
        }
    }

    int width = MAP_WIDTH;
    int height = MAP_HEIGHT;
    for (UINT level = 0; level < 5; ++level) {
        D3DLOCKED_RECT rect{};
        if (FAILED(IDirect3DTexture9_LockRect(texture, level, &rect, nullptr, 0))) {
            IDirect3DTexture9_Release(texture);
            return nullptr;
        }
        for (int y = 0; y < height; ++y) {
            auto *row = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(rect.pBits) + y * rect.Pitch);
            for (int x = 0; x < width; ++x) {
                const auto &c = pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
                row[x] = 0xFF000000u | static_cast<uint32_t>(c.r + 0.5f) << 16 | static_cast<uint32_t>(c.g + 0.5f) << 8 | static_cast<uint32_t>(c.b + 0.5f);
            }
        }
        IDirect3DTexture9_UnlockRect(texture, level);

        std::vector<color> smaller(static_cast<size_t>(width / 2) * static_cast<size_t>(height / 2));
        for (int y = 0; y < height / 2; ++y) {
            for (int x = 0; x < width / 2; ++x) {
                color sum;
                for (int k = 0; k < 4; ++k) {
                    const auto &c = pixels[static_cast<size_t>(y * 2 + k / 2) * static_cast<size_t>(width) + static_cast<size_t>(x * 2 + k % 2)];
                    sum = {sum.r + c.r / 4, sum.g + c.g / 4, sum.b + c.b / 4};
                }
                smaller[static_cast<size_t>(y) * static_cast<size_t>(width / 2) + static_cast<size_t>(x)] = sum;
            }
        }
        pixels.swap(smaller);
        width /= 2;
        height /= 2;
    }
    return texture;
}

IDirect3DTexture9 *g_picture = nullptr;
IDirect3DTexture9 *g_photos[2]{};  // mods\\menu: picture and icon, like those of the other landmarks
bool g_photos_read = false;

// DXT1 with all its levels
IDirect3DTexture9 *read_photo(const char *name)
{
    FILE *file = std::fopen(mod_loader::find_file(std::string{"menu\\"} + name).c_str(), "rb");
    auto *dev = device();
    if (file == nullptr || dev == nullptr) {
        if (file != nullptr) {
            std::fclose(file);
        }
        return nullptr;
    }
    std::vector<uint8_t> data(2 * 1024 * 1024);
    data.resize(std::fread(data.data(), 1, data.size(), file));
    std::fclose(file);
    constexpr size_t HEADER = 128;
    const auto number = [&data](size_t at) {
        uint32_t value = 0;
        std::memcpy(&value, data.data() + at, 4);
        return value;
    };
    if (data.size() <= HEADER || std::memcmp(data.data(), "DDS ", 4) != 0 || number(84) != D3DFMT_DXT1) {
        return nullptr;
    }
    const uint32_t height = number(12);
    const uint32_t width = number(16);
    const uint32_t levels = std::max(number(28), 1u);
    IDirect3DTexture9 *texture = nullptr;
    if (width < 4 || height < 4 || width > 1024 || height > 1024 || levels > 11 || (std::max(width, height) >> (levels - 1)) == 0 ||
        FAILED(IDirect3DDevice9_CreateTexture(dev, width, height, levels, 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &texture, nullptr))) {
        return nullptr;
    }
    size_t at = HEADER;
    for (uint32_t i = 0; i < levels; ++i) {
        const size_t row = size_t{(std::max(width >> i, 1u) + 3) / 4} * 8;
        const uint32_t rows = (std::max(height >> i, 1u) + 3) / 4;
        D3DLOCKED_RECT rect{};
        if (at + row * rows > data.size() || FAILED(IDirect3DTexture9_LockRect(texture, i, &rect, nullptr, 0))) {
            IDirect3DTexture9_Release(texture);
            return nullptr;
        }
        for (uint32_t y = 0; y < rows; ++y, at += row) {
            std::memcpy(static_cast<uint8_t *>(rect.pBits) + y * static_cast<size_t>(rect.Pitch), data.data() + at, row);
        }
        IDirect3DTexture9_UnlockRect(texture, i);
    }
    return texture;
}

IDirect3DTexture9 *create_picture()
{
    auto *dev = device();
    IDirect3DTexture9 *texture = nullptr;
    if (dev == nullptr || FAILED(IDirect3DDevice9_CreateTexture(dev, 256, 256, 1, 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &texture, nullptr))) {
        return nullptr;
    }
    D3DLOCKED_RECT rect{};
    if (FAILED(IDirect3DTexture9_LockRect(texture, 0, &rect, nullptr, 0))) {
        IDirect3DTexture9_Release(texture);
        return nullptr;
    }
    constexpr size_t ROW = 64 * 8;
    static_assert(sizeof(PICTURE) == 64 * ROW);
    for (int y = 0; y < 64; ++y) {
        std::memcpy(static_cast<uint8_t *>(rect.pBits) + y * rect.Pitch, reinterpret_cast<const uint8_t *>(PICTURE) + static_cast<size_t>(y) * ROW, ROW);
    }
    IDirect3DTexture9_UnlockRect(texture, 0);
    return texture;
}

// ---------------------------------------------------------------------------------------------
// Test

struct test_t {
    int next = 0;
    float wait = 0;
    int target = -1;
    float loading = 0;  // seconds left for the district
    bool down = false;
    bool surveyed = false;
};

test_t g_test;

const char *region_state(vec3 at)
{
    const auto region = region_at(at);
    return region == 0 ? "none" : (mem<uint32_t>(region + 0x50) & 0x10) != 0 ? "loaded" : "not loaded";
}

void survey()
{
    log_line("--- rays from above, without moving the hero");
    for (const auto &point : TEST_POINTS) {
        hit_t hit;
        const bool found = ray(point.at, {point.at.x, point.at.y - 40, point.at.z}, hit);
        log_line("%-14s from %.1f %.1f %.1f: %s at %.2f, normal y %.2f, %s, district %s", point.name, precise(point.at.x),
                 precise(point.at.y), precise(point.at.z), found ? "ground" : "NOTHING", precise(hit.point.y), precise(hit.normal.y),
                 is_own(hit.box) ? "own box" : "city", region_state(point.at));
    }
    hit_t hit;
    const bool found = ray({242, 80, 1700}, {242, 80, 1760}, hit);
    log_line("ray at the front of the statue: %s at z %.2f, normal z %.2f", found ? "hit" : "NOTHING", precise(hit.point.z),
             precise(hit.normal.z));
}

void advance_test(float dt)
{
    if (g_cfg.test_key == 0 || !hero_exists()) {
        return;
    }
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    const bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(g_cfg.test_key) & 0x8000) != 0;
    const bool pressed = down && !g_test.down;
    g_test.down = down;

    // The hero stays above the point until its district and the walls are there
    if (g_test.target >= 0 && g_test.loading > 0) {
        const auto &point = TEST_POINTS[g_test.target];
        g_test.loading -= dt;
        hit_t hit;
        const auto region = region_at(point.at);
        const bool loaded = region != 0 && (mem<uint32_t>(region + 0x50) & 0x10) != 0;
        if (loaded && ray(point.at, {point.at.x, point.at.y - 40, point.at.z}, hit)) {
            vec3 to{hit.point.x, hit.point.y + 1.1f, hit.point.z};
            ccall<void>(0x0064D280, &to, 1);
            g_test.loading = 0;
            g_test.wait = 2;
        } else if (g_test.loading <= 0) {
            log_line("FAILED '%s': no ground, district %s", point.name, region_state(point.at));
            g_test.target = -1;
        } else {
            vec3 to = point.at;
            ccall<void>(0x0064D280, &to, 1);
        }
        return;
    }
    if (g_test.target >= 0) {
        g_test.wait -= dt;
        if (g_test.wait <= 0) {
            const auto &point = TEST_POINTS[g_test.target];
            const auto at = hero_position();
            hit_t hit;
            const bool found = ray({at.x, at.y + 0.5f, at.z}, {at.x, at.y - 80, at.z}, hit);
            log_line("%s '%s': hero %.1f %.2f %.1f, %.2f above the ground (%s), district %s",
                     found && at.y - hit.point.y < 3 ? "OK" : "FAILED", point.name, precise(at.x), precise(at.y), precise(at.z),
                     found ? precise(at.y - hit.point.y) : -1.0, is_own(hit.box) ? "own box" : "city", region_state(at));
            g_test.target = -1;
        }
        return;
    }
    if (!pressed) {
        return;
    }
    if (!g_test.surveyed) {
        g_test.surveyed = true;
        survey();
    }
    int index = g_test.next;
    if (!g_cfg.ships && index >= 1 && index <= 4) {
        index = 5;
    }
    g_test.next = (index + 1) % TEST_COUNT;
    g_test.target = index;
    g_test.loading = 20;
}

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
step_t g_original_step = nullptr;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    g_original_step(self, 0, dt);
    advance_test(std::clamp(dt, 0.0f, 0.1f));
}

// ---------------------------------------------------------------------------------------------

uint32_t call_target(uint32_t address)
{
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(address + 1), 4);
    return address + 5 + static_cast<uint32_t>(rel);
}

// The first instructions of a function, then a jump behind them. They must not depend on their place.
template <typename T>
T trampoline(uint32_t address, uint32_t size)
{
    auto *code = static_cast<uint8_t *>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (code == nullptr) {
        return nullptr;
    }
    // SET_JUMP writes 6 bytes (jump and ret), so at least 6 have to be moved. A call as the second instruction stays correct
    std::memcpy(code, &mem<uint8_t>(address), size);
    if (size == 10 && code[5] == 0xE8) {
        const uint32_t called = address + 10 + mem<uint32_t>(address + 6);
        const uint32_t way = called - (address_of(code) + 10);
        std::memcpy(code + 6, &way, 4);
    }
    code[size] = 0xE9;
    const uint32_t rel = address + size - (address_of(code) + size + 5);
    std::memcpy(code + size + 1, &rel, 4);
    return reinterpret_cast<T>(code);
}

bool g_installed = false;

bool unexpected(const char *part, uint32_t address)
{
    const auto *bytes = &mem<uint8_t>(address);
    log_line("%s off: unexpected code at 0x%08X: %02X %02X %02X %02X %02X %02X %02X %02X", part, static_cast<unsigned>(address), bytes[0], bytes[1],
             bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7]);
    return false;
}

struct call_t {
    uint32_t address;
    uint32_t *next;  // what is called there, perhaps already the code of another module
};

// The calls that other modules have redirected before are kept in the chain
bool take_calls(const char *part, std::initializer_list<call_t> calls)
{
    for (const auto &call : calls) {
        if (mem<uint8_t>(call.address) != 0xE8) {
            return unexpected(part, call.address);
        }
    }
    for (const auto &call : calls) {
        *call.next = call_target(call.address);
    }
    return true;
}

bool install_saves()
{
    // 0x0057D65B behind it belongs to difficulty.cpp, only the five bytes of its own are compared
    constexpr uint8_t SAVED[] = {0x8B, 0x4C, 0x24, 0x2C, 0x5F};
    if (!modern_ini::bytes_match(0x0057D656, SAVED, sizeof(SAVED))) {
        return unexpected("savegames", 0x0057D656);
    }
    if (!take_calls("savegames", {{0x0057F523, &g_after_load}, {0x00623854, &g_after_menu}, {0x005583A3, &g_tokens}})) {
        return false;
    }
    load_entries();
    REDIRECT(0x0057F523, loaded_hook);
    REDIRECT(0x0057D656, saved_hook);
    REDIRECT(0x00623854, leave_main_menu);
    REDIRECT(0x005583A3, advance_tokens);
    return true;
}

bool install_landmark()
{
    constexpr uint8_t SPAWN[] = {0x6A, 0xFF, 0x68, 0x64, 0x10, 0x83, 0x00};
    constexpr uint8_t REMOVE[] = {0x53, 0x8B, 0x1D, 0x98, 0xFF, 0x95, 0x00};
    if (!modern_ini::bytes_match(0x0054BE20, SPAWN, sizeof(SPAWN))) {
        return unexpected("landmark", 0x0054BE20);
    }
    if (!modern_ini::bytes_match(0x00550B20, REMOVE, sizeof(REMOVE))) {
        return unexpected("landmark", 0x00550B20);
    }
    g_token.name[1] = sizeof(g_token_name) - 1;
    g_token.name[2] = address_of(g_token_name);
    g_token.at = {TORCH.x, TORCH.y + 1.2f, TORCH.z + 2.9f};
    g_token.id = TOKEN_ID;
    return true;
}

}  // namespace

void liberty_render()
{
    if (!g_installed || !hero_exists()) {
        return;
    }
    if (!find_original()) {
        static bool noted = false;
        if (!noted) {
            noted = true;
            log_line("mesh of the original statue: %08x with %u sections, own model waits", g_original.mesh, g_original.count);
        }
        return;
    }
    if (!g_model.tried) {
        g_model.tried = true;
        g_model.ready = create_model(g_original.mesh, g_original.count);
    }
    if (!g_model.ready) {
        show_original(true);
        return;
    }

    const auto at = hero_position();
    const bool near_enough = std::hypot(at.x - 200, at.z - 1700) < g_cfg.distance;
    if (!near_enough || !update_materials(g_original.mesh, g_original.count)) {
        show_original(true);
        return;
    }
    show_original(false);
    for (int i = 0; i < OBJECT_COUNT; ++i) {
        if (is_ship(i) && !g_cfg.ships) {
            continue;
        }
        const auto o = OBJECTS[i].origin;
        alignas(16) const float matrix[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {o.x, o.y, o.z, 1}};
        ccall<void>(0x00770360, &g_model.meshes[i], &matrix[0][0], 0u, 0u);
    }
}

// Meshes of the city, called by the game's own wds_render_manager::render
void __fastcall render_city(void *self, void *, void *view)
{
    reinterpret_cast<void(__fastcall *)(void *, void *, void *)>(0x0053D560)(self, nullptr, view);
    liberty_render();
}

void liberty_patch()
{
    using namespace modern_ini;
    if (get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    g_cfg.ships = get_int(SECTION, "Ships", 1) != 0;
    g_cfg.landmark = get_int(SECTION, "Landmark", 1) != 0;
    g_cfg.lights = get_int(SECTION, "NightLights", 1) != 0;
    g_cfg.smooth = get_int(SECTION, "SmoothNormals", 1) != 0;
    g_cfg.swing = get_int(SECTION, "SwingAssist", 1) != 0;
    g_cfg.distance = std::clamp(get_float(SECTION, "Distance", 1800), 300.0f, 6000.0f);
    g_cfg.test_key = parse_key(get_string(SECTION, "TestKey", "0"));

    constexpr uint8_t LINE[] = {0x83, 0xEC, 0x50, 0x53, 0x8B, 0x5C, 0x24, 0x5C, 0x56, 0x57};
    constexpr uint8_t SPHERE[] = {0x83, 0xEC, 0x50, 0xD9, 0x44, 0x24, 0x58, 0x53, 0xD8, 0x1D};
    constexpr uint8_t EXIT[] = {0x6A, 0xFF, 0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x68, 0xDE, 0xE5, 0x83, 0x00};
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t ENTRY[] = {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04, 0x85, 0xC0};
    if (!bytes_match(0x00533260, LINE, sizeof(LINE)) || !bytes_match(0x005333C0, SPHERE, sizeof(SPHERE)) ||
        !bytes_match(0x006944D0, EXIT, sizeof(EXIT)) || !bytes_match(0x00436930, ENTRY, sizeof(ENTRY)) ||
        mem<uint8_t>(0x00538552) != 0xE8 || call_target(0x00538552) != 0x00532FF0 || mem<uint8_t>(0x005385B4) != 0xE8 ||
        call_target(0x005385B4) != 0x00532FF0 || mem<uint8_t>(0x0054B403) != 0xE8 || call_target(0x0054B403) != 0x0053D560) {
        log_line("unexpected code, Liberty Island stays as it was");
        return;
    }

    g_line = trampoline<line_t>(0x00533260, 8);
    g_sphere = trampoline<sphere_t>(0x005333C0, 7);
    g_exit = trampoline<exit_function_t>(0x006944D0, 8);
    if (g_line == nullptr || g_sphere == nullptr || g_exit == nullptr) {
        return;
    }
    build_nodes();
    REDIRECT(0x0054B403, render_city);
    SET_JUMP(0x00533260, query_line);
    SET_JUMP(0x005333C0, query_sphere);
    SET_JUMP(0x006944D0, engage_water_exit);
    REDIRECT(0x00538552, find_glass_house);
    REDIRECT(0x005385B4, find_glass_house);
    // stack size, call of the stack helper, then the switch for the search
    constexpr uint8_t SWING[] = {0xB8, 0x7C, 0x14, 0x00, 0x00, 0xE8, 0xA6, 0xBF, 0x39, 0x00, 0xA0, 0xD0, 0xF4, 0x91, 0x00};
    if (g_cfg.swing || g_cfg.log) {
        if (!bytes_match(0x00486280, SWING, sizeof(SWING))) {
            unexpected("additional swing points", 0x00486280);
        } else if (g_find_swing = trampoline<find_swing_t>(0x00486280, 10); g_find_swing != nullptr) {
            SET_JUMP(0x00486280, find_swing);
            log_line("search for swing points connected at 0x00486280, additional points %s", g_cfg.swing ? "on" : "off");
        }
    }
    if (g_cfg.test_key != 0 && bytes_match(0x005D70B1, STEP, sizeof(STEP))) {
        g_original_step = reinterpret_cast<step_t>(call_target(0x005D70B8));
        REDIRECT(0x005D70B8, game_step);
    }
    g_installed = true;
    g_painter = CreateThread(nullptr, 0, paint_thread, nullptr, 0, nullptr);
    g_saves = install_saves();
    g_landmark = g_saves && install_landmark();
    log_line("on: %d boxes, ships %s, landmark %s, savegames %s", g_node_count, g_cfg.ships ? "yes" : "no", g_landmark && g_cfg.landmark ? "yes" : "no",
             g_saves ? "yes" : "no");
}

namespace liberty {

bool has_island()
{
    return g_installed;
}

bool visited()
{
    return g_progress.visited || !g_saves;
}

const map_picture_t *map_picture()
{
    static map_picture_t s_picture = MAP_AREA;
    static bool s_tried = false;
    if (g_installed && !s_tried && device() != nullptr) {
        s_tried = true;
        s_picture.texture = create_map();
        log_line("picture for the map %s", s_picture.texture != nullptr ? "created" : "could not be created");
    }
    return s_picture.texture != nullptr ? &s_picture : nullptr;
}

bool has_landmark()
{
    return g_landmark && g_cfg.landmark;
}

bool landmark_found()
{
    return g_progress.found;
}

IDirect3DTexture9 *landmark_picture(bool icon)
{
    if (!g_photos_read && device() != nullptr) {
        g_photos_read = true;
        g_photos[0] = read_photo("torch.dds");
        g_photos[1] = read_photo("torch_icon.dds");
    }
    if (g_photos[icon ? 1 : 0] != nullptr) {
        return g_photos[icon ? 1 : 0];
    }
    if (g_picture == nullptr) {
        g_picture = create_picture();
    }
    return g_picture;
}

}  // namespace liberty

void reload::liberty()
{
    g_cfg.swing = modern_ini::get_int("Liberty", "SwingAssist", 1) != 0;
    g_cfg.distance = std::clamp(modern_ini::get_float("Liberty", "Distance", 1800), 300.0f, 6000.0f);
}
