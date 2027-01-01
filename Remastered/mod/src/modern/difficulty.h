#pragma once

// Difficulty of the whole game, see [Difficulty] in usm_modern.ini.
extern void difficulty_patch();

namespace difficulty {

enum level_id { FRIENDLY, AMAZING, SPECTACULAR, ULTIMATE, LEVEL_COUNT };

// AMAZING = the original game. Always AMAZING during a session of the arena, which has grades of its own.
int level();
const char *name(int level);

// Of the running savegame, in the main menu of the one "continue" takes. Stored at once.
int chosen_level();
void choose_level(int level);

}  // namespace difficulty
