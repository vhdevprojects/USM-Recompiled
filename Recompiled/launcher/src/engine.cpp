#include "engine.h"

#include "files.h"
#include "platform.h"
#include "sha256.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <memory>
#include <set>
#include <thread>

namespace engine {

namespace {

using namespace files;
using clock = std::chrono::steady_clock;

#ifdef _WIN32
constexpr const char *PROGRAM_END = ".exe";
#else
constexpr const char *PROGRAM_END = "";
#endif

struct failure {
    problem why;
    std::string detail;
    std::string mod = {};  // whose task it was, if of an optional one
};

struct script {
    std::string line;
    double seconds = 0;
};

std::vector<std::string> split(const std::string &text, char at)
{
    std::vector<std::string> out;
    for (size_t from = 0; from <= text.size();) {
        const auto to = std::min(text.find(at, from), text.size());
        if (to > from) {
            out.push_back(text.substr(from, to - from));
        }
        from = to + 1;
    }
    return out;
}

void replace_all(std::string &text, const std::string &from, const std::string &to)
{
    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) {
        text.replace(at, from.size(), to);
    }
}

double since(clock::time_point t) { return std::chrono::duration<double>(clock::now() - t).count(); }

struct recipe {
    std::string text;
    std::vector<script> scripts;
    std::vector<script> mod_scripts;  // for each mod with a DLL
    std::vector<std::string> mod_find;  // for a DLL of somebody else without a list of its functions: [NAME=VALUE] SCRIPT ARGUMENTS, one behind the other
    std::map<std::string, std::string> values;
    std::vector<std::string> versions;  // "checksum|size"

    bool load(const std::string &game)
    {
        if (!read(game + "engine/recipe.txt", this->text)) {
            return false;
        }
        replace_all(this->text, "\r", "");
        for (const auto &line : split(this->text, '\n')) {
            const auto equal = line.find('=');
            if (line[0] == '#' || equal == std::string::npos) {
                continue;
            }
            const auto name = line.substr(0, equal);
            const auto value = line.substr(equal + 1);
            if (name == "translate" || name == "mod.translate") {
                const auto bar = value.rfind('|');
                (name == "translate" ? this->scripts : this->mod_scripts).push_back({value.substr(0, bar), std::atof(value.substr(bar + 1).c_str())});
            } else if (name == "mod.find") {
                this->mod_find.push_back(value);
            } else if (name == "exe") {
                this->versions.push_back(value);
            } else {
                this->values[name] = value;
            }
        }
        return !this->scripts.empty();
    }
    std::string get(const std::string &name) const
    {
        const auto it = this->values.find(name);
        return it != this->values.end() ? it->second : std::string{};
    }
    double number(const std::string &name) const
    {
        const auto it = this->values.find(name);
        return it != this->values.end() ? std::atof(it->second.c_str()) : 0;
    }
    bool knows(const std::string &exe) const
    {
        std::error_code e;
        const auto size = fs::file_size(path(exe), e);
        if (e || std::none_of(this->versions.begin(), this->versions.end(), [&](const auto &v) { return v.substr(v.find('|') + 1) == std::to_string(size); })) {
            return false;
        }
        std::string data;
        read(exe, data);
        const auto sum = sha256::of(data);
        return std::any_of(this->versions.begin(), this->versions.end(), [&](const auto &v) { return v.substr(0, v.find('|')) == sum; });
    }
};

constexpr const char *CHANGED = "userdata/changed_places.txt";   // written by the game: places a mod has changed that the translation did not know
constexpr const char *PLACES = "userdata/foreign_places.json";   // those of all mods of others together

// Quick question to the program of a setup step: is its result there, and does it fit?
std::string name_of(const setup_step &s) { return s.id + (s.warm_up ? "-warm" : ""); }

bool is_fresh(const setup_step &s, const std::string &game, bool ask_again = false)
{
    // A warm-up asks the driver, a tenth of a second: once per start of the launcher is enough
    static std::map<std::string, bool> known;
    static std::mutex lock;
    const std::lock_guard guard{lock};
    if (const auto it = known.find(s.folder + name_of(s)); s.warm_up && !ask_again && it != known.end()) {
        return it->second;
    }
    const auto answer = [&](bool yes) { return s.warm_up ? known[s.folder + name_of(s)] = yes : yes; };
    if (!s.warm_up && !exists(s.folder + s.out)) {
        return false;
    }
    std::error_code e;
    fs::create_directories(path(game + "build/log"), e);
    auto words = split(s.fresh, ' ');
    words.insert(words.begin(), s.folder + s.program);
    platform::process p;
    std::string error;
    int code = 1;
    if (!p.start(words, s.folder, {}, game + "build/log/fresh-" + name_of(s) + ".txt", error)) {
        return answer(s.warm_up);
    }
    for (const auto begin = clock::now(); !p.finished(code); std::this_thread::sleep_for(std::chrono::milliseconds(5))) {
        if (since(begin) > 10) {
            return answer(s.warm_up);
        }
    }
    return answer(code == 0);
}

double size_mb(const std::string &folder)
{
    std::error_code e;
    double sum = 0;
    for (fs::recursive_directory_iterator it(path(folder), e), end; !e && it != end; it.increment(e)) {
        std::error_code f;
        if (it->is_regular_file(f)) {
            sum += static_cast<double>(it->file_size(f));
        }
    }
    return sum / 1e6;
}

constexpr const char *SEEN = "userdata/foreign_places.seen";     // checksum of the last CHANGED: what cannot be solved must not be tried at each start

bool has_new_places(const std::string &game)
{
    std::string changed;
    std::string seen;
    if (!read(game + CHANGED, changed) || changed.empty()) {
        return false;
    }
    read(game + SEEN, seen);
    return sha256::of(changed) != seen;
}

std::string key_file(const std::string &file) { return file + ".key"; }

// One program that has to run. Tasks that wait for nothing run at the same time.
struct task {
    enum class kind { script, compile, link, data } what = kind::script;
    std::string name;                 // for the log file
    std::vector<std::string> words;
    std::string folder;
    std::map<std::string, std::string> variables;
    double seconds = 0;               // on the PC of the recipe
    double size = 0;                  // of a file to be compiled
    std::vector<std::string> after;   // names of tasks
    std::function<void()> then;       // after success, may add tasks
    bool early = false;               // before all others that are possible
    int tries = 0;
    platform::process process;
    clock::time_point begin;
};

// The C files of one translation, of the game or of a mod
struct part_of_game {
    std::string folder;       // below build/
    std::string short_folder; // without the key
    std::set<std::string> known;  // functions declared in the headers
    std::string key;          // of everything the files depend on
    std::string headers_key;  // when the headers are there
    int left = 0;             // parts still to be written
    double size = 0;          // guess for the bytes of C in one part, for the remaining time
    bool headers = false;
    std::vector<std::string> waiting;  // files that wait for the headers
};

class maker {
public:
    maker(const settings &s, job &j) : m_set(s), m_job(j), m_build(s.game + "build/"), m_engine(s.game + "engine/") {}

