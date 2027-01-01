// Web shooters: what there is, what is owned and what is worn. The drawing is in suits.cpp, the page in wardrobe.cpp.
//
// The file of the progress is read line by line. A line that makes no sense is left out, a missing file means that nothing
// is owned. It is only written when something was bought or chosen, first as a complete new file.
#include "webshooters.h"

#include "controller_ini.h"
#include "language.h"
#include "suits.h"
#include "../modapi/mod_events.h"
#include "../modapi/mod_loader.h"
#include "../modapi/playthrough_records.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace webshooters {
namespace {

struct record_t {
    uint32_t playthrough = 0;  // see playthrough_records.h
    std::string equipped;      // "" = none
    std::set<std::string> unlocked;
};

constexpr int UNSAVED = -1;
std::map<int, record_t> g_records;
int g_slot = UNSAVED;
int g_shown_slot = UNSAVED;

bool g_enabled = false;
bool g_unlock_all = false;
bool g_log = false;
std::string g_test;  // TestModel
std::string g_root;  // mods\webshooters with a backslash at the end
std::string g_suits;
std::vector<model_t> g_models;
std::set<std::string> g_fits;                       // files made for single costumes: "<model>/<costume>.mesh", ".dds", "_worn.dds"
std::map<std::string, std::string> g_without_own;  // costume -> parts.mesh without its own web shooters

void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    char text[400];
    va_list list;
    va_start(list, format);
    std::vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "[WebShooters] %s\n", text);
        std::fclose(file);
    }
}

std::string progress_path()
{
    return modern_ini::exe_dir() + "usm_webshooters.ini";
}

// false = there is a file that could not be read, then it must not be replaced either
bool read_text(const std::string &path, std::string &text)
{
    constexpr long MOST = 4 << 20;
    text.clear();
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES;
    }
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    bool good = size >= 0 && size <= MOST;
    if (good && size > 0) {
        text.resize(static_cast<size_t>(size));
        good = std::fread(text.data(), 1, text.size(), file) == text.size();
    }
    std::fclose(file);
    return good;
}

