#include "hidden.h"

#include "look_scene.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace hidden {

counters g_count;

namespace {

constexpr uint32_t SLOTS = 4096;       // questions on their way, a power of two
constexpr uint32_t MOST = 900;         // per picture
constexpr int EMPTY_ANSWERS = 9;       // until a figure counts as hidden, more than the eight offsets of the picture in look_temporal
constexpr uint32_t STAY_MS = 350;      // a figure that was seen stays at least this long
constexpr uint32_t OLD = 10;           // pictures, an older answer says nothing
constexpr float MARGIN = 1.0f;         // metres around the figure
constexpr float EDGE = 6.0f;           // metres, the nearest edge something comes out from behind
constexpr float MOST_MARGIN = 25.0f;

enum state_t : uint8_t { UNKNOWN, WAITS, DONE };

struct slot_t {
    IDirect3DQuery9 *query = nullptr;
    uint32_t number = 0;
    uint32_t picture = 0;
    DWORD points = 0;
    state_t state = UNKNOWN;
    bool test = false;
};

struct box_t {
    float corners[8][3];  // relative to the camera
};

slot_t g_slots[SLOTS];
uint32_t g_next = 1;    // number of the next question
uint32_t g_first = 1;   // the oldest one without an answer
uint32_t g_drawn = 1;   // up to here they were given to the graphics card
std::vector<box_t> g_boxes;  // from g_drawn on
IDirect3DVertexBuffer9 *g_vertices = nullptr;
IDirect3DIndexBuffer9 *g_indices = nullptr;
bool g_failed = false;

bool g_on = false;
bool g_test = false;
uint32_t g_picture = 100;
uint32_t g_epoch = 1;
uint32_t g_now = 0;
int64_t g_last = 0;
float g_eye[3]{};
float g_speed = 0;
float g_spread = 0;     // margin per metre of distance
uint8_t g_phase = 0;

slot_t &slot_of(uint32_t number)
{
    return g_slots[number % SLOTS];
}

int64_t ticks()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

// Answers arrive in the order of the questions
void collect()
{
    while (g_first != g_drawn) {
        auto &slot = slot_of(g_first);
        DWORD points = 0;
        const HRESULT result = slot.query->lpVtbl->GetData(slot.query, &points, sizeof(points), 0);
        if (result == S_FALSE) {
            break;
        }
        slot.state = result == S_OK ? DONE : UNKNOWN;
        slot.points = points;
        if (slot.test && result == S_OK && points > 0) {
            ++g_count.late;
            g_count.late_points += static_cast<int>(points);
            g_count.late_most = std::max(g_count.late_most, static_cast<int>(points));
        }
        ++g_first;
    }
}

void forget_questions()
{
    for (; g_first != g_next; ++g_first) {
        slot_of(g_first).state = UNKNOWN;
    }
    g_drawn = g_next;
    g_boxes.clear();
    ++g_epoch;
}

// A question about a box that stands on the ground. 0: no room
uint32_t add(const float *at, float fx, float fz, float half_length, float half_width, float bottom, float top, bool test)
{
    if (g_boxes.size() >= MOST || g_next - g_first >= SLOTS - 1) {
        return 0;
    }
    auto &box = g_boxes.emplace_back();
    for (int i = 0; i < 8; ++i) {
        const float along = (i & 1) != 0 ? half_length : -half_length;
        const float side = (i & 2) != 0 ? half_width : -half_width;
        box.corners[i][0] = at[0] - g_eye[0] + fx * along + fz * side;
        box.corners[i][1] = at[1] - g_eye[1] + ((i & 4) != 0 ? top : bottom);
        box.corners[i][2] = at[2] - g_eye[2] + fz * along - fx * side;
    }
    auto &slot = slot_of(g_next);
    slot.number = g_next;
    slot.picture = g_picture;
    slot.state = WAITS;
    slot.test = test;
    ++g_count.asked;
    return g_next++;
}

struct vertex {
    float place[4];
    float unused[2];
};

bool create(IDirect3DDevice9 *dev, const IDirect3DDevice9Vtbl &original)
{
    if (g_vertices != nullptr && g_indices != nullptr) {
        return true;
    }
    if (g_failed) {
        return false;
    }
    g_failed = true;
    static constexpr uint16_t CUBE[36] = {0, 1, 3, 0, 3, 2, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4,
                                          2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 3, 7, 1, 7, 5};
    void *data = nullptr;
    if (FAILED(original.CreateVertexBuffer(dev, MOST * 8 * sizeof(vertex), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT,
                                           &g_vertices, nullptr)) ||
        FAILED(original.CreateIndexBuffer(dev, sizeof(CUBE), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT,
                                          &g_indices, nullptr)) ||
        FAILED(g_indices->lpVtbl->Lock(g_indices, 0, 0, &data, D3DLOCK_DISCARD))) {
        release();
        g_failed = true;
        return false;
    }
    std::memcpy(data, CUBE, sizeof(CUBE));
    g_indices->lpVtbl->Unlock(g_indices);
    g_failed = false;
    return true;
}

}  // namespace

