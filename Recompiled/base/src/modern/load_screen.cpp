// Loading screens in the look of the new menus
//
// While a savegame or a mission is loaded, the game does not draw its world (flag 0x165 of the game). The mission
// manager then shows one of two things, by its state at 0xFC:
//   3 = faded to black: a black picture
//   4 = the comic cover of the mission (pack ts_..., show_mission_loading_panel 0x005DA4B0), drawn twice, then
//       its pack is taken out of the memory again
// and 0x005BB220 puts a red sign on top that blinks. It is called once per round of the main loop, between two steps
// of the loading, so this is the place where the new pictures are drawn as well: at most one every 34 ms, all other
// rounds go on at once.
//
// The comic cover is copied out of the picture before its pack goes. Every texture is managed or lives for one call
// only, a lost device needs nothing.

#include "load_screen.h"

#include "arena.h"
#include "carnage.h"
#include "controller_ini.h"
#include "language.h"
#include "ui_canvas.h"

#include "func_wrapper.h"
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
#include <string>

namespace {

constexpr double INTERVAL = 0.034;       // between two pictures
constexpr double SIGN_DELAY = 0.5;       // of a picture that was only faded to black, as in the original
constexpr double FADE = 0.4;             // of our own cover into the game
constexpr UINT COVER_WIDTH = 1920;       // largest copy of the comic cover

enum class kind {
    none,
    full,   // cover of our own
    comic,  // cover of the mission
    dark,   // black, only the sign
};

struct {
    kind now = kind::none;       // what the picture that is just being sent shows
    kind shown = kind::none;     // since the loading began
    bool take_cover = false;     // the picture that is just being sent is the comic cover
    int hero = -1;               // carnage::hero_t, -1 = not known
    bool from_savegame = false;  // loaded from the pause menu, its waiting has not begun yet
    bool interrupted = false;    // until the next loading: the game shows something of its own
    bool log = false;
    double since = 0;
    double left_at = 0;          // the game goes on: the cover fades from here
    double last_picture = -100;
    double last_loading = -100;  // the savegame module was busy or the main menu was open
    int pictures = 0;
    int rounds = 0;
    IDirect3DTexture9 *cover = nullptr;
    uint32_t original_picture = 0;
} g;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [LoadScreen] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double now_seconds()
{
    static const double period = [] {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return 1.0 / static_cast<double>(frequency.QuadPart);
    }();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) * period;
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

uint32_t missions() { return var<uint32_t>(0x00968518); }

int fade_state()
{
    return missions() != 0 ? mem<int>(missions() + 0xFC) : 0;
}

float fade_amount()
{
    return missions() != 0 ? mem<float>(missions() + 0xF4) : 0;
}

bool savegame_is_loading()
{
    const auto game = var<uint32_t>(0x009682E0);
    const auto saves = game != 0 ? mem<uint32_t>(game + 0xC0) : 0;
    return var<uint32_t>(0x00937B20) != 0 || (saves != 0 && mem<bool>(saves + 0x4C2));
}

// The hero of the last picture of the running game. While something is loaded there is none for a while, and another
// one may come: the symbol does not change in the middle of a loading screen.
void remember_hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    if (var<uint32_t>(0x00937B20) != 0) {
        g.hero = -1;  // main menu
    } else if (world != 0 && mem<int>(world + 0x238) > 0) {
        g.hero = carnage::current_hero();
    }
}

ui::symbol_id hero_symbol()
{
    constexpr ui::symbol_id SYMBOLS[carnage::HERO_COUNT] = {ui::SYM_SPIDER, ui::SYM_VENOM, ui::SYM_CARNAGE};
    return SYMBOLS[g.hero >= 0 ? g.hero : carnage::current_hero()];
}

// cut_scene_player: a scene of the game engine is prepared or runs
bool scene_is_playing()
{
    const auto player = static_cast<uint32_t>(CDECL_CALL(0x007411C0));
    return player != 0 && (mem<bool>(player + 0xE1) || mem<bool>(player + 0xE2));
}

// ---------------------------------------------------------------------------------------------
// Pictures

void draw_full(ui::canvas &c)
{
    const float u = c.u;
    c.box(0, 0, c.width, c.height, 0, ui::NIGHT);
    c.dots(0, c.height * 0.45f, c.width, c.height * 0.55f, 0, 0x00000000, ui::NIGHT_DOTS, 22 * u, false);
    c.box(-c.height * ui::TILT, 0, c.height * ui::TILT + 26 * u, c.height, ui::TILT, ui::RED);
    // The hero in the place of the opponent on the cover of the arena
    const float size = 300 * u;
    const float left = (c.width - size) * 0.5f;
    const float top = c.height * 0.46f - size * 0.5f;
    c.misprint(left, top, size, size, 0, 10 * u);
    c.panel(left, top, size, size, 0, ui::NIGHT_LIGHT);
    c.symbol(hero_symbol(), {c.width * 0.5f, top + size * 0.5f}, 118 * u, ui::PAPER);
}