bool exists(const std::string &path)
{
    const auto kind = GetFileAttributesA(path.c_str());
    return kind != INVALID_FILE_ATTRIBUTES && (kind & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// Calls use(section, key, value) for every line that has the right form
template <typename F>
void each_line(const std::string &text, F use)
{
    std::string section;
    for (size_t at = 0; at < text.size();) {
        auto end = text.find('\n', at);
        end = end == std::string::npos ? text.size() : end;
        auto line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        if (line.size() > 2 && line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }
        const auto equal = line.find('=');
        if (equal != std::string::npos && equal != 0 && line[0] != ';') {
            use(section, line.substr(0, equal), line.substr(equal + 1));
        }
    }
}

record_t &record()
{
    return g_records[g_shown_slot != UNSAVED ? g_shown_slot : g_slot];
}

const model_t *find(const std::string &id)
{
    const auto it = std::find_if(g_models.begin(), g_models.end(), [&](const model_t &m) { return m.id == id; });
    return it != g_models.end() ? &*it : nullptr;
}

bool g_keep_file = false;  // the file is there but cannot be read

void load_progress()
{
    std::string text;
    if (!read_text(progress_path(), text)) {
        g_keep_file = true;
        log_line("usm_webshooters.ini cannot be read, it stays as it is and nothing is written");
        return;
    }
    each_line(text, [](const std::string &section, const std::string &key, const std::string &value) {
        char *end = nullptr;
        const long slot = section.rfind("Slot", 0) == 0 ? std::strtol(section.c_str() + 4, &end, 10) : -1;
        if (end == nullptr || end == section.c_str() + 4 || *end != 0 || !playthrough_records::is_key(static_cast<int>(slot))) {
            return;
        }
        auto &r = g_records[static_cast<int>(slot)];
        // Names of models that are not installed at the moment are kept, they may come back
        if (key == "Playthrough") {
            r.playthrough = static_cast<uint32_t>(std::strtoul(value.c_str(), nullptr, 10));
        } else if (key == "Worn" && value.size() < 64) {
            r.equipped = value;
        } else if (key == "Unlocked" && !value.empty() && value.size() < 64) {
            r.unlocked.insert(value);
        }
    });
}

// Opening and closing a file can take half a second, so a thread of its own writes. The last text wins.
struct {
    SRWLOCK lock{};     // of the text
    SRWLOCK writing{};  // one after the other
    std::string text;
} g_writer;
std::string g_written;

DWORD WINAPI write_thread(void *)
{
    AcquireSRWLockExclusive(&g_writer.writing);
    std::string text;
    AcquireSRWLockExclusive(&g_writer.lock);
    text.swap(g_writer.text);
    ReleaseSRWLockExclusive(&g_writer.lock);
    // Complete new file first, so that a crash never leaves half of it
    const auto fresh = progress_path() + ".new";
    if (FILE *file = text.empty() ? nullptr : std::fopen(fresh.c_str(), "wb")) {
        const bool complete = std::fwrite(text.data(), 1, text.size(), file) == text.size();
        if (std::fclose(file) == 0 && complete) {
            MoveFileExA(fresh.c_str(), progress_path().c_str(), MOVEFILE_REPLACE_EXISTING);
        }
    }
    ReleaseSRWLockExclusive(&g_writer.writing);
    return 0;
}

void save_progress()
{
    if ((g_slot == UNSAVED && g_shown_slot == UNSAVED) || suits::is_test_balance() || g_keep_file) {
        return;
    }
    std::string text = "; Web shooters of each savegame slot (usm_modern.ini, [WebShooters]). Deleting this file only resets these.\n";
    for (const auto &[slot, r] : g_records) {
        if (slot == UNSAVED || (r.equipped.empty() && r.unlocked.empty())) {
            continue;
        }
        text += "[Slot" + std::to_string(slot) + "]\nPlaythrough=" + std::to_string(r.playthrough) + "\nWorn=" + r.equipped + "\n";
        for (const auto &id : r.unlocked) {
            text += "Unlocked=" + id + "\n";
        }
    }
    if (text == g_written) {
        return;
    }
    g_written = text;
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.text = std::move(text);
    ReleaseSRWLockExclusive(&g_writer.lock);
    if (const HANDLE thread = CreateThread(nullptr, 0, write_thread, nullptr, 0, nullptr); thread != nullptr) {
        CloseHandle(thread);
    } else {
        write_thread(nullptr);
    }
}

template <typename F>
void each_file(const std::string &pattern, F use)
{
    WIN32_FIND_DATAA found{};
    const HANDLE search = FindFirstFileA(pattern.c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (found.cFileName[0] != '.') {
            use(found);
        }
    } while (FindNextFileA(search, &found) != 0);
    FindClose(search);
}

void find_models()
{
    each_file(g_root + "*", [](const WIN32_FIND_DATAA &found) {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || found.cFileName[0] == '_') {
            return;
        }
        model_t m;
        m.id = found.cFileName;
        m.folder = g_root + m.id + "\\";
        std::string text;
        if (!exists(m.folder + "shooter.ini") || !read_text(m.folder + "shooter.ini", text) || !exists(m.folder + "shooter.mesh") || !exists(m.folder + "shooter.dds")) {
            log_line("%s is not complete, left out", m.id.c_str());
            return;
        }
        each_line(text, [&](const std::string &section, const std::string &key, const std::string &value) {
            if (section == "LeftOut") {
                m.left_out[key] = value;
            } else if (key == "Name") {
                m.name = value;
            } else if (key == "Origin") {
                m.origin = value;
            } else if (key == "Price") {
                m.price = std::clamp(std::atoi(value.c_str()), 0, 9999);
            } else if (key == "Order") {
                m.order = std::atoi(value.c_str());
            }
        });
        m.name = m.name.empty() ? m.id : m.name;
        each_file(m.folder + "fit\\*", [&](const WIN32_FIND_DATAA &file) { g_fits.insert(m.id + "/" + file.cFileName); });
        g_models.push_back(std::move(m));
    });
    std::sort(g_models.begin(), g_models.end(), [](const model_t &a, const model_t &b) { return a.order != b.order ? a.order < b.order : a.id < b.id; });

    // The file without the own web shooters was made from one version of the parts. If the costume has been changed since, it
    // stays as it is and gets no others.
    std::string text;
    if (read_text(g_root + "_own\\own.ini", text)) {
        each_line(text, [](const std::string &, const std::string &id, const std::string &size) {
            WIN32_FILE_ATTRIBUTE_DATA data{};
            const auto path = g_root + "_own\\" + id + ".mesh";
            const bool same = GetFileAttributesExA((g_suits + "spider\\" + id + "\\parts.mesh").c_str(), GetFileExInfoStandard, &data) != 0 && data.nFileSizeHigh == 0 &&
                              data.nFileSizeLow == static_cast<DWORD>(std::strtoul(size.c_str(), nullptr, 10));
            g_without_own[id] = same && exists(path) ? path : "";
            if (!same) {
                log_line("%s: the costume is another version, it keeps its own web shooters", id.c_str());
            }
        });
    }
}

// The version made for one costume, or the one for all
std::string file_of(const model_t &model, const suits::suit_t *suit, const char *ending, const char *common)
{
    const auto own = (suit != nullptr ? suit->id : std::string{"original"}) + ending;
    return model.folder + (g_fits.count(model.id + "/" + own) != 0 ? "fit\\" + own : std::string{common});
}

std::string costume_id(const suits::suit_t *suit)
{
    return suit != nullptr ? suit->id : "original";
}

}  // namespace

