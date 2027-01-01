// Colour and shape of the webs of Spider-Man.
//
// The game has no choice for this: every costume, the black suit too, brings the same bytes of the same few pictures
// (spideywebstring for all lines, fx_webtile around enemies ...), always drawn with white. So the pictures decide, and
// all of them pass one function when they are set for drawing: 0x007754B0. If a web of the player comes along there, a
// copy in another colour is set instead. Nothing in the memory of the game is changed, so nothing becomes stale when a
// pack is unloaded. A copy is made once, when a web is seen for the first time after the colour was changed. It is as
// large as the picture it comes from: about 1 MB for all of them together.
//
// Shapes other than "original" replace the picture by a drawing of the mod: webs/<shape>/<name>.web. It has only brightness, edge and
// alpha, the colour is mixed in here. The edge is a thin line around the web: violet light around dark webs at night, ink around
// white ones by day. The drawing of a line is twice as long as that of the game, so the tube is told to repeat it half as often.
// That, a little more width and the slow life of the symbiote are set only while the tube draws itself and taken back at once:
// length, points and everything the game calculates with stay untouched. Memory: 3 MB for a line or a corner, 1.4 MB for the others.
// A drawing is read and coloured by a helper thread and handed to Direct3D in small portions over some pictures of the game. Until it
// is complete the web keeps the look it had, so a new colour, shape or time of day never makes the game wait.
#include "web_style.h"

#include "controller_ini.h"
#include "daytime.h"
#include "ini_store.h"
#include "ini_text.h"
#include "language.h"
#include "look_hdr.h"
#include "settings_reload.h"
#include "suits.h"
#include "utility.h"
#include "web_color.h"

#include "modapi/mod_loader.h"

#include "../ngl.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace web_style {
namespace {

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

struct style_t {
    const char *id;
    language::phrase name;
    const web_color::paint *paint;  // null = the pictures of the game
};

// [0] depends on the costume
constexpr style_t STYLES[] = {
    {"auto", words<"AUTOMATIC", "AUTOMATIQUE", "AUTOMATISCH", "AUTOMÁTICO", "AUTOMATICO">, nullptr},
    {"white", words<"WHITE", "BLANCHE", "WEISS", "BLANCA", "BIANCA">, nullptr},
    {"black", words<"BLACK", "NOIRE", "SCHWARZ", "NEGRA", "NERA">, &web_color::BLACK},
    {"red", words<"RED", "ROUGE", "ROT", "ROJA", "ROSSA">, &web_color::RED},
    {"gold", words<"GOLD", "DORÉE", "GOLD", "DORADA", "DORATA">, &web_color::GOLD},
    {"green", words<"NEON GREEN", "VERT NÉON", "NEONGRÜN", "VERDE NEÓN", "VERDE NEON">, &web_color::GREEN},
    {"violet", words<"VIOLET", "VIOLETTE", "VIOLETT", "VIOLETA", "VIOLA">, &web_color::VIOLET},
};
constexpr int STYLE_COUNT = static_cast<int>(std::size(STYLES));
enum { AUTO, WHITE };
constexpr int BLACK = 2, VIOLET = STYLE_COUNT - 1;

// Suits of the symbiote: nearly black with a violet light, in this game it is violet rather than black. Any other suit can say it itself: Webs=violet in its suit.ini
constexpr const char *SYMBIOTE_SUITS[] = {"usm_blacksuit", "classic_black", "webbed_black", "symbiote", "black_suit", "spectacular_black"};
// These too are symbiotes, but not violet ones. Any suit can say its shape itself: WebShape=symbiote
constexpr const char *LIVING_SUITS[] = {"anti_venom", "miles_king_in_black"};

struct shape_entry {
    const char *id;
    language::phrase name;
};
// In the order of the switch; [0] depends on the costume, the others are shape_t + 1
constexpr shape_entry SHAPES[] = {
    {"auto", words<"AUTOMATIC", "AUTOMATIQUE", "AUTOMATISCH", "AUTOMÁTICO", "AUTOMATICO">},
    {"original", words<"ORIGINAL", "D'ORIGINE", "ORIGINAL", "ORIGINAL", "ORIGINALE">},
    {"classic", words<"CLASSIC", "CLASSIQUE", "KLASSISCH", "CLÁSICA", "CLASSICA">},
    {"symbiote", words<"SYMBIOTE", "SYMBIOTE", "SYMBIONT", "SIMBIONTE", "SIMBIONTE">},
    {"organic", words<"ORGANIC", "ORGANIQUE", "ORGANISCH", "ORGÁNICA", "ORGANICA">},
};
constexpr int SHAPE_COUNT = static_cast<int>(std::size(SHAPES));
constexpr const char *id_of(shape_t shape) { return SHAPES[static_cast<int>(shape) + 1].id; }

// Webs of other mods: webs\<id>\web.ini. With drawings (*.web) it is one more shape, with Body= one more colour. It moves and lies like
// the shape named in Like=, and a drawing that is missing is taken from there
struct own_web {
    std::string id;
    std::string name;
    shape_t like = shape_t::classic;
    bool drawn = false;
    bool coloured = false;
    web_color::paint paint{};
};
std::vector<own_web> g_own;  // filled once at the start, the pointers into it stay
std::vector<int> g_own_shapes, g_own_colors;

const own_web *own_shape(int i) { return i < SHAPE_COUNT ? nullptr : &g_own[static_cast<size_t>(g_own_shapes[static_cast<size_t>(i - SHAPE_COUNT)])]; }
const own_web *own_color(int i) { return i < STYLE_COUNT ? nullptr : &g_own[static_cast<size_t>(g_own_colors[static_cast<size_t>(i - STYLE_COUNT)])]; }
int shape_count() { return SHAPE_COUNT + static_cast<int>(g_own_shapes.size()); }
int style_count() { return STYLE_COUNT + static_cast<int>(g_own_colors.size()); }
const char *shape_id(int i) { const auto *own = own_shape(i); return own != nullptr ? own->id.c_str() : SHAPES[i % SHAPE_COUNT].id; }
const char *style_id(int i) { const auto *own = own_color(i); return own != nullptr ? own->id.c_str() : STYLES[i % STYLE_COUNT].id; }
const char *shape_name(int i) { const auto *own = own_shape(i); return own != nullptr ? own->name.c_str() : SHAPES[i % SHAPE_COUNT].name.get(); }
const char *style_name(int i) { const auto *own = own_color(i); return own != nullptr ? own->name.c_str() : STYLES[i % STYLE_COUNT].name.get(); }
const web_color::paint *style_paint(int i) { const auto *own = own_color(i); return own != nullptr ? &own->paint : STYLES[i % STYLE_COUNT].paint; }

// What decides how a web looks in this picture
struct look_t {
    const web_color::paint *paint = nullptr;  // null = the picture as it is
    int color = WHITE;  // for its name
    shape_t shape = shape_t::original;
    const own_web *own = nullptr;  // drawing of another mod, "shape" is then the one it is like
    int night = 0;                 // 0..NIGHTS, for the edge

