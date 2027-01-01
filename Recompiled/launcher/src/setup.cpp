#include "setup.h"

#include "engine.h"
#include "files.h"
#include "mod_manifest.h"
#include "platform.h"

#include <map>

namespace setup {

namespace {

using namespace files;

struct known_file {
    const char *name;
    uintmax_t size;
};
constexpr known_file FILES[] = {
#include "files.inc"
};

constexpr const char *MARK = "userdata/own_folder.txt";
constexpr const char *SAVES = "userdata/Activision/Ultimate Spider-Man/Save/";
constexpr const char *PLAYER_FILES[] = {"usm_modern.ini", "usm_suits.ini", "usm_webshooters.ini", "usm_awards.ini", "usm_crimes.ini", "usm_side_jobs.ini", "usm_storm.ini",
                                        "usm_arena.txt", "usm_difficulty.txt", "usm_liberty.txt", "usm_heroes.txt", "usm_saves.txt"};

uintmax_t size_of(const std::string &p)
{
    std::error_code e;
    const auto size = fs::file_size(path(p), e);
    return e ? 0 : size;
}

// In the builds up to now USM.exe has the name of the game
std::string place_of(const std::string &original, const std::string &name)
{
    const std::string other = original + "Ultimate Spider-Man Remastered.exe";
    if (name != "USM.exe" || exists(original + name)) {
        return original + name;
    }
    return exists(other) ? other : exists(original + files::EXE_PLACE) ? original + files::EXE_PLACE : original + name;
}

bool copy(const std::string &from, const std::string &to, std::string &error)
{
    std::error_code e;
    const auto part = to + ".new";
    patiently(e, [&] { fs::copy_file(path(from), path(part), fs::copy_options::overwrite_existing, e); });
    if (!e) {
        fs::permissions(path(part), fs::perms::owner_write, fs::perm_options::add, e);  // from a disc: read only
        patiently(e, [&] { fs::rename(path(part), path(to), e); });
    }
    if (e) {
        error = text_of(path(to).filename()) + ": " + e.message();
        return false;
    }
    return true;
}

// The game only reads its archives, sounds and films. Texts and ini files it also writes (packs/pc/string_hash_dictionary.txt), and a write into a hard
// link would change the original too. So only these kinds are linked, everything else is copied (4 MB).
bool only_read(const fs::path &file)
{
    auto kind = text_of(file.extension());
    std::transform(kind.begin(), kind.end(), kind.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    constexpr const char *KINDS[] = {".pcpack", ".wbk", ".pak", ".dat", ".atvi", ".bin"};
    return std::find(std::begin(KINDS), std::end(KINDS), kind) != std::end(KINDS);
}

bool same_drive(const std::string &original, const std::string &target)
{
    if (other_drive) {
        return false;
    }
    std::error_code e;
    const auto test = path(target + "link_test.tmp");
    fs::remove(test, e);
    fs::create_hard_link(path(original + "data/packs/amalga_PC.PAK"), test, e);
    const bool ok = !e;
    fs::remove(test, e);
    return ok;
}

// File by file. What is there already and the same stays.
bool fill_data(const std::string &original, const std::string &target, std::string &error)
{
    std::error_code e;
    const auto from = path(original + "data");
    const auto to = path(target + "data");
    fs::create_directories(to, e);
    fs::recursive_directory_iterator it(from, e);
    for (const fs::recursive_directory_iterator end; !e && it != end; it.increment(e)) {
        const auto place = to / it->path().lexically_relative(from);
        std::error_code f;
        if (it->is_directory(f)) {
            fs::create_directories(place, f);
            continue;
        }
        if (only_read(it->path())) {
            if (fs::equivalent(it->path(), place, f)) {
                continue;
            }
            auto part = place;
            part += ".new";
            fs::remove(part, f);
            fs::create_hard_link(it->path(), part, f);
            if (!f) {
                fs::rename(part, place, f);
            }
            if (!f) {
                continue;
            }
        } else if (fs::exists(place, f)) {
            continue;  // written by the game since then
        }
        if (!copy(text_of(it->path()), text_of(place), error)) {
            return false;
        }
    }
    if (e) {
        error = "data: " + e.message();
    }
    return !e;
}

bool bring_data(const std::string &original, const std::string &target, data_way &way, std::string &error)
{
    std::error_code e;
    const bool folder = fs::exists(path(target + "data"), e) && !platform::is_link(target + "data");
    way = same_drive(original, target) ? data_way::hard_links : folder ? data_way::copy : data_way::folder_link;
    if (way == data_way::folder_link) {
        if (platform::link_folder(original + "data", target + "data", error)) {
            return true;
        }
        way = data_way::copy;
    }
    if (platform::is_link(target + "data") && !platform::unlink_folder(target + "data", error)) {
        return false;
    }
    if (way == data_way::copy) {
        if (const auto space = fs::space(path(target), e); !e && space.available < 2'500'000'000ull) {
            error = "data: 2.5 GB";
            return false;
        }
    }
    return fill_data(original, target, error);
}

// One file of the player. Never over one that is here, unless he wants that: then the old one stays in userdata/replaced
bool take_file(const std::string &from, const std::string &target, const std::string &name, take what, std::atomic<int> &count, std::string &error)
{
    std::error_code e;
    if (!exists(from) || (exists(target + name) && what != take::replace)) {
        return true;
    }
    if (exists(target + name)) {
        const auto first = target + "userdata/replaced/" + text_of(path(name).filename());
        auto old = first;
        for (int i = 2; exists(old); ++i) {  // never over one that was kept earlier
            old = first + "." + std::to_string(i);
        }
        fs::create_directories(path(target + "userdata/replaced"), e);
        if (!copy(target + name, old, error)) {
            return false;
        }
    }
    if (!copy(from, target + name, error)) {
        return false;
    }
    ++count;
    return true;
}

// Folders of earlier Remastered versions: the chosen one, then the one played last
std::vector<std::string> earlier_versions(const std::string &original, const std::string &target)
{
    const auto time_of = [](const std::string &p) {
        std::error_code e;
        const auto t = fs::last_write_time(path(p + "usm_modern.ini"), e);
        return e ? fs::file_time_type::min() : t;
    };
    std::vector<std::string> out;
    if (saves_only_from.empty()) {
        for (const auto &f : find_originals(target)) {
            std::error_code e;
            if (exists(f + "usm_modern.ini") && !fs::equivalent(path(f), path(original), e)) {
                out.push_back(f);
            }
        }
        std::stable_sort(out.begin(), out.end(), [&](const auto &a, const auto &b) { return time_of(a) > time_of(b); });
        out.resize(std::min<size_t>(out.size(), 1));
    }
    out.insert(out.begin(), original);
    return out;
}

// The game also writes files for empty slots, nothing but zeros. They are no savegames and must not hide one of another place
bool is_savegame(const std::string &file)
{
    std::string data;
    return files::read(file, data) && std::any_of(data.begin(), data.end(), [](char c) { return c != 0; });
}

bool take_over(const std::string &original, const std::string &target, take what, work &w)
{
    const auto versions = earlier_versions(original, target);
    std::vector<std::string> places;
    for (const auto &v : versions) {
        if (exists(v + MARK)) {
            places.push_back(v + SAVES);
        }
    }
    places.push_back(saves_only_from.empty() ? platform::original_saves() : saves_only_from);
    w.saves = 0;
    for (const char *name : {"Save0", "Save1", "Save2"}) {
        for (const auto &from : places) {
            if (is_savegame(from + name)) {
                const auto how = is_savegame(target + SAVES + name) ? what : take::replace;  // an empty slot here hides nothing
                if (!take_file(from + name, target, std::string{SAVES} + name, how, w.saves, w.error)) {
                    return false;
                }
                break;
            }
        }
    }
    for (const char *name : PLAYER_FILES) {
        for (const auto &from : versions) {
            if (exists(from + name)) {
                if (!take_file(from + name, target, name, what, w.others, w.error)) {
                    return false;
                }
                break;
            }
        }
    }
    // Volumes, keys and language: the game keeps them in this file, the original in the registry of Windows
    constexpr const char *SETTINGS = "registry.txt";
    if (exists(versions[0] + SETTINGS)) {
        return take_file(versions[0] + SETTINGS, target, SETTINGS, what, w.others, w.error);
    }
    if (const auto text = platform::original_settings(); !text.empty() && !exists(target + SETTINGS)) {
        w.others += write(target + SETTINGS, text) ? 1 : 0;
    }
    return true;
}

// What the launcher has put into mods/remastered: a picture that still looks like then is not the player's, and may be replaced by a newer one.
// userdata/pictures.txt: first line "state=NUMBER", then for each file "size time time_of_the_source name"
class picture_list {
public:
    struct entry {
        uintmax_t size = 0;
        long long time = 0;
        long long source_time = 0;
        bool operator==(const entry &) const = default;
    };

    explicit picture_list(const std::string &target) : m_file(target + "userdata/pictures.txt")
    {
        std::string text;
        this->m_known = read(this->m_file, text);
        size_t at = 0;
        while (at < text.size()) {
            const auto end = std::min(text.find('\n', at), text.size());
            const auto line = text.substr(at, end - at);
            at = end + 1;
            entry n;
            int used = 0;
            if (line.rfind("state=", 0) == 0) {
                this->state = line.substr(6);
            } else if (std::sscanf(line.c_str(), "%ju %lld %lld %n", &n.size, &n.time, &n.source_time, &used) == 3 && used > 0) {
                this->files[line.substr(static_cast<size_t>(used))] = n;
            }
        }
    }

    bool is_known() const { return this->m_known; }

    bool save() const
    {
        std::string text = "state=" + this->state + "\n";
        for (const auto &[name, n] : this->files) {
            text += std::to_string(n.size) + " " + std::to_string(n.time) + " " + std::to_string(n.source_time) + " " + name + "\n";
        }
        std::error_code e;
        fs::create_directories(path(this->m_file).parent_path(), e);
        return write(this->m_file, text);
    }

    static entry look(const fs::path &file, long long source_time)
    {
        std::error_code e;
        const auto size = fs::file_size(file, e);
        return {e ? 0 : size, time_of(file), source_time};
    }

    static long long time_of(const fs::path &file)
    {
        std::error_code e;
        const auto t = fs::last_write_time(file, e);
        return e ? 0 : static_cast<long long>(t.time_since_epoch().count());
    }

    std::string state;  // number of the pictures in mod.json when they were looked for last
    std::map<std::string, entry> files;

private:
    std::string m_file;
    bool m_known = false;
};

std::string picture_number(const std::string &mod_json)
{
    std::string text;
    std::string error;
    std::map<std::string, std::string> values;
    return files::read(mod_json, text) && mod_manifest::reader{text}.read(values, error) ? values["pictures"] : "";
}

// "complete": true = the mod brings all its pictures itself
bool is_complete(const std::string &mod_json)
{
    std::string text;
    std::string error;
    std::map<std::string, std::string> values;
    return files::read(mod_json, text) && mod_manifest::reader{text}.read(values, error) && values["complete"] == "true";
}

// One picture: linked if it is missing, or newer in the original and here still as the launcher has put it. ini files may be edited, they are copied
bool bring_picture(const fs::path &from, const fs::path &goal, const std::string &name, const std::string &target, picture_list &list, work &w)
{
    std::error_code e;
    const auto source_time = picture_list::time_of(from);
    const auto old = list.files.find(name);
    if (fs::exists(goal, e)) {
        if (fs::equivalent(from, goal, e)) {
            list.files[name] = picture_list::look(goal, source_time);
            return true;
        }
        if (old != list.files.end()) {
            if (picture_list::look(goal, old->second.source_time) != old->second || source_time <= old->second.source_time) {
                return true;  // changed by the player, or nothing new
            }
        } else if (list.is_known() || source_time <= picture_list::time_of(goal) || !platform::is_from_before(text_of(goal), target + MARK)) {
            return true;
        } else {  // made by a launcher that kept no list: most likely ours, so the old one is kept
            const auto kept = path(target + "userdata/replaced/pictures/" + name);
            fs::create_directories(kept.parent_path(), e);
            fs::rename(goal, kept, e);
            if (e) {
                return true;
            }
        }
    }
    fs::create_directories(goal.parent_path(), e);
    e.clear();
    bool linked = false;
    if (from.extension() != ".ini") {
        auto part = goal;
        part += ".new";
        fs::remove(part, e);
        fs::create_hard_link(from, part, e);
        if (!e) {
            fs::rename(part, goal, e);  // a new name, never a write into the file that is there
        }
        linked = !e;
    }
    if (!linked && !copy(text_of(from), text_of(goal), w.error)) {
        return false;
    }
    list.files[name] = picture_list::look(goal, source_time);
    ++w.pictures;
    return true;
}

// The pictures and models of the Remastered mod (3 GB) are not in the package. An earlier version has them, in mods/ or mods/remastered/. They get into our
// mods/remastered as a second name of the same file, so they need no space. The game only reads them.
bool bring_pictures(const std::vector<std::string> &versions, const std::string &target, work &w)
{
    std::error_code e;
    const auto place = target + "mods/remastered/";
    if (!exists(place + "mod.json") || is_complete(place + "mod.json")) {
        return true;
    }
    picture_list list{target};
    const auto number = picture_number(place + "mod.json");
    for (const char *name : {"menu", "look", "suits", "textures", "webshooters"}) {
        for (const auto &version : versions) {
            auto from = version + "mods/remastered/" + name;
            if (!fs::is_directory(path(from), e)) {
                from = version + "mods/" + name;
            }
            if (!fs::is_directory(path(from), e)) {
                continue;
            }
            const auto to = place + name;
            if (!same_drive(version, target)) {  // as the data: a link, the earlier version has to stay
                std::string ignored;
                if (!fs::exists(path(to), e) || platform::is_link(to)) {
                    w.pictures += platform::link_folder(from, to, ignored) ? 1 : 0;
                }
                break;
            }
            if (platform::is_link(to) && !platform::unlink_folder(to, w.error)) {
                return false;
            }
            fs::recursive_directory_iterator it(path(from), e);
            for (const fs::recursive_directory_iterator end; !e && it != end; it.increment(e)) {
                const auto below = it->path().lexically_relative(path(from));
                std::error_code f;
                if (it->is_directory(f)) {
                    fs::create_directories(path(to) / below, f);
                } else if (!bring_picture(it->path(), path(to) / below, std::string{name} + "/" + text_of(below), target, list, w)) {
                    list.save();
                    return false;
                }
            }
            break;
        }
    }
    // An original with older pictures than the mod needs: look again the next time
    const auto theirs = picture_number(versions[0] + "mods/remastered/mod.json");
    w.original_older = !number.empty() && !theirs.empty() && std::atoll(theirs.c_str()) < std::atoll(number.c_str());
    list.state = w.original_older ? "" : number;
    list.save();
    return true;
}

bool make(const std::string &original, const std::string &target, take what, work &w)
{
    std::error_code e;
    w.now = step::files;
    fs::create_directories(path(target + "userdata"), e);
    for (const auto &f : FILES) {
        const std::string name = f.name;
        if (name.find('/') == std::string::npos && !copy(place_of(original, name), target + (name == "USM.exe" ? files::EXE_PLACE : name), w.error)) {
            return false;
        }
    }
    if (exists(original + "shaders") && !exists(target + "shaders")) {
        fs::copy(path(original + "shaders"), path(target + "shaders"), fs::copy_options::recursive, e);
    }

    w.now = step::link;
    data_way way{};
    if (!bring_data(original, target, way, w.error)) {
        return false;
    }

    w.now = step::pictures;
    if (!bring_pictures(earlier_versions(original, target), target, w)) {
        return false;
    }

    // Afterwards both games go their own ways
    w.now = step::saves;
    fs::create_directories(path(target + SAVES), e);
    fs::create_directories(path(target + "userdata/Activision/Ultimate Spider-Man/Screenshot"), e);
    if (what != take::nothing && !take_over(original, target, what, w)) {
        return false;
    }
    w.now = step::settings;
    if (!write(target + MARK, "This folder has its own savegames (below userdata) and its own settings. Written by the launcher, do not delete it.\n"
                              "Original=" + original + "\nData=" + (way == data_way::hard_links ? "hard links" : way == data_way::folder_link ? "folder link" : "copy") + "\n")) {
        w.error = MARK;
        return false;
    }
    return true;
}

}  // namespace

void look_for_pictures(const std::string &target, work &w)
{
    w.error.clear();
    w.pictures = 0;
    w.original_gone = false;
    w.original_older = false;
    const auto original = original_of(target);
    const auto number = picture_number(target + "mods/remastered/mod.json");
    if (!is_done(target) || original.empty() || is_complete(target + "mods/remastered/mod.json") || (!number.empty() && picture_list{target}.state == number)) {
        return;
    }
    std::error_code e;
    if (!fs::is_directory(path(original), e)) {
        w.original_gone = true;
        return;
    }
    bring_pictures({original}, target, w);
}

bool lacks_pictures(const std::string &target)
{
    const auto place = target + "mods/remastered/";
    for (const char *name : {"menu", "look", "suits", "textures", "webshooters"}) {
        if (platform::is_link(place + name) && !exists(place + name)) {
            return true;
        }
    }
    std::error_code e;
    const auto number = picture_number(place + "mod.json");
    const auto original = original_of(target);
    return !is_complete(place + "mod.json") && !number.empty() && !original.empty() && picture_list{target}.state != number && !fs::is_directory(path(original), e);
}

result check(const std::string &original, const std::string &target)
{
    result r;
    std::error_code e;
    r.own_folder = fs::equivalent(path(original), path(target), e);
    r.bad_path = !platform::game_can_read(target);
    for (const auto &f : FILES) {
        const auto size = size_of(place_of(original, f.name));
        if (size == 0) {
            r.example = r.missing++ == 0 ? f.name : r.example;
        } else if (f.name == std::string{"USM.exe"}) {
            r.wrong_exe = !engine::known_exe({target, {}, {}, 0}, place_of(original, f.name));
        } else if (f.size != 0 && size != f.size) {
            ++r.different;
        }
    }
    r.way = same_drive(original, target) ? data_way::hard_links : data_way::folder_link;
    return r;
}

namespace {

bool is_game(const fs::path &p)
{
    std::error_code e;
    return exists(place_of(text_of(p) + "/", "USM.exe")) && fs::exists(p / "data" / "packs", e);
}

// The folder itself and what lies up to "deep" levels below it, the nearest first. Not our own folder, no links, and an end also in a very full folder
std::vector<std::string> games_in(const fs::path &start, int deep, const std::string &target)
{
    constexpr size_t MOST = 4000;
    std::vector<std::string> found;
    std::vector<std::pair<fs::path, int>> folders{{start, 0}};
    for (size_t i = 0; i < folders.size(); ++i) {
        const auto [folder, level] = folders[i];
        std::error_code e;
        if (fs::equivalent(folder, path(target), e)) {
            continue;
        }
        if (is_game(folder)) {
            found.push_back(text_of(folder) + "/");
            continue;
        }
        if (level == deep) {
            continue;
        }
        e.clear();
        for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, e), end; !e && it != end && folders.size() < MOST; it.increment(e)) {
            std::error_code no;
            if (it->is_directory(no) && !it->is_symlink(no)) {
                folders.emplace_back(it->path(), level + 1);
            }
        }
    }
    return found;
}

fs::path without_slash(const std::string &folder)
{
    const auto p = path(folder);
    return p.has_filename() || p == p.root_path() ? p : p.parent_path();
}

}  // namespace

