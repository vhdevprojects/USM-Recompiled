#pragma once

// Loads the game's own sound bank with Carnage's voice and tentacles while he is played, see [Carnage] OwnSounds in
// usm_modern.ini. After carnage_patch.
extern void carnage_sounds_patch();

// The names of the sound groups in his attack animations (tent_long, exert_attack ...) are answered: with his own sounds if
// the bank is there, otherwise with those of Venom. Only then they may stand in the pack.
extern bool carnage_sounds_installed();
