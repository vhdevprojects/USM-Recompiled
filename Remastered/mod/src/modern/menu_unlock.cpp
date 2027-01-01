// New look of the unlockables: list of the galleries, landmarks, covers, concept art and its pictures, characters and
// costumes. The figure of the last two is drawn by the game in a comic panel in front of the page.
//
// Same technique as menu_skin.cpp: only Draw is replaced, the original keeps its states, textures and texts.

#include "menu_pages.h"
#include "menu_shared.h"

#include "controller_ini.h"
#include "language.h"
#include "liberty.h"

#include "string_hash.h"
#include "variable.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <unordered_set>
#include <utility>

namespace {

using namespace menu_shared;

constexpr int TEXT_COVER = 311;
constexpr int TEXT_LOCKED = 324;

menu_view::gallery_model g_model;
menu_view::animation g_animation;
menu_view::areas g_areas;
double g_drawn = -10.0;
void *g_page = nullptr;  // the menu drawn last
bool g_waiting = false;

void render_page(unsigned int *&, void *)
{
    if (!g_waiting) {
        return;
    }

    g_waiting = false;
    render([](float width, float height) {
        const double now = seconds();
        menu_view::draw_gallery(g_model, g_options, g_animation, g_areas, width, height, now);
        g_drawn = now;
        page_drawn(g_areas);
    });
}

void begin_model(void *page, bool can_select)
{
    if (g_page != page) {
        g_page = page;
        g_animation = {};
    }

    g_model = {};
    const auto style = current_style();
    if (can_select) {
        g_model.hints.push_back(make_hint(style, action::select, TEXT_SELECT));
    }
    g_model.hints.push_back(make_hint(style, action::back, TEXT_BACK));
    g_model.hints.push_back(make_hint(style, action::resume, TEXT_RESUME));
}

//--------------------------------------------------------------------------------- list of the galleries

constexpr uintptr_t MAIN_DRAW = 0x0062DC60;
constexpr int GALLERIES = 5;
constexpr int TEXT_GALLERIES = 310;
constexpr int TEXT_TRAILER = 251;

bool read_main(void *page)
{
    using count_t = int(__fastcall *)(void *, void *);
    const int count = reinterpret_cast<count_t>(0x006255D0)(page, nullptr);
    const int selected = field<int>(page, 0xF4);
    auto *title = field<void *>(page, 0xEC);
    if (title == nullptr || count < GALLERIES || count > GALLERIES + 1 || selected < 0 || selected >= count) {
        return false;
    }

    begin_model(page, true);
    auto &model = g_model;
    model.title = upper(text_of(title));
    model.selected = selected;
    for (int i = 0; i < count; ++i) {
        // Quads of the picture and of its frame, two textures
        const size_t entry = 0x74 + static_cast<size_t>(i) * 0x10;
        menu_view::gallery_model::row row;
        row.label = upper(game_text(i < GALLERIES ? TEXT_GALLERIES + i : TEXT_TRAILER));
        read_image(field<void *>(page, entry), row.icon);
        model.rows.push_back(std::move(row));
    }

    model.name = model.rows[static_cast<size_t>(selected)].label;
    return read_image(field<void *>(page, 0x54), model.picture);
}

void __fastcall main_draw(void *page, void *)
{
    draw_menu(page, MAIN_DRAW, read_main, render_page, g_waiting);
}

//--------------------------------------------------------------------------------------------- galleries

// Same build in all of them: up to seven visible entries of a ring, the selected one is the second.
struct gallery {
    uintptr_t draw;
    int count;
    size_t selected;
    size_t entries;   // quad, one or two textures, unlocked
    size_t unlocked;  // offset in an entry, the last field
    size_t title;
    size_t picture;  // quad
    int names;       // number of the first text
    bool can_select;
    size_t panel = 0;  // comic panel of the figure
};

constexpr gallery LANDMARKS{0x00614FF0, 15, 0x1B4, 0xBC, 0x0C, 0x98, 0x68, 374, false};
constexpr gallery COVERS{0x00615320, 79, 0x594, 0x9C, 0x0C, 0x98, 0x78, 0, false};
constexpr gallery CONCEPT_ART{0x006156E0, 19, 0x1E4, 0xAC, 0x0C, 0xA4, 0x80, 389, true};
constexpr gallery CHARACTERS{0x00614450, 40, 0x298, 0xB0, 0x08, 0xAC, 0x54, 325, false, 0x2D8};
constexpr gallery COSTUMES{0x00614D00, 6, 0x114, 0xC4, 0x08, 0xC0, 0x7C, 366, true, 0x14C};

// The landmark on the torch (liberty.cpp) follows the fifteen of the game. The page knows nothing of it: it stays on its
// last entry meanwhile.
constexpr auto TORCH_NAME = words<"TORCH OF LIBERTY", "FLAMBEAU DE LA LIBERTÉ", "FACKEL DER FREIHEIT", "ANTORCHA DE LA LIBERTAD", "FIACCOLA DELLA LIBERTÀ">;
void *g_torch_page = nullptr;  // page on which it is selected

bool torch_selected(void *page)
{
    return g_torch_page == page && field<int>(page, LANDMARKS.selected) == LANDMARKS.count - 1 && liberty::has_landmark();
}

menu_view::image torch_picture(bool icon)
{
    menu_view::image result;
    result.texture = liberty::landmark_picture(icon);
    result.aspect = icon ? 1.0f : 414.0f / 274;  // as the others, their pictures are squeezed into a square too
    return result;
}

// Place of a comic panel, 0..1 of the screen. Its page is 640x480 units large, always covers the whole screen and has
// its origin at the lower left.
bool read_panel(void *panel, menu_view::area &place)
{
    if (panel == nullptr) {
        return false;
    }

    const float x = field<float>(panel, 0x34);  // middle
    const float y = field<float>(panel, 0x38);
    const float half_width = field<float>(panel, 0x44) * 0.5f;
    const float half_height = field<float>(panel, 0x48) * 0.5f;
    place = {(x - half_width) / 640.0f, 1.0f - (y + half_height) / 480.0f, (x + half_width) / 640.0f,
             1.0f - (y - half_height) / 480.0f};
    // The layout has room for a figure right of the middle only. Also false for NaN.
    return x > 320.0f && x < 480.0f && place.y0 > 0.1f && place.y0 < 0.4f && place.y1 > 0.6f && place.y1 < 0.9f;
}

template <const gallery &G>
bool read_gallery(void *page)
{
    int selected = field<int>(page, G.selected);
    auto *title = field<void *>(page, G.title);
    if (title == nullptr || selected < 0 || selected >= G.count) {
        return false;
    }
    const bool more = G.selected == LANDMARKS.selected && G.count == LANDMARKS.count && liberty::has_landmark();
    const int count = G.count + (more ? 1 : 0);
    if (more && torch_selected(page)) {
        selected = G.count;
    }

    menu_view::area figure;
    if (G.panel != 0 && !read_panel(field<void *>(page, G.panel), figure)) {
        return false;
    }

    const auto entry = [&](int i) { return G.entries + static_cast<size_t>(i) * (G.unlocked + 4); };
    const auto is_locked = [&](int i) { return i == G.count ? !liberty::landmark_found() && !var<bool>(0x00960E1C) :  // the cheat "whole gallery"
                               !field<bool>(page, entry(i) + G.unlocked); };
    const auto name = [&](int i) {
        if (i == G.count && !is_locked(i)) {
            return upper(to_wide(TORCH_NAME.get()));
        }
        return upper(game_text(is_locked(i) ? TEXT_LOCKED : G.names != 0 ? G.names + i : TEXT_COVER));
    };

    begin_model(page, G.can_select && !is_locked(selected));
    auto &model = g_model;
    model.title = upper(text_of(title));
    model.ring = count > menu_view::GALLERY_ROWS;
    model.has_figure = G.panel != 0;
    model.figure = figure;
    model.selected = 1;
    for (int place = 0; place < std::min(count, menu_view::GALLERY_ROWS); ++place) {
        const int i = (selected + place - 1 + count) % count;
        menu_view::gallery_model::row row;
        row.label = name(i);
        row.number = i + 1;
        row.locked = is_locked(i);
        // The covers are only loaded in part. The original draws these seven as well, so their pictures are there.
        if (!row.locked && i == G.count) {
            row.icon = torch_picture(true);
        } else if (!row.locked) {
            read_image(field<void *>(page, entry(i)), row.icon);
        }
        model.rows.push_back(std::move(row));
    }

    model.locked = is_locked(selected);
    model.name = name(selected);
    // A break after a hyphen, only the narrow rows need it
    for (size_t at = 1; (at = model.name.find(L"- ", at)) != std::wstring::npos; ++at) {
        if (model.name[at - 1] != L' ') {
            model.name.erase(at + 1, 1);
        }
    }
    model.number = selected + 1;
    model.count = count;
    if (selected == G.count) {
        if (!model.locked) {
            model.picture = torch_picture(false);
        }
        return true;
    }
    return read_image(field<void *>(page, G.picture), model.picture) || model.locked;
}

template <const gallery &G>
void __fastcall gallery_draw(void *page, void *)
{
    draw_menu(page, G.draw, read_gallery<G>, render_page, g_waiting);
}

using move_t = void(__fastcall *)(void *, void *, int);
constexpr uintptr_t LANDMARK_UP = 0x006264D0;
constexpr uintptr_t LANDMARK_DOWN = 0x00626580;

// Sound of the two functions above, played by them: they move there and back.
void stay_on_last(void *page, int device)
{
    reinterpret_cast<move_t>(LANDMARK_DOWN)(page, nullptr, device);
    auto &selected = field<int>(page, LANDMARKS.selected);
    if (selected != LANDMARKS.count - 1) {
        // The step back without its sound: number, then the pictures of the page
        selected = LANDMARKS.count - 1;
        reinterpret_cast<move_t>(0x00626310)(page, nullptr, 1);
    }
}

void __fastcall landmark_up(void *page, void *, int device)
{
    if (torch_selected(page)) {
        g_torch_page = nullptr;
        stay_on_last(page, device);
        return;
    }
    const bool first = field<int>(page, LANDMARKS.selected) == 0;
    reinterpret_cast<move_t>(LANDMARK_UP)(page, nullptr, device);
    g_torch_page = first && liberty::has_landmark() ? page : nullptr;
}

void __fastcall landmark_down(void *page, void *, int device)
{
    if (!torch_selected(page) && field<int>(page, LANDMARKS.selected) == LANDMARKS.count - 1 && liberty::has_landmark()) {
        stay_on_last(page, device);
        g_torch_page = page;
        return;
    }
    g_torch_page = nullptr;
    reinterpret_cast<move_t>(LANDMARK_DOWN)(page, nullptr, device);
}

//------------------------------------------------------------------------------- pictures of a concept art

constexpr uintptr_t PICTURES_DRAW = 0x00615920;
constexpr int MAX_PICTURES = 40;

// Many concept pictures contain a box that was never filled in ("INFORMATIONAL TEXT GOES HERE", or only a blank area).
// Bit n - 1 of row m - 1: U_I_CONARTB_Mmm_nn has it.
bool has_dummy_text(uint32_t name)
{
    static constexpr uint64_t PICTURES[] = {
        0xFBF96, 0xFFF, 0xF9F, 0x1CF,
        0x3FFFF, 0xFF, 0x3E0, 0xF83,
        0x63F, 0xFFFC3F, 0x1FFFFF, 0x1F,
        0xFFC1F, 0x1FFFF, 0x7FF, 0xFE7F,
        0x1F8, 0xFFC3BF, 0x1FC03FFFF,
    };
    static_assert(to_hash("U_I_CONARTB_M03_05") == 0x65F14658);

    static const auto s_names = [] {
        std::unordered_set<uint32_t> names;
        for (size_t m = 0; m < std::size(PICTURES); ++m) {
            for (int n = 0; n < 64; ++n) {
                if ((PICTURES[m] >> n & 1) != 0) {
                    char text[32];
                    std::snprintf(text, sizeof(text), "U_I_CONARTB_M%02d_%02d", static_cast<int>(m) + 1, n + 1);
                    names.insert(to_hash(text));
                }
            }
        }
        return names;
    }();
    return s_names.count(name) != 0;
}

bool read_pictures(void *page)
{
    auto *name = field<void *>(page, 0x64);
    const int count = field<int>(page, 0x68);
    const int selected = field<int>(page, 0x10C);
    if (name == nullptr || count < 1 || count > MAX_PICTURES || selected < 0 || selected >= count) {
        return false;
    }

    begin_model(page, false);
    auto &model = g_model;
    model.title = upper(game_text(312));
    model.name = upper(text_of(name));
    model.number = selected + 1;
    model.count = count;
    if (!read_image(field<void *>(page, 0x48), model.picture)) {
        return false;
    }
    model.label = has_dummy_text(model.picture.name);
    return true;
}

void __fastcall pictures_draw(void *page, void *)
{
    draw_menu(page, PICTURES_DRAW, read_pictures, render_page, g_waiting);
}

//------------------------------------------------------------------------------------------------ mouse

// What the callers make of the result: 0 leaves the menu, 1 = one up, n > 2 = n - 2 down
constexpr int NOTHING = -1;
constexpr int LEAVE = 0;
constexpr int UP = 1;
constexpr int DOWN = 2;

bool hit(void *cursor, int entry)
{
    return find_entry(cursor, g_areas, entry, entry + 1) >= 0;
}

int __fastcall hit_main(void *cursor, void *)
{
    if (!recent(g_drawn)) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }
    if (hit(cursor, menu_view::GALLERY_LEAVE)) {
        return LEAVE;
    }