std::string find_near(const std::string &chosen, const std::string &target)
{
    if (chosen.empty() || check(chosen, target).missing == 0) {
        return chosen;
    }
    const auto start = without_slash(chosen);
    std::vector<std::string> found = games_in(start, 3, target);
    auto above = start;
    for (int i = 0; i < 2 && found.empty() && above.has_relative_path(); ++i) {  // the folder "data" or "packs" of the game was chosen
        above = above.parent_path();
        std::error_code e;
        if (is_game(above) && !fs::equivalent(above, path(target), e)) {
            found.push_back(text_of(above) + "/");
        }
    }
    std::string best = chosen;
    int missing = check(chosen, target).missing;
    for (const auto &f : found) {
        if (const auto c = check(f, target); c.missing < missing) {
            best = f;
            missing = c.missing;
        }
    }
    return best;
}

std::vector<std::string> find_originals(const std::string &target)
{
    std::vector<std::string> found;
    const auto own = without_slash(target);
    auto places = platform::usual_places();
    places.insert(places.begin(), {text_of(own.parent_path()) + "/", text_of(own.parent_path().parent_path()) + "/"});
    for (const auto &place : places) {
        for (const auto &game : games_in(without_slash(place), 2, target)) {
            if (std::find(found.begin(), found.end(), game) == found.end()) {
                found.push_back(game);
            }
        }
    }
    return found;
}

bool is_done(const std::string &target)
{
    return exists(target + MARK) && exists(target + files::exe_in(target)) && exists(target + "data/packs");
}

bool is_broken(const std::string &target)
{
    return exists(target + MARK) && !is_done(target);
}

std::string original_of(const std::string &target)
{
    std::string text;
    read(target + MARK, text);
    const auto at = text.find("Original=");
    return at == std::string::npos ? std::string{} : text.substr(at + 9, text.find('\n', at) - at - 9);
}

bool has_own_files(const std::string &target)
{
    const auto here = [&](const std::string &name) { return exists(target + name); };
    return here(std::string{SAVES} + "Save0") || here(std::string{SAVES} + "Save1") || here(std::string{SAVES} + "Save2") || std::any_of(std::begin(PLAYER_FILES), std::end(PLAYER_FILES), here);
}

std::string saves_of(const std::string &target) { return target + SAVES; }

void run(const std::string &original, const std::string &target, take what, work &w)
{
    w.error.clear();
    w.saves = -1;
    w.others = 0;
    w.pictures = 0;
    w.now = make(original, target, what, w) ? step::done : step::failed;
}

}  // namespace setup
