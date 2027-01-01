#pragma once

// "Add a mod": brings the folder of a mod from anywhere on this PC into mods/. On the same drive the files are hard links: at once, no extra space, and what
// was chosen can be deleted afterwards. Otherwise they are copied. mod.json comes last, so a mod that is only half there is never in the list.
// Files the player already has in the folder of the mod stay, the same ones are not copied again: a stopped copy goes on where it was.

#include "files.h"
#include "mod_manifest.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace add_mod {

namespace fs = files::fs;

enum class step { idle, look, copy, done, failed };
enum class problem { none, no_mod, bad_file, here_already, space, copy, stopped };

struct work {
    std::atomic<step> now{step::idle};
    std::atomic<bool> cancel{false};
    std::atomic<uint64_t> all{0};     // bytes
    std::atomic<uint64_t> so_far{0};
    problem why = problem::none;      // the rest is to be read when now is done or failed
    std::string detail;
    std::vector<std::string> ids;     // what was brought in
};

struct found {
    fs::path from;
    std::string id;
};

inline bool is_inside(const fs::path &what, const fs::path &folder)
{
    std::error_code e;
    for (auto p = fs::weakly_canonical(what, e); !p.empty(); p = p.parent_path()) {
        if (fs::equivalent(p, folder, e)) {
            return true;
        }
        if (p == p.parent_path()) {
            break;
        }
    }
    return false;
}

// The chosen folder itself, or the nearest ones below it (three levels): "Downloads/my_mod/mods/my_mod" is found from each of them
inline std::vector<found> look(const fs::path &chosen, const fs::path &own_mods, work &w)
{
    std::vector<found> out;
    std::vector<fs::path> level{chosen};
    for (int depth = 0; depth <= 3 && out.empty() && !level.empty() && !w.cancel; ++depth) {
        std::vector<fs::path> next;
        for (const auto &place : level) {
            std::error_code e;
            if (is_inside(place, own_mods)) {
                w.why = problem::here_already;
                continue;
            }
            if (fs::exists(place / "mod.json", e)) {
                std::string text;
                mod_manifest::manifest about;
                std::string error;
                files::read(files::text_of(place / "mod.json"), text);
                if (mod_manifest::read_manifest(text, "win32", about, error, files::text_of(place.filename()))) {
                    out.push_back({place, about.id});
                } else {
                    w.why = problem::bad_file;
                    w.detail = files::text_of(place.filename()) + "/mod.json: " + error;
                }
                continue;
            }
            int count = 0;
            for (fs::directory_iterator it(place, fs::directory_options::skip_permission_denied, e), end; !e && it != end && count < 2000; it.increment(e), ++count) {
                std::error_code f;
                if (it->is_directory(f) && !it->is_symlink(f)) {
                    next.push_back(it->path());
                }
            }
        }
        level = std::move(next);
    }
    return out;
}

// Where it goes: over the folder that has this mod already, otherwise into a new one with the name of the id
inline fs::path place_of(const std::string &id, const fs::path &own_mods)
{
    std::error_code e;
    for (fs::directory_iterator it(own_mods, e), end; !e && it != end; it.increment(e)) {
        std::string text;
        mod_manifest::manifest about;
        std::string error;
        if (files::read(files::text_of(it->path() / "mod.json"), text) && mod_manifest::read_manifest(text, "win32", about, error, files::text_of(it->path().filename())) && about.id == id) {
            return it->path();
        }
    }
    return own_mods / files::path(id);
}

inline bool same(const fs::path &from, const fs::path &to)
{
    std::error_code e;
    if (!fs::exists(to, e)) {
        return false;
    }
    if (fs::equivalent(from, to, e)) {
        return true;
    }
    const auto size = fs::file_size(from, e);
    if (e || fs::file_size(to, e) != size || e) {
        return false;
    }
    const auto old = fs::last_write_time(from, e);
    return !e && fs::last_write_time(to, e) == old && !e;
}

// Beside its place first: a file is there whole or not at all, and a link to something else is not written through
inline bool bring(const fs::path &from, const fs::path &to, std::string &error)
{
    std::error_code e;
    fs::create_directories(to.parent_path(), e);
    auto beside = to;
    beside += ".part";
    fs::remove(beside, e);
    fs::create_hard_link(from, beside, e);
    if (e) {
        e.clear();
        fs::copy_file(from, beside, e);
        if (!e) {
            std::error_code f;
            fs::last_write_time(beside, fs::last_write_time(from, f), f);
        }
    }
    if (!e) {
        fs::rename(beside, to, e);
    }
    if (e) {
        error = files::text_of(to.filename()) + ": " + e.message();
        std::error_code f;
        fs::remove(beside, f);
        return false;
    }
    return true;
}

inline bool run_one(const found &mod, const fs::path &own_mods, work &w)
{
    std::error_code e;
    const auto place = place_of(mod.id, own_mods);
    std::vector<std::pair<fs::path, uint64_t>> list;
    uint64_t missing = 0;
    for (fs::recursive_directory_iterator it(mod.from, e), end; !e && it != end; it.increment(e)) {
        std::error_code f;
        if (it->is_symlink(f) || !it->is_regular_file(f)) {
            continue;
        }
        const auto below = it->path().lexically_relative(mod.from);
        if (below == fs::path{"mod.json"} || same(it->path(), place / below)) {
            continue;
        }
        const auto size = it->file_size(f);
        list.emplace_back(below, size);
        missing += size;
    }
    if (e) {
        w.why = problem::copy;
        w.detail = e.message();
        return false;
    }
    fs::create_directories(place, e);
    if (e) {
        w.why = problem::copy;
        w.detail = e.message();
        return false;
    }
    // On another drive it needs the room
    const auto test = place / "link_test.tmp";
    fs::remove(test, e);
    fs::create_hard_link(mod.from / "mod.json", test, e);
    const bool links = !e;
    fs::remove(test, e);
    if (const auto room = fs::space(place, e); !links && !e && room.available < missing + (uint64_t{200} << 20)) {
        w.why = problem::space;
        w.detail = std::to_string((missing + (uint64_t{200} << 20) - room.available + (uint64_t{1} << 30) - 1) >> 30) + " GB";
        return false;
    }
    w.all += missing;
    fs::remove(place / "mod.json", e);  // not in the list until it is whole
    for (const auto &[below, size] : list) {
        if (w.cancel) {
            w.why = problem::stopped;
            return false;
        }
        if (!bring(mod.from / below, place / below, w.detail)) {
            w.why = problem::copy;
            return false;
        }
        w.so_far += size;
    }
    if (!bring(mod.from / "mod.json", place / "mod.json", w.detail)) {
        w.why = problem::copy;
        return false;
    }
    w.ids.push_back(mod.id);
    return true;
}

// In a thread
inline void run(const std::string &chosen, const std::string &folder, work &w)
{
    const auto own = files::path(folder + "mods");
    std::error_code e;
    fs::create_directories(own, e);
    const auto from = files::path(chosen.size() > 1 && chosen.back() == '/' ? chosen.substr(0, chosen.size() - 1) : chosen);
    const auto list = look(from, own, w);
    if (list.empty()) {
        w.why = w.cancel ? problem::stopped : w.why == problem::none ? problem::no_mod : w.why;
        w.now = step::failed;
        return;
    }
    w.why = problem::none;
    w.now = step::copy;
    for (const auto &mod : list) {
        if (!run_one(mod, own, w)) {
            w.now = step::failed;
            return;
        }
    }
    w.now = step::done;
}

}  // namespace add_mod
