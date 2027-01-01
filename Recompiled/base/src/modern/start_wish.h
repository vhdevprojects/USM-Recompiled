#pragma once

// What the launcher asks for: environment variable USM_START = continue, load:0, load:1 or load:2. The game goes through its main menu by itself then.
// Everything else, or no variable: the main menu as always. A wish that does not work out within a minute is dropped, the menu stays.
extern void start_wish_patch();