    bool same(const look_t &other) const { return paint == other.paint && shape == other.shape && own == other.own && night == other.night; }
};
constexpr int NIGHTS = 3;

// Pictures of webs, by the hash of their name. The black and white silhouettes of the end of mission 7 and the symbol
// of webbed enemies in the HUD are not among them.
struct picture_t {
    uint32_t hash;
    const char *name;
    nglTexture copy;  // only what 0x007754B0 reads
    IDirect3DTexture9 *texture;
    bool wanted;    // made in advance, the others when they are seen for the first time (story)
    bool failed;    // there is none in the look "made", the picture of the game is drawn
    look_t made{};  // look of "texture", older than g_now while the new one is being prepared
};
picture_t g_pictures[] = {
    {0x611E7083, "spideywebstring", {}, nullptr, true, false},   // all lines
    {0x5EF799B8, "fx_web_shot", {}, nullptr, true, false},       // splat in a corner
    {0x6C5DAA21, "fx_websplatb", {}, nullptr, true, false},      // splat on walls and the ground
    {0x9E12DAA9, "fx_webtile", {}, nullptr, true, false},        // around enemies
    {0x9E122B1D, "fx_websack", {}, nullptr, false, false},        // around the Rhino, cutscene
    {0x84EC8145, "spideywebstringb", {}, nullptr, false, false},  // thick lines
    {0x84EC8146, "spideywebstringc", {}, nullptr, false, false},
};

bool g_installed = false;
bool g_log = false;
int g_chosen = AUTO;
int g_chosen_shape = 0;
look_t g_now;  // look of this picture
bool g_moves = true;
uint32_t g_frame = 0xFFFFFFFF;

bool g_enemy_web = false;  // picture of stage 0

using set_texture_t = void(__cdecl *)(uint32_t, nglTexture *, uint32_t, int);
set_texture_t g_original = nullptr;

void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Webs] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

int find_style(const std::string &id)
{
    for (int i = 0; i < style_count(); ++i) {
        if (ini_text::same(id, style_id(i))) {
            return i;
        }
    }
    return -1;
}

int find_shape(const std::string &id)
{
    for (int i = 0; i < shape_count(); ++i) {
        if (ini_text::same(id, shape_id(i))) {
            return i;
        }
    }
    return -1;
}

template <size_t N>
bool is_one_of(const char *const (&list)[N], const std::string &id)
{
    return std::any_of(std::begin(list), std::end(list), [&](const char *one) { return id == one; });
}

// Everything a costume says about its webs. dark = as living mass its violet is nearly black
struct wish_t {
    int color = WHITE;
    bool dark = false;
    shape_t shape = shape_t::classic;
    const own_web *own = nullptr;
};

wish_t wish_of(const suits::suit_t &suit)
{
    wish_t wish;
    const bool white = is_one_of(LIVING_SUITS, suit.id);
    if (const int own = find_shape(suit.web_shape); own > 0) {
        wish.own = own_shape(own);
        wish.shape = wish.own != nullptr ? wish.own->like : static_cast<shape_t>(own - 1);
    } else if (white || is_one_of(SYMBIOTE_SUITS, suit.id)) {
        wish.shape = shape_t::symbiote;
    }
    if (const int own = find_style(suit.webs); own > AUTO) {
        wish.color = own;
    } else if (wish.shape == shape_t::symbiote && !white) {
        wish.color = VIOLET;
        wish.dark = true;
    }
    return wish;
}

wish_t wish_of_costume()
{
    const auto &worn = suits::wearing(suits::SPIDER);
    if (worn.id.empty()) {
        // The black suit of the game without an entry in mods\suits
        const auto world = mem<uint32_t>(0x0095C770);
        const auto *figure = world != 0 ? mem<const char *>(world + 0x3E8) : nullptr;
        return figure != nullptr && _strnicmp(figure, "usm_blacksuit", 13) == 0 ? wish_t{VIOLET, true, shape_t::symbiote, nullptr} : wish_t{};
    }
    static uint32_t s_changes = 0;
    static wish_t s_wish;
    if (s_changes != worn.changes) {
        s_changes = worn.changes;
        const auto *suit = suits::find(suits::SPIDER, worn.id);
        s_wish = suit != nullptr ? wish_of(*suit) : wish_t{};
        log_line("%s: %s, %s", worn.id.c_str(), style_id(s_wish.color), s_wish.own != nullptr ? s_wish.own->id.c_str() : id_of(s_wish.shape));
    }
    return s_wish;
}

