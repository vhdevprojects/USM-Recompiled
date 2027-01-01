#pragma once

struct IDirect3DDevice9;

// Test help: writes small copies of the pictures the game shows, with their time, to find screens that are only seen
// for a moment. Only with the environment variable USM_LOAD_FILM = an existing folder. USM_LOAD_FILM_WIDTH: size of
// the copies, 480 without it. Called before every Present.
extern void load_film_picture(IDirect3DDevice9 *dev);
