#pragma once

// The one list of all changes of the game's code and tables: address, kind, size, target and owner.
//
// Everything that writes into USM.exe has to pass usm_patch_note() right before it writes. REDIRECT, SET_JUMP, set_vfunc
// (utility.h), set_nop (main.cpp) and code_patch::write do it already, so their callers need nothing. What still writes by
// itself is found by compare(): it holds the code against a copy from the start.
//
// This is also the list a static recompilation of USM.exe would need: there a jump written at run time has no effect, a
// replaced function or a call site can be taken over by name, and bytes inside of a function have to be done by hand.
//
// PatchList=1 in [Debug] of usm_modern.ini or USM_PATCH_LIST=1 in the environment writes usm_patches.txt.

#include "../utility/patch_note.h"

namespace patch_registry {

// Name of the group that is being installed, for the entries that follow. Has to stay valid.
void set_owner(const char *name);
const char *owner();

bool wanted();

// Copy of code and tables as they are now. Before the first change, only for the list
void remember_original();

// Changed bytes that nobody has noted are added for the owner of now
void compare();

void write_list();

}  // namespace patch_registry