look_t look_of(wish_t wish)
{
    look_t look;
    look.own = g_chosen_shape == 0 ? wish.own : own_shape(g_chosen_shape);
    look.shape = look.own != nullptr ? look.own->like : g_chosen_shape == 0 ? wish.shape : static_cast<shape_t>(g_chosen_shape - 1);
    // The automatic colour follows the shape the player has chosen. Only a symbiote costume keeps its own as living mass
    if (const bool living = look.shape == shape_t::symbiote; living != (wish.shape == shape_t::symbiote)) {
        wish.color = living ? VIOLET : WHITE;
        wish.dark = living;
    }
    const int color = g_chosen == AUTO ? wish.color : g_chosen;
    look.color = color;
    look.paint = style_paint(color);
    // The colour that belongs to a drawing of its own, unless the costume or the player names another
    if (g_chosen == AUTO && look.own != nullptr && look.own->coloured && (wish.color == WHITE || wish.dark)) {
        look.color = find_style(look.own->id);
        look.paint = &look.own->paint;
        return look;
    }
    if (look.shape == shape_t::original) {
        if (color == WHITE) {
            look.paint = &web_color::SPLAT_WHITE;  // lines and splats, the pictures of the game are grey green
        }
        return look;
    }
    const bool mass = look.shape == shape_t::symbiote;
    if (color == WHITE) {
        look.paint = mass ? &web_color::LIVING_WHITE : &web_color::WHITE;
    } else if (mass && look.paint == &web_color::BLACK) {
        look.paint = &web_color::LIVING_BLACK;
    } else if (mass && g_chosen == AUTO && wish.dark) {
        look.paint = &web_color::DARK;
        look.color = BLACK;
    }
    return look;
}

// In steps, so that the pictures are not made anew all the time while it gets dark
int night_step()
{
    static int s_step = 0;
    const auto &day = daytime::now();
    const float dark = std::clamp(day.night + 0.35f * day.rain + 0.4f * day.weights[3], 0.0f, 1.0f) * NIGHTS;
    if (std::fabs(dark - static_cast<float>(s_step)) > 0.65f) {
        s_step = static_cast<int>(dark + 0.5f);
    }
    return s_step;
}

// Once in a picture
void update()
{
    // As Venom or Carnage the webs belong to somebody else.
    g_now = suits::playing() != suits::SPIDER ? look_t{} : look_of(wish_of_costume());
    g_now.night = g_now.shape == shape_t::original ? 0 : night_step();
}

// ---- drawings of the mod

struct drawing_t {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t levels = 0;
    std::vector<uint8_t> data;
};

constexpr size_t DRAWING_HEAD = 16;  // "WEB1", width, height, levels

size_t plane_size(uint32_t w, uint32_t h)
{
    return static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4) * 8;
}

bool read_drawing(const std::string &path, drawing_t &to)
{
    FILE *file = path.empty() ? nullptr : std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    if (size > static_cast<long>(DRAWING_HEAD) && size < 16 * 1024 * 1024) {
        to.data.resize(static_cast<size_t>(size));
        if (std::fread(to.data.data(), 1, to.data.size(), file) != to.data.size()) {
            to.data.clear();
        }
    }
    std::fclose(file);
    if (to.data.empty() || std::memcmp(to.data.data(), "WEB1", 4) != 0) {
        return false;
    }
    std::memcpy(&to.width, to.data.data() + 4, 4);
    std::memcpy(&to.height, to.data.data() + 8, 4);
    std::memcpy(&to.levels, to.data.data() + 12, 4);
    if (to.width == 0 || to.height == 0 || to.width > 4096 || to.height > 4096 || to.levels == 0 || to.levels > 13) {
        return false;
    }
    size_t need = DRAWING_HEAD;
    for (uint32_t i = 0; i < to.levels; ++i) {
        need += 3 * plane_size(std::max(to.width >> i, 1u), std::max(to.height >> i, 1u));
    }
    return need == to.data.size();
}

// 16 values of a block: two ends and six steps between them, or four steps, 0 and 255 (as the alpha of DXT5)
void read_block(const uint8_t *block, uint8_t (&out)[16])
{
    const int a = block[0];
    const int b = block[1];
    int step[8] = {a, b};
    for (int i = 1; i < 7; ++i) {
        step[i + 1] = a > b ? ((7 - i) * a + i * b + 3) / 7 : i < 5 ? ((5 - i) * a + i * b + 2) / 5 : i == 5 ? 0 : 255;
    }
    uint64_t bits = 0;
    std::memcpy(&bits, block + 2, 6);
    for (int i = 0; i < 16; ++i, bits >>= 3) {
        out[i] = static_cast<uint8_t>(step[bits & 7]);
    }
}

constexpr uint32_t EDGES = 16;

// Colour of every brightness, with every strength of the edge. far_away = 0..1, for the small levels of a line: the light of a dark one is
// brighter there, and the ink around a white one goes, it would only make it grey
std::vector<uint32_t> mix_colors(const look_t &look, float far_away)
{
    const auto &p = *look.paint;
    const float body = web_color::luminance(p.body);
    const float night = static_cast<float>(look.night) / NIGHTS;
    const bool dark = body < 0.45f && p.body[0] < p.body[2];  // black and violet, red is seen by itself
    const bool white = body > 0.75f && p.body[2] > 0.7f;
    const bool living = look.shape == shape_t::symbiote;
    const float strength = dark ? 0.12f * (1 - far_away) + (0.88f + 0.12f * far_away) * night : white ? 0.6f * (1 - night) * (1 - (living ? 0.5f : 0.85f) * far_away) : 0.0f;
    const float edge[3] = {dark ? 0.56f + 0.12f * far_away : p.ink[0], dark ? 0.50f + 0.10f * far_away : p.ink[1], dark ? 1.0f : p.ink[2]};
    const float depth = dark ? 1 - 0.5f * std::max(far_away * 1.5f - 0.5f, 0.0f) * (1 - night) : 1;  // by day a far dark line is seen as ink against the walls
    std::vector<uint32_t> colors(256 * EDGES);
    for (uint32_t e = 0; e < EDGES; ++e) {
        const float share = strength * static_cast<float>(e) / (EDGES - 1);
        for (uint32_t tone = 0; tone < 256; ++tone) {
            float rgb[3];
            web_color::mix(p, static_cast<float>(tone) / 255 * depth, rgb);
            uint32_t value = 0;
            for (int i = 0; i < 3; ++i) {
                value = value << 8 | static_cast<uint32_t>((rgb[i] + (edge[i] - rgb[i]) * share) * 255 + 0.5f);
            }
            colors[e * 256 + tone] = value;
        }
    }
    return colors;
}

