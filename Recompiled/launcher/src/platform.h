#pragma once

// Everything that is different on another system. A new system (Linux, Android) needs one more file like platform_win.cpp and nothing else.
// All paths and texts are UTF-8, folders end with a slash.

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace platform {

struct glyph {
    int width = 0;  // of the picture
    int height = 0;
    int left = 0;   // from the pen to the picture
    int top = 0;    // from the base line up to the picture
    float advance = 0;
    std::vector<uint8_t> alpha;  // width * height
};

// One letter of the font of the game menus. narrow = the condensed one
bool draw_glyph(bool narrow, int pixels, uint32_t letter, glyph &out);

// Folder "link" shows what is in "target", without a copy. An existing link is replaced, a real folder never.
bool link_folder(const std::string &target, const std::string &link, std::string &error);
bool unlink_folder(const std::string &link, std::string &error);  // only the link, never what is behind it
bool is_link(const std::string &folder);
bool is_from_before(const std::string &file, const std::string &other);  // made and written last before other was written. false = later or not known

// Where the original keeps savegames, and where installations are usually found
std::string original_saves();
std::vector<std::string> usual_places();

// The settings the original keeps outside of its folder (volumes, keys, language), as the text of registry.txt of our game. Only read, empty = none
std::string original_settings();
// The game reads its folder with one byte for each letter: false = letters in it that this Windows cannot write so
bool game_can_read(const std::string &folder);
int game_language();  // 0 to 4 = en, fr, de, es, it. -1 = not known

// wish: empty, "continue" or "load:0" to "load:2", for the game in the variable USM_START
bool start_game(const std::string &program, const std::vector<std::string> &arguments, const std::string &wish, std::string &error);
bool game_is_running();

// Linux: a program file carries no icon there. Two starters with our icons, in our folder and in the menu of the desktop. Windows: nothing to do
void make_starters(const std::string &folder, const std::string &program);

// A program in the background: lowest priority, no window, its output goes into a file. It ends together with this object and with the launcher,
// also what it has started itself.
class process {
public:
    process();
    ~process();
    bool start(const std::vector<std::string> &words, const std::string &folder, const std::map<std::string, std::string> &variables, const std::string &output, std::string &error);
    bool finished(int &code);

private:
    struct inner;
    std::unique_ptr<inner> m_inner;
};

// For the new graphics. The answer of a process of its own, see graphics_win.cpp
struct graphics {
    enum answer { unknown, good, no_vulkan, too_old, little_memory, no_start } what = unknown;
    std::string name;  // of the card
    double memory_mb = 0;
};
// dxvk: the file, "" = not needed. features: names of Vulkan, between them spaces
graphics check_graphics(const std::string &dxvk, double needed_mb, const std::string &vulkan, const std::string &features);

double free_memory_mb();
void keep_awake(bool on);  // the PC does not go to sleep meanwhile

}  // namespace platform