    void run()
    {
        this->m_job.now = step::check;
        if (!this->m_recipe.load(this->m_set.game)) {
            throw failure{problem::package, "engine/recipe.txt"};
        }
        this->m_zig = this->m_engine + "zig/zig" + PROGRAM_END;
        this->m_translator = this->m_engine + "usm-translator" + PROGRAM_END;
        for (const auto &tool : {this->m_zig, this->m_translator}) {
            if (!exists(tool)) {
                throw failure{problem::package, tool.substr(this->m_set.game.size())};
            }
        }
        if (!this->m_recipe.knows(this->m_set.game + files::exe_in(this->m_set.game))) {
            throw failure{problem::unknown_exe, "USM.exe"};
        }
        std::error_code e;
        for (const char *folder : {"tr", "out", "obj", "log"}) {
            fs::create_directories(path(this->m_build + folder), e);
        }
        if (const double needed = needed_mb(this->m_set), there = free_mb(this->m_set.game); there >= 0 && there < needed) {
            throw failure{problem::no_space, std::to_string(static_cast<int>(needed / 1000) + 1) + " GB"};
        }
        this->m_begin = clock::now();
        this->m_speed = this->read_speed();
        this->m_count = this->processes();
        this->m_job.now = step::translate;
        this->take_places();
        this->plan();
        this->work();
        this->finish();
    }