// All levels behind each other, as A8R8G8B8
void paint(const drawing_t &from, const look_t &look, std::vector<uint32_t> &to)
{
    size_t size = 0;
    for (uint32_t level = 0; level < from.levels; ++level) {
        size += static_cast<size_t>(std::max(from.width >> level, 1u)) * std::max(from.height >> level, 1u);
    }
    to.resize(size);
    const bool line = from.height == from.width * 8;
    const uint8_t *data = from.data.data() + DRAWING_HEAD;
    uint32_t *pixels = to.data();
    for (uint32_t level = 0; level < from.levels; ++level) {
        const auto colors = mix_colors(look, line ? std::min(static_cast<float>(level) / 3, 1.0f) : 0.0f);
        const uint32_t w = std::max(from.width >> level, 1u);
        const uint32_t h = std::max(from.height >> level, 1u);
        const size_t plane = plane_size(w, h);
        const uint8_t *block = data;
        for (uint32_t y = 0; y < h; y += 4) {
            for (uint32_t x = 0; x < w; x += 4, block += 8) {
                uint8_t tone[16], rim[16], alpha[16];
                read_block(block, tone);
                read_block(block + plane, rim);
                read_block(block + 2 * plane, alpha);
                for (uint32_t i = 0; i < 16; ++i) {
                    const uint32_t px = x + (i & 3);
                    const uint32_t py = y + (i >> 2);
                    if (px < w && py < h) {
                        pixels[py * w + px] = static_cast<uint32_t>(alpha[i]) << 24 | colors[(rim[i] >> 4) * 256u + tone[i]];
                    }
                }
            }
        }
        data += 3 * plane;
        pixels += static_cast<size_t>(w) * h;
    }
}

// ---- one drawing at a time: the helper thread reads and paints it, then the game takes it over in portions

int64_t now_ticks()
{
    LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    return ticks.QuadPart;
}

// The difference first: Direct3D lets the game calculate with few digits, large numbers in ms would be rounded to 16 ms
double ms_since(int64_t begin)
{
    LARGE_INTEGER second;
    QueryPerformanceFrequency(&second);
    return static_cast<double>(now_ticks() - begin) * 1000.0 / static_cast<double>(second.QuadPart);
}

struct job_t {
    // Written before the thread starts, or by the thread; the game reads the results only after the thread has ended
    HANDLE thread = nullptr;
    picture_t *picture = nullptr;
    look_t look;
    std::string path;
    std::vector<uint32_t> pixels;
    uint32_t width = 0, height = 0, levels = 0;
    bool painted = false;
    double thread_ms = 0;
    // Only the game
    IDirect3DTexture9 *texture = nullptr;
    uint32_t level = 0, row = 0;
    size_t place = 0;
    int portions = 0;
    int rest = 0;            // pictures of the game until the next job, they still belong to the measurement
    double longest = 0;      // of the portions
    double longest_gap = 0;  // between two pictures of the game
};
job_t g_job;
double g_usual_gap = 0;

DWORD WINAPI paint_thread(void *)
{
    auto &job = g_job;
    const int64_t begin = now_ticks();
    drawing_t drawing;
    job.painted = read_drawing(job.path, drawing);
    if (job.painted) {
        paint(drawing, job.look, job.pixels);
        job.width = drawing.width;
        job.height = drawing.height;
        job.levels = drawing.levels;
    }
    job.thread_ms = ms_since(begin);
    return 0;
}

void finish(IDirect3DTexture9 *texture)
{
    auto &p = *g_job.picture;
    if (p.texture != nullptr) {
        IDirect3DTexture9_Release(p.texture);  // Direct3D keeps it as long as it is set
    }
    p.texture = texture;
    p.failed = texture == nullptr;
    p.made = g_job.look;
    g_job.texture = nullptr;
    g_job.pixels = {};
    g_job.rest = 3;
}

// The next portion. At most 512 KB, that is well below a millisecond
void take_over()
{
    constexpr size_t PORTION = 128 * 1024;  // pixels
    auto &job = g_job;
    if (!job.painted) {
        finish(nullptr);
        return;
    }
    if (job.texture == nullptr) {
        auto *dev = mem<IDirect3DDevice9 *>(0x00971F94);
        if (dev == nullptr || FAILED(IDirect3DDevice9_CreateTexture(dev, job.width, job.height, job.levels, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                                                    &job.texture, nullptr))) {
            job.texture = nullptr;
            finish(nullptr);
        }
        return;
    }
    for (size_t left = PORTION; left > 0 && job.level < job.levels;) {
        const uint32_t w = std::max(job.width >> job.level, 1u);
        const uint32_t h = std::max(job.height >> job.level, 1u);
        const uint32_t rows = std::min(h - job.row, static_cast<uint32_t>(left / w));
        if (rows == 0) {
            return;
        }
        const RECT part{0, static_cast<LONG>(job.row), static_cast<LONG>(w), static_cast<LONG>(job.row + rows)};
        D3DLOCKED_RECT to{};
        if (FAILED(IDirect3DTexture9_LockRect(job.texture, job.level, &to, &part, 0))) {
            IDirect3DTexture9_Release(job.texture);
            finish(nullptr);
            return;
        }
        for (uint32_t y = 0; y < rows; ++y) {
            std::memcpy(static_cast<uint8_t *>(to.pBits) + y * static_cast<uint32_t>(to.Pitch), &job.pixels[job.place], w * 4);
            job.place += w;
        }
        IDirect3DTexture9_UnlockRect(job.texture, job.level);
        left -= static_cast<size_t>(rows) * w;
        job.row += rows;
        if (job.row == h) {
            job.row = 0;
            ++job.level;
        }
    }
    if (job.level == job.levels) {
        finish(job.texture);
    }
}

