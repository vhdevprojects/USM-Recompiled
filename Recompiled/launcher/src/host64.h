// host64.ini in the game folder: real full screen of the 64 bit program. It is off as long as the file or the line is missing.
// Switched on for everybody by engine/recipe.txt: host64.FullScreen=1 (0 = off). HDR does not work yet and has no switch. A file the player has changed is left alone.
#pragma once

#include "files.h"
#include "sha256.h"

#include <string>

namespace host64 {

inline bool is_on(const std::string &recipe, const std::string &name)
{
    return ("\n" + recipe).find("\nhost64." + name + "=1") != std::string::npos;
}

inline void write(const std::string &folder)
{
    const auto file = folder + "host64.ini";
    const auto note = folder + "userdata/host64.sum";  // of the file the launcher wrote itself
    std::string recipe, now, sum;
    if (!files::read(folder + "engine/recipe.txt", recipe)) {
        return;
    }
    const bool there = files::exists(file);
    if (there && (!files::read(file, now) || !files::read(note, sum) || sum != sha256::of(now))) {
        return;  // of the player
    }
    const bool full_screen = is_on(recipe, "FullScreen");
    std::error_code e;
    if (!full_screen) {
        if (there) {
            files::fs::remove(files::path(file), e);
            files::fs::remove(files::path(note), e);
        }
        return;
    }
    const std::string text = "; Real full screen of the 64 bit version. 1 = can be used, 0 = off. It also needs Borderless=0 in usm_modern.ini\r\n"
                             "; The launcher does not touch this file again once you change it.\r\nFullScreen = 1\r\n";
    if (text != now) {
        files::write(note, sha256::of(text));  // first: a file without its note would count as one of the player
        files::write(file, text);
    }
}

}  // namespace host64
