#pragma once

// The list of the mods: folders in mods/ with a mod.json. What is on is in mods/enabled.txt, the game reads the same file.

#include "engine.h"
#include "files.h"
#include "mod_manifest.h"
#include "sha256.h"

#include <map>
#include <string>
#include <vector>

namespace mods {

enum class state { on, off, bad_file, needs_newer_base, other_exe, same_id, other_build, incomplete };

struct entry {
    std::string folder;
    mod_manifest::manifest about;
    state now = state::on;
    std::string detail;  // of bad_file, of same_id: the folder that is used, of incomplete: what is missing
    bool wanted = true;  // of incomplete: on as soon as it is whole

    bool can_switch() const { return now == state::on || now == state::off; }
};

struct base_t {
    std::string version;  // of the base in engine/, a mod may need a newer one
    std::string exes;     // checksums of the USM.exe it knows
    bool code = false;
    bool dlls = false;
    std::string abi;      // "base_abi" of mods that are built together with this base
};

inline base_t read_base(const std::string &folder)
{
    // The base says itself which build it is: "USM-BASE|1.0.0|10a684c0abcc|"
    static std::string of;
    static std::string abi;
    if (of != folder) {
        of = folder;
        abi.clear();
        std::string data;
        const std::string mark = "USM-BASE|";
        if (files::read(folder + "engine/base/binkw32.dll", data)) {
            const auto at = data.find(mark);
            const auto from = at == std::string::npos ? at : data.find('|', at + mark.size());
            const auto to = from == std::string::npos ? from : data.find('|', from + 1);
            if (to != std::string::npos && to - from < 40) {
                abi = data.substr(from + 1, to - from - 1);
            }
        }
    }
    const auto about = engine::about(folder);
    return {about.base, about.exes, about.code, about.dlls, abi};
}

// The game knows nothing of "incomplete", for it such a mod is off. The word behind it says that the player did not do that
constexpr const char *WAITS = "=0 # incomplete";

inline bool waits(const std::string &enabled, const std::string &id) { return ("\n" + enabled).find("\n" + id + WAITS) != std::string::npos; }

inline std::string missing_of(const std::string &place, const std::string &content)
{
    std::string out;
    for (size_t from = 0; from < content.size();) {
        const auto to = std::min(content.find(' ', from), content.size());
        if (const auto one = content.substr(from, to - from); mod_manifest::stays_inside(one)) {
            std::error_code e;
            const auto p = files::path(place + "/" + one);
            if (!files::fs::exists(p, e) || (files::fs::is_directory(p, e) && files::fs::is_empty(p, e))) {
                out += (out.empty() ? "" : ", ") + one;
            }
        }
        from = to + 1;
    }
    return out;
}

inline std::vector<entry> read_list(const std::string &folder, const base_t &base)
{
    std::vector<entry> list;
    std::string text;
    files::read(folder + "mods/enabled.txt", text);
    const auto as_written = text;
    const auto enabled = mod_manifest::read_enabled(text);
    std::error_code e;
    for (files::fs::directory_iterator it(files::path(folder + "mods"), e), end; !e && it != end; it.increment(e)) {
        const auto place = files::text_of(it->path());
        if (!files::exists(place + "/mod.json")) {
            continue;
        }
        entry m;
        m.folder = place;
        files::read(place + "/mod.json", text);
        if (!mod_manifest::read_manifest(text, "win32", m.about, m.detail, files::text_of(it->path().filename()))) {
            m.now = state::bad_file;
            m.about.name = files::text_of(it->path().filename());
            list.push_back(m);
            continue;
        }
        mod_manifest::version have;
        mod_manifest::version needed;
        const bool known = mod_manifest::read_version(base.version, have);
        mod_manifest::read_version(m.about.base, needed);
        const auto place_in_list = enabled.find(m.about.id);
        if ((known && !m.about.base.empty() && !mod_manifest::fits(have, needed)) || (!m.about.code.empty() && !base.code) || (!m.about.dll.empty() && !base.dlls)) {
            m.now = state::needs_newer_base;
        } else if (!m.about.exe.empty() && base.exes.find(m.about.exe) == std::string::npos) {
            m.now = state::other_exe;
        } else if (!m.about.base_abi.empty() && !base.abi.empty() && m.about.base_abi != base.abi) {
            m.now = state::other_build;
        } else {
            m.now = place_in_list == enabled.end() || place_in_list->second || waits(as_written, m.about.id) ? state::on : state::off;
            m.detail = missing_of(place, m.about.content);
            if (!m.detail.empty()) {
                m.wanted = m.now == state::on;
                m.now = state::incomplete;
            }
        }
        // Two folders with the same id: the game takes the first one it can use, so does the launcher
        const auto twin = std::find_if(list.begin(), list.end(), [&](const entry &one) { return one.can_switch() && one.about.id == m.about.id; });
        if (m.can_switch() && twin != list.end()) {
            m.now = state::same_id;
            m.detail = files::text_of(files::path(twin->folder).filename());
        }
        list.push_back(m);
    }
    std::sort(list.begin(), list.end(), [](const entry &a, const entry &b) {
        return a.about.priority != b.about.priority ? a.about.priority > b.about.priority : a.about.id < b.about.id;
    });
    return list;
}

// What the switched on mods have for the translator, see work/recomp-mods/INTERFACE.md. Order by id: the priority says nothing about the code,
// and moving a mod in the list shall not mean translating again.
inline std::vector<engine::mod> code_of(const std::string &folder, const std::vector<entry> &list)
{
    std::vector<engine::mod> out;
    for (const auto &m : list) {
        if (m.now != state::on || (m.about.code.empty() && m.about.dll.empty())) {
            continue;
        }
        const auto place = m.folder.substr(folder.size()) + "/";
        const auto file = [&](const std::string &name) { return name.empty() ? name : place + name; };
        out.push_back({m.about.id, file(m.about.code), file(m.about.dll), file(m.about.funcs), m.about.id != "remastered"});
    }
    std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.optional != b.optional ? b.optional : a.id < b.id; });  // those of others last: a conflict is theirs then
    // Our own base (wide screen, controllers, loader of the mods) belongs to the game: always on, before all mods
    std::string text;
    std::string error;
    mod_manifest::manifest base;
    if (files::read(folder + "engine/base/mod.json", text) && mod_manifest::read_manifest(text, "win32", base, error, "base")) {
        const auto file = [](const std::string &name) { return name.empty() ? name : "engine/base/" + name; };
        out.insert(out.begin(), {"base", file(base.code), file(base.dll), file(base.funcs)});
    }
    return out;
}