void begin(bool on, const float *eye, bool test)
{
    const int64_t start = ticks();
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    const double seconds = g_last == 0 ? 1.0 : static_cast<double>(start - g_last) / static_cast<double>(frequency.QuadPart);
    g_last = start;
    g_now = GetTickCount();
    g_test = test;
    ++g_picture;
    if (g_drawn != g_next || on != g_on) {  // the last picture was not one of the world
        forget_questions();
    }
    g_on = on;
    if (!on) {
        return;
    }
    collect();

    float way = 0;
    for (int i = 0; i < 3; ++i) {
        way += (eye[i] - g_eye[i]) * (eye[i] - g_eye[i]);
        g_eye[i] = eye[i];
    }
    way = std::sqrt(way);
    if (way > 10.0f || seconds > 0.5) {
        ++g_epoch;
    }
    const float speed = way / static_cast<float>(std::clamp(seconds, 0.002, 0.5));
    g_speed = speed > g_speed ? speed : g_speed + (speed - g_speed) * 0.1f;
    const float delay = static_cast<float>(std::clamp(seconds * 3.5, 0.03, 0.08));
    g_spread = std::min(g_speed * delay / EDGE, 0.25f);
    ++g_count.pictures;
    g_count.ticks += ticks() - start;
}

bool behind(sight &s, const float *at, float forward_x, float forward_z, float half_length, float half_width, float height,
            float distance)
{
    if (!g_on) {
        return false;
    }
    if (s.epoch != g_epoch || g_picture - s.called > 2) {
        s.phase = s.phase == 0 ? static_cast<uint8_t>(++g_phase | 0x80) : s.phase;
        s.epoch = g_epoch;
        s.waiting = s.empty = 0;
        s.away = s.known = false;
        s.answered = g_picture;
        s.seen = g_now - STAY_MS;
    }
    s.called = g_picture;

    int used = 0;
    for (; used < s.waiting; ++used) {
        const auto &slot = slot_of(s.asked[used]);
        if (slot.number != s.asked[used] || slot.state == UNKNOWN) {
            s.away = false;
            s.empty = 0;
            continue;
        }
        if (slot.state == WAITS) {
            break;
        }
        s.answered = slot.picture;
        s.known = true;
        if (slot.points > 0) {
            s.away = false;
            s.empty = 0;
            s.seen = g_now;
        } else if (s.empty < 100) {
            ++s.empty;
        }
    }
    if (used > 0) {
        s.waiting = static_cast<uint8_t>(s.waiting - used);
        std::memmove(s.asked, s.asked + used, s.waiting * sizeof(s.asked[0]));
    }
    if (g_picture - s.answered > OLD) {
        s.away = false;
        s.empty = 0;
    } else if (s.empty >= EMPTY_ANSWERS && g_now - s.seen >= STAY_MS) {
        s.away = true;
    }

    const float margin = std::min(MARGIN + distance * g_spread, MOST_MARGIN);
    if (distance < margin + half_length + 10.0f) {
        s.away = false;
        return false;
    }
    // 5 and 7: with 4 or 8 every question of a figure would meet the same one of the eight offsets
    const uint32_t turn = g_picture + s.phase;
    const bool due = s.away ? g_speed > 0.3f || turn % 5 == 0 : s.empty > 0 || turn % 7 == 0 || (!s.known && s.waiting == 0);
    if (due && s.waiting < 4) {
        if (const uint32_t number = add(at, forward_x, forward_z, half_length + margin, half_width + margin, -0.5f, height + margin, false);
            number != 0) {
            s.asked[s.waiting++] = number;
        }
    }
    if (s.away) {
        ++g_count.away;
        if (g_test) {
            add(at, forward_x, forward_z, half_length, half_width, 0.3f, height, true);
        }
        return true;
    }
    ++g_count.shown;
    return false;
}

