#pragma once

// Makes the game out of the player's own USM.exe: translates it to C, compiles and links it. What to run and with which flags stands in engine/recipe.txt,
// so a new version of the translator or of the run time needs no change here.
// Several programs run at once: the C files are written in parts, and what is there is compiled while the next parts are still being written.
// Everything that is made in between lies in build/ of the game folder. Each step and each compiled file carries a key made of all it depends on:
// what fits is used again. That is how it goes on after a cancel, and why another set of mods only compiles what is different.

#include <atomic>
#include <string>
#include <vector>

namespace engine {

enum class step { idle, check, translate, compile, link, done, failed };

enum class problem {
    none,
    cancelled,
    package,      // a part of this package is missing
    unknown_exe,  // no version we know
    no_space,
    translate,
    compile,
    link,         // the finished program could not be made or put into its place
};

struct job {
    std::atomic<step> now{step::idle};
    std::atomic<bool> cancel{false};
    std::atomic<float> part{0};         // of the whole, 0 to 1, never goes back
    std::atomic<int> seconds_left{-1};  // -1 = not known yet
    std::atomic<int> files_done{0};
    std::atomic<int> files{0};
    std::atomic<int> data{-1};             // setup steps of the mods, percent of all. -1 = there are none
    std::atomic<int> data_step{0};         // which of them is at work
    std::atomic<int> data_part{0};         // percent of this one
    std::atomic<bool> data_failed{false};  // one did not work. The game is there all the same, the mod has to do without
    // To be read when now is failed
    problem why = problem::none;
    std::string detail;
    std::vector<std::pair<std::string, std::string>> dropped;  // to be read when now is done: mods left out, id and reason
};

// What a switched on mod brings for the translation. Paths below the game folder
struct mod {
    std::string id;
    std::string code;   // places it changes in the game (live.json)
    std::string dll;    // its own program part, 32 bit, is translated too
    std::string funcs;  // list of the functions in it
    bool optional = false;  // of somebody else: if it cannot be translated, the game is made without it
};

// A setup step of a mod (mod_manifest.h), its program runs in the folder of the mod
struct setup_step {
    std::string id;       // of the mod
    bool warm_up = false; // only makes the first start quicker, may fail
    std::string folder;   // of the mod, whole path with a slash at the end
    std::string program;  // below it
    std::string out;
    std::string write;    // arguments, with the paths filled in
    std::string fresh;
    double seconds = 0;
    double mega = 0;
};

struct settings {
    std::string game;                // folder with USM.exe and engine/
    std::vector<mod> mods;           // the switched on ones that have anything to translate
    std::vector<setup_step> steps;   // of the switched on mods, only those that may run: a program of somebody else waits for the yes of the player
    int processes = 0;               // 0 = by processor and memory
};

struct state {
    bool once_more = false;  // the game has found places changed by a mod of somebody else, they have to be translated too
    bool package = false;    // engine/ is there
    bool made = false;       // the program is there and was made by this package from this exe with these mods
    bool no_data = false;    // the result of a setup step is missing or no longer fits the files of the player
    int first_step = 0;      // the first of those
    bool playable = false;   // a program is there, perhaps an old one
};

struct about_t {
    std::string name;
    std::string base;
    std::string exes;
    bool code = false;  // its translator knows mods that change places in the game
    bool dlls = false;  // ... and mods with a DLL
};

about_t about(const std::string &game);
double needed_mb(const settings &s);              // on the drive of the game folder for making the game, less what is there already
double free_mb(const std::string &game);          // -1 = not known
inline double test_free_mb = -1;                  // for tests: as if so much were free
bool knows_step(const std::string &game, const std::string &sum);  // a setup step this package was made with, see mods::step_sum
state look(const settings &s);
bool known_exe(const settings &s, const std::string &exe);
void make(const settings &s, job &j);  // in a thread
std::string program(const std::string &game);
std::vector<std::string> program_arguments(const std::string &game);

}  // namespace engine