void begin_job(picture_t &picture)
{
    g_job = {};
    g_job.picture = &picture;
    g_job.look = g_now;
    const auto file = std::string{"\\"} + picture.name + ".web";
    g_job.path = g_now.own != nullptr ? mod_loader::find_file("webs\\" + g_now.own->id + file) : std::string{};
    if (g_job.path.empty()) {
        g_job.path = mod_loader::find_file(std::string{"webs\\"} + id_of(g_now.shape) + file);
    }
    g_job.thread = CreateThread(nullptr, 0, paint_thread, nullptr, CREATE_SUSPENDED, nullptr);
    if (g_job.thread == nullptr) {
        finish(nullptr);
        return;
    }
    SetThreadPriority(g_job.thread, THREAD_PRIORITY_BELOW_NORMAL);
    ResumeThread(g_job.thread);
}

// Once in a picture of the game
void work()
{
    static int64_t s_last = now_ticks();
    const double gap = ms_since(s_last);
    const int64_t begin = now_ticks();
    s_last = begin;

    auto &job = g_job;
    if (job.picture == nullptr) {
        g_usual_gap += (std::min(gap, 100.0) - g_usual_gap) * 0.05;
        if (g_now.paint == nullptr || g_now.shape == shape_t::original) {
            return;
        }
        const auto next = std::find_if(std::begin(g_pictures), std::end(g_pictures), [](const picture_t &p) {
            return p.wanted && !((p.texture != nullptr || p.failed) && p.made.same(g_now));
        });
        if (next == std::end(g_pictures)) {
            return;
        }
        begin_job(*next);
        job.longest = ms_since(begin);
        return;
    }
    job.longest_gap = std::max(job.longest_gap, gap);
    if (job.rest > 0) {
        if (--job.rest == 0) {
            log_line("%s, %s in %s, night %d: %s; helper %.1f ms, game %d portions, longest %.2f ms; longest picture %.1f ms, usual %.1f ms",
                     job.picture->name, id_of(job.look.shape), style_id(job.look.color), job.look.night,
                     job.picture->failed ? "NOT made" : "made", job.thread_ms, job.portions, job.longest, job.longest_gap, g_usual_gap);
            job.picture = nullptr;
        }
        return;
    }
    if (job.thread != nullptr) {
        if (WaitForSingleObject(job.thread, 0) != WAIT_OBJECT_0) {
            return;
        }
        CloseHandle(job.thread);
        job.thread = nullptr;
    }
    ++job.portions;
    take_over();
    job.longest = std::max(job.longest, ms_since(begin));
}

void once_in_a_picture()
{
    if (const auto frame = mem<uint32_t>(0x00972904); frame != g_frame) {
        g_frame = frame;
        update();
        work();
    }
}

IDirect3DTexture9 *colored_copy(IDirect3DTexture9 *source, const web_color::paint &paint, const char *&problem)
{
    auto *dev = mem<IDirect3DDevice9 *>(0x00971F94);
    D3DSURFACE_DESC desc{};
    problem = "no picture";
    if (dev == nullptr || source == nullptr || FAILED(IDirect3DTexture9_GetLevelDesc(source, 0, &desc)) || !is_managed_pool(desc.Pool)) {
        return nullptr;
    }
    problem = "unknown format";
    const bool dxt1 = desc.Format == D3DFMT_DXT1;
    const bool raw = desc.Format == D3DFMT_A8R8G8B8;
    if (!dxt1 && !raw && desc.Format != D3DFMT_DXT3 && desc.Format != D3DFMT_DXT5) {
        return nullptr;
    }
    problem = "no memory";
    const DWORD levels = IDirect3DTexture9_GetLevelCount(source);
    IDirect3DTexture9 *copy = nullptr;
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, desc.Width, desc.Height, levels, 0, desc.Format, D3DPOOL_MANAGED, &copy, nullptr))) {
        return nullptr;
    }

    const UINT step = raw ? 4 : dxt1 ? 8 : 16;
    const UINT color = raw || dxt1 ? 0 : 8;
    float gain = 1.3f;
    for (DWORD level = 0; level < levels; ++level) {
        D3DLOCKED_RECT from{};
        D3DLOCKED_RECT to{};
        IDirect3DTexture9_GetLevelDesc(source, level, &desc);
        const bool readable = SUCCEEDED(IDirect3DTexture9_LockRect(source, level, &from, nullptr, D3DLOCK_READONLY));
        const bool writable = readable && SUCCEEDED(IDirect3DTexture9_LockRect(copy, level, &to, nullptr, 0));
        if (writable) {
            const UINT rows = raw ? desc.Height : (desc.Height + 3) / 4;
            const UINT bytes = (raw ? desc.Width : (desc.Width + 3) / 4) * step;
            for (UINT y = 0; y < rows; ++y) {
                std::memcpy(static_cast<uint8_t *>(to.pBits) + y * static_cast<UINT>(to.Pitch),
                            static_cast<const uint8_t *>(from.pBits) + y * static_cast<UINT>(from.Pitch), bytes);
            }
            // Read from the copy, its memory is not slower
            const auto each = [&](auto &&action) {
                for (UINT y = 0; y < rows; ++y) {
                    auto *row = static_cast<uint8_t *>(to.pBits) + y * static_cast<UINT>(to.Pitch);
                    for (UINT x = 0; x < bytes; x += step) {
                        action(row + x + color);
                    }
                }
            };
            if (raw) {
                each([&](uint8_t *pixel) {
                    float rgb[3];
                    web_color::mix(paint, (0.3f * pixel[2] + 0.55f * pixel[1] + 0.15f * pixel[0]) / 255 * gain, rgb);
                    for (int i = 0; i < 3; ++i) {
                        pixel[2 - i] = static_cast<uint8_t>(rgb[i] * 255 + 0.5f);
                    }
                });
            } else {
                if (level == 0) {
                    web_color::histogram bright;
                    each([&](uint8_t *block) { bright.add(block, dxt1); });
                    gain = bright.gain();
                }
                each([&](uint8_t *block) { web_color::change_block(block, dxt1, paint, gain); });
            }
            IDirect3DTexture9_UnlockRect(copy, level);
        }
        if (readable) {
            IDirect3DTexture9_UnlockRect(source, level);
        }
        if (!writable) {
            problem = "not readable";
            IDirect3DTexture9_Release(copy);
            return nullptr;
        }
    }
    return copy;
}

