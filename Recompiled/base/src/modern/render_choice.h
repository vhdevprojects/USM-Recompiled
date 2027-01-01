#pragma once

// Graphics (Remastered or Original) and style (Modern, Spider-Verse, Noir or Sixties): usm_modern.ini, [Look] Graphics and Style, [Remastered].
//
// Files from before the key Graphics keep the choice of the player: without the key, or with "auto", Style=0 means Original and every
// other style Remastered. The host reads the file with the same rule before Direct3D starts. What the host gets: render_choice_api.h
namespace render_choice {

enum class renderer {
    none,      // 32 bit version: Remastered is the look of look.cpp
    ready,     // the new renderer runs or can be switched on at once
    original,  // started with the original graphics, the new ones need a restart
    failed     // could not start, the game is drawn as in the 32 bit version
};

renderer state();
const char *why_failed();  // may be empty

bool remastered();  // as chosen, also while a restart is needed for it
void choose_remastered(bool on);
bool waits_for_restart();

// Numbers in the ini of the player: never change their meaning, new styles go to the end
enum style_number { STYLE_MODERN = 1, STYLE_VERSE = 2, STYLE_NOIR = 3, STYLE_SIXTIES = 4, STYLE_LAST = STYLE_SIXTIES };

int style();  // one of the numbers above, also while Original is chosen
void choose_style(int style);

// For look.cpp: 0 = Original, else as style(). 0 also while a restart is needed.
int shown_style();

// Reads the ini again and tells the host. After every change of these keys and of the quality preset.
void refresh();

// The settings page opens or closes
void page_shown(bool open);

}  // namespace render_choice
