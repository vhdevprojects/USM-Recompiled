#pragma once

// A game folder made by the launcher has its own savegames and settings: savegames below userdata\, the settings of the original (volumes, keys,
// language) under a registry key of their own. So the original installation stays as it is, whatever is played here. Switched on by the file
// userdata\own_folder.txt, which only the launcher writes. Without it everything is where it always was.
extern void own_folder_patch();