void draw_picture(ui::canvas &c, kind what, float alpha)
{
    c.alpha = alpha;
    switch (what) {
    case kind::full:
        if (!arena::draw_loading(c)) {
            draw_full(c);
            load_screen::draw_sign(c);
        }
        break;
    case kind::comic:
        c.box(0, 0, c.width, c.height, 0, 0xFF000000);
        if (g.cover != nullptr) {
            c.image(g.cover, {{0, 0}, {c.width, 0}, {0, c.height}, {c.width, c.height}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}});
        }
        load_screen::draw_sign(c);
        break;
    case kind::dark:
        c.box(0, 0, c.width, c.height, 0, 0xFF000000);
        if (now_seconds() - g.since > SIGN_DELAY) {
            load_screen::draw_sign(c);
        }
        break;
    case kind::none: break;
    }
    c.alpha = 1;
}

// The comic cover as a texture that survives everything
void take_cover(IDirect3DDevice9 *dev, IDirect3DSurface9 *back)
{
    release(g.cover);
    D3DSURFACE_DESC desc{};
    if (FAILED(IDirect3DSurface9_GetDesc(back, &desc)) || desc.Width == 0) {
        return;
    }
    const UINT width = std::min(desc.Width, COVER_WIDTH);
    const UINT height = std::max(desc.Height * width / desc.Width, 1u);
    IDirect3DSurface9 *small = nullptr;
    IDirect3DSurface9 *memory = nullptr;
    D3DLOCKED_RECT from{};
    D3DLOCKED_RECT to{};
    bool done = false;
    if (SUCCEEDED(IDirect3DDevice9_CreateRenderTarget(dev, width, height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &small, nullptr)) &&
        SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, width, height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &memory, nullptr)) &&
        SUCCEEDED(IDirect3DDevice9_CreateTexture(dev, width, height, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &g.cover, nullptr)) &&
        SUCCEEDED(IDirect3DDevice9_StretchRect(dev, back, nullptr, small, nullptr, D3DTEXF_LINEAR)) &&
        SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(dev, small, memory)) &&
        SUCCEEDED(IDirect3DSurface9_LockRect(memory, &from, nullptr, D3DLOCK_READONLY))) {
        if (SUCCEEDED(IDirect3DTexture9_LockRect(g.cover, 0, &to, nullptr, 0))) {
            for (UINT y = 0; y < height; ++y) {
                std::memcpy(static_cast<uint8_t *>(to.pBits) + y * to.Pitch, static_cast<const uint8_t *>(from.pBits) + y * from.Pitch,
                            static_cast<size_t>(width) * 4);
            }
            IDirect3DTexture9_UnlockRect(g.cover, 0);
            done = true;
        }
        IDirect3DSurface9_UnlockRect(memory);
    }
    release(small);
    release(memory);
    if (!done) {
        release(g.cover);
        log_line("the comic cover could not be copied");
    }
}

