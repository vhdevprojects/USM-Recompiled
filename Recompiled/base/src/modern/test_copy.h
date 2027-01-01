#pragma once

// Test help: lets several copies of the game run side by side. Only with the environment variable USM_TEST_COPY,
// which is set by tools/test/par.js. The copy then has no lock against a second start and keeps its savegames in
// its own folder "userdata" instead of the documents of the user.
extern bool test_copy_active();

// With USM_BACKGROUND=1 as well: the window of a test stays behind all others and never takes the focus
bool test_copy_in_background();
extern void test_copy_patch();  // after main_menu_return_patch, whose place in the picture it continues

// "shot <name>" of the pad script ([Controller] TestScript): the next finished picture becomes photos\<name>.png
extern void test_copy_shot(const char *name);