// The picture in the colours of the mod: small, and only made when the player changes something
void color_original(picture_t &p, const nglTexture &texture)
{
    const char *problem = "";
    auto *copy = colored_copy(texture.DXTexture, *g_now.paint, problem);
    if (p.texture != nullptr) {
        IDirect3DTexture9_Release(p.texture);
    }
    p.texture = copy;
    p.failed = copy == nullptr;
    p.made = g_now;
    log_line("%s, original in %s: %s", p.name, style_id(g_now.color), p.failed ? problem : "made");
}

// What is drawn for a web now, null = the picture of the game. The thick lines of the story come late, until then the usual one is used
const picture_t *shown(const picture_t &p)
{
    if (g_now.paint == nullptr) {
        return nullptr;
    }
    if (p.texture != nullptr) {
        return &p;
    }
    const bool thick_line = &p >= &g_pictures[5];
    return thick_line && !p.failed && g_now.shape != shape_t::original && g_pictures[0].texture != nullptr ? &g_pictures[0] : nullptr;
}

nglTexture *instead_of(nglTexture *texture)
{
    const auto it = std::find_if(std::begin(g_pictures), std::end(g_pictures),
                                 [hash = mem<uint32_t>(reinterpret_cast<uint32_t>(&texture->FileName))](const picture_t &p) { return p.hash == hash; });
    if (it == std::end(g_pictures) || g_now.paint == nullptr) {
        return texture;
    }
    static const picture_t *s_seen[std::size(g_pictures)];
    if (auto &seen = s_seen[it - std::begin(g_pictures)]; seen == nullptr) {
        seen = it;
        log_line("%s is drawn for the first time", it->name);
    }
    if (g_now.shape != shape_t::original) {
        it->wanted = true;
    } else if (!it->made.same(g_now) || (it->texture == nullptr && !it->failed)) {
        color_original(*it, *texture);
    }
    const auto *from = shown(*it);
    if (from == nullptr) {
        return texture;
    }
    it->copy = *texture;
    it->copy.DXTexture = from->texture;
    it->copy.field_48 = nullptr;  // no palette
    return &it->copy;
}