// Called between BeginScene and EndScene, before all other modules
void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g.original_picture)();

    kind what = g.now;
    if (what == kind::none && g.shown == kind::none && !g.take_cover) {
        remember_hero();
    }
    float alpha = 1;
    if (what == kind::none && g.shown != kind::none && !g.take_cover) {
        // An ordinary picture of the game, before, between or after those of the loading
        const bool loading = fade_state() > 2;
        const bool scene = scene_is_playing();
        if (loading && (scene || g.shown != kind::full)) {
            // A scene has begun, its pictures do not alternate with those of the loading
            g.interrupted = true;
        } else if (loading) {
            g.left_at = 0;
            what = g.interrupted ? kind::none : kind::full;
        } else if (g.shown == kind::full && !g.interrupted && !scene) {
            // The game goes on from black, mostly with a fade: the cover goes away with it
            const double now = now_seconds();
            if (g.left_at <= 0) {
                g.left_at = now;
            }
            alpha = std::clamp(std::max(static_cast<float>(1 - (now - g.left_at) / FADE), fade_state() == 0 ? 0.0f : fade_amount()), 0.0f, 1.0f);
            what = kind::full;
        }
        if (!loading && (what == kind::none || alpha <= 0)) {
            what = kind::none;
            g.shown = kind::none;
            g.interrupted = false;
            release(g.cover);
        }
    }
    auto *dev = ui::device();
    if ((what == kind::none && !g.take_cover) || dev == nullptr) {
        return;
    }

    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }
    if (g.take_cover) {
        take_cover(dev, back);
    }
    if (what != kind::none && ui::ready(dev)) {
        static ui::canvas canvas;
        canvas.begin();
        draw_picture(canvas, what, alpha);

        IDirect3DSurface9 *old_target = nullptr;
        IDirect3DSurface9 *old_depth = nullptr;
        IDirect3DDevice9_GetRenderTarget(dev, 0, &old_target);
        IDirect3DDevice9_GetDepthStencilSurface(dev, &old_depth);
        D3DVIEWPORT9 view{};
        IDirect3DDevice9_GetViewport(dev, &view);
        IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
        IDirect3DDevice9_SetRenderTarget(dev, 0, back);
        canvas.render(dev);
        IDirect3DDevice9_SetRenderTarget(dev, 0, old_target);
        IDirect3DDevice9_SetDepthStencilSurface(dev, old_depth);
        IDirect3DDevice9_SetViewport(dev, &view);
        release(old_target);
        release(old_depth);
    }
    release(back);
}

// ---------------------------------------------------------------------------------------------
// Course of the loading

void start(kind what)
{
    if (g.shown == what) {
        return;
    }
    g.shown = what;
    g.interrupted = false;
    g.left_at = 0;
    g.since = now_seconds();
    g.pictures = 0;
    g.rounds = 0;
}

// nglListSend for the two black pictures of a fade that takes no time (0x005BACA0). They are the first ones after the
// menu, so the cover is there at once.
void __cdecl send_black(int flip)
{
    if (savegame_is_loading()) {
        g.last_loading = now_seconds();
        start(kind::full);
        g.now = kind::full;
    }
    CDECL_CALL(0x0076EA10, flip);
    g.now = kind::none;
}

// nglListSend for the two pictures of the comic cover. The arena keeps its own picture.
void __cdecl send_cover(int flip)
{
    if (arena::is_loading()) {
        start(kind::full);
        g.now = kind::full;
    } else {
        g.take_cover = g.shown != kind::comic || g.cover == nullptr;
        start(kind::comic);
        if (!g.take_cover) {
            g.now = kind::comic;  // the second one already has the sign
        }
    }
    CDECL_CALL(0x0076EA10, flip);
    g.take_cover = false;
    g.now = kind::none;
}

// A call in the second half of load_game (0x0057F410), when a savegame is loaded from the pause menu: the flag of the
// savegame is already gone when the waiting begins
void __fastcall savegame_loaded(void *self, void *)
{
    g.last_loading = now_seconds();
    g.from_savegame = true;
    reinterpret_cast<void(__fastcall *)(void *, void *)>(0x005BB5B0)(self, nullptr);
}

// Replaces 0x005BB220: the red sign
void __fastcall draw_waiting(uint32_t self, uint32_t, float)
{
    ++g.rounds;
    const double now = now_seconds();
    if (savegame_is_loading()) {
        g.last_loading = now;
    }

    g.left_at = 0;
    const int state = mem<int>(self + 0xFC);
    if (state == 4) {
        if (g.shown == kind::none) {
            start(arena::is_loading() ? kind::full : kind::comic);
        }
    } else if (g.shown != kind::full) {
        const bool savegame = g.from_savegame && now - g.last_loading < 10;
        g.from_savegame = false;
        start(savegame || now - g.last_loading < 1 || arena::is_loading() ? kind::full : kind::dark);
    } else {
        g.from_savegame = false;
    }

    if (g.interrupted || now - g.last_picture < INTERVAL) {
        return;
    }
    g.last_picture = now;
    ++g.pictures;
    g.now = g.shown;
    // As in the original, without its shapes
    CDECL_CALL(0x0076E050);
    CDECL_CALL(0x0076C970, 0);
    CDECL_CALL(0x00769DB0, 1);
    CDECL_CALL(0x0076A380, 0.0f, 0.0f, 0.0f, 1.0f);
    CDECL_CALL(0x0076A030);
    CDECL_CALL(0x0076EA10, 1);
    g.now = kind::none;
}