    // A mod of somebody else with a DLL is on
    static bool foreign(const settings &s)
    {
        return std::any_of(s.mods.begin(), s.mods.end(), [](const auto &m) { return m.optional && !m.dll.empty(); });
    }

private:
    // Nobody has measured what a mod of somebody else changes in the game. The game itself notes places it did not know, they get into a list for the next
    // translation. One list for all such mods, from nothing if others are on than before.
    void take_places()
    {
        const auto line = this->m_recipe.get("mod.places");
        if (!foreign(this->m_set) || line.empty()) {
            return;
        }
        std::error_code e;
        const auto changed = this->m_set.game + CHANGED;
        const auto places = this->m_set.game + PLACES;
        std::string who;
        std::string known;
        std::string only;
        int count = 0;
        for (const auto &m : this->m_set.mods) {
            if (m.optional && !m.dll.empty()) {
                who += m.id + " " + sha256::of(this->content(this->m_set.game + m.dll)) + "\n";
                only = ++count == 1 ? m.id : "";
            }
            known += m.code.empty() ? "" : " ../../" + m.code;
        }
        if (this->content(key_file(places)) != who) {
            fs::remove(path(places), e);
            fs::remove(path(changed), e);
            fs::remove(path(this->m_set.game + SEEN), e);
            fs::create_directories(path(places).parent_path(), e);
            write(key_file(places), who);
        }
        if (!has_new_places(this->m_set.game) || !exists(this->m_build + "out/functions.json")) {
            return;
        }
        auto words = split(line + " ../../" + CHANGED + " ../../" + PLACES + known, ' ');
        words[0] = this->m_engine + "src/tr/" + words[0];
        words.insert(words.begin(), this->m_translator);
        const auto log = this->m_build + "log/places.txt";
        platform::process process;
        std::string error;
        int code = 0;
        if (!process.start(words, this->m_build + "tr", {{"EXE", "../../" + files::exe_in(this->m_set.game)}}, log, error)) {
            throw failure{problem::translate, error};
        }
        while (!process.finished(code)) {
            if (this->m_job.cancel) {
                throw failure{problem::cancelled, ""};
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
        }
        write(this->m_set.game + SEEN, sha256::of(this->content(changed)));
        fs::remove(path(changed), e);
        if (code != 0) {
            throw failure{problem::translate, this->log_end(log), only};
        }
    }

    const settings &m_set;
    job &m_job;
    std::string m_build;
    std::string m_engine;
    std::string m_zig;
    std::string m_translator;
    recipe m_recipe;
    clock::time_point m_begin;
    double m_speed = 1;  // this PC against the one the seconds of the recipe come from, 2 = twice as slow
    bool m_measured = false;
    int m_count = 1;

    std::vector<std::unique_ptr<task>> m_waiting;
    std::vector<std::unique_ptr<task>> m_running;
    std::set<std::string> m_open;  // names of the tasks that are not finished
    std::map<std::string, part_of_game> m_parts;
    std::set<std::string> m_folders;  // of C files, those of this time
    std::map<std::string, std::string> m_objects;  // file and its key, all that belong to the program
    std::string m_common_key;                      // compiler, flags and our own headers
    double m_left_size = 0;      // of the files known to be compiled
    double m_done_size = 0;
    double m_busy = 0;           // seconds of the finished ones together
    double m_unknown_size = 0;   // guess for the parts not written yet
    const std::string SETUP = "setup-";    // names of the tasks: with the id of the mod
    std::map<std::string, int> m_steps;  // percent, by the id of the mod
    int m_all_parts = 0;
    bool m_linking = false;

    double read_speed() const
    {
        std::string text;
        const double v = read(this->m_build + "speed.txt", text) ? std::atof(text.c_str()) : 0;
        return v > 0.05 && v < 50 ? v : 1;
    }

    int processes() const
    {
        if (this->m_set.processes > 0) {
            return this->m_set.processes;
        }
        const int cores = std::max(static_cast<int>(std::thread::hardware_concurrency()), 1);
        const int by_memory = static_cast<int>(platform::free_memory_mb() / this->m_recipe.number("memory"));
        return std::clamp(std::min(cores - (cores >= 8 ? 2 : cores >= 3 ? 1 : 0), by_memory), 1, 32);
    }

    std::string log_end(const std::string &file) const
    {
        std::string text;
        read(file, text);
        // The first line that says error or conflict, otherwise the last one
        const auto lines = split(text, '\n');
        for (const auto &l : lines) {  // a sentence for the user
            if (l.rfind("REFUSED: ", 0) == 0) {
                return l.substr(9, 300);
            }
        }
        for (const auto &l : lines) {
            if (l.find("rror") != std::string::npos || l.find("CONFLICT") != std::string::npos) {
                return l.substr(0, 300);
            }
        }
        return lines.empty() ? text_of(path(file).filename()) : lines.back().substr(0, 300);
    }

    std::string content(const std::string &file) const
    {
        std::string data;
        read(file, data);
        return data;
    }

    task &add(std::unique_ptr<task> t)
    {
        this->m_open.insert(t->name);
        this->m_waiting.push_back(std::move(t));
        return *this->m_waiting.back();
    }

    // -------- the plan

    void plan()
    {
        // Everything the scripts depend on
        sha256 sum;
        std::error_code e;
        std::vector<std::string> scripts;
        for (fs::directory_iterator it(path(this->m_engine + "src/tr"), e), end; !e && it != end; it.increment(e)) {
            scripts.push_back(text_of(it->path()));
        }
        std::sort(scripts.begin(), scripts.end());
        for (const auto &s : scripts) {
            sum.add(this->content(s));
        }
        sum.add(this->content(this->m_translator));
        const auto tools = sum.hex();
        // Another engine: nothing of what the scripts of the old one have written may be read by the new ones. Compiled files stay, they have their own keys
        if (const auto mark = this->m_build + "out/tools.txt"; this->content(mark) != tools) {
            fs::remove_all(path(this->m_build + "out"), e);
            fs::create_directories(path(this->m_build + "out"), e);
            write(mark, tools);
        }
        const auto lists = this->m_engine + "src/lists";
        if (exists(lists)) {
            fs::copy(path(lists), path(this->m_build + "out"), fs::copy_options::overwrite_existing, e);
        }

        this->find_common_key();
        this->plan_data();
        this->plan_own_files();
        this->plan_warm_up();

        // The game
        auto key = sha256::of(tools + sha256::of(this->content(this->m_set.game + files::exe_in(this->m_set.game))));
        std::string live;
        for (const auto &m : this->m_set.mods) {
            if (!m.code.empty()) {
                live += (live.empty() ? "live=" : ",") + ("../../" + m.code);
            }
        }
        if (foreign(this->m_set) && exists(this->m_set.game + PLACES)) {
            live += (live.empty() ? "live=" : ",") + ("../../" + std::string{PLACES});
        }
        this->plan_scripts("game", key, this->m_recipe.scripts, {}, {{"@mods", live}}, "gen");
        this->plan_mods(tools);
    }

    // The program parts (DLLs) of the mods, see work/recomp-mods/INTERFACE.md. All folders are seen from build/tr
    void plan_mods(const std::string &tools)
    {
        if (this->m_recipe.get("mod.tables").empty()) {
            return;
        }
        // Who answers the imports depends on our own files
        auto own = tools;
        for (const auto &f : this->own_files()) {
            own = sha256::of(own + this->content(this->m_build + f));
        }
        const auto dlls = this->mods_with_dll();
        std::vector<std::string> folders;
        std::vector<std::map<std::string, std::string>> words;
        std::string all;
        std::string all_keys = own;
        std::string before;
        std::vector<std::string> images;  // tasks
        std::vector<std::string> keys;
        for (size_t i = 0; i < dlls.size(); ++i) {
            const auto &m = dlls[i];
            const bool find = m.optional && m.funcs.empty();
            if (find && this->m_recipe.mod_find.empty()) {
                throw failure{problem::translate, "its DLL comes without a list of functions, this version cannot translate that yet", m.id};
            }
            const auto folder = "../out/mod-" + m.id;
            char base[16];
            std::snprintf(base, sizeof(base), "%zx", (i + 1) << 24);
            std::error_code e;
            fs::create_directories(path(this->m_build + "tr/" + folder + "/image"), e);
            words.push_back({{"@dll", "../../" + m.dll}, {"@funcs", find ? folder + "/funcs.json" : "../../" + (m.funcs.empty() ? m.dll : m.funcs)}, {"@base", base}, {"@name", text_of(path(m.dll).filename())},
                             {"@engine", "../../engine/src"}, {"@before", all}, {"@img", folder}});
            const auto name = "mod-" + m.id;
            for (size_t k = 0; find && k < this->m_recipe.mod_find.size(); ++k) {
                const auto step = name + ".find" + std::to_string(k + 1);
                all_keys = sha256::of(all_keys + this->plan_step(step, all_keys, this->m_recipe.mod_find[k], words[i], before));
                before = step;
            }
            // One after the other: a DLL may use variables of those before it
            keys.push_back(this->plan_step(name + ".image", tools + all_keys, this->m_recipe.get("mod.image"), words[i], before));
            before = name + ".image";
            images.push_back(before);
            all_keys = sha256::of(all_keys + keys[i]);
            this->plan_step(name + ".file", keys[i], this->m_recipe.get("mod.file"), words[i], before);
            this->plan_scripts(name, keys[i], this->m_recipe.mod_scripts, {{"MODIMG", folder}}, words[i], "gen-" + name, before);
            all += (all.empty() ? "" : " ") + folder;
            folders.push_back(folder);
        }
        for (size_t i = 0; i < dlls.size(); ++i) {
            std::string others;
            for (size_t k = 0; k < dlls.size(); ++k) {
                others += k == i ? "" : (others.empty() ? "" : " ") + folders[k];
            }
            words[i]["@others"] = others;
            this->plan_step("mod-" + dlls[i].id + ".imports", all_keys, (dlls[i].optional ? "STRICT=" + dlls[i].id + " " : "") + this->m_recipe.get("mod.imports"), words[i], before);
        }
        this->plan_step("mods", all_keys, this->m_recipe.get("mod.tables"), {{"@all", all}}, before);  // also without any mod
    }

    // One script that is quick and stands for itself. The C files it writes belong to the program. Returns the key of its result
    std::string plan_step(const std::string &name, const std::string &key_before, std::string line, const std::map<std::string, std::string> &words, const std::string &after)
    {
        for (const auto &[from, to] : words) {
            replace_all(line, from, to);
        }
        const auto key = sha256::of(key_before + "\n" + line + "\n" + this->content_of_named(line));
        const auto file = this->m_build + "out/" + name + ".key";
        const auto list = this->m_build + "out/" + name + ".txt";
        const auto compile = [this, name, list] {
            for (auto l : split(this->content(list), '\n')) {
                if (l.size() > 5 && l.rfind("../", 0) == 0 && l.substr(l.size() - 2) == ".c") {
                    l.erase(0, 3);  // from build/tr to build
                    this->plan_compile(l, name + ".c", this->m_common_key, "sys", {});
                }
            }
        };
        if (this->content(file) == key) {
            compile();
            return key;
        }
        std::error_code e;
        fs::remove(path(file), e);
        auto t = std::make_unique<task>();
        t->name = name;
        t->words = split(line, ' ');
        t->variables = {{"WRITTEN", list}};
        for (size_t equal = 0; (equal = t->words[0].find('=')) != std::string::npos; t->words.erase(t->words.begin())) {
            t->variables[t->words[0].substr(0, equal)] = t->words[0].substr(equal + 1);
        }
        t->words[0] = this->m_engine + "src/tr/" + t->words[0];
        t->words.insert(t->words.begin(), this->m_translator);
        t->folder = this->m_build + "tr";
        t->seconds = 1;
        t->early = true;
        if (!after.empty()) {
            t->after.push_back(after);
        }
        t->then = [file, key, compile] {
            write(file, key);
            compile();
        };
        this->add(std::move(t));
        return key;
    }

    // Files that are named count with their content, not those the scripts make themselves
    std::string content_of_named(const std::string &line) const
    {
        std::string out;
        for (auto word : split(line, ' ')) {
            word = word.substr(word.find('=') + 1);
            for (const auto &one : split(word, ',')) {
                if (one.rfind("../../", 0) == 0) {
                    out += sha256::of(this->content(this->m_build + "tr/" + one));
                }
            }
        }
        return out;
    }

    std::vector<mod> mods_with_dll() const
    {
        std::vector<mod> out;
        std::copy_if(this->m_set.mods.begin(), this->m_set.mods.end(), std::back_inserter(out), [](const auto &m) { return !m.dll.empty(); });
        return out;
    }

    // Scripts one behind the other. The last one writes the C files, in parts at the same time
    void plan_scripts(const std::string &name, std::string key, const std::vector<script> &list, const std::map<std::string, std::string> &variables,
                      const std::map<std::string, std::string> &words, const std::string &short_folder, const std::string &after = {})
    {
        std::vector<std::string> keys;
        std::vector<std::string> lines;
        for (const auto &s : list) {
            auto line = s.line;
            for (const auto &[from, to] : words) {
                replace_all(line, from, to);
            }
            key = sha256::of(key + "\n" + line + "\n" + this->content_of_named(line));
            lines.push_back(line);
            keys.push_back(key);
        }
        const auto key_of = [this, name](size_t i) { return this->m_build + "out/" + name + "." + std::to_string(i) + ".key"; };
        const auto have = [&](size_t i) { return this->content(key_of(i)) == keys[i]; };
        size_t first = 0;
        while (first + 1 < list.size() && have(first)) {
            ++first;
        }
        std::error_code e;
        if (first + 1 < list.size()) {  // they work on the same lists, so all of them again
            first = 0;
            for (size_t i = 0; i < list.size(); ++i) {
                fs::remove(path(key_of(i)), e);
            }
        }
        const auto base_task = [&](size_t i) {
            auto t = std::make_unique<task>();
            t->words = split(lines[i], ' ');
            t->words[0] = this->m_engine + "src/tr/" + t->words[0];
            t->words.insert(t->words.begin(), this->m_translator);
            t->folder = this->m_build + "tr";
            t->early = true;
            t->variables = variables;
            t->variables["EXE"] = "../../" + files::exe_in(this->m_set.game);
            return t;
        };
        for (size_t i = first; i + 1 < list.size(); ++i) {
            auto t = base_task(i);
            t->name = name + "-" + std::to_string(i);
            t->seconds = list[i].seconds;
            if (i > 0) {
                t->after.push_back(name + "-" + std::to_string(i - 1));
            } else if (!after.empty()) {
                t->after.push_back(after);
            }
            t->then = [file = key_of(i), key = keys[i]] { write(file, key); };
            this->add(std::move(t));
        }

        // The parts. Their number is fixed, so what is done counts after a cancel.
        // Each set of mods has a folder of its own, so switching a mod off and on again costs little
        const size_t last = list.size() - 1;
        const auto folder = short_folder + "-" + keys[last].substr(0, 8);
        for (auto &line : lines) {
            replace_all(line, "@out", folder);
        }
        auto &part = this->m_parts[name];
        part.folder = folder;
        part.short_folder = short_folder;
        this->m_folders.insert(folder);
        part.key = keys[last];
        const auto place = this->m_build + folder;
        if (this->content(place + "/all.key") != part.key) {
            fs::remove_all(path(place), e);
            fs::create_directories(path(place), e);
            write(place + "/all.key", part.key);
        }
        // "game.parts": the second generator looks at the whole game before it writes, parts would only repeat that
        const auto own = (name == "game" ? name : std::string{"mod"}) + ".parts";
        const int parts = std::max(static_cast<int>(this->m_recipe.number(this->m_recipe.get(own).empty() ? "parts" : own)), 1);
        part.left = parts;
        // "game.size": MB of C for the game. "mod.size": bytes of C for one byte of the DLL. Without them "size" and "parts" of the first generator
        part.size = this->m_recipe.number("size") * 1e6 / std::max(this->m_recipe.number("parts"), 1.0);
        if (name == "game" && !this->m_recipe.get("game.size").empty()) {
            part.size = this->m_recipe.number("game.size") * 1e6 / parts;
        }
        for (const auto &m : this->m_set.mods) {
            if (name == "mod-" + m.id && !this->m_recipe.get("mod.size").empty()) {
                const auto bytes = fs::file_size(path(m.dll), e);
                part.size = e ? part.size : this->m_recipe.number("mod.size") * static_cast<double>(bytes) / parts;
            }
        }
        for (int k = 0; k < parts; ++k) {
            const auto file = place + "/part" + std::to_string(k) + ".txt";
            ++this->m_all_parts;
            this->m_unknown_size += part.size;
            if (exists(file)) {
                this->part_is_there(name, k);
                continue;
            }
            auto t = base_task(last);
            t->name = name + "-part" + std::to_string(k);
            t->seconds = list[last].seconds / parts + 0.7;
            t->variables["PART"] = std::to_string(k) + "/" + std::to_string(parts);
            t->variables["WRITTEN"] = file;  // the list of the files, comes last
            if (last > first || (last > 0 && !have(last - 1))) {
                t->after.push_back(name + "-" + std::to_string(last - 1));
            }
            if (last == 0 && !after.empty()) {
                t->after.push_back(after);
            }
            t->then = [this, name, k] { this->part_is_there(name, k); };
            this->add(std::move(t));
        }
    }

    // Part 0 also brings the headers
    void part_is_there(const std::string &name, int k)
    {
        auto &part = this->m_parts[name];
        const auto place = this->m_build + part.folder + "/";
        --part.left;
        this->m_unknown_size -= part.size;
        for (const auto &line : split(this->content(place + "part" + std::to_string(k) + ".txt"), '\n')) {
            const auto file = text_of(path(line).filename());
            if (file.size() > 2 && file.substr(file.size() - 2) == ".c") {
                part.waiting.push_back(file);
            }
        }
        if (k == 0) {
            sha256 sum;
            sum.add(this->m_common_key);
            std::vector<std::string> headers;
            std::error_code e;
            for (fs::directory_iterator it(path(place), e), end; !e && it != end; it.increment(e)) {
                if (it->path().extension() == ".h") {
                    headers.push_back(text_of(it->path()));
                }
            }
            std::sort(headers.begin(), headers.end());
            for (const auto &h : headers) {
                // A declaration counts only for the files that use the function: another mod must not change all
                for (const auto &line : split(this->content(h), '\n')) {
                    // second generator: void f_X(CPU*);u64 GCALL g_X(CPU*,u32,u32);
                    if (const auto second = line.find("(CPU*);u64 GCALL g_"); line.rfind("void ", 0) == 0 && second != std::string::npos) {
                        part.known.insert(line.substr(5, second - 5));
                        part.known.insert(line.substr(second + 17, line.find('(', second + 17) - second - 17));
                    } else if (line.rfind("void ", 0) == 0 && line.size() > 12 && line.substr(line.size() - 7) == "(CPU*);") {
                        part.known.insert(line.substr(5, line.size() - 12));
                    } else {
                        sum.add(line + "\n");
                    }
                }
            }
            part.headers_key = sum.hex();
            part.headers = true;
        }
        if (part.headers) {
            for (const auto &file : std::exchange(part.waiting, {})) {
                this->plan_compile(part.folder + "/" + file, part.short_folder + "_" + file, part.headers_key, name == "game" ? "game" : "gen", {"-I" + part.folder}, &part.known);
            }
        }
    }

    // -------- C -> objects

    std::string placed(std::string text) const
    {
        replace_all(text, "@src", "../engine/src");
        return text;
    }

    void find_common_key()
    {
        std::vector<std::string> headers;
        std::error_code e;
        for (fs::recursive_directory_iterator it(path(this->m_engine + "src"), e), end; !e && it != end; it.increment(e)) {
            if (const auto kind = it->path().extension(); kind == ".h" || kind == ".inc") {
                headers.push_back(text_of(it->path()));
            }
        }
        std::sort(headers.begin(), headers.end());
        sha256 sum;
        sum.add(this->m_recipe.get("target") + "\n" + this->m_recipe.get("flags") + "\n");
        sum.add(std::to_string(fs::file_size(path(this->m_zig), e)));  // another compiler, other objects
        for (const auto &h : headers) {
            sum.add(this->content(h));
        }
        this->m_common_key = sum.hex();
    }

    // Beside the translation. After a cancel one begins again
    void plan_data()
    {
        for (const auto &s : this->m_set.steps) {
            const auto file = s.folder + s.out;
            std::error_code e;
            fs::remove(path(file + ".new"), e);  // of one that was stopped
            auto &now = this->m_steps[name_of(s)];
            now = is_fresh(s, this->m_set.game, true) ? 100 : 0;
            if (now == 100) {
                continue;
            }
            fs::create_directories(path(file).parent_path(), e);
            auto t = std::make_unique<task>();
            t->what = task::kind::data;
            t->name = SETUP + name_of(s);
            if (s.warm_up) {
                t->after.push_back(SETUP + s.id);
            }
            t->words = split(s.write, ' ');
            t->words.insert(t->words.begin(), s.folder + s.program);
            t->folder = s.folder;
            t->seconds = s.seconds;
            t->early = true;
            t->then = [this, s] {
                if (is_fresh(s, this->m_set.game, true) || s.warm_up) {
                    this->m_steps[name_of(s)] = 100;
                } else {  // it said it was done
                    this->m_job.data_failed = true;
                }
                this->show_data();
            };
            this->add(std::move(t));
        }
        this->show_data();
    }

    void show_data()
    {
        for (const auto &t : this->m_running) {
            if (t->what != task::kind::data) {
                continue;
            }
            const auto text = this->content(this->log_of(*t));
            if (const auto at = text.rfind("progress "); at != std::string::npos) {
                auto &now = this->m_steps[t->name.substr(SETUP.size())];
                now = std::max(now, std::min(std::atoi(text.c_str() + at + 9), 99));
            }
        }
        double sum = 0;
        double all = 0;
        for (size_t i = 0; i < this->m_set.steps.size(); ++i) {
            const auto &s = this->m_set.steps[i];
            sum += this->m_steps[name_of(s)] * std::max(s.seconds, 1.0);
            all += std::max(s.seconds, 1.0);
            if (!this->m_job.data_failed && this->m_open.count(SETUP + name_of(s)) != 0 && (
                !s.warm_up || this->m_open.count(SETUP + s.id) == 0)) {
                this->m_job.data_step = static_cast<int>(i);
                this->m_job.data_part = this->m_steps[name_of(s)];
            }
        }
        if (all > 0) {
            this->m_job.data = static_cast<int>(sum / all);
        }
    }

    // A warm-up that did not work is over too
    bool may_fail(const task &t)
    {
        for (const auto &s : this->m_set.steps) {
            if (s.warm_up && t.name == SETUP + name_of(s)) {
                is_fresh(s, this->m_set.game, true);
                this->m_steps[name_of(s)] = 100;
                return true;
            }
        }
        return false;
    }

    void drop_half(const task &t)
    {
        for (const auto &s : this->m_set.steps) {
            std::error_code e;
            if (t.name == SETUP + name_of(s)) {
                fs::remove(path(s.folder + s.out + ".new"), e);
            }
        }
    }

    // The run time of the engine does not need the translated files
    std::vector<std::string> own_files() const
    {
        std::vector<std::string> out;
        for (const auto &pattern : split(this->m_recipe.get("sources"), ' ')) {
            const auto slash = pattern.rfind('/');
            const auto folder = this->placed(pattern.substr(0, slash));
            const auto wanted = pattern.substr(slash + 1);
            std::error_code e;
            for (fs::directory_iterator it(path(this->m_build + folder), e), end; !e && it != end; it.increment(e)) {
                const auto file = text_of(it->path().filename());
                if (it->path().extension() == ".c" && (wanted == "*.c" || wanted == file)) {
                    out.push_back(folder + "/" + file);
                }
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    void plan_own_files()
    {
        for (const auto &f : this->own_files()) {
            const auto file = text_of(path(f).filename());
            const auto kind = text_of(path(f).parent_path().filename());
            this->plan_compile(f, kind + "_" + file, this->m_common_key, kind, {});
        }
    }

    // Zig makes its start code and import libraries once per PC, at the first link. That goes on in the background here, so the real link is short
    void plan_warm_up()
    {
        const auto key = sha256::of(this->m_common_key + this->m_recipe.get("link"));
        const auto file = this->m_build + "zig-cache/warm.key";
        if (this->content(file) == key) {
            return;
        }
        write(this->m_build + "log/warm.c", "int main(void) { return 0; }\n");
        auto t = std::make_unique<task>();
        t->what = task::kind::compile;
        t->name = "warm";
        t->words = {this->m_zig, "cc", "-target", this->m_recipe.get("target"), "-s", "-o", "log/warm.out", "log/warm.c"};
        for (const auto &w : split(this->placed(this->m_recipe.get("link")), ' ')) {
            t->words.push_back(w);
        }
        t->folder = this->m_build;
        t->early = true;
        t->then = [this, file, key] {
            std::error_code e;
            fs::create_directories(path(this->m_build + "zig-cache"), e);
            for (const char *left : {"log/warm.c", "log/warm.out", "log/warm.pdb"}) {
                fs::remove(path(this->m_build + left), e);
            }
            write(file, key);
        };
        this->add(std::move(t));
    }

    static constexpr size_t KEY_LENGTH = 12;

    // Names like f_40a1c0 and a_40a1c0
    static std::string used_names(const std::string &data, const std::set<std::string> &known)
    {
        std::set<std::string> used;
        const auto letter = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
        for (size_t i = 0; i + 2 < data.size(); ++i) {
            if (data[i + 1] == '_' && letter(data[i]) && (i == 0 || !letter(data[i - 1]))) {
                size_t end = i + 2;
                while (end < data.size() && letter(data[end])) {
                    ++end;
                }
                if (auto name = data.substr(i, end - i); known.count(name) != 0) {
                    used.insert(std::move(name));
                }
                i = end - 1;
            }
        }
        std::string out;
        for (const auto &u : used) {
            out += u + " ";
        }
        return out;
    }

    void plan_compile(const std::string &file, const std::string &flat, const std::string &key, const std::string &flags_of, const std::vector<std::string> &more, const std::set<std::string> *known = nullptr)
    {
        const auto data = this->content(this->m_build + file);
        const auto extra = this->placed(this->m_recipe.get("flags." + flags_of));
        const auto full_key = sha256{}.add(key).add(extra + "\n").add(data).add(known != nullptr ? used_names(data, *known) : "").hex();
        const auto object = "obj/" + flat.substr(0, flat.size() - 2) + "." + full_key.substr(0, KEY_LENGTH) + ".o";
        this->m_objects[object] = full_key;
        ++this->m_job.files;
        if (exists(this->m_build + object) && this->content(this->m_build + key_file(object)) == full_key) {
            ++this->m_job.files_done;
            return;
        }
        auto t = std::make_unique<task>();
        t->what = task::kind::compile;
        t->name = object.substr(4);
        t->words = {this->m_zig, "cc", "-target", this->m_recipe.get("target"), "-c"};
        for (const auto &f : split(this->placed(this->m_recipe.get("flags")) + " " + extra, ' ')) {
            t->words.push_back(f);
        }
        t->words.insert(t->words.end(), more.begin(), more.end());
        t->words.insert(t->words.end(), {"-o", object, file});
        t->folder = this->m_build;
        t->size = static_cast<double>(data.size()) + 30000;
        this->m_left_size += t->size;
        std::error_code e;
        fs::remove(path(this->m_build + key_file(object)), e);
        t->then = [this, object, full_key, size = t->size] {
            write(this->m_build + key_file(object), full_key);
            ++this->m_job.files_done;
            this->m_left_size -= size;
            this->m_done_size += size;
        };
        this->add(std::move(t));
    }

    // -------- objects -> program

    std::string link_key() const
    {
        sha256 sum;
        sum.add(this->m_recipe.get("link"));
        for (const auto &[object, key] : this->m_objects) {
            sum.add(object + key);
        }
        return sum.hex();
    }

    std::string fresh_program() const { return "program.new" + std::string{PROGRAM_END}; }

    void plan_link()
    {
        this->m_linking = true;
        if (exists(program(this->m_set.game)) && this->content(this->m_build + "program.key") == this->link_key()) {
            return;
        }
        std::string list;
        for (const auto &[object, key] : this->m_objects) {
            list += object + "\n";
        }
        write(this->m_build + "objects.rsp", list);
        auto t = std::make_unique<task>();
        t->what = task::kind::link;
        t->name = "link";
        t->words = {this->m_zig, "cc", "-target", this->m_recipe.get("target"), "-s", "-o", this->fresh_program(), "@objects.rsp"};
        for (const auto &w : split(this->placed(this->m_recipe.get("link")), ' ')) {
            t->words.push_back(w);
        }
        t->folder = this->m_build;
        t->seconds = this->m_recipe.number("link_seconds");
        t->then = [this] {
            const auto target = program(this->m_set.game);
            std::error_code e;
            files::patiently(e, [&] { fs::rename(path(this->m_build + this->fresh_program()), path(target), e); });
            if (e) {  // the game still runs
                throw failure{problem::link, text_of(path(target).filename()) + ": " + e.message()};
            }
            write(this->m_build + "program.key", this->link_key());
        };
        this->add(std::move(t));
    }

    // -------- doing it

    void work()
    {
        for (;;) {
            this->start_tasks();
            if (this->m_running.empty() && this->m_waiting.empty()) {
                if (this->m_linking) {
                    return;
                }
                this->plan_link();
                this->show();
                continue;
            }
            if (this->m_job.cancel) {
                throw failure{problem::cancelled, ""};  // the running programs end with their objects
            }
            for (size_t i = 0; i < this->m_running.size();) {
                int code = 0;
                if (!this->m_running[i]->process.finished(code)) {
                    ++i;
                    continue;
                }
                auto t = std::move(this->m_running[i]);
                this->m_running.erase(this->m_running.begin() + static_cast<std::ptrdiff_t>(i));
                this->ended(std::move(t), code);
            }
            this->show();
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
        }
    }

    void start_tasks()
    {
        while (static_cast<int>(this->m_running.size()) < this->m_count) {
            // Scripts first, others wait for them. Of the files the long ones first
            size_t best = this->m_waiting.size();
            for (size_t i = 0; i < this->m_waiting.size(); ++i) {
                const auto &t = *this->m_waiting[i];
                if (std::any_of(t.after.begin(), t.after.end(), [&](const auto &a) { return this->m_open.count(a) != 0; })) {
                    continue;
                }
                if (best == this->m_waiting.size() || std::pair{t.early, t.size} > std::pair{this->m_waiting[best]->early, this->m_waiting[best]->size}) {
                    best = i;
                }
            }
            if (best == this->m_waiting.size()) {
                return;
            }
            auto t = std::move(this->m_waiting[best]);
            this->m_waiting.erase(this->m_waiting.begin() + static_cast<std::ptrdiff_t>(best));
            auto variables = t->variables;
            variables["ZIG_GLOBAL_CACHE_DIR"] = this->m_build + "zig-cache";
            variables["ZIG_LOCAL_CACHE_DIR"] = this->m_build + "zig-cache/local";
            t->begin = clock::now();
            std::string error;
            if (!t->process.start(t->words, t->folder, variables, this->log_of(*t), error)) {
                if (t->what == task::kind::data) {
                    this->m_open.erase(t->name);
                    this->m_job.data_failed = this->m_job.data_failed || !this->may_fail(*t);
                    continue;
                }
                throw failure{this->problem_of(*t), text_of(path(t->words[0]).filename()) + ": " + error};
            }
            this->m_running.push_back(std::move(t));
        }
    }

    // Names of tasks: mod-ID.image, gen-mod-ID_file ...
    std::string mod_of(const std::string &task_name) const
    {
        for (const auto &m : this->m_set.mods) {
            const auto at = task_name.find("mod-" + m.id);
            const auto end = at + 4 + m.id.size();
            if (m.optional && at != std::string::npos && (end == task_name.size() || task_name[end] == '.' || task_name[end] == '_' || task_name.compare(end, 5, "-part") == 0)) {
                return m.id;
            }
        }
        // The game itself does not go together with a list of places: that of a mod of somebody else, they come last
        if (task_name.rfind("game-", 0) == 0) {
            for (auto m = this->m_set.mods.rbegin(); m != this->m_set.mods.rend(); ++m) {
                if (m->optional && !m->code.empty()) {
                    return m->id;
                }
            }
        }
        return "";
    }

    std::string log_of(const task &t) const { return this->m_build + "log/" + t.name + ".txt"; }
    static problem problem_of(const task &t) { return t.what == task::kind::script ? problem::translate : t.what == task::kind::compile ? problem::compile : problem::link; }

    void ended(std::unique_ptr<task> t, int code)
    {
        if (code != 0 && t->what == task::kind::data) {  // the game can be played without it
            this->drop_half(*t);
            this->m_open.erase(t->name);
            this->m_job.data_failed = this->m_job.data_failed || !this->may_fail(*t);
            this->show_data();
            return;
        }
        if (code != 0) {
            // Once more: too little memory for so many at a time, or a virus scanner that held a file
            if (++t->tries < 2) {
                this->m_waiting.push_back(std::move(t));
                return;
            }
            const auto reason = this->log_end(this->log_of(*t));
            throw failure{this->problem_of(*t), reason, this->mod_of(t->name)};
        }
        const double took = since(t->begin);
        if (t->what == task::kind::compile) {
            this->m_busy += t->size > 0 ? took : 0;
            std::error_code e;
            fs::remove(path(this->log_of(*t)), e);
        } else if (t->what == task::kind::script && t->seconds > 3) {
            this->m_speed = this->m_measured ? (this->m_speed + took / t->seconds) / 2 : took / t->seconds;
            this->m_measured = true;
        }
        if (t->then) {
            t->then();
        }
        this->m_open.erase(t->name);
    }

    // Remaining time: all open work shared by the processes, but at least the longest chain that has to go one after the other
    void show()
    {
        // The first files are small and say little: the guess counts like 4 MB of them
        constexpr double GUESS = 4e6;
        const double per_size = (this->m_busy + GUESS * 1e-6 * this->m_recipe.number("compile") * this->m_speed) / (this->m_done_size + GUESS);
        this->show_data();
        double work = this->m_left_size * per_size;
        double chain = 0;
        double open_scripts = 0;
        const auto look_at = [&](const task &t, double gone) {
            const double planned = t.what == task::kind::compile ? t.size * per_size : t.seconds * this->m_speed;
            const double left = std::max(planned - gone, gone > 0 ? planned * 0.05 : planned);
            if (t.what == task::kind::data) {
                work += left;
            } else if (t.what == task::kind::script) {
                work += left;
                open_scripts += 1;
                chain += t.name.find("-part") == std::string::npos && t.name.rfind("game", 0) == 0 ? left : 0;
            } else if (t.what == task::kind::compile) {
                work -= planned - left;
            } else {
                chain += left;
            }
        };
        for (const auto &t : this->m_waiting) {
            look_at(*t, 0);
        }
        for (const auto &t : this->m_running) {
            look_at(*t, std::max(since(t->begin), 0.001));
        }
        // Files nobody has seen yet, by the share of the parts that are open
        work += std::max(this->m_unknown_size, 0.0) * per_size;
        const double link = this->m_linking ? 0 : this->m_recipe.number("link_seconds") * this->m_speed;
        const double left = std::max(work / this->m_count, chain) + link;
        const double gone = since(this->m_begin);
        const auto part = static_cast<float>(gone / (gone + std::max(left, 0.5)));
        this->m_job.part = std::max(this->m_job.part.load(), part);
        this->m_job.seconds_left = static_cast<int>(left);
        this->m_job.now = this->m_linking ? step::link : open_scripts > 0 ? step::translate : step::compile;
    }

    // The data of the program parts of mods, in a folder beside the game. Only those of the mods that are on
    void place_images()
    {
        const auto folder = this->m_recipe.get("mod.folder");
        if (folder.empty()) {
            return;
        }
        std::error_code e;
        std::set<std::string> wanted;
        for (const auto &m : this->mods_with_dll()) {
            fs::create_directories(path(this->m_set.game + folder), e);
            for (const auto &made : split(this->content(this->m_build + "out/mod-" + m.id + ".file.txt"), '\n')) {
                if (made.size() < 5 || made.substr(made.size() - 4) != ".img") {
                    continue;
                }
                const auto from = path(this->m_build + "tr/" + made);
                const auto name = text_of(from.filename());
                std::error_code f;
                files::patiently(f, [&] { fs::copy_file(from, path(this->m_set.game + folder + "/" + name), fs::copy_options::overwrite_existing, f); });
                if (f) {
                    throw failure{problem::link, folder + "/" + name + ": " + f.message()};
                }
                wanted.insert(name);
            }
        }
        for (fs::directory_iterator it(path(this->m_set.game + folder), e), end; !e && it != end; it.increment(e)) {
            if (it->path().extension() == ".img" && wanted.count(text_of(it->path().filename())) == 0) {
                std::error_code f;
                fs::remove(it->path(), f);
            }
        }
    }

    // Names in the folder: NAME and at the end a key of so many characters. Keeps those needed now and the newest other one of each NAME
    void tidy(const std::string &folder, const std::set<std::string> &needed, size_t key_length)
    {
        std::error_code e;
        std::map<std::string, std::vector<std::pair<fs::file_time_type, fs::path>>> others;
        for (fs::directory_iterator it(path(this->m_build + folder), e), end; !e && it != end; it.increment(e)) {
            const auto name = text_of(it->path().filename());
            const bool right = folder.empty() ? name.rfind("gen", 0) == 0 && name.size() > key_length + 1 && name[name.size() - key_length - 1] == '-'
                                              : name.size() > key_length && name.substr(name.size() - 2) == ".o";
            if (right && needed.count(name) == 0) {
                std::error_code f;
                others[name.substr(0, name.size() - key_length)].emplace_back(it->last_write_time(f), it->path());
            }
        }
        for (auto &[name, list] : others) {
            std::sort(list.begin(), list.end());
            for (size_t i = 0; i + 1 < list.size(); ++i) {
                fs::remove_all(list[i].second, e);
                fs::remove(path(key_file(text_of(list[i].second))), e);
            }
        }
    }

    void finish()
    {
        std::error_code e;
        // Objects and C files of another set of mods stay, one older version of each
        std::set<std::string> objects;
        for (const auto &[object, key] : this->m_objects) {
            objects.insert(object.substr(4));
        }
        this->tidy("obj", objects, KEY_LENGTH + 2);
        this->tidy("", this->m_folders, 8);
        this->place_images();
        write(this->m_build + "made.txt", made_text(this->m_recipe, this->m_set));
        fs::remove_all(path(this->m_build + "zig-cache/local"), e);
        write(this->m_build + "speed.txt", std::to_string(this->m_speed) + "\n");  // for the first guess of the next time
        this->m_job.part = 1;
        this->m_job.seconds_left = 0;
    }

public:
    static std::string made_text(const recipe &r, const settings &s)
    {
        std::string text = sha256::of(r.text) + "\n";
        std::string data;
        if (foreign(s) && read(s.game + PLACES, data)) {
            text += sha256::of(data) + "\n";
        }
        for (const auto &m : s.mods) {
            text += m.id + "\n";
            for (const auto &file : {m.code, m.dll, m.funcs}) {
                if (!file.empty() && read(s.game + file, data)) {
                    text += sha256::of(data) + "\n";
                }
            }
        }
        return text;
    }
};

}  // namespace

double needed_mb(const settings &s)
{
    recipe r;
    if (!r.load(s.game)) {
        return 0;
    }
    double steps = 0;  // even if a result is there: the new one lies beside it for a moment
    for (const auto &step : s.steps) {
        steps += step.mega;
    }
    return std::max(r.number("space") + 400 * static_cast<double>(s.mods.size()) - size_mb(s.game + "build"), 100.0) + steps;
}

double free_mb(const std::string &game)
{
    std::error_code e;
    const auto space = fs::space(path(game), e);
    return test_free_mb >= 0 ? test_free_mb : e ? -1 : static_cast<double>(space.available) / 1e6;
}

bool knows_step(const std::string &game, const std::string &sum)
{
    recipe r;
    return r.load(game) && (" " + r.get("setup.known") + " ").find(" " + sum + " ") != std::string::npos;
}

std::string program(const std::string &game)
{
    recipe r;
    r.load(game);
    return game + r.get("out");
}

std::vector<std::string> program_arguments(const std::string &game)
{
    recipe r;
    r.load(game);
    auto text = r.get("run");
    std::vector<std::string> out;
    for (auto word : split(text, ' ')) {
        replace_all(word, "@game", game.substr(0, game.size() - 1));
        out.push_back(word);
    }
    return out;
}

about_t about(const std::string &game)
{
    recipe r;
    about_t out;
    if (r.load(game)) {
        out = {r.get("name"), r.get("base"), "", r.get("mods").find("code") != std::string::npos, !r.get("mod.tables").empty()};
        for (const auto &v : r.versions) {
            out.exes += v + " ";
        }
    }
    return out;
}

state look(const settings &s)
{
    state out;
    recipe r;
    out.package = r.load(s.game);
    if (out.package) {
        std::string have;
        out.playable = exists(s.game + r.get("out"));
        out.made = out.playable && read(s.game + "build/made.txt", have) && have == maker::made_text(r, s);
        out.once_more = out.made && maker::foreign(s) && has_new_places(s.game) && !r.get("mod.places").empty();
        out.made = out.made && !out.once_more;
        for (size_t i = 0; out.made && !out.no_data && i < s.steps.size(); ++i) {
            out.no_data = !is_fresh(s.steps[i], s.game);
            out.first_step = static_cast<int>(i);
        }
    }
    return out;
}

bool known_exe(const settings &s, const std::string &exe)
{
    recipe r;
    return r.load(s.game) && r.knows(exe);
}

// Is this one whole object of JSON? Only its form
static bool is_json(const std::string &t)
{
    std::string open;
    bool text = false;
    bool ended = false;
    for (size_t i = t.compare(0, 3, "\xEF\xBB\xBF") == 0 ? t.size() : 0; i < t.size(); ++i) {  // the scripts do not take that mark
        const char c = t[i];
        if (text) {
            i += c == '\\' ? 1 : 0;
            text = c != '"';
        } else if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
            continue;
        } else if (ended || (open.empty() && c != '{')) {
            return false;
        } else if (c == '{' || c == '[') {
            open += c == '{' ? '}' : ']';
        } else if (c == '}' || c == ']') {
            if (open.back() != c) {
                return false;
            }
            open.pop_back();
            ended = open.empty();
        } else {
            text = c == '"';
        }
    }
    return ended;
}

// Mods of others before anything is translated: what cannot work is left out and named, the rest of the game is made. Folders with other signs than
// a-z, 0-9, _ - . are copied, the lines for the scripts are split at spaces and commas
static void look_at_mods(settings &s, job &j)
{
    std::vector<mod> out;
    std::error_code e;
    fs::remove_all(path(s.game + "build/in"), e);
    const auto simple = [](const std::string &name) {
        return std::all_of(name.begin(), name.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == '/'; });
    };
    const auto same = [](std::string a, std::string b) {
        const auto small = [](std::string x) { x = x.substr(x.rfind('/') + 1); for (char &c : x) { c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; } return x; };
        return small(std::move(a)) == small(std::move(b));
    };
    for (auto m : s.mods) {
        std::string why;
        std::string data;
        const std::array<std::string *, 3> files{&m.dll, &m.code, &m.funcs};
        for (const auto *f : files) {
            const auto name = f->substr(f->rfind('/') + 1);
            if (m.optional && why.empty() && !f->empty()) {
                why = !simple(name) ? "the name of a file may only have the signs a-z, 0-9, _ - and .: " + name
                      : !read(s.game + *f, data) ? "a file is missing: " + name
                      : f != &m.dll && !is_json(data) ? "a file is damaged: " + name : "";
            }
        }
        for (const auto &one : out) {  // the game tells the DLLs apart by their names
            if (m.optional && why.empty() && !m.dll.empty() && same(one.dll, m.dll)) {
                why = "its DLL has the same name as that of " + one.id + ": " + m.dll.substr(m.dll.rfind('/') + 1);
            }
        }
        if (!why.empty()) {
            j.dropped.emplace_back(m.id, why);
            continue;
        }
        const auto place = "build/in/" + m.id + "/";
        for (auto *f : files) {
            if (m.optional && !f->empty() && !simple(*f)) {
                fs::create_directories(path(s.game + place), e);
                const auto to = place + f->substr(f->rfind('/') + 1);
                fs::copy_file(path(s.game + *f), path(s.game + to), fs::copy_options::overwrite_existing, e);
                *f = to;
            }
        }
        out.push_back(m);
    }
    s.mods = out;
}

// The game just built reads its copy of USM.exe at the new place: nobody shall click the old one and get an error. Only in a folder this launcher has set
// up, and a second file only goes if it is the same one. If it does not work, the game takes USM.exe as before.
static void hide_exe(const std::string &game)
{
    const auto old = path(game + "USM.exe"), place = path(game + files::EXE_PLACE);
    std::error_code e;
    if (!exists(game + "userdata/own_folder.txt") || !fs::is_regular_file(old, e)) {
        return;
    }
    if (!fs::exists(place, e)) {
        files::patiently(e, [&] { fs::rename(old, place, e); });
        return;
    }
    std::string one, two;
    if (files::read(game + "USM.exe", one) && files::read(game + files::EXE_PLACE, two) && one == two) {
        fs::remove(old, e);
    }
}

// true = once more, without a mod of somebody else that cannot be translated
static bool make_once(settings &s, job &j)
{
    try {
        maker{s, j}.run();
        hide_exe(s.game);
        j.now = step::done;
    } catch (const failure &f) {
        if (!f.mod.empty() && !j.cancel) {
            std::erase_if(s.mods, [&](const auto &m) { return m.id == f.mod; });
            j.dropped.emplace_back(f.mod, f.detail);
            return true;
        }
        j.why = f.why;
        j.detail = f.detail;
        j.now = step::failed;
    } catch (const std::exception &e) {
        j.why = problem::package;
        j.detail = e.what();
        j.now = step::failed;
    }
    return false;
}

void make(const settings &s, job &j)
{
    j.why = problem::none;
    j.detail.clear();
    j.part = 0;
    j.seconds_left = -1;
    j.files = j.files_done = 0;
    j.data = -1;
    j.data_step = 0;
    j.data_failed = false;
    j.dropped.clear();
    platform::keep_awake(true);
    auto now = s;
    look_at_mods(now, j);
    for (bool again = true; again;) {
        again = make_once(now, j);
    }
    platform::keep_awake(false);
}

}  // namespace engine