    constexpr int OPEN = 6;
    const int count = static_cast<int>(g_model.rows.size());
    const int row = find_entry(cursor, g_areas, 0, count);
    if (row < 0) {
        return hit(cursor, menu_view::GALLERY_PICTURE) ? OPEN : NOTHING;
    }

    const int steps = (row - g_model.selected + count) % count;
    if (steps == 0) {
        return OPEN;
    }
    if (steps == count - 1) {
        return UP;
    }
    if (DOWN + steps == OPEN) {
        // Four down is taken by "open": in a list of six this is two up.
        using move_t = void(__fastcall *)(void *, void *, int);
        field<move_t>(field<void *>(g_page, 0), 0x3C)(g_page, nullptr, 0);
        return UP;
    }
    return DOWN + steps;
}

int hit_gallery(void *cursor, int open)
{
    if (!recent(g_drawn)) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }
    if (hit(cursor, menu_view::GALLERY_LEAVE)) {
        return LEAVE;
    }

    const int place = find_entry(cursor, g_areas, 0, menu_view::GALLERY_ROWS);
    if (place == g_model.selected || hit(cursor, menu_view::GALLERY_PICTURE)) {
        return open;
    }
    return place < 0 ? NOTHING : place + 1;
}

int __fastcall hit_ring(void *cursor, void *)
{
    return hit_gallery(cursor, NOTHING);
}

