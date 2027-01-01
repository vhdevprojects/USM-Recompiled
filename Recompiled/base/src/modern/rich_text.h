#pragma once

#include "ui_canvas.h"

#include <string>
#include <vector>

struct IDirect3DTexture9;

// Texts of the game (FEText, FEMultiLineText) in the new font, with keys and pad symbols between the words. The line
// breaks of the original are only kept behind the end of a sentence, everything else is wrapped again.
namespace rich_text {

struct piece {
    enum kind_t { word, key, symbol } kind = word;
    std::string text;      // Windows-1252
    bool space = false;    // before it
    IDirect3DTexture9 *texture = nullptr;
    ui::vec2 uv0, uv1;
    float aspect = 1;
};

using paragraph = std::vector<piece>;

struct layout {
    struct item {
        piece what;
        float x = 0;
        float width = 0;
    };

    struct line {
        std::vector<item> items;
        float width = 0;
    };

    std::vector<line> lines;
    float size = 0;
    float width = 0;   // of the longest line
    float height = 0;
};

inline constexpr float LINE_HEIGHT = 1.38f;  // of the font size

// Lets the game draw the text and takes the result away again. A text with button names changes with the device
// (prompts.cpp) only while it is drawn.
void refresh(void *element);

// One symbol of the button font: " cross, % circle, # square, $ triangle, ( L1, ' R1, & L2, ! R2, for the pad in use.
// False when there is no font yet.
bool pad_symbol(piece &out, char glyph);

// Text without symbols
std::string plain(void *element);
std::vector<paragraph> read(void *element);
layout arrange(const ui::canvas &canvas, const std::vector<paragraph> &text, float size, float width);

// align 0: x is the left edge, 0.5: the middle. y: top
void draw(ui::canvas &canvas, const layout &text, float x, float y, uint32_t color, float align = 0);

float key_width(const ui::canvas &canvas, const std::string &name, float size);
// Line with keys and what they do: "Cross / A: OK     Circle / B: back". Pad buttons become the symbols of the pad in use,
// keys of the keyboard get a frame. Gets smaller when it is wider than the room. align 1: x is the right edge
void draw_hint(ui::canvas &canvas, const std::string &hint, float x, float baseline, float size, float room, uint32_t color, float align = 0);

void draw_key(ui::canvas &canvas, const std::string &name, float x, float baseline, float size);

}  // namespace rich_text