// Replaces the call of 0x005BAC00, which every fade back to the game begins with
void __fastcall begin_game(uint32_t self, uint32_t)
{
    if (g.log && g.shown != kind::none) {
        constexpr const char *NAMES[] = {"none", "full", "comic", "dark"};
        log_line("%s: %.2f s, %d pictures, %d rounds", NAMES[static_cast<int>(g.shown)], now_seconds() - g.since, g.pictures, g.rounds);
    }
    if (g.shown != kind::full) {
        g.shown = kind::none;
    }
    release(g.cover);
    reinterpret_cast<void(__fastcall *)(uint32_t, uint32_t)>(0x005BAC00)(self, 0);
}

bool calls(uint32_t at, uint32_t target)
{
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(at + 1), 4);
    return mem<uint8_t>(at) == 0xE8 && at + 5 + static_cast<uint32_t>(distance) == target;
}

}  // namespace

void load_screen::draw_sign(ui::canvas &c, int symbol)
{
    const float u = c.u;
    const float margin = ui::standard_margin(c.width, c.height);
    const char *text = tr<"LOADING", "CHARGEMENT", "LADEN", "CARGANDO", "CARICAMENTO">();
    const float size = 40 * u;
    const float height = 60 * u;
    const float dots = 78 * u;
    const float width = c.text_width(ui::FONT_TEXT, text, size) + 60 * u + dots;
    const float right = c.width - margin;
    const float x = right - width;
    const float y = c.height - margin - height;
    const double now = now_seconds();

    c.misprint(x, y, width, height, ui::TILT, 7 * u);
    c.panel(x, y, width, height, ui::TILT, ui::RED);
    c.text(ui::FONT_TEXT, text, x + 32 * u, y + 44 * u, size, ui::PAPER);
    // Three small slanted boxes, one after the other lights up
    for (int i = 0; i < 3; ++i) {
        const auto wave = static_cast<float>(0.5 + 0.5 * std::cos((std::fmod(now, 0.9) / 0.9 - i / 3.0) * 6.2831853));
        const float half = (7 + 4 * wave) * u;
        const float middle = right - dots + (4 + 25 * static_cast<float>(i)) * u;
        c.box(middle - half, y + height * 0.5f - half, 2 * half, 2 * half, ui::TILT, ui::with_alpha(ui::YELLOW, 0.35f + 0.65f * wave));
    }

    // The sign of the hero in front of it
    const float box = 84 * u;
    const float left = x - box - 8 * u;
    const float top = y + height * 0.5f - box * 0.5f;
    c.panel(left, top, box, box, ui::TILT, ui::NIGHT);
    const auto swing = static_cast<float>(std::sin(std::fmod(now, 1.8) / 1.8 * 6.2831853));
    c.symbol(symbol >= 0 ? static_cast<ui::symbol_id>(symbol) : hero_symbol(), {left + box * 0.5f, top + box * 0.5f}, 31 * u, ui::PAPER, 0.22f * swing);
}

void load_screen_patch()
{
    // Together with the new main menu: whoever wants the old menus gets the old sign as well
    if (modern_ini::get_int("Menu", "MainSkin", 1) == 0 || modern_ini::get_int("Menu", "LoadingSkin", 1) == 0) {
        return;
    }
    constexpr uint8_t AFTER_PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    if (!calls(0x005E1725, 0x005BB220) || !calls(0x005BADDA, 0x005BAC00) || !calls(0x005BACFD, 0x0076EA10) || !calls(0x005BAD2C, 0x0076EA10) ||
        !calls(0x005DA633, 0x0076EA10) || !calls(0x005DA660, 0x0076EA10) || mem<uint8_t>(0x0076E999) != 0xE8 ||
        !modern_ini::bytes_match(0x0076E99E, AFTER_PICTURE, sizeof(AFTER_PICTURE))) {
        log_line("the code of the game is not as expected, the original sign stays");
        return;
    }

    g.log = modern_ini::get_int("Loading", "LogTimes", 0) != 0 || GetEnvironmentVariableA("USM_LOAD_FILM", nullptr, 0) != 0;
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(0x0076E99A), 4);
    g.original_picture = 0x0076E99E + static_cast<uint32_t>(distance);
    ui::prepare();
    REDIRECT(0x0076E999, finish_picture);
    REDIRECT(0x005E1725, draw_waiting);
    REDIRECT(0x005BADDA, begin_game);
    if (calls(0x0057F486, 0x005BB5B0)) {
        REDIRECT(0x0057F486, savegame_loaded);
    }
    REDIRECT(0x005BACFD, send_black);
    REDIRECT(0x005BAD2C, send_black);
    REDIRECT(0x005DA633, send_cover);
    REDIRECT(0x005DA660, send_cover);
    log_line("ready");
}