void ask(IDirect3DDevice9 *dev, const IDirect3DDevice9Vtbl &original, IDirect3DVertexShader9 *vertex_shader,
         IDirect3DPixelShader9 *pixel, const look_scene::camera &cam, const float *offset, IDirect3DSurface9 *target,
         IDirect3DSurface9 *depth)
{
    if (g_drawn == g_next || g_boxes.empty()) {
        return;
    }
    const int64_t start = ticks();
    void *data = nullptr;
    if (!create(dev, original) || FAILED(g_vertices->lpVtbl->Lock(g_vertices, 0, static_cast<UINT>(g_boxes.size() * 8 * sizeof(vertex)),
                                                                &data, D3DLOCK_DISCARD))) {
        forget_questions();
        return;
    }
    auto *out = static_cast<vertex *>(data);
    for (const auto &box : g_boxes) {
        for (const auto &p : box.corners) {
            float v[3];
            for (int k = 0; k < 3; ++k) {
                v[k] = p[0] * cam.rows[0][k] + p[1] * cam.rows[1][k] + p[2] * cam.rows[2][k];
            }
            *out++ = {{v[0] / cam.tan_x + offset[0] * v[2], v[1] / cam.tan_y + offset[1] * v[2], (v[2] - cam.near_z) * cam.depth, v[2]}, {}};
        }
    }
    g_vertices->lpVtbl->Unlock(g_vertices);

    original.SetRenderTarget(dev, 0, target);
    original.SetDepthStencilSurface(dev, depth);
    for (const auto &[state, value] : {std::pair{D3DRS_ZENABLE, DWORD{TRUE}}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL},
                                       {D3DRS_ALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
                                       {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FILLMODE, D3DFILL_SOLID},
                                       {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_COLORWRITEENABLE, 0}, {D3DRS_SLOPESCALEDEPTHBIAS, 0},
                                       {D3DRS_DEPTHBIAS, 0}}) {
        original.SetRenderState(dev, state, value);
    }
    original.SetFVF(dev, D3DFVF_XYZW | D3DFVF_TEX1);
    original.SetVertexShader(dev, vertex_shader);
    original.SetPixelShader(dev, pixel);
    original.SetStreamSourceFreq(dev, 0, 1);
    original.SetStreamSource(dev, 0, g_vertices, 0, sizeof(vertex));
    original.SetIndices(dev, g_indices);
    for (INT i = 0; g_drawn != g_next; ++i) {
        auto &slot = slot_of(g_drawn);
        if (slot.query == nullptr && FAILED(original.CreateQuery(dev, D3DQUERYTYPE_OCCLUSION, &slot.query))) {
            slot.query = nullptr;
            forget_questions();
            break;
        }
        slot.query->lpVtbl->Issue(slot.query, D3DISSUE_BEGIN);
        original.DrawIndexedPrimitive(dev, D3DPT_TRIANGLELIST, i * 8, 0, 8, 0, 12);
        slot.query->lpVtbl->Issue(slot.query, D3DISSUE_END);
        ++g_drawn;
    }
    g_boxes.clear();
    g_count.ticks += ticks() - start;
}

void release()
{
    forget_questions();
    for (auto &slot : g_slots) {
        if (slot.query != nullptr) {
            slot.query->lpVtbl->Release(slot.query);
            slot.query = nullptr;
        }
    }
    if (g_vertices != nullptr) {
        g_vertices->lpVtbl->Release(g_vertices);
        g_vertices = nullptr;
    }
    if (g_indices != nullptr) {
        g_indices->lpVtbl->Release(g_indices);
        g_indices = nullptr;
    }
    g_failed = false;
}

}  // namespace hidden