int __fastcall hit_concept_art(void *cursor, void *)
{
    return hit_gallery(cursor, 8);
}

// 1 = next picture
int __fastcall hit_picture(void *cursor, void *)
{
    if (!recent(g_drawn)) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }
    return hit(cursor, menu_view::GALLERY_LEAVE) ? LEAVE : hit(cursor, menu_view::GALLERY_PICTURE) ? 1 : NOTHING;
}

}  // namespace

void menu_skin_unlock()
{
    if (modern_ini::get_int(SECTION, "UnlockSkin", 1) != 0 &&
        install("unlockables",
                {{0x00894920, MAIN_DRAW, main_draw},
                 {0x00894C20, LANDMARKS.draw, gallery_draw<LANDMARKS>},
                 {0x00894CD0, COVERS.draw, gallery_draw<COVERS>},
                 {0x00894E00, CONCEPT_ART.draw, gallery_draw<CONCEPT_ART>},
                 {0x00894EB0, PICTURES_DRAW, pictures_draw}},
                {{0x00625629, HIT_AREA, address_of(hit_main)},
                 {0x00626879, HIT_AREA, address_of(hit_ring)},
                 {0x00626CE9, HIT_AREA, address_of(hit_ring)},
                 {0x00627419, HIT_AREA, address_of(hit_concept_art)},
                 {0x006159D9, HIT_AREA, address_of(hit_picture)}})) {
        install_cursor();
        install("landmark on the torch", {{0x00894C44, LANDMARK_UP, reinterpret_cast<draw_t>(address_of(landmark_up))}, {0x00894C48, LANDMARK_DOWN, reinterpret_cast<draw_t>(address_of(landmark_down))}}, {});
    }

    if (modern_ini::get_int(SECTION, "ModelSkin", 1) != 0 &&
        install("characters and costumes",
                {{0x008949E0, CHARACTERS.draw, gallery_draw<CHARACTERS>}, {0x00894B58, COSTUMES.draw, gallery_draw<COSTUMES>}},
                {{0x00625879, HIT_AREA, address_of(hit_ring)}, {0x006260B9, HIT_AREA, address_of(hit_ring)}})) {
        install_cursor();
    }
}
