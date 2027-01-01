// See menu_canvas.h

#include "menu_canvas.h"

#include "menu_speed.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <tuple>

namespace menu_canvas {

namespace {

constexpr DWORD FORMAT = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;
constexpr uint32_t MAX_SHAPES = 16000;  // per call, 16 bit indices
constexpr size_t MAX_TEXTS = 128;
constexpr int DOT_SIZE = 64;
constexpr float DOT_RADIUS = 30.0f;  // inside the dot texture

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

bool same(float a, float b)
{
    return std::abs(a - b) < 1.0e-4f;
}

using text_key = std::tuple<std::wstring, int, int>;

struct canvas_t {
    IDirect3DDevice9 *device = nullptr;
    IDirect3DTexture9 *dot = nullptr;  // white circle, its centre is used for plain shapes
    IDirect3DIndexBuffer9 *indices = nullptr;
    std::vector<uint16_t> index_data;
    std::map<text_key, text_image> texts;
    std::vector<mesh *> meshes;
    mesh immediate;
    uint32_t frame = 0;

    // between begin and end
    IDirect3DStateBlock9 *states = nullptr;
    D3DVIEWPORT9 viewport{};
    DWORD tracked[3]{};
};

// Never destroyed: the device may be gone when the process ends.
canvas_t &canvas()
{
    static auto *instance = new canvas_t{};
    return *instance;
}

// look.cpp follows these through SetRenderState, a state block does not pass by there.
constexpr D3DRENDERSTATETYPE TRACKED[3]{D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ALPHABLENDENABLE};

IDirect3DTexture9 *create_texture(IDirect3DDevice9 *device, int width, int height, int levels)
{
    IDirect3DTexture9 *texture = nullptr;
    if (FAILED(IDirect3DDevice9_CreateTexture(device, static_cast<UINT>(width), static_cast<UINT>(height),
                                              static_cast<UINT>(levels), 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture,
                                              nullptr))) {
        return nullptr;
    }

    return texture;
}

IDirect3DTexture9 *create_dot(IDirect3DDevice9 *device)
{
    constexpr int LEVELS = 5;
    auto *texture = create_texture(device, DOT_SIZE, DOT_SIZE, LEVELS);
    for (int level = 0; texture != nullptr && level < LEVELS; ++level) {
        const int size = DOT_SIZE >> level;
        const auto scale = static_cast<float>(1 << level);
        D3DLOCKED_RECT locked{};
        if (FAILED(IDirect3DTexture9_LockRect(texture, static_cast<UINT>(level), &locked, nullptr, 0))) {
            release(texture);
            break;
        }

        for (int y = 0; y < size; ++y) {
            auto *row = static_cast<uint8_t *>(locked.pBits) + y * locked.Pitch;
            for (int x = 0; x < size; ++x) {
                const float half = static_cast<float>(size) * 0.5f;
                const float distance =
                    std::hypot(static_cast<float>(x) + 0.5f - half, static_cast<float>(y) + 0.5f - half) - DOT_RADIUS / scale;
                const uint32_t value = static_cast<uint32_t>(std::clamp(0.5f - distance, 0.0f, 1.0f) * 255.0f + 0.5f) << 24 |
                                       0x00FFFFFF;
                std::memcpy(row + x * 4, &value, sizeof(value));
            }
        }

        IDirect3DTexture9_UnlockRect(texture, static_cast<UINT>(level));
    }

    return texture;
}

bool create_indices(IDirect3DDevice9 *device)
{
    auto &c = canvas();
    if (c.index_data.empty()) {
        c.index_data.reserve(MAX_SHAPES * 6);
        for (uint32_t i = 0; i < MAX_SHAPES; ++i) {
            for (const uint32_t corner : {0u, 1u, 2u, 2u, 1u, 3u}) {
                c.index_data.push_back(static_cast<uint16_t>(i * 4 + corner));
            }
        }
    }

    const auto bytes = static_cast<UINT>(c.index_data.size() * sizeof(uint16_t));
    void *data = nullptr;
    if (FAILED(IDirect3DDevice9_CreateIndexBuffer(device, bytes, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED,
                                                  &c.indices, nullptr)) ||
        FAILED(IDirect3DIndexBuffer9_Lock(c.indices, 0, 0, &data, 0))) {
        release(c.indices);
        return false;
    }

    std::memcpy(data, c.index_data.data(), bytes);
    IDirect3DIndexBuffer9_Unlock(c.indices);
    return true;
}

void drop_everything()
{
    auto &c = canvas();
    for (auto *m : c.meshes) {
        release(m->buffer);
        m->built_width = 0.0f;
    }

    for (auto &[key, image] : c.texts) {
        release(image.texture);
    }

    c.texts.clear();
    release(c.indices);
    release(c.dot);
    c.device = nullptr;
}

bool prepare(IDirect3DDevice9 *device)
{
    auto &c = canvas();
    if (c.device != device) {
        if (c.device != nullptr) {
            drop_everything();
        }
        c.device = device;
    }

    if (c.dot == nullptr) {
        c.dot = create_dot(device);
    }

    return c.dot != nullptr && (c.indices != nullptr || create_indices(device));
}

void flush()
{
    auto &c = canvas();
    auto &m = c.immediate;
    for (const auto &batch : m.batches) {
        IDirect3DDevice9_SetTexture(c.device, 0, reinterpret_cast<IDirect3DBaseTexture9 *>(batch.texture));
        for (uint32_t done = 0; done < batch.count;) {
            const uint32_t shapes = std::min(batch.count - done, MAX_SHAPES);
            IDirect3DDevice9_DrawIndexedPrimitiveUP(c.device, D3DPT_TRIANGLELIST, 0, shapes * 4, shapes * 2,
                                                    c.index_data.data(), D3DFMT_INDEX16,
                                                    m.vertices.data() + (batch.first + done) * 4, sizeof(vertex));
            done += shapes;
        }
    }

    m.vertices.clear();
    m.batches.clear();
}

vertex *add_shape(mesh *to, IDirect3DTexture9 *texture)
{
    auto &m = to != nullptr ? *to : canvas().immediate;
    if (m.batches.empty() || m.batches.back().texture != texture) {
        m.batches.push_back({texture, static_cast<uint32_t>(m.vertices.size() / 4), 0});
    }

    ++m.batches.back().count;
    m.vertices.resize(m.vertices.size() + 4);
    return m.vertices.data() + m.vertices.size() - 4;
}

void plain_quad(mesh *to, point a, point b, point c, point d, color ca, color cb, color cc, color cd)
{
    auto *v = add_shape(to, canvas().dot);
    v[0] = {a.x, a.y, 0.0f, ca, 0.5f, 0.5f};
    v[1] = {b.x, b.y, 0.0f, cb, 0.5f, 0.5f};
    v[2] = {c.x, c.y, 0.0f, cc, 0.5f, 0.5f};
    v[3] = {d.x, d.y, 0.0f, cd, 0.5f, 0.5f};
}

int CALLBACK font_found(const LOGFONTW *, const TEXTMETRICW *, DWORD, LPARAM found)
{
    *reinterpret_cast<bool *>(found) = true;
    return 0;
}

bool font_exists(HDC dc, const wchar_t *name)
{
    LOGFONTW font{};
    font.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(font.lfFaceName, name, LF_FACESIZE);
    bool found = false;
    EnumFontFamiliesExW(dc, &font, font_found, reinterpret_cast<LPARAM>(&found), 0);
    return found;
}

struct font_choice {
    const wchar_t *name;
    int weight;
};

font_choice find_font(HDC dc, face f)
{
    static constexpr font_choice TITLE[]{{L"Bahnschrift Condensed", FW_BOLD}, {L"Arial Narrow", FW_BOLD}, {L"Segoe UI", FW_BOLD}};
    static constexpr font_choice TEXT[]{
        {L"Bahnschrift SemiBold", FW_SEMIBOLD}, {L"Bahnschrift", FW_SEMIBOLD}, {L"Segoe UI", FW_SEMIBOLD}};
    for (const auto &choice : f == face::title ? TITLE : TEXT) {
        if (font_exists(dc, choice.name)) {
            return choice;
        }
    }

    return {L"Arial", FW_BOLD};
}

HFONT create_font(HDC dc, int size, face f)
{
    static const font_choice s_fonts[2]{find_font(dc, face::title), find_font(dc, face::text)};
    const auto &choice = s_fonts[f == face::title ? 0 : 1];
    return CreateFontW(-size, 0, 0, 0, choice.weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, choice.name);
}

bool render_text(IDirect3DDevice9 *device, const std::wstring &string, int size, face f, text_image &out)
{
    const HDC dc = CreateCompatibleDC(nullptr);
    if (dc == nullptr) {
        return false;
    }

    const HFONT font = create_font(dc, size, f);
    const HGDIOBJ old_font = font != nullptr ? SelectObject(dc, font) : nullptr;
    const auto length = static_cast<int>(string.size());

    SIZE extent{};
    TEXTMETRICW metrics{};
    bool ok = font != nullptr && GetTextExtentPoint32W(dc, string.c_str(), length, &extent) != 0 &&
              GetTextMetricsW(dc, &metrics) != 0 && extent.cx > 0;
    if (ok) {
        out.size = size;
        out.pad = std::max(4, size / 8);
        out.width = static_cast<float>(extent.cx);
        out.baseline = static_cast<float>(out.pad + metrics.tmAscent);
        out.texture_width = std::min(4096L, extent.cx + out.pad * 2);
        out.texture_height = std::min(4096L, extent.cy + out.pad * 2);

        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = out.texture_width;
        info.bmiHeader.biHeight = -out.texture_height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;

        void *bits = nullptr;
        const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        ok = bitmap != nullptr;
        if (ok) {
            const HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
            const auto count = static_cast<size_t>(out.texture_width) * static_cast<size_t>(out.texture_height);
            std::memset(bits, 0, count * 4);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            ok = TextOutW(dc, out.pad, out.pad, string.c_str(), length) != 0;
            GdiFlush();

            D3DLOCKED_RECT locked{};
            out.texture = ok ? create_texture(device, out.texture_width, out.texture_height, 1) : nullptr;
            ok = out.texture != nullptr && SUCCEEDED(IDirect3DTexture9_LockRect(out.texture, 0, &locked, nullptr, 0));
            if (ok) {
                const auto *source = static_cast<const uint8_t *>(bits);
                for (int y = 0; y < out.texture_height; ++y) {
                    auto *row = static_cast<uint8_t *>(locked.pBits) + y * locked.Pitch;
                    for (int x = 0; x < out.texture_width; ++x) {
                        const uint8_t *from = source + (static_cast<size_t>(y) * out.texture_width + x) * 4;
                        const uint32_t value = static_cast<uint32_t>(from[1]) << 24 | 0x00FFFFFF;
                        std::memcpy(row + x * 4, &value, sizeof(value));
                    }
                }
                IDirect3DTexture9_UnlockRect(out.texture, 0);
            } else {
                release(out.texture);
            }

            SelectObject(dc, old_bitmap);
            DeleteObject(bitmap);
        }
    }

    if (font != nullptr) {
        SelectObject(dc, old_font);
        DeleteObject(font);
    }

    DeleteDC(dc);
    return ok;
}

void set_states(IDirect3DDevice9 *device, float width, float height)
{
    static constexpr struct {
        D3DRENDERSTATETYPE state;
        DWORD value;
    } STATES[]{{D3DRS_ZENABLE, FALSE},
               {D3DRS_ZWRITEENABLE, FALSE},
               {D3DRS_ALPHABLENDENABLE, TRUE},
               {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
               {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
               {D3DRS_BLENDOP, D3DBLENDOP_ADD},
               {D3DRS_SEPARATEALPHABLENDENABLE, FALSE},
               {D3DRS_ALPHATESTENABLE, FALSE},
               {D3DRS_STENCILENABLE, FALSE},
               {D3DRS_CULLMODE, D3DCULL_NONE},
               {D3DRS_FILLMODE, D3DFILL_SOLID},
               {D3DRS_SHADEMODE, D3DSHADE_GOURAUD},
               {D3DRS_SCISSORTESTENABLE, FALSE},
               {D3DRS_CLIPPLANEENABLE, 0},
               {D3DRS_FOGENABLE, FALSE},
               {D3DRS_LIGHTING, FALSE},
               {D3DRS_COLORVERTEX, TRUE},
               {D3DRS_SPECULARENABLE, FALSE},
               {D3DRS_VERTEXBLEND, D3DVBF_DISABLE},
               {D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE},
               {D3DRS_WRAP0, 0},
               {D3DRS_SRGBWRITEENABLE, FALSE},
               {D3DRS_COLORWRITEENABLE, 15}};
    for (const auto &[state, value] : STATES) {
        IDirect3DDevice9_SetRenderState(device, state, value);
    }

    static constexpr struct {
        DWORD stage;
        D3DTEXTURESTAGESTATETYPE state;
        DWORD value;
    } STAGES[]{{0, D3DTSS_COLOROP, D3DTOP_MODULATE},
               {0, D3DTSS_COLORARG1, D3DTA_TEXTURE},
               {0, D3DTSS_COLORARG2, D3DTA_DIFFUSE},
               {0, D3DTSS_ALPHAOP, D3DTOP_MODULATE},
               {0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
               {0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE},
               {0, D3DTSS_RESULTARG, D3DTA_CURRENT},
               {0, D3DTSS_TEXCOORDINDEX, 0},
               {0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE},
               {1, D3DTSS_COLOROP, D3DTOP_SELECTARG1},
               {1, D3DTSS_COLORARG1, D3DTA_CURRENT},
               {1, D3DTSS_ALPHAOP, D3DTOP_MODULATE},
               {1, D3DTSS_ALPHAARG1, D3DTA_CURRENT},
               {1, D3DTSS_ALPHAARG2, D3DTA_TFACTOR},
               {1, D3DTSS_RESULTARG, D3DTA_CURRENT},
               {2, D3DTSS_COLOROP, D3DTOP_DISABLE},
               {2, D3DTSS_ALPHAOP, D3DTOP_DISABLE}};
    for (const auto &[stage, state, value] : STAGES) {
        IDirect3DDevice9_SetTextureStageState(device, stage, state, value);
    }

    static constexpr struct {
        D3DSAMPLERSTATETYPE state;
        DWORD value;
    } SAMPLER[]{{D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP},
                {D3DSAMP_MINFILTER, D3DTEXF_LINEAR},   {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR},
                {D3DSAMP_MIPFILTER, D3DTEXF_LINEAR},   {D3DSAMP_MIPMAPLODBIAS, 0},
                {D3DSAMP_MAXMIPLEVEL, 0},              {D3DSAMP_SRGBTEXTURE, FALSE}};
    for (const auto &[state, value] : SAMPLER) {
        IDirect3DDevice9_SetSamplerState(device, 0, state, value);
    }

    IDirect3DDevice9_SetTexture(device, 1, nullptr);
    IDirect3DDevice9_SetVertexShader(device, nullptr);
    IDirect3DDevice9_SetPixelShader(device, nullptr);
    IDirect3DDevice9_SetFVF(device, FORMAT);
    IDirect3DDevice9_SetStreamSourceFreq(device, 0, 1);

    D3DMATRIX identity{};
    identity._11 = identity._22 = identity._33 = identity._44 = 1.0f;
    IDirect3DDevice9_SetTransform(device, D3DTS_VIEW, &identity);

    // Pixel centres of Direct3D 9 lie on whole numbers.
    D3DMATRIX projection = identity;
    projection._11 = 2.0f / width;
    projection._22 = -2.0f / height;
    projection._41 = -1.0f - 1.0f / width;
    projection._42 = 1.0f + 1.0f / height;
    IDirect3DDevice9_SetTransform(device, D3DTS_PROJECTION, &projection);

    const D3DVIEWPORT9 view{0, 0, static_cast<DWORD>(width), static_cast<DWORD>(height), 0.0f, 1.0f};
    IDirect3DDevice9_SetViewport(device, &view);
}

}  // namespace

int64_t g_begun = 0;  // for the measurement

bool begin(IDirect3DDevice9 *device, float &width, float &height)
{
    g_begun = menu_speed::begin();
    auto &c = canvas();
    if (device == nullptr || IDirect3DDevice9_TestCooperativeLevel(device) != D3D_OK || !prepare(device)) {
        return false;
    }

    IDirect3DSurface9 *target = nullptr;
    D3DSURFACE_DESC desc{};
    if (FAILED(IDirect3DDevice9_GetRenderTarget(device, 0, &target)) || FAILED(IDirect3DSurface9_GetDesc(target, &desc))) {
        release(target);
        return false;
    }

    release(target);
    width = static_cast<float>(desc.Width);
    height = static_cast<float>(desc.Height);

    for (size_t i = 0; i < std::size(TRACKED); ++i) {
        IDirect3DDevice9_GetRenderState(device, TRACKED[i], &c.tracked[i]);
    }

    IDirect3DDevice9_GetViewport(device, &c.viewport);
    if (FAILED(IDirect3DDevice9_CreateStateBlock(device, D3DSBT_ALL, &c.states))) {
        c.states = nullptr;
        return false;
    }

    ++c.frame;
    set_states(device, width, height);
    set_transform(0.0f, 0.0f, 1.0f);
    return true;
}

void end()
{
    auto &c = canvas();
    if (c.states == nullptr) {
        return;
    }

    flush();
    IDirect3DStateBlock9_Apply(c.states);
    release(c.states);
    IDirect3DDevice9_SetViewport(c.device, &c.viewport);
    for (size_t i = 0; i < std::size(TRACKED); ++i) {
        IDirect3DDevice9_SetRenderState(c.device, TRACKED[i], c.tracked[i]);
    }

    // Texts no longer in use, the oldest first
    while (c.texts.size() > MAX_TEXTS) {
        const auto oldest = std::min_element(c.texts.begin(), c.texts.end(), [](const auto &a, const auto &b) {
            return a.second.used < b.second.used;
        });
        release(oldest->second.texture);
        c.texts.erase(oldest);
    }

    menu_speed::part("drawing the menu", g_begun);
}

void set_transform(float x, float y, float alpha)
{
    flush();
    auto *device = canvas().device;
    D3DMATRIX world{};
    world._11 = world._22 = world._33 = world._44 = 1.0f;
    world._41 = x;
    world._42 = y;
    IDirect3DDevice9_SetTransform(device, D3DTS_WORLD, &world);
    IDirect3DDevice9_SetRenderState(device, D3DRS_TEXTUREFACTOR, fade(0xFFFFFFFF, alpha));
}

void rectangle(mesh *to, float x0, float y0, float x1, float y1, color c)
{
    plain_quad(to, {x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}, c, c, c, c);
}

void gradient(mesh *to, const point (&p)[4], const color (&c)[4])
{
    plain_quad(to, p[0], p[1], p[2], p[3], c[0], c[1], c[2], c[3]);
}

void polygon(mesh *to, const point *points, int count, color c)
{
    constexpr int LIMIT = 200;
    if (count < 3 || count > LIMIT) {
        return;
    }

    float area = 0.0f;
    for (int i = 0; i < count; ++i) {
        const auto &a = points[i];
        const auto &b = points[(i + 1) % count];
        area += a.x * b.y - b.x * a.y;
    }

    const float side = area > 0.0f ? 1.0f : -1.0f;
    const auto normal = [&](int i) {
        const auto &a = points[(i + count) % count];
        const auto &b = points[(i + 1) % count];
        const float length = std::max(std::hypot(b.x - a.x, b.y - a.y), 0.0001f);
        return point{(b.y - a.y) / length * side, (a.x - b.x) / length * side};
    };

    // Half a pixel to both sides of the edge
    point inner[LIMIT];
    point outer[LIMIT];
    for (int i = 0; i < count; ++i) {
        const auto n0 = normal(i - 1);
        const auto n1 = normal(i);
        const float dot_product = std::max(1.0f + n0.x * n1.x + n0.y * n1.y, 0.35f);
        const float x = (n0.x + n1.x) / dot_product * 0.5f;
        const float y = (n0.y + n1.y) / dot_product * 0.5f;
        inner[i] = {points[i].x - x, points[i].y - y};
        outer[i] = {points[i].x + x, points[i].y + y};
    }

    for (int i = 1; i + 1 < count; i += 2) {
        const auto &last = inner[std::min(i + 2, count - 1)];
        plain_quad(to, inner[0], inner[i], last, inner[i + 1], c, c, c, c);
    }

    const color clear = c & 0x00FFFFFF;
    for (int i = 0; i < count; ++i) {
        const int next = (i + 1) % count;
        plain_quad(to, inner[i], inner[next], outer[i], outer[next], c, c, clear, clear);
    }
}

void rounded(mesh *to, float x0, float y0, float x1, float y1, float radius, color c)
{
    constexpr int STEPS = 8;
    radius = std::min({radius, (x1 - x0) * 0.5f, (y1 - y0) * 0.5f});
    const point centers[4]{{x1 - radius, y1 - radius}, {x0 + radius, y1 - radius}, {x0 + radius, y0 + radius}, {x1 - radius, y0 + radius}};
    point points[4 * (STEPS + 1)];
    int count = 0;
    for (int corner = 0; corner < 4; ++corner) {
        for (int i = 0; i <= STEPS; ++i) {
            const float angle = (static_cast<float>(corner) + static_cast<float>(i) / STEPS) * 1.5707963f;
            points[count++] = {centers[corner].x + std::cos(angle) * radius, centers[corner].y + std::sin(angle) * radius};
        }
    }

    polygon(to, points, count, c);
}

void line(mesh *to, point a, point b, float width, color c)
{
    const float length = std::max(std::hypot(b.x - a.x, b.y - a.y), 0.0001f);
    const float x = -(b.y - a.y) / length * width * 0.5f;
    const float y = (b.x - a.x) / length * width * 0.5f;
    const point points[4]{{a.x + x, a.y + y}, {b.x + x, b.y + y}, {b.x - x, b.y - y}, {a.x - x, a.y - y}};
    polygon(to, points, 4, c);
}

void dot(mesh *to, float x, float y, float radius, color c)
{
    const float half = radius * (static_cast<float>(DOT_SIZE) * 0.5f / DOT_RADIUS);
    auto *v = add_shape(to, canvas().dot);
    v[0] = {x - half, y - half, 0.0f, c, 0.0f, 0.0f};
    v[1] = {x + half, y - half, 0.0f, c, 1.0f, 0.0f};
    v[2] = {x - half, y + half, 0.0f, c, 0.0f, 1.0f};
    v[3] = {x + half, y + half, 0.0f, c, 1.0f, 1.0f};
}

void picture(IDirect3DTexture9 *texture, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1,
             color c)
{
    if (texture == nullptr) {
        return;
    }

    auto *v = add_shape(nullptr, texture);
    v[0] = {x0, y0, 0.0f, c, u0, v0};
    v[1] = {x1, y0, 0.0f, c, u1, v0};
    v[2] = {x0, y1, 0.0f, c, u0, v1};
    v[3] = {x1, y1, 0.0f, c, u1, v1};
}

void textured(IDirect3DTexture9 *texture, const vertex (&corners)[4])
{
    std::copy(std::begin(corners), std::end(corners), add_shape(nullptr, texture));
}

IDirect3DDevice9 *device()
{
    return canvas().device;
}

bool needs_build(mesh &m, float width, float height, float key)
{
    if (m.buffer != nullptr && same(m.built_width, width) && same(m.built_height, height) &&
        same(m.built_key, key)) {
        return false;
    }

    release(m.buffer);
    m.vertices.clear();
    m.batches.clear();
    m.built_width = width;
    m.built_height = height;
    m.built_key = key;
    return true;
}

void draw_static(mesh &m)
{
    auto &c = canvas();
    flush();
    if (m.buffer == nullptr) {
        const auto bytes = static_cast<UINT>(m.vertices.size() * sizeof(vertex));
        void *data = nullptr;
        if (bytes == 0 ||
            FAILED(IDirect3DDevice9_CreateVertexBuffer(c.device, bytes, D3DUSAGE_WRITEONLY, FORMAT, D3DPOOL_MANAGED,
                                                       &m.buffer, nullptr)) ||
            FAILED(IDirect3DVertexBuffer9_Lock(m.buffer, 0, 0, &data, 0))) {
            release(m.buffer);
            return;
        }

        std::memcpy(data, m.vertices.data(), bytes);
        IDirect3DVertexBuffer9_Unlock(m.buffer);
        std::vector<vertex>{}.swap(m.vertices);
        if (std::find(c.meshes.begin(), c.meshes.end(), &m) == c.meshes.end()) {
            c.meshes.push_back(&m);
        }
    }

    IDirect3DDevice9_SetStreamSource(c.device, 0, m.buffer, 0, sizeof(vertex));
    IDirect3DDevice9_SetIndices(c.device, c.indices);
    for (const auto &batch : m.batches) {
        IDirect3DDevice9_SetTexture(c.device, 0, reinterpret_cast<IDirect3DBaseTexture9 *>(batch.texture));
        for (uint32_t done = 0; done < batch.count;) {
            const uint32_t shapes = std::min(batch.count - done, MAX_SHAPES);
            IDirect3DDevice9_DrawIndexedPrimitive(c.device, D3DPT_TRIANGLELIST, static_cast<INT>((batch.first + done) * 4), 0,
                                                  shapes * 4, 0, shapes * 2);
            done += shapes;
        }
    }
}

const text_image *text(const std::wstring &string, float size, face f)
{
    auto &c = canvas();
    const int pixels = std::clamp(static_cast<int>(size + 0.5f), 6, 400);
    if (string.empty()) {
        return nullptr;
    }

    auto [it, created] = c.texts.try_emplace(text_key{string, pixels, static_cast<int>(f)});
    if (created) {
        render_text(c.device, string, pixels, f, it->second);  // an empty entry is not tried again
    }

    it->second.used = c.frame;
    return it->second.texture != nullptr ? &it->second : nullptr;
}

float text_width(const std::wstring &string, float size, face f)
{
    static auto *s_widths = new std::map<text_key, float>{};
    const int pixels = std::clamp(static_cast<int>(size + 0.5f), 6, 400);
    if (s_widths->size() > 1000) {
        s_widths->clear();
    }

    const auto [it, created] = s_widths->try_emplace(text_key{string, pixels, static_cast<int>(f)}, 0.0f);
    if (created) {
        const HDC dc = CreateCompatibleDC(nullptr);
        const HFONT font = dc != nullptr ? create_font(dc, pixels, f) : nullptr;
        if (font != nullptr) {
            const HGDIOBJ old_font = SelectObject(dc, font);
            SIZE extent{};
            if (GetTextExtentPoint32W(dc, string.c_str(), static_cast<int>(string.size()), &extent) != 0) {
                it->second = static_cast<float>(extent.cx);
            }
            SelectObject(dc, old_font);
            DeleteObject(font);
        }
        if (dc != nullptr) {
            DeleteDC(dc);
        }
    }

    return it->second;
}

void draw_text(const text_image *image, float x, float baseline, float scale, float slant, color c)
{
    if (image == nullptr) {
        return;
    }

    if (same(scale, 1.0f) && same(slant, 0.0f)) {
        x = std::floor(x + 0.5f);
    }

    if (same(scale, 1.0f)) {
        baseline = std::floor(baseline + 0.5f);
    }

    const float left = x - static_cast<float>(image->pad) * scale;
    const float right = left + static_cast<float>(image->texture_width) * scale;
    const float up = image->baseline * scale;
    const float down = (static_cast<float>(image->texture_height) - image->baseline) * scale;
    auto *v = add_shape(nullptr, image->texture);
    v[0] = {left + up * slant, baseline - up, 0.0f, c, 0.0f, 0.0f};
    v[1] = {right + up * slant, baseline - up, 0.0f, c, 1.0f, 0.0f};
    v[2] = {left - down * slant, baseline + down, 0.0f, c, 0.0f, 1.0f};
    v[3] = {right - down * slant, baseline + down, 0.0f, c, 1.0f, 1.0f};
}

color fade(color c, float alpha)
{
    const float value = static_cast<float>(c >> 24) * std::clamp(alpha, 0.0f, 1.0f);
    return (c & 0x00FFFFFF) | static_cast<uint32_t>(value + 0.5f) << 24;
}

}  // namespace menu_canvas