void load(const std::string &suits_folder)
{
    using namespace modern_ini;
    g_log = get_int("WebShooters", "Log", 0) != 0;
    g_unlock_all = get_int("WebShooters", "UnlockAll", 0) != 0;
    g_test = get_string("WebShooters", "TestModel", "");
    g_suits = suits_folder;
    if (get_int("WebShooters", "Enabled", 1) == 0) {
        return;
    }
    const auto known = mod_loader::find_file("webshooters\\_own\\own.ini");
    g_root = known.empty() ? exe_dir() + "mods\\webshooters\\" : known.substr(0, known.size() - 12);
    find_models();
    if (g_models.empty()) {
        log_line("no models in %s", g_root.c_str());
        return;
    }
    g_enabled = true;
    load_progress();
    log_line("%u models, %u made for single costumes", static_cast<unsigned>(g_models.size()), static_cast<unsigned>(g_fits.size()));
}

bool is_on()
{
    return g_enabled;
}

const std::vector<model_t> &all()
{
    return g_models;
}

bool is_unlocked(const model_t &model)
{
    return g_unlock_all || model.price == 0 || record().unlocked.count(model.id) != 0;
}

bool unlock(const model_t &model)
{
    // Nothing is taken for what could not be written down
    if (is_unlocked(model) || (g_keep_file && !suits::is_test_balance()) || !suits::pay(model.price)) {
        return false;
    }
    record().unlocked.insert(model.id);
    save_progress();
    log_line("unlocked %s for %d", model.id.c_str(), model.price);
    return true;
}

void equip(const model_t *model)
{
    if (model == nullptr || is_unlocked(*model)) {
        record().equipped = model != nullptr ? model->id : "";
        save_progress();
    }
}

const model_t *equipped()
{
    if (!g_enabled) {
        return nullptr;
    }
    if (!g_test.empty()) {
        return find(g_test);
    }
    const auto *model = find(record().equipped);
    return model != nullptr && is_unlocked(*model) ? model : nullptr;
}

const char *why_not(const model_t &model, const suits::suit_t *suit)
{
    const auto id = costume_id(suit);
    if (const auto own = g_without_own.find(id); own != g_without_own.end() && own->second.empty()) {
        return tr<"This costume has its own", "Ce costume a les siens", "Dieses Kostüm hat eigene", "Este traje tiene los suyos", "Questo costume ha i suoi">();
    }
    const auto it = model.left_out.find(id);
    if (it == model.left_out.end()) {
        return nullptr;
    }
    if (it->second == "sleeve") {
        return tr<"Does not fit over this sleeve", "Ne va pas sur cette manche", "Passt nicht über diesen Ärmel", "No cabe sobre esta manga", "Non va su questa manica">();
    }
    if (it->second == "armor") {
        return tr<"Does not fit over this armor", "Ne va pas sur cette armure", "Passt nicht über diese Rüstung", "No cabe sobre esta armadura", "Non va su questa armatura">();
    }
    return tr<"Does not fit this costume", "Ne va pas avec ce costume", "Passt nicht zu diesem Kostüm", "No va con este traje", "Non va con questo costume">();
}

const model_t *worn_with(const suits::suit_t *suit)
{
    const auto *model = equipped();
    return model != nullptr && why_not(*model, suit) == nullptr ? model : nullptr;
}

std::string mesh_of(const model_t &model, const suits::suit_t *suit)
{
    return file_of(model, suit, ".mesh", "shooter.mesh");
}

std::string texture_of(const model_t &model, const suits::suit_t *suit)
{
    return file_of(model, suit, ".dds", "shooter.dds");
}

std::string parts_without_own(const suits::suit_t *suit)
{
    const auto it = worn_with(suit) != nullptr ? g_without_own.find(costume_id(suit)) : g_without_own.end();
    return it != g_without_own.end() ? it->second : std::string{};
}

std::string arm_picture(const suits::suit_t *suit)
{
    return g_root + "_arms\\" + costume_id(suit) + ".dds";
}

std::string shooter_picture(const model_t &model, const suits::suit_t *suit)
{
    return file_of(model, suit, "_worn.dds", "worn.dds");
}

void slot_loaded(int slot)
{
    g_slot = slot;
    g_shown_slot = UNSAVED;
    g_records.erase(UNSAVED);
    playthrough_records::take(g_records, slot, mod_events::playthrough_of(slot), mod_events::first_playthrough_of(slot));
}

void slot_saved(int slot)
{
    if (slot != g_slot) {
        playthrough_records::put(g_records, slot, record_t{record()}, mod_events::playthrough_saved(slot), mod_events::first_playthrough_of(slot));
        g_slot = slot;
    }
    g_records.erase(UNSAVED);
    if (g_enabled) {
        save_progress();
    }
}

void look_at_slot(int slot)
{
    g_shown_slot = slot;
    if (slot != UNSAVED) {
        playthrough_records::take(g_records, slot, mod_events::playthrough_of(slot), mod_events::first_playthrough_of(slot));
    }
}

void forget_unsaved()
{
    g_records.erase(UNSAVED);
    g_slot = UNSAVED;
}

}  // namespace webshooters
