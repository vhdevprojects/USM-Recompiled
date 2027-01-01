#pragma once

#include "menu_view.h"

#include <array>
#include <string>
#include <vector>

// Look of the other pages: options, questions and the pages for saving and loading. Same rules as menu_view.h.
namespace menu_view {

//--------------------------------------------------------------------------------------------- options

struct option_row {
    std::wstring label;
    std::wstring value;
    bool arrows = false;  // value can be changed to the left and right
    bool slider = false;
    bool disabled = false;
    float amount = 0.0f;     // of the slider, 0..1
    float range = 1.0f;      // share of the slider area the knob can reach, see 0x00583F20
    std::wstring low, high;  // names of the ends of the slider
};

struct binding_cell {
    std::wstring device;  // "" = keyboard
    std::wstring text;
};

struct options_model {
    std::wstring title;
    std::wstring tabs[3];
    int tab = 0;
    bool tabs_selected = false;
    std::vector<option_row> rows;
    int selected = -1;

    // Page of the keys: a table above the rows
    bool table = false;
    std::wstring columns[4];
    std::vector<std::array<binding_cell, 4>> lines;  // visible ones only
    int line_count = 13;    // places
    int line = -1;          // selected cell
    int column = -1;
    float scroll = 0.0f;    // 0..1 - thumb
    float thumb = 1.0f;     // 0..1, 1 = everything is visible
    std::vector<hint> hints;
};

struct options_areas {
    area tabs[3];
    std::vector<area> rows;
    std::vector<area> sliders;  // empty area = none
    area table;
    float header_height = 0.0f;
    float line_height = 0.0f;
    float columns[5]{};  // edges from left to right, 0..1
    area scrollbar;
};

void draw_options(const options_model &model, const settings &options, animation &state, options_areas &out, float width,
                  float height, double now);

// Question or message in front of anything. Only the dialog of the model is used.
void draw_question(const pause_model &model, const settings &options, animation &state, areas &out, float width,
                   float height, double now);

//-------------------------------------------------------------------------------------- saving, loading

struct save_model {
    struct slot {
        std::wstring name;
        std::wstring detail;
        bool disabled = false;
    };

    std::wstring title;
    bool main_menu = false;  // city as background instead of the game
    bool on_picture = false;  // without pages: the background is drawn already
    bool open = true;
    std::vector<slot> slots;  // empty = only background and question
    int selected = 0;
    std::vector<hint> hints;
    pause_model question;
};

void draw_save(const save_model &model, const settings &options, animation &state, areas &out, float width, float height,
               double now);

//------------------------------------------------------------------------------------ name of a new profile

constexpr int NAME_LETTERS = 8;

struct name_model {
    std::wstring title;
    bool open = true;
    std::wstring letters[NAME_LETTERS];  // one each, empty = blank
    int selected = 0;
    std::wstring accept;  // button
    std::vector<hint> hints;
};

// out.entries: letters; out.choices: arrows above and below the selected one; out.buttons[0]: accept
void draw_name(const name_model &model, const settings &options, animation &state, areas &out, float width, float height,
               double now);

//---------------------------------------------------------------------------------------------- messages

struct message_model {
    std::wstring title;
    bool open = true;
    std::vector<std::wstring> rows;  // visible ones only
    int selected = -1;               // -1 = none, back_selected or an empty list
    bool back_selected = false;
    int first = 0;                   // number of the first visible message
    int count = 0;
    std::vector<hint> hints;         // the last one is "back"
    pause_model question;            // an opened message
};

constexpr int MESSAGE_ROWS = 8;

// out.entries: rows and, at MESSAGE_ROWS, "back"; out.choices: upper and lower half of the scroll bar
void draw_messages(const message_model &model, const settings &options, animation &state, areas &out, float width,
                   float height, double now);

//------------------------------------------------------------------------- awards, status, city goals

struct status_model {
    struct row {
        std::wstring label;
        std::wstring value;
        float progress = -1.0f;  // 0..1, negative = no bar
        bool reached = false;
    };

    std::wstring title;
    bool open = true;
    std::vector<row> rows;    // visible ones only
    int selected = -1;        // -1 = none or back_selected
    bool back_selected = false;
    int first = 0;            // number of the first visible row
    int count = 0;
    std::wstring explanation;
    std::wstring banner;      // empty = none
    std::vector<hint> hints;  // the last one is "back"
};

constexpr int STATUS_ROWS = 6;

// out.entries: rows and, at STATUS_ROWS, "back"; out.choices: upper and lower half of the scroll bar
void draw_status(const status_model &model, const settings &options, animation &state, areas &out, float width,
                 float height, double now);

//---------------------------------------------------------------------------------------- unlockables

struct gallery_model {
    struct row {
        std::wstring label;
        int number = 0;  // 0 = none
        image icon;
        bool locked = false;
    };

    std::wstring title;
    std::vector<row> rows;  // empty = the picture fills the page
    int selected = -1;
    bool ring = false;      // there is more above and below the rows
    image picture;
    bool locked = false;
    std::wstring name;      // below the picture
    int number = 0;         // of the picture, 0 = none
    int count = 0;
    bool label = false;     // name and number lie on the upper right part of the picture, where the original has a dummy text
    std::vector<hint> hints;  // the last one leaves the page

    // The game draws a figure in front of the page. figure: its place, 0..1 of the screen. The picture is only the
    // backdrop then, the frame is built around the middle of the figure.
    bool has_figure = false;
    area figure;
};

constexpr int GALLERY_ROWS = 7;
constexpr int GALLERY_PICTURE = GALLERY_ROWS;
constexpr int GALLERY_LEAVE = GALLERY_ROWS + 1;

// out.entries: rows, picture and last button hint
void draw_gallery(const gallery_model &model, const settings &options, animation &state, areas &out, float width,
                  float height, double now);

}  // namespace menu_view
