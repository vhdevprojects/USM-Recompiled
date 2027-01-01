#pragma once

#include "menu_view.h"
#include "prompt_glyphs.h"

#include "utility.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

// Shared by menu_skin.cpp (pause and main menu) and the files of the other pages, see the end.
namespace menu_shared {

inline constexpr auto *SECTION = "Menu";

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...);
double seconds();
bool recent(double time);

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<void *>(static_cast<uint8_t *>(object) + offset));
}

//------------------------------------------------------------------------------------ what the game shows

inline constexpr size_t TEXT_X = 0x34;  // FEText
inline constexpr size_t TEXT_COLOR = 0x4C;
inline constexpr uint32_t DISABLED_COLOR = 0x808080;

// Texts of the game (global_text_enum)
inline constexpr int TEXT_RESUME = 3;
inline constexpr int TEXT_SELECT = 7;
inline constexpr int TEXT_BACK = 8;
inline constexpr int TEXT_OPTIONS = 236;

std::wstring to_wide(const char *text);
std::wstring upper(std::wstring text);
std::wstring game_text(int index);
bool is_shown(void *element);
// FEText or FEMultiLineText, the second one keeps its text in lines.
std::vector<std::wstring> lines_of(void *element);
std::wstring text_of(void *element);
// quad: PanelQuad with one picture. False: there is none.
bool read_image(void *quad, menu_view::image &result);

// The transition of the pause menu (menu 1 of the system) draws a page as well while it changes to another one.
struct transition {
    bool active = false;
    bool open = true;
    double last = -10.0;

    bool is_open(void *system)
    {
        const double now = seconds();
        if (now - last > 0.3) {
            active = false;
            open = true;
        }
        last = now;
        if (field<int>(system, 0x0C) != 1) {
            active = true;
            open = true;
        } else if (active) {
            open = false;
        }
        return open;
    }
};

//---------------------------------------------------------------------------------------- button hints

enum class action { select, back, resume };

pad_style current_style();
// For places where the caller knows whether the pad was used last.
pad_style current_style(bool pad_used);
menu_view::hint make_hint(pad_style style, action what, int label);

//-------------------------------------------------------------------------------------------- drawing

extern menu_view::settings g_options;

// False: not possible now, the originals stay after some attempts.
bool begin_page(float &width, float &height);
void end_page();
bool has_failed();

template <typename Function>
void render(Function &&draw)
{
    float width = 0.0f;
    float height = 0.0f;
    if (begin_page(width, height)) {
        draw(width, height);
        end_page();
    }
}

void page_drawn(const menu_view::areas &areas);
// The main menu without its list, behind the questions. false = it has its original look
bool draw_main_backdrop(float width, float height, double now);

using draw_t = void(__fastcall *)(void *, void *);

// Runs the original Draw, which also sets texts and colours. If the state of the menu can be read, its shapes are
// replaced by the new picture.
void draw_menu(void *menu, uintptr_t original, bool (*read)(void *), void (*render_function)(unsigned int *&, void *),
               bool &waiting);

//---------------------------------------------------------------------------------------------- mouse

using hit_text_t = int(__fastcall *)(void *, void *, void **, int, int, int, int);
using hit_area_t = int(__fastcall *)(void *, void *);
inline constexpr uintptr_t HIT_TEXT = 0x00581CD0;
inline constexpr uintptr_t HIT_AREA = 0x005A0330;

bool cursor_position(void *cursor, const menu_view::areas &areas, float &x, float &y);
int find_entry(void *cursor, const menu_view::areas &areas, int first, int last);

//-------------------------------------------------------------------------------------------- patches

struct call_patch {
    uintptr_t address;
    uintptr_t original;
    void *hook;
};

struct table_patch {
    uintptr_t address;
    uintptr_t original;
    draw_t hook;
};

// All or nothing
bool install(const char *name, std::initializer_list<table_patch> tables, std::initializer_list<call_patch> calls);
void install_cursor();

template <typename Function>
void *address_of(Function *function)
{
    return reinterpret_cast<void *>(function);
}

}  // namespace menu_shared

extern void menu_skin_pages();    // menu_skin_pages.cpp
extern void menu_skin_options();  // menu_options.cpp
extern void menu_skin_status();   // menu_status.cpp
extern void menu_skin_unlock();   // menu_unlock.cpp