// The settings with their explanations, usm_modern.default.ini in the folder of a mod: only for a player who has no file yet, his own one is never touched.
// Not before the setup, it brings his old file
inline void bring_settings(const std::string &folder, const std::vector<entry> &list)
{
    const auto file = files::path(folder + "usm_modern.ini");
    std::error_code e;
    if (files::fs::exists(file, e) || e) {
        return;
    }
    for (const auto &m : list) {
        std::string text;
        if (m.now == state::on && files::read(m.folder + "/usm_modern.default.ini", text) && !text.empty()) {
            files::write(folder + "usm_modern.ini", text);
            return;
        }
    }
}

// ---- setup steps

// Does the player want the new graphics of this mod?
inline bool is_wanted(const std::string &folder, const entry &m)
{
    const auto &o = m.about.off;
    if (o.file.empty()) {
        return true;
    }
    const files::ini ini{folder + o.file};
    const auto now = ini.get(o.section, o.key, "auto");
    return now != "auto" && !now.empty() ? now != o.is : o.old_key.empty() || ini.get(o.section, o.old_key, "") != o.old_is;
}

// A file from before the key: its word is written down, so the game needs to know one key only
inline void write_wish(const std::string &folder, const std::vector<entry> &list)
{
    for (const auto &m : list) {
        const auto &o = m.about.off;
        if (m.now == state::on && !o.file.empty() && files::exists(folder + o.file) && !is_wanted(folder, m)) {
            if (files::ini ini{folder + o.file}; ini.get(o.section, o.key, "") != o.is) {
                ini.set(o.section, o.key, o.is);
            }
        }
    }
}

// What all of them need together
inline mod_manifest::graphics_needs needs_of(const std::string &folder, const std::vector<entry> &list)
{
    mod_manifest::graphics_needs all;
    for (const auto &m : list) {
        if (const auto &n = m.about.needs; m.now == state::on && n.any() && is_wanted(folder, m)) {
            all.vulkan = std::max(all.vulkan, n.vulkan);
            all.features += (all.features.empty() || n.features.empty() ? "" : " ") + n.features;
            all.memory_mb = std::max(all.memory_mb, n.memory_mb);
            all.dxvk = all.dxvk || n.dxvk;
        }
    }
    return all;
}

enum class consent { known, yes, no, ask };

constexpr const char *CONSENT = "userdata/setup_programs.txt";  // lines "checksum id yes" or "... no"

// Of the program and of what it is told (package_mod.js makes the same one)
inline std::string step_sum(const entry &m, const mod_manifest::setup_step &s)
{
    std::string data;
    files::read(m.folder + "/" + s.program, data);
    return sha256::of(sha256::of(data) + "\n" + s.program + "\n" + s.in + "\n" + s.out + "\n" + s.write + "\n" + s.fresh);
}

inline std::string sum_of(const entry &m)
{
    return m.about.warm_up.program.empty() ? step_sum(m, m.about.setup) : sha256::of(step_sum(m, m.about.setup) + step_sum(m, m.about.warm_up));
}

inline bool has_program(const entry &m) { return !m.about.setup.program.empty() || !m.about.warm_up.program.empty(); }

