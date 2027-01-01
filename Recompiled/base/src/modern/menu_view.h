#pragma once

#include <windows.h>

#include <d3d9.h>

#include <cstdint>
#include <string>
#include <vector>

// Look of the new pause and main menu. Knows nothing about the game: menu_skin.cpp fills the models.
//
// The height of the picture is always 1080 units, the width follows from the screen. Everything is anchored to the
// true edges of the picture and never stretched.
namespace menu_view {

struct entry {
    std::wstring text;
    bool visible = false;
    bool disabled = false;
};

struct hint {
    // symbol of the pad font or, without texture, a key with this name
    IDirect3DTexture9 *texture = nullptr;
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
    float aspect = 1.0f;
    std::wstring key;
    std::wstring label;
};

constexpr int MAX_ENTRIES = 11;

// What the picture needs beyond the current state of the menu
struct animation {
    double time = 0.0;  // of the last picture, seconds
    float shown = 0.0f;
    float dialog = 0.0f;
    float selected[MAX_ENTRIES]{};
};

struct settings {
    bool motion = true;
    float safe_width = 0.0f;  // widest aspect ratio for the content, 0 = true edge
};

struct list_model {
    entry entries[MAX_ENTRIES];
    int count = 0;
    int selected = -1;
    std::vector<hint> hints;
};

struct pause_model {
    std::wstring title;
    list_model list;
    bool open = true;  // false: moves out of the picture

    bool dialog = false;
    std::wstring dialog_title;  // above the text, empty = none
    std::vector<std::wstring> dialog_text;
    std::wstring buttons[2];  // from left to right, empty = none, a single one is in the middle
    float dialog_progress = -1.0f;  // 0..1, negative = no bar
    int selected_button = 0;
    std::vector<std::wstring> choices;  // instead of the buttons: answers below each other
    int selected_choice = 0;
    std::vector<hint> dialog_hints;
};

struct main_model {
    bool start = false;  // start screen instead of the list
    list_model list;

    std::vector<std::wstring> status;
    float progress = -1.0f;  // 0..1, negative = no bar
    std::wstring prompt;     // press start

    IDirect3DTexture9 *logo = nullptr;
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
};

// Breaks a text into lines of about this number of characters.
std::vector<std::wstring> wrap_text(const std::wstring &string, size_t length);

struct area {
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;

    bool contains(float x, float y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

// Part of a texture of the game
struct image {
    IDirect3DTexture9 *texture = nullptr;
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    float aspect = 1.0f;  // width / height as shown by the original
    uint32_t name = 0;    // hash of the name of the texture, 0 = unknown
    // The covers lie on their side in the texture, their quads turn them: the top of the picture is the left edge
    // (u0) and its left edge is the bottom (v1).
    bool turned = false;
};

// Where the entries were drawn last, in pixels
struct areas {
    float width = 0.0f;
    float height = 0.0f;
    area entries[MAX_ENTRIES];
    area buttons[2];
    area choices[4];
};

// Between menu_canvas::begin() and end(). now: seconds.
void draw_pause(const pause_model &model, const settings &options, animation &state, areas &out, float width, float height,
                double now);
// Text in the middle of an empty page
void draw_notice(const std::vector<std::wstring> &lines, float width, float height);
void draw_main(const main_model &model, const settings &options, animation &state, areas &out, float width, float height,
               double now);

}  // namespace menu_view