bool is_readable(const void *address, size_t size)
{
    MEMORY_BASIC_INFORMATION info{};
    if (reinterpret_cast<uint32_t>(address) < 0x10000 || VirtualQuery(address, &info, sizeof(info)) == 0 || info.State != MEM_COMMIT ||
        (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
        return false;
    }
    return reinterpret_cast<uint32_t>(address) + size <= reinterpret_cast<uint32_t>(info.BaseAddress) + info.RegionSize;
}

// Net for textures that refer to others: format 16 with a list of frames, 17 with the picture behind its palette. If
// the memory of such a texture was released or never filled, 0x007754B0 would read any address. A pair that was good
// once is not asked for again, there are only a few of them.
bool refers_to_a_texture(const nglTexture *texture)
{
    const void *next = nullptr;
    if ((texture->m_format & 0xFF) == 0x10) {
        const uint32_t count = texture->m_num_palettes;  // of the frames
        if (count == 0 || count > 1024) {
            return false;
        }
        const auto *entry = texture->Frames + mem<uint32_t>(0x0097383C) % count;
        if (!is_readable(entry, sizeof(*entry))) {
            return false;
        }
        next = *entry;
    } else {
        next = reinterpret_cast<const void *>(texture->m_num_palettes);
    }

    static const void *s_good[64][2];
    const auto key = reinterpret_cast<uint32_t>(next);
    auto &good = s_good[(key >> 4 ^ key >> 10) & 63];
    if (good[0] == texture && good[1] == next && next != nullptr) {
        return true;
    }
    if (!is_readable(next, 0x60)) {
        return false;
    }
    good[0] = texture;
    good[1] = next;
    return true;
}

void report_texture(const nglTexture *texture)
{
    static int s_count = 0;
    if (++s_count > 3) {
        return;
    }
    const bool before = g_log;
    g_log = true;
    log_line("texture %p of format %u refers to nothing readable (count %u, list %p), the default is drawn", static_cast<const void *>(texture),
             static_cast<unsigned>(texture->m_format & 0xFF), static_cast<unsigned>(texture->m_num_palettes), static_cast<const void *>(texture->Frames));
    g_log = before;
}

void __cdecl set_texture(uint32_t stage, nglTexture *texture, uint32_t filter, int mip)
{
    if (texture != nullptr && (texture->m_format & 0xFE) == 0x10 && !refers_to_a_texture(texture)) {
        report_texture(texture);
        texture = mem<nglTexture *>(0x00973838);
        if (texture == nullptr) {
            return;
        }
    }
    if (stage == 0) {
        g_enemy_web = texture != nullptr && mem<uint32_t>(reinterpret_cast<uint32_t>(&texture->FileName)) == g_pictures[3].hash;
    }
    // Formats 16 and 17 are lists of other pictures and pictures with a palette, no web is one.
    once_in_a_picture();
    if (texture != nullptr && (texture->m_format & 0xFE) != 0x10) {
        texture = instead_of(texture);
    }
    g_original(stage, texture, filter, mip);
}

// ---- lines: at every drawing a tube builds a flat band that faces the camera (0x005A5B10)

using render_t = void(__fastcall *)(uint32_t, void *, float);
render_t g_render_tube = nullptr;
render_t g_render_web = nullptr;

// The picture of a tube that shows a web of the player, null = another tube
const picture_t *line_of(uint32_t tube)
{
    constexpr uint32_t MATERIAL = 0xD0, NAME = 0x1C;
    const auto material = mem<uint32_t>(tube + MATERIAL);
    const auto *name = material != 0 ? mem<const uint32_t *>(material + NAME) : nullptr;  // hash of its picture
    if (name == nullptr) {
        return nullptr;
    }
    for (const int i : {0, 5, 6}) {
        if (g_pictures[i].hash == *name) {
            return &g_pictures[i];
        }
    }
    return nullptr;
}

void draw_line(render_t original, uint32_t tube, void *edx, float alpha)
{
    const auto *line = g_now.paint == nullptr || g_now.shape == shape_t::original ? nullptr : line_of(tube);
    line = line != nullptr ? shown(*line) : nullptr;
    // Without a drawing the picture of the game is seen, it keeps its own length
    if (line == nullptr || line->made.shape == shape_t::original) {
        original(tube, edx, alpha);
        return;
    }
    constexpr uint32_t SIDES = 0x74, READY = 0x78, TILES = 0xF8, START = 0x104;
    auto &tiles = mem<float>(tube + TILES);
    auto &start = mem<float>(tube + START);
    const float old_tiles = tiles;
    const float old_start = start;
    tiles *= 0.5f;

    float wide = 1.0f;
    if (line->made.shape == shape_t::symbiote) {
        wide = 1.22f;
        if (g_moves) {
            const float time = static_cast<float>(GetTickCount() % 600000u) * 0.001f;
            wide += 0.055f * std::sin(time * 2.4f) + 0.02f * std::sin(time * 5.3f + 1);
            start += std::fmod(time * 0.02f, 1.0f);  // the drops creep along
        }
    }
    // Places of the two sides: a list of x, y. The game makes it anew when the radius of the tube was changed
    struct list_t {
        float *values;
        uint32_t count;
    };
    const auto *sides = mem<uint8_t>(tube + READY) != 0 ? mem<const list_t *>(tube + SIDES) : nullptr;
    std::array<float, 8> kept{};
    const size_t count = sides != nullptr && sides->values != nullptr && sides->count * 2 <= kept.size() && wide > 1.0f ? sides->count * 2 : 0;
    for (size_t i = 0; i < count; ++i) {
        kept[i] = sides->values[i];
        sides->values[i] *= wide;
    }
    original(tube, edx, alpha);
    for (size_t i = 0; i < count; ++i) {
        sides->values[i] = kept[i];
    }
    tiles = old_tiles;
    start = old_start;
}

void __fastcall render_tube(uint32_t tube, void *edx, float alpha)
{
    draw_line(g_render_tube, tube, edx, alpha);
}

void __fastcall render_web(uint32_t tube, void *edx, float alpha)
{
    draw_line(g_render_web, tube, edx, alpha);
}

// Six digits, "" = not given
bool read_color(const char *path, const char *key, float (&to)[3])
{
    char text[32];
    unsigned value = 0;
    GetPrivateProfileStringA("Web", key, "", text, sizeof(text), path);
    if (std::sscanf(text, "%6x", &value) != 1) {
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        to[i] = static_cast<float>(value >> (16 - 8 * i) & 255) / 255;
    }
    return true;
}

void find_own()
{
    constexpr size_t MOST = 40;
    for (const auto &root : mod_loader::folders("webs")) {
        WIN32_FIND_DATAA found;
        const auto search = FindFirstFileA((root + "*").c_str(), &found);
        if (search == INVALID_HANDLE_VALUE) {
            continue;
        }
        do {
            const auto path = root + found.cFileName + "\\web.ini";
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
                continue;
            }
            own_web web;
            web.id = found.cFileName;
            const bool known = find_shape(web.id) >= 0 || find_style(web.id) >= 0 ||
                               std::any_of(g_own.begin(), g_own.end(), [&](const own_web &one) { return ini_text::same(one.id, web.id.c_str()); });
            if (known || g_own.size() >= MOST) {
                log_line("%s is left out: the name is taken, or there are too many", path.c_str());
                continue;
            }
            char text[64];
            GetPrivateProfileStringA("Web", "Name", web.id.c_str(), text, sizeof(text), path.c_str());
            web.name = text;
            std::transform(web.name.begin(), web.name.end(), web.name.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; });
            GetPrivateProfileStringA("Web", "Like", "classic", text, sizeof(text), path.c_str());
            const int like = find_shape(text);
            web.like = like > 1 && like < SHAPE_COUNT ? static_cast<shape_t>(like - 1) : shape_t::classic;
            web.drawn = GetFileAttributesA((root + web.id + "\\spideywebstring.web").c_str()) != INVALID_FILE_ATTRIBUTES;
            web.paint = web.like == shape_t::symbiote ? web_color::LIVING_WHITE : web_color::WHITE;
            web.coloured = read_color(path.c_str(), "Body", web.paint.body);
            if (web.coloured) {
                for (int i = 0; i < 3; ++i) {
                    web.paint.ink[i] = web.paint.body[i] * 0.06f;
                    web.paint.light[i] = web.paint.body[i] + (1 - web.paint.body[i]) * 0.7f;
                }
                read_color(path.c_str(), "Ink", web.paint.ink);
                read_color(path.c_str(), "Light", web.paint.light);
            }
            log_line("%s: %s, like %s%s%s", path.c_str(), web.name.c_str(), id_of(web.like), web.drawn ? ", own drawing" : "", web.coloured ? ", own colour" : "");
            g_own.push_back(std::move(web));
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    for (size_t i = 0; i < g_own.size(); ++i) {
        if (g_own[i].drawn) {
            g_own_shapes.push_back(static_cast<int>(i));
        }
        if (g_own[i].coloured) {
            g_own_colors.push_back(static_cast<int>(i));
        }
    }
}

void read_ini()
{
    g_chosen = std::max(find_style(modern_ini::get_string("Webs", "Style", "auto")), 0);
    g_chosen_shape = std::max(find_shape(modern_ini::get_string("Webs", "Shape", "auto")), 0);
    g_moves = modern_ini::get_int("Webs", "Alive", 1) != 0;
    g_frame = 0xFFFFFFFF;
}

}  // namespace

bool is_installed()
{
    return g_installed;
}

void step(int by)
{
    const int next = (g_chosen + by % style_count() + style_count()) % style_count();
    ini_store::set("Webs", "Style", style_id(next));
    read_ini();
}