// May the program of this mod run? The one of our mod is known. Another one only after the player said yes, and a changed one asks again
inline consent may_run(const std::string &folder, const entry &m)
{
    // One question for both programs of a mod, so one checksum of both
    if ((m.about.setup.program.empty() || engine::knows_step(folder, step_sum(m, m.about.setup))) && (m.about.warm_up.program.empty() || engine::knows_step(folder, step_sum(m, m.about.warm_up)))) {
        return consent::known;
    }
    const auto sum = sum_of(m);
    std::string text;
    files::read(folder + CONSENT, text);
    text = "\n" + text;
    return text.find("\n" + sum + " " + m.about.id + " yes\n") != std::string::npos  ? consent::yes
           : text.find("\n" + sum + " " + m.about.id + " no\n") != std::string::npos ? consent::no
                                                                                    : consent::ask;
}

// answer: yes, no or ask (= forget what was said)
inline bool set_consent(const std::string &folder, const entry &m, consent answer)
{
    std::string text;
    if (!files::read(folder + CONSENT, text) && answer == consent::ask) {
        return true;
    }
    std::string out;
    for (size_t from = 0; from < text.size();) {
        const auto to = std::min(text.find('\n', from), text.size());
        if (const auto line = text.substr(from, to - from); line.find(" " + m.about.id + " ") == std::string::npos) {
            out += line + "\n";
        }
        from = to + 1;
    }
    if (answer != consent::ask) {
        out += sum_of(m) + " " + m.about.id + (answer == consent::yes ? " yes\n" : " no\n");
    }
    std::error_code e;
    files::fs::create_directories(files::path(folder + "userdata"), e);
    return files::write(folder + CONSENT, out);
}

inline bool has_step(const std::string &folder, const entry &m)
{
    const auto there = [&](const mod_manifest::setup_step &s) { return !s.program.empty() && files::exists(m.folder + "/" + s.program); };
    return m.now == state::on && (there(m.about.setup) || there(m.about.warm_up)) && is_wanted(folder, m);
}

inline const entry *unasked(const std::string &folder, const std::vector<entry> &list)
{
    for (const auto &m : list) {
        if (has_step(folder, m) && may_run(folder, m) == consent::ask) {
            return &m;
        }
    }
    return nullptr;
}

inline std::vector<engine::setup_step> steps_of(const std::string &folder, const std::vector<entry> &list)
{
    std::vector<engine::setup_step> out;
    for (const auto &m : list) {
        if (!has_step(folder, m)) {
            continue;
        }
        if (const auto may = may_run(folder, m); may != consent::known && may != consent::yes) {
            continue;
        }
        for (const auto *step : {&m.about.setup, &m.about.warm_up}) {
            const auto &s = *step;
            if (s.program.empty() || !files::exists(m.folder + "/" + s.program)) {
                continue;
            }
            const auto filled = [&](std::string text) {  // short paths without the name of the game folder: it may have letters the program cannot read
                for (const auto &[from, to] : {std::pair<std::string, std::string>{"@in", "../../" + s.in}, {"@out", s.out}}) {
                    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) {
                        text.replace(at, from.size(), to);
                    }
                }
                return text;
            };
            out.push_back({m.about.id, &s == &m.about.warm_up, m.folder + "/", s.program, s.out, filled(s.write), filled(s.fresh), s.seconds, s.mega});
        }
    }
    return out;
}

// Lines of mods that are not there at the moment stay
inline bool write_list(const std::string &folder, const std::vector<entry> &list)
{
    std::string text;
    files::read(folder + "mods/enabled.txt", text);
    auto enabled = mod_manifest::read_enabled(text);
    for (const auto &m : list) {
        if (m.can_switch() || m.now == state::incomplete) {
            enabled[m.about.id] = m.now == state::on;
        }
    }
    const auto before = text;
    text = "# Mods: id=1 on, id=0 off. A mod that is not in the list is on. Also in the launcher, page \"Mods\".\n";
    for (const auto &[id, on] : enabled) {
        const bool waiting = std::any_of(list.begin(), list.end(), [&id = id](const entry &m) { return m.now == state::incomplete && m.wanted && m.about.id == id; });
        text += id + (on ? "=1" : waiting ? WAITS : "=0") + "\n";
    }
    return text == before || files::write(folder + "mods/enabled.txt", text);
}

// A mod has lost a part or is whole again: the game shall know it too
inline void tell_game(const std::string &folder, const std::vector<entry> &list)
{
    std::string text;
    files::read(folder + "mods/enabled.txt", text);
    if (std::any_of(list.begin(), list.end(), [&](const entry &m) { return (m.now == state::incomplete && m.wanted) != waits(text, m.about.id) && (m.can_switch() || m.now == state::incomplete); })) {
        write_list(folder, list);
    }
}

}  // namespace mods
