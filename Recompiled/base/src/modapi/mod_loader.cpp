#include "mod_loader.h"

#include "mod_events.h"
#include "mod_manifest.h"
#include "patch_order.h"
#include "patch_registry.h"
#include "state_probe.h"
#include "usm_mod_api.h"

#include "modern/code_patch.h"
#include "modern/controller_ini.h"
#include "modern/ini_store.h"
#include "modern/settings_menu.h"

#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#ifndef USM_BASE_ABI
#define USM_BASE_ABI "unknown"
#endif

extern BOOL set_text_to_writable();
extern BOOL restore_text_perms();

struct usm_mod {
    mod_manifest::manifest about;
    std::string folder;  // with a backslash at the end
    HMODULE dll = nullptr;
    bool running = false;
    usm_api api{};
};

namespace {

#define USM_BASE_VERSION "1.0.0"
constexpr const char *BASE_VERSION = USM_BASE_VERSION;
[[gnu::used]] constexpr char BASE_MARK[] = "USM-BASE|" USM_BASE_VERSION "|" USM_BASE_ABI "|";  // the launcher looks for it in the file
constexpr const char *PLATFORM = "win32";
constexpr uint32_t WIN_MAIN_CALL = 0x00822556;

std::deque<usm_mod> g_mods;  // sorted, the most important one first. Mods keep pointers to their entry
std::string g_game;          // folder with a backslash at the end
uint32_t g_win_main = 0;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    char line[900];
    const int start = std::snprintf(line, sizeof(line), "%10lu [Mods] ", GetTickCount());
    va_list args;
    va_start(args, format);
    std::vsnprintf(line + start, sizeof(line) - static_cast<size_t>(start), format, args);
    va_end(args);
    if (FILE *file = std::fopen((g_game + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%s\n", line);
        std::fclose(file);
    }
}

bool read_text(const std::string &path, std::string &text)
{
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    char buffer[4096];
    for (size_t size; (size = std::fread(buffer, 1, sizeof(buffer), file)) != 0 && text.size() < 1024 * 1024;) {
        text.append(buffer, size);
    }
    std::fclose(file);
    return true;
}

bool exists(const std::string &path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// ---------------------------------------------------------------------------------------------
// What the mods can call

int copy_out(const std::string &text, char *out, int size)
{
    if (out != nullptr && size > 0) {
        std::snprintf(out, static_cast<size_t>(size), "%s", text.c_str());
    }
    return static_cast<int>(text.size());
}

void api_log(usm_mod_handle self, const char *text)
{
    log_line("%s: %s", self != nullptr ? self->about.id.c_str() : "?", text != nullptr ? text : "");
}

int api_setting_get(const char *section, const char *key, const char *standard, char *out, int size)
{
    return copy_out(modern_ini::get_string(section, key, standard != nullptr ? standard : ""), out, size);
}

void api_setting_set(const char *section, const char *key, const char *value)
{
    ini_store::set(section, key, value != nullptr ? value : "");
}

const char *api_keep_text(const char *text)
{
    static std::deque<std::string> s_texts;
    return text != nullptr ? s_texts.emplace_back(text).c_str() : nullptr;
}

// UTF-8 -> Windows-1252, the character set of the game
const char *keep_1252(const char *text)
{
    wchar_t wide[1024]{};
    char result[1024]{};
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, 1023);
    WideCharToMultiByte(1252, 0, wide, -1, result, 1023, "?", nullptr);
    return api_keep_text(result);
}

language::phrase phrase_of(const usm_text &text)
{
    language::phrase result{};
    for (int i = 0; i < 5; ++i) {
        const char *one = text.text[i] != nullptr ? text.text[i] : text.text[0];
        result.text[i] = one != nullptr ? keep_1252(one) : "";
    }
    return result;
}

int api_add_row(usm_mod_handle self, const usm_row *from)
{
    static std::deque<settings::row> s_rows;
    static std::deque<std::vector<settings::option>> s_options;
    if (from == nullptr || from->size < sizeof(usm_row) || from->type > USM_ROW_ACTION || from->page >= settings::PAGE_COUNT ||
        (from->type != USM_ROW_HEADING && from->type != USM_ROW_ACTION && (from->section == nullptr || from->key == nullptr))) {
        log_line("%s: a row for the settings was refused, it is not complete", self->about.id.c_str());
        return 0;
    }
    constexpr settings::kind KINDS[] = {settings::kind::heading, settings::kind::toggle, settings::kind::choice, settings::kind::number,
                                        settings::kind::action};
    settings::row row;
    row.page = static_cast<settings::page_id>(from->page);
    row.type = KINDS[from->type];
    row.section = api_keep_text(from->section);
    row.key = api_keep_text(from->key);
    row.standard = from->standard != nullptr ? api_keep_text(from->standard) : "0";
    row.name = phrase_of(from->name);
    row.help = phrase_of(from->help);
    row.when = from->needs_restart != 0 ? settings::RESTART : settings::NOW;
    row.low = from->low;
    row.high = from->high;
    row.step = from->step;
    row.unit = from->unit != nullptr ? api_keep_text(from->unit) : "";
    if (from->type == USM_ROW_ACTION) {
        row.run = from->apply;
    } else {
        row.apply = from->apply;
    }
    if (from->options != nullptr && from->option_count > 0) {
        auto &list = s_options.emplace_back();
        for (uint32_t i = 0; i < from->option_count; ++i) {
            list.push_back({api_keep_text(from->options[i].value), phrase_of(from->options[i].name)});
        }
        row.options = list.data();
        row.option_count = list.size();
    }
    settings::add(&s_rows.emplace_back(row), 1);
    return 1;
}

uint32_t api_playthrough_of(int32_t slot) { return mod_events::playthrough_of(slot); }

int api_on_event(usm_mod_handle self, uint32_t event, int32_t order, usm_event_fn function, void *user)
{
    return mod_events::subscribe(event, order, function, user, self->about.id.c_str()) ? 1 : 0;
}

int api_add_patch_group(usm_mod_handle self, const char *name, const char *after, void (*function)())
{
    if (name == nullptr || function == nullptr) {
        return 0;
    }
    if (!patch_order::add_after(name, after, function, self->about.id.c_str())) {
        log_line("%s: there is no group \"%s\", \"%s\" comes at the end", self->about.id.c_str(), after, name);
    }
    return 1;
}

// The game lies at the place it was built for, so a name is the place itself
void *api_place(usm_address name)
{
    return reinterpret_cast<void *>(name);
}

void *api_patch_call(uint32_t address, uint32_t original, const void *function)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t distance = 0;
    std::memcpy(&distance, code + 1, sizeof(distance));
    const uint32_t now = address + 5 + static_cast<uint32_t>(distance);
    return code[0] == 0xE8 && (original == 0 || now == original) && code_patch::call(address, function) ? api_place(now) : nullptr;
}

void *api_patch_table(uint32_t address, uint32_t original, const void *function)
{
    const uint32_t now = *reinterpret_cast<const uint32_t *>(address);
    return (original == 0 || now == original) && code_patch::write(address, &function, 4, USM_PATCH_TABLE) ? api_place(now) : nullptr;
}

int api_patch_function(uint32_t address, const void *expected, uint32_t expected_size, const void *function)
{
    if (expected == nullptr || expected_size < 5 || std::memcmp(reinterpret_cast<const void *>(address), expected, expected_size) != 0) {
        return 0;
    }
    uint8_t code[5] = {0xE9};
    const uint32_t distance = reinterpret_cast<uint32_t>(function) - address - 5;
    std::memcpy(code + 1, &distance, 4);
    return code_patch::write(address, code, sizeof(code), USM_PATCH_FUNCTION) ? 1 : 0;
}

int api_patch_bytes(uint32_t address, const void *expected, const void *bytes, uint32_t size)
{
    return expected != nullptr && std::memcmp(reinterpret_cast<const void *>(address), expected, size) == 0 && code_patch::write(address, bytes, size) ? 1 : 0;
}

int api_find_file(const char *name, char *out, int size)
{
    const auto path = name != nullptr ? mod_loader::find_file(name) : std::string{};
    copy_out(path, out, size);
    return path.empty() ? 0 : 1;
}

void api_each_folder(const char *name, void (*function)(void *, const char *), void *user)
{
    for (const auto &folder : mod_loader::folders(name)) {
        function(user, folder.c_str());
    }
}

void api_hold_savegames(int on)
{
    mod_events::hold_savegames(on != 0);
}

struct offer_t {
    uint32_t version;
    const void *what;
};
std::map<std::string, offer_t> g_offers;

int api_offer(usm_mod_handle self, const char *name, uint32_t version, const void *what)
{
    const bool fresh = name != nullptr && g_offers.insert({name, {version, what}}).second;
    if (!fresh) {
        log_line("%s: \"%s\" is offered by another mod already", self->about.id.c_str(), name != nullptr ? name : "");
    }
    return fresh ? 1 : 0;
}

// Same rule as for the base: first half of the version equal, second half not older
const void *api_ask(const char *name, uint32_t version)
{
    const auto it = name != nullptr ? g_offers.find(name) : g_offers.end();
    const bool fits = it != g_offers.end() && it->second.version >> 16 == version >> 16 && (it->second.version & 0xFFFF) >= (version & 0xFFFF);
    return fits ? it->second.what : nullptr;
}

// ---------------------------------------------------------------------------------------------
// Finding and starting

void find_mods()
{
    std::string list;
    read_text(g_game + "mods\\enabled.txt", list);
    auto enabled = mod_manifest::read_enabled(list);
    char only[256]{};  // USM_MODS=none or a,b: for tests, wins over the file
    const bool forced = GetEnvironmentVariableA("USM_MODS", only, sizeof(only)) != 0;

    WIN32_FIND_DATAA entry{};
    const HANDLE search = FindFirstFileA((g_game + "mods\\*").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        const auto folder = g_game + "mods\\" + entry.cFileName + "\\";
        std::string text;
        if (entry.cFileName[0] == '.' || (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || !read_text(folder + "mod.json", text)) {
            continue;
        }
        usm_mod mod;
        std::string error;
        mod.folder = folder;
        if (!mod_manifest::read_manifest(text, PLATFORM, mod.about, error, entry.cFileName)) {
            log_line("mods\\%s NOT LOADED: mod.json, %s", entry.cFileName, error.c_str());
            continue;
        }
        const auto &about = mod.about;
        const auto it = enabled.find(about.id);
        const bool on = forced ? ("," + std::string{only} + ",").find("," + about.id + ",") != std::string::npos : it == enabled.end() || it->second;
        if (!on) {
            log_line("%s %s is switched off", about.name.c_str(), about.version.c_str());
            continue;
        }
        mod_manifest::version have;
        mod_manifest::version needed;
        mod_manifest::read_version(BASE_VERSION, have);
        mod_manifest::read_version(about.base, needed);
        if (!about.base.empty() && !mod_manifest::fits(have, needed)) {
            log_line("%s %s NOT LOADED: it needs base %s, this is base %s", about.name.c_str(), about.version.c_str(), about.base.c_str(), BASE_VERSION);
            continue;
        }
        if (!about.base_abi.empty() && about.base_abi != USM_BASE_ABI) {
            log_line("%s %s NOT LOADED: it was built together with another binkw32.dll (%s, this one is %s)", about.name.c_str(), about.version.c_str(),
                     about.base_abi.c_str(), USM_BASE_ABI);
            continue;
        }
        const auto twin = std::find_if(g_mods.begin(), g_mods.end(), [&](const usm_mod &m) { return m.about.id == about.id; });
        if (twin != g_mods.end()) {
            log_line("mods\\%s NOT LOADED: \"%s\" is there already in %s", entry.cFileName, about.id.c_str(), twin->folder.c_str());
            continue;
        }
        g_mods.push_back(mod);
    } while (FindNextFileA(search, &entry) != 0);
    FindClose(search);
    std::sort(g_mods.begin(), g_mods.end(), [](const usm_mod &a, const usm_mod &b) {
        return a.about.priority != b.about.priority ? a.about.priority > b.about.priority : a.about.id < b.about.id;
    });
}

void start_mod(usm_mod &mod)
{
    const auto &about = mod.about;
    const auto refused = [&](const std::string &why) {
        log_line("%s %s NOT LOADED: %s", about.name.c_str(), about.version.c_str(), why.c_str());
        if (mod.dll != nullptr) {
            FreeLibrary(mod.dll);
            mod.dll = nullptr;
        }
    };
    if (about.dll.empty()) {
        mod.running = true;
        log_line("%s %s: files, priority %d", about.name.c_str(), about.version.c_str(), about.priority);
        return;
    }

    // Without this Windows shows a window of its own about a missing DLL or function
    const UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    mod.dll = LoadLibraryExA((mod.folder + about.dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    const DWORD error = GetLastError();
    SetErrorMode(mode);
    if (mod.dll == nullptr) {
        refused(about.dll + (error == ERROR_MOD_NOT_FOUND    ? " or a DLL it needs is missing"
                             : error == ERROR_PROC_NOT_FOUND ? " needs a function this base does not have"
                             : error == ERROR_BAD_EXE_FORMAT ? " is not a 32 bit DLL"
                                                             : " cannot be loaded, error " + std::to_string(error)));
        return;
    }
    const auto get_version = reinterpret_cast<usm_mod_api_version_fn>(reinterpret_cast<void *>(GetProcAddress(mod.dll, "usm_mod_api_version")));
    const auto init = reinterpret_cast<usm_mod_init_fn>(reinterpret_cast<void *>(GetProcAddress(mod.dll, "usm_mod_init")));
    if (get_version == nullptr || init == nullptr) {
        refused(about.dll + " does not export usm_mod_api_version and usm_mod_init");
        return;
    }
    const uint32_t wanted = get_version();
    if (wanted >> 16 != USM_API_MAJOR || (wanted & 0xFFFF) > USM_API_MINOR) {
        refused("interface " + std::to_string(wanted >> 16) + "." + std::to_string(wanted & 0xFFFF) + " is needed, this base has " +
                std::to_string(USM_API_MAJOR) + "." + std::to_string(USM_API_MINOR));
        return;
    }

    mod.api = {sizeof(usm_api), USM_API_VERSION, &mod, about.id.c_str(), mod.folder.c_str(), g_game.c_str(), BASE_VERSION, api_log, api_setting_get,
               api_setting_set, api_add_row, api_on_event, api_add_patch_group, api_place, api_place, api_patch_call, api_patch_table, api_patch_function, api_patch_bytes,
               api_find_file, api_each_folder, api_keep_text, api_hold_savegames, api_offer, api_ask, api_playthrough_of};
    // Its groups, rows and events are taken back only by not starting it, so a mod has to decide before it registers anything.
    if (const int result = init(&mod.api); result != 0) {
        log_line("%s %s has refused to start, code %d", about.name.c_str(), about.version.c_str(), result);
        return;
    }
    mod.running = true;
    log_line("%s %s: %s at 0x%08X, priority %d", about.name.c_str(), about.version.c_str(), about.dll.c_str(),
             static_cast<unsigned>(reinterpret_cast<uint32_t>(mod.dll)), about.priority);
}

int __stdcall win_main(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    state_probe::start();
    log_line("base %s, interface %u.%u, build %s", BASE_VERSION, USM_API_MAJOR, USM_API_MINOR, USM_BASE_ABI);
    find_mods();
    for (auto &mod : g_mods) {
        start_mod(mod);
    }
    if (set_text_to_writable()) {
        patch_order::run_all();
        restore_text_perms();
    }
    if (patch_registry::wanted()) {
        patch_registry::write_list();
    }

    using win_main_t = int(__stdcall *)(HINSTANCE, HINSTANCE, LPSTR, int);
    const int result = reinterpret_cast<win_main_t>(g_win_main)(instance, previous, command, show);
    for (auto mod = g_mods.rbegin(); mod != g_mods.rend(); ++mod) {
        if (mod->running && mod->dll != nullptr) {
            if (const auto stop = reinterpret_cast<usm_mod_shutdown_fn>(reinterpret_cast<void *>(GetProcAddress(mod->dll, "usm_mod_shutdown")))) {
                stop();
            }
        }
    }
    return result;
}

}  // namespace

namespace mod_loader {

void prepare()
{
    g_game = modern_ini::exe_dir();
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(WIN_MAIN_CALL + 1), sizeof(distance));
    if (*reinterpret_cast<const uint8_t *>(WIN_MAIN_CALL) != 0xE8) {
        log_line("unexpected code at the start of the game: only the original runs");
        return;
    }
    g_win_main = WIN_MAIN_CALL + 5 + static_cast<uint32_t>(distance);
    REDIRECT(WIN_MAIN_CALL, win_main);
}

std::string find_file(const std::string &name)
{
    if (const auto loose = g_game + "mods\\" + name; exists(loose)) {
        return loose;
    }
    for (const auto &mod : g_mods) {
        if (mod.running && exists(mod.folder + name)) {
            return mod.folder + name;
        }
    }
    return {};
}

std::vector<std::string> folders(const std::string &name)
{
    std::vector<std::string> result;
    if (const auto loose = g_game + "mods\\" + name; exists(loose)) {
        result.push_back(loose + "\\");
    }
    for (const auto &mod : g_mods) {
        if (mod.running && exists(mod.folder + name)) {
            result.push_back(mod.folder + name + "\\");
        }
    }
    return result;
}

bool is_running(const char *id)
{
    return std::any_of(g_mods.begin(), g_mods.end(), [&](const usm_mod &m) { return m.running && m.about.id == id; });
}

}  // namespace mod_loader
