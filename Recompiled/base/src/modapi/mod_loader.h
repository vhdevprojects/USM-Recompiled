#pragma once

#include <string>
#include <vector>

// Finds the mods in mods\<name>\mod.json, starts their DLLs and answers their calls (usm_mod_api.h). Folders without a
// mod.json (suits, textures, menu, look) stay what they are: loose files that count more than those of any mod.
namespace mod_loader {

// In DllMain: takes over the call of WinMain. Everything else happens there, outside of the lock Windows holds while it loads
// DLLs, but before the first code of the game's own start.
void prepare();

// Full path of the file that counts, "" = nobody has it. name = "menu\\torch.dds"
std::string find_file(const std::string &name);
// All folders with this name that exist, the most important one first, with a backslash at the end. name = "textures"
std::vector<std::string> folders(const std::string &name);

bool is_running(const char *id);

}  // namespace mod_loader