void step_shape(int by)
{
    const int next = (g_chosen_shape + by % shape_count() + shape_count()) % shape_count();
    ini_store::set("Webs", "Shape", shape_id(next));
    read_ini();
}

const char *chosen_shape_name()
{
    return shape_name(g_chosen_shape);
}

bool is_shape_automatic()
{
    return g_chosen_shape == 0;
}

const char *chosen_name()
{
    return style_name(g_chosen);
}

bool is_automatic()
{
    return g_chosen == AUTO;
}

namespace {

sample_t sample_of(const look_t &look)
{
    const auto color = [](const float (&c)[3]) {
        uint32_t value = 0xFF;
        for (const float part : c) {
            value = value << 8 | static_cast<uint32_t>(part * 255 + 0.5f);
        }
        return value;
    };
    const auto &paint = look.paint != nullptr ? *look.paint : web_color::WHITE;
    return {style_name(look.color), color(paint.body), color(paint.light), color(paint.ink), look.shape,
            look.own != nullptr ? look.own->name.c_str() : SHAPES[static_cast<int>(look.shape) + 1].name.get()};
}

}  // namespace

sample_t sample(const suits::suit_t *suit)
{
    return sample_of(look_of(suit != nullptr ? wish_of(*suit) : wish_t{}));
}

// Light of a figure's section: direction, colour, ambient, contrast, flags (USPersonNode::GetLightInfo)
using light_info_t = bool(__fastcall *)(void *, void *, float *);
light_info_t g_light_info = nullptr;

bool __fastcall light_info(void *node, void *edx, float *info)
{
    const bool result = g_light_info(node, edx, info);
    const auto picture = mem<uint32_t>(reinterpret_cast<uint32_t>(node) + 0x1C);
    if (!result || picture == 0 || mem<uint32_t>(picture + 0x60) != g_pictures[3].hash) {
        return result;
    }
    // Neutral, and never darker than a light grey: the web is white in the blue shade of a street too
    float *color = info + 4;
    float *ambient = info + 8;
    const auto lightness = [](const float *c) { return 0.3f * c[0] + 0.55f * c[1] + 0.15f * c[2]; };
    const float shade = std::clamp(lightness(ambient), 0.80f, 1.0f);
    const float sun = std::clamp(lightness(color), 0.25f, 1.0f);
    for (int i = 0; i < 3; ++i) {
        ambient[i] = shade;
        color[i] = sun;
    }
    return result;
}

bool is_enemy_web()
{
    return g_enemy_web;
}

const float *tint_of(const void *material)
{
    // More than 1: two corners of the splat on walls are painted half dark. The shader of the game stops at 1
    static constexpr float LIGHT[4] = {1.7f, 1.7f, 1.7f, 1};
    const auto *name = *static_cast<const uint32_t *const *>(material);  // hash of the name, the material is called like its picture
    if (!g_installed || name == nullptr || suits::playing() != suits::SPIDER) {
        return nullptr;
    }
    const auto is = [hash = *name](int i) { return g_pictures[i].hash == hash; };
    return is(1) || is(2) || is(4) ? LIGHT : nullptr;
}

sample_t now()
{
    once_in_a_picture();
    return sample_of(g_now);
}

}  // namespace web_style

void web_style_patch()
{
    using namespace web_style;
    g_log = modern_ini::get_int("Webs", "Log", 0) != 0;
    find_own();
    read_ini();

    // SET_JUMP writes 6 bytes. The first three instructions have 8 and do not depend on their place.
    constexpr uint32_t SET_TEXTURE = 0x007754B0;
    constexpr uint8_t START[] = {0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5C, 0x24, 0x18};
    if (std::memcmp(reinterpret_cast<const void *>(SET_TEXTURE), START, sizeof(START)) != 0) {
        g_log = true;
        log_line("unexpected bytes, not installed");
        return;
    }
    auto *code = static_cast<uint8_t *>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (code == nullptr) {
        return;
    }
    std::memcpy(code, START, sizeof(START));
    code[sizeof(START)] = 0xE9;
    const uint32_t way = SET_TEXTURE + sizeof(START) - (reinterpret_cast<uint32_t>(code) + sizeof(START) + 5);
    std::memcpy(code + sizeof(START) + 1, &way, 4);
    g_original = reinterpret_cast<set_texture_t>(code);
    SET_JUMP(SET_TEXTURE, set_texture);
    g_installed = true;

    // The light of the web around caught enemies
    constexpr uint32_t LIGHT_CALL = 0x0041C56A;
    if (mem<uint8_t>(LIGHT_CALL) == 0xE8) {
        g_light_info = reinterpret_cast<light_info_t>(LIGHT_CALL + 5 + mem<uint32_t>(LIGHT_CALL + 1));
        REDIRECT(LIGHT_CALL, light_info);
    } else {
        g_log = true;
        log_line("unexpected call for the light of figures, webs around enemies keep the colour of the shade");
    }

    // How tubes draw themselves, in the tables of polytube and web_polytube
    constexpr uint32_t TUBE_SLOT = 0x0088F2C0 + 0x1AC, WEB_SLOT = 0x0087E738 + 0x1AC;
    if (mem<uint32_t>(TUBE_SLOT) == 0x005A5B10 && mem<uint32_t>(WEB_SLOT) == 0x0044BAD0) {
        const auto take = [](uint32_t slot, render_t own) {
            const auto before = mem<render_t>(slot);
            DWORD old = 0;
            VirtualProtect(reinterpret_cast<void *>(slot), 4, PAGE_READWRITE, &old);
            mem<render_t>(slot) = own;
            VirtualProtect(reinterpret_cast<void *>(slot), 4, old, &old);
            return before;
        };
        g_render_tube = take(TUBE_SLOT, &render_tube);
        g_render_web = take(WEB_SLOT, &render_web);
    } else {
        g_log = true;
        log_line("unexpected table of the tubes, lines keep the width and length of the game");
    }
}

void reload::webs()
{
    web_style::read_ini();
}
