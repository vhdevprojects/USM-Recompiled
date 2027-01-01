#pragma once

// Makes the game folder: the folder of the launcher gets the data of the original without using its space twice, copies of its few small files, and its own savegames
// and settings. The original is only read. Can be repeated at any time, what is there already of the player stays.

#include <atomic>
#include <string>
#include <vector>

namespace setup {

// How the data gets here. hard_links: the same files under a second name, they stay even if the original is moved or deleted. Only possible on the
// same drive. folder_link: the original has to stay where it is. copy: if neither is possible.
enum class data_way { hard_links, folder_link, copy };

struct result {
    int missing = 0;
    int different = 0;        // other size than in the known version
    bool wrong_exe = false;   // the translator only fits the versions of USM.exe named in engine/recipe.txt
    bool own_folder = false;  // the folder of the launcher itself
    bool bad_path = false;    // the game could not read the name of our own folder
    std::string example;      // first missing file
    data_way way = data_way::folder_link;

    bool good() const { return missing == 0 && !wrong_exe && !own_folder && !bad_path; }
};

inline bool other_drive = false;  // for tests: as if hard links were not possible
inline std::string saves_only_from;  // for tests: this folder in place of the one in the documents, and no search for other installations

// Savegames, progress and settings of an earlier installation. Always copies, the originals are never changed.
enum class take { nothing, missing, replace };  // replace: what is here already is moved to userdata/replaced first

result check(const std::string &original, const std::string &target);

// The folder of the game near the chosen one: up to three levels below, or above if its folder "data" was chosen. The chosen one if there is none
std::string find_near(const std::string &chosen, const std::string &target);

// Installations next to us and at the usual places
std::vector<std::string> find_originals(const std::string &target);

bool is_done(const std::string &target);
bool is_broken(const std::string &target);  // it was set up once, but something is gone
std::string original_of(const std::string &target);
std::string saves_of(const std::string &target);

enum class step { idle, files, link, pictures, saves, settings, done, failed };

struct work {
    std::atomic<step> now{step::idle};
    std::string error;  // to be read when now is failed
    std::atomic<int> saves{-1};  // savegames taken over, -1 = not wanted
    std::atomic<int> others{0};  // files with progress and settings taken over
    std::atomic<int> pictures{0};  // pictures and models for the Remastered mod, from an earlier version
    std::atomic<bool> original_gone{false};    // the folder with new pictures is not there
    std::atomic<bool> original_older{false};   // it is there, but its pictures are older than the mod
};

// After an update: links what is missing or newer in the folder of the original. A picture of the player is never touched, nothing is taken away.
// Looks only if "pictures" in the mod.json of the mod is another number than the last time; without that number each time
void look_for_pictures(const std::string &target, work &w);
bool lacks_pictures(const std::string &target);  // newer ones are needed and the original is gone, or the link to it leads nowhere

void run(const std::string &original, const std::string &target, take what, work &w);
bool has_own_files(const std::string &target);  // savegames or progress are here already  // in a thread

}  // namespace setup
