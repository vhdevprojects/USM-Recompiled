#pragma once

#include <string>

// Name of a key by its scan code, in the language of the game. Windows only knows the names of its own keyboard layout:
// in English menus a German Windows would show "EINGABE". Empty = the key has no name.
extern std::wstring key_name_of(unsigned scan_code);

// The same in the code page of the game's fonts (1252)
extern std::string key_name_1252(unsigned scan_code);
