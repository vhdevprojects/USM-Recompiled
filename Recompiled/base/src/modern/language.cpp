#include "language.h"

#include "controller_ini.h"
#include "modapi/mod_events.h"
#include "language_texts.h"

#include "crt_heap.h"
#include "fileusm.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// The game has a text pack per language, GLOBALTEXT_*.PCPACK, and a small file usm_lt?.usm with the texts of the PC
// version. Only the English one of the small files exists here; the others come from language_texts.h.
//
// To change the language while the game runs, both are read again into memory of our own and the pointers of the game
// are moved to them. The old ones are never released: the game keeps pointers to single texts. Menus that already
// exist have copies of their texts; renew() finds those and gives them back in the new language.

namespace {

using namespace language;

constexpr auto *SECTION = "Language";
constexpr const char *CODES[COUNT] = {"en", "fr", "de", "es", "it"};
constexpr const char *PACKS[COUNT] = {"ENGLISH", "FRENCH", "GERMAN", "SPANISH", "ITALIAN"};
constexpr char LETTERS[COUNT] = {'e', 'f', 'g', 's', 'i'};
constexpr int AUTOMATIC = -1;

constexpr int GLOBAL_TEXTS = 478;

// localized_string_table in the pack: the first three are offsets there
struct text_table {
    const char **texts;
    int count;
    char *characters;
    int script_texts;
};
static_assert(sizeof(text_table) == 0x10);

int g_choice = AUTOMATIC;  // of the ini
uint32_t g_setting = 0;    // of the game

FileUSM *g_files[COUNT]{};
text_table *g_tables[COUNT]{};
std::unordered_map<std::string, const char *> g_renewed;
bool g_seen[COUNT]{};  // languages that texts of the menus can still have
bool g_log = false;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fputs("[language] ", file);
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

int parse(const std::string &text)
{
    for (uint32_t i = 0; i < COUNT; ++i) {
        if (_stricmp(text.c_str(), CODES[i]) == 0) {
            return static_cast<int>(i);
        }
    }
    return AUTOMATIC;
}

//----------------------------------------------------------------------------------- usm_lt?.usm

// Lines "key=text" one after the other, the first one of a key counts. Allocated like the game does it.
FileUSM *make_file(const std::vector<std::string> &lines)
{
    size_t size = 0;
    for (const auto &line : lines) {
        size += line.size() + 1;
    }

    auto *file = static_cast<FileUSM *>(crt_heap::malloc(sizeof(FileUSM)));
    auto *buffer = static_cast<char *>(crt_heap::malloc(size + 1));
    auto **list = static_cast<char **>(crt_heap::malloc(lines.size() * sizeof(char *)));
    if (file == nullptr || buffer == nullptr || list == nullptr) {
        return nullptr;
    }

    file->field_0 = buffer;
    file->field_4 = list;
    file->field_8 = static_cast<int>(size);
    file->field_C = static_cast<int>(lines.size());
    for (size_t i = 0; i < lines.size(); ++i) {
        list[i] = buffer;
        std::memcpy(buffer, lines[i].c_str(), lines[i].size() + 1);
        buffer += lines[i].size() + 1;
    }
    *buffer = '\0';
    return file;
}

std::string line_of(const char *key, const char *text)
{
    std::string line = std::string{key} + "=";
    for (; *text != '\0'; ++text) {
        if (*text == '\n') {
            line += '\r';
        }
        line += *text;
    }
    return line;
}

void texts_were_read(FileUSM *file)
{
    if (file != nullptr) {
        mod_events::texts(USM_TEXTS_FILE, const_cast<const char **>(file->field_4), file->field_C);
    }
}

// original: may be nullptr. Its texts come first, so a real file of another edition of the game wins.
FileUSM *complete(FileUSM *original, uint32_t language)
{
    if (language == english) {
        texts_were_read(original);
        return original;
    }

    std::vector<std::string> lines;
    for (int i = 0; original != nullptr && i < original->field_C; ++i) {
        lines.emplace_back(original->field_4[i]);
    }

    for (const auto &entry : language_texts::ENTRIES) {
        lines.push_back(line_of(entry.key, entry.text.text[language]));
    }
    for (const char *key : language_texts::EMPTY_KEYS) {
        lines.push_back(line_of(key, ""));
    }
    for (const auto &entry : language_texts::CORRECTIONS) {
        if (entry.language == language) {
            lines.push_back(line_of(entry.key, entry.text.text[language]));
        }
    }

    auto *file = make_file(lines);
    file = file != nullptr ? file : original;
    texts_were_read(file);
    return file;
}

FileUSM *file_of(uint32_t language)
{
    if (g_files[language] == nullptr) {
        char path[] = "data\\usm_lt?.usm";
        *std::strchr(path, '?') = LETTERS[language];
        g_files[language] = complete(create_usm_file(path, nullptr), language);
    }
    return g_files[language];
}

//---------------------------------------------------------------------------------- GLOBALTEXT_*

// Resource pack: the table lies on a multiple of 4 bytes, its header is known.
text_table *read_table(uint32_t language)
{
    const std::string path = modern_ini::exe_dir() + "data\\packs\\pc\\GLOBALTEXT_" + PACKS[language] + ".PCPACK";
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        log_line("%s does not exist", path.c_str());
        return nullptr;
    }

    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    auto *data = size > 0x100 ? static_cast<uint8_t *>(crt_heap::malloc(static_cast<size_t>(size) + 1)) : nullptr;
    const bool ok = data != nullptr && std::fread(data, 1, static_cast<size_t>(size), file) == static_cast<size_t>(size);
    std::fclose(file);

    for (long at = 0; ok && at + 0x10 < size; at += 4) {
        uint32_t header[4];
        std::memcpy(header, data + at, sizeof(header));
        const auto count = header[1];
        if (header[0] != 0x10 || count != header[3] + GLOBAL_TEXTS || count > 0x4000 || header[2] != 0x10 + 4 * count) {
            continue;
        }

        const auto left = static_cast<uint32_t>(size - at);
        if (header[2] >= left) {
            continue;
        }

        data[size] = 0;
        auto *table = reinterpret_cast<text_table *>(data + at);
        auto *offsets = reinterpret_cast<uint32_t *>(data + at + 0x10);
        bool valid = true;
        for (uint32_t i = 0; i < count && valid; ++i) {
            valid = offsets[i] < left - header[2];
        }
        if (!valid) {
            continue;
        }

        table->texts = reinterpret_cast<const char **>(offsets);
        table->characters = reinterpret_cast<char *>(data + at + header[2]);
        for (uint32_t i = 0; i < count; ++i) {
            char key[16];
            std::snprintf(key, sizeof(key), "%u", static_cast<unsigned>(i));
            char *text = get_msg(file_of(language), key);  // like 0x0060BD30
            text = text != nullptr ? text : table->characters + offsets[i];
            table->texts[i] = text;
            for (; *text != '\0'; ++text) {
                if (static_cast<uint8_t>(*text) == 0xA0) {
                    *text = ' ';
                }
            }
        }
        mod_events::texts(USM_TEXTS_PACK, table->texts, table->count);
        return table;
    }

    log_line("%s was not understood", path.c_str());
    crt_heap::free(data);
    return nullptr;
}

text_table *&table_of_game()
{
    return *reinterpret_cast<text_table **>(var<uint8_t *>(0x009682E0) + 0x7C);
}

text_table *table_of(uint32_t language)
{
    if (g_tables[language] == nullptr) {
        g_tables[language] = read_table(language);
    }
    return g_tables[language];
}

//------------------------------------------------------------------------------------ change it now

constexpr auto OPTION_LABEL = words<"Language", "Langue", "Sprache", "Idioma", "Lingua">;
constexpr auto OPTION_LABEL_LATER =
    words<"Language (partly after a restart)", "Langue (en partie au redémarrage)", "Sprache (teils nach Neustart)",
          "Idioma (en parte al reiniciar)", "Lingua (in parte al riavvio)">;
constexpr auto OPTION_AUTOMATIC = words<"Automatic", "Automatique", "Automatisch", "Automático", "Automatico">;

// Texts of rows that look_menu.cpp and difficulty.cpp give to the game, for renew()
constexpr phrase OTHER_ROWS[] = {words<"Graphics Style", "Style graphique", "Grafikstil", "Estilo gráfico", "Stile grafico">,
                                 words<"Difficulty", "Difficulté", "Schwierigkeit", "Dificultad", "Difficoltà">};

void add_renewed(uint32_t from, uint32_t to, const std::unordered_set<std::string> &known)
{
    const auto add = [&known](const char *old_text, const char *new_text) {
        if (old_text != nullptr && new_text != nullptr && *old_text != '\0' && *new_text != '\0' &&
            !known.contains(old_text)) {
            g_renewed.try_emplace(old_text, new_text);
        }
    };

    for (const auto &entry : language_texts::ENTRIES) {
        add(get_msg(file_of(from), entry.key), get_msg(file_of(to), entry.key));
    }

    const auto *a = table_of(from);
    const auto *b = table_of(to);
    for (int i = 0; a != nullptr && b != nullptr && i < a->count && i < b->count; ++i) {
        add(a->texts[i], b->texts[i]);
    }
    add(OPTION_AUTOMATIC.text[from], OPTION_AUTOMATIC.text[to]);
    for (const auto &row : OTHER_ROWS) {
        add(row.text[from], row.text[to]);
    }
}

void collect_renewed(uint32_t now)
{
    // A text that the new language has as well stays: "MISSION" is right in English and German.
    std::unordered_set<std::string> known;
    for (const auto &entry : language_texts::ENTRIES) {
        if (const char *text = get_msg(file_of(now), entry.key); text != nullptr) {
            known.emplace(text);
        }
    }
    if (const auto *table = table_of(now); table != nullptr) {
        for (int i = 0; i < table->count; ++i) {
            known.emplace(table->texts[i]);
        }
    }

    g_renewed.clear();
    for (uint32_t i = 0; i < COUNT; ++i) {
        if (g_seen[i] && i != now) {
            add_renewed(i, now, known);
        }
    }
}

// Names of the keys, one per 256 bytes, copied from the file at the start (0x00820760)
void renew_key_names()
{
    auto *names = var<char *>(0x00987948);
    for (size_t i = 0; names != nullptr && i < 256; ++i) {
        char *name = names + 0x28A4 + i * 0x100;
        if (std::memchr(name, '\0', 0x100) == nullptr) {
            continue;
        }
        if (const char *text = renew(name); text != name && std::strlen(text) < 0x100) {
            std::strcpy(name, text);
        }
    }
}

bool change_to(uint32_t language)
{
    const auto old = current();
    if (language == old) {
        return true;
    }

    auto *file = file_of(language);
    auto *table = var<uint8_t *>(0x009682E0) != nullptr ? table_of(language) : nullptr;
    if (file == nullptr || table == nullptr || table_of_game() == nullptr ||
        table->count != table_of_game()->count) {
        log_line("%s to %s is only possible after a restart", CODES[old], CODES[language]);
        return false;
    }

    // What the game uses now can have texts of a real usm_lt?.usm, which read_table() has seen too.
    g_seen[old] = true;
    g_fileUSM = file;
    table_of_game() = table;
    var<uint32_t>(0x0096B430) = language;
    collect_renewed(language);
    renew_key_names();
    log_line("%s to %s, %u old texts known", CODES[old], CODES[language], static_cast<unsigned>(g_renewed.size()));
    return true;
}

//------------------------------------------------------------------------------ row in the options

// See look_menu.cpp, the row works the same way. Whoever changed these calls before gets everything that does not
// belong to this row.
struct item_list {
    int allocator;
    void **begin;
    void **end;
    void **capacity;
};
static_assert(sizeof(item_list) == 0x10);

using callback_t = void(__cdecl *)(void *item, int message, void *user);
using add_t = void(__fastcall *)(item_list *list, void *, void **item);
using sound_t = void *(__cdecl *)(void *result, uint32_t name, uint32_t volume, uint32_t pitch);

constexpr int MESSAGE_CLICK = 2;
constexpr int UNUSED_SELECTOR_ID = 0x18;
constexpr size_t ITEM_SIZE = 0xB0;
constexpr int VALUE_COUNT = static_cast<int>(COUNT) + 1;

item_list &video_items = var<item_list>(0x00967680);
item_list &video_selectable = var<item_list>(0x00966D00);

add_t g_next_add = nullptr;
callback_t g_next_confirm = nullptr;
sound_t g_next_left = nullptr;
sound_t g_next_right = nullptr;

void *g_item = nullptr;
uint32_t g_start_language = COUNT;

template <typename T>
T &part(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

template <typename... Args>
void call_virtual(void *item, size_t offset, Args... args)
{
    using function_t = void(__fastcall *)(void *, void *, Args...);
    reinterpret_cast<function_t>(part<void **>(item, 0)[offset / 4])(item, nullptr, args...);
}

void show_value(void *item, int value)
{
    using function_t = void(__fastcall *)(void *, void *, int);
    reinterpret_cast<function_t>(0x0059E4C0)(item, nullptr, value);
}

const char *label()
{
    return (current() == g_start_language ? OPTION_LABEL : OPTION_LABEL_LATER).get();
}

bool choose(void *item, int value)
{
    g_choice = value - 1;
    const char *code = g_choice == AUTOMATIC ? "auto" : CODES[g_choice];
    ini_store::set(SECTION, "Language", code);

    const auto language = g_choice == AUTOMATIC ? g_setting : static_cast<uint32_t>(g_choice);
    if (g_start_language >= COUNT) {
        g_start_language = current();
    }

    const bool changed = change_to(language);
    if (item == nullptr) {
        return changed;
    }
    call_virtual(item, 0x2C, changed ? label() : OPTION_LABEL_LATER.get());
    return changed;
}

void __cdecl game_callback(void *item, int message, void *user)
{
    reinterpret_cast<callback_t>(0x005A4080)(item, message, user);
}

// Click with the mouse; the game itself goes to the next value.
void __cdecl on_item_event(void *item, int message, void *user)
{
    game_callback(item, message, user);
    if (item != nullptr && item == g_item && message == MESSAGE_CLICK && part<bool>(item, 0x51)) {
        choose(item, part<int>(item, 0xAC));
    }
}

// Enter and the pad call the function of the game directly.
void __cdecl on_confirm(void *item, int message, void *user)
{
    (item != nullptr && item == g_item ? on_item_event : g_next_confirm)(item, message, user);
}

void step_current(int direction)
{
    if (g_item == nullptr || var<void *>(0x0096192C) != g_item || !part<bool>(g_item, 0x51) ||
        var<item_list *>(0x00961928) != &video_selectable) {
        return;
    }

    const int value = (g_choice + 1 + direction + VALUE_COUNT) % VALUE_COUNT;
    show_value(g_item, value);
    choose(g_item, value);
}

void *__cdecl on_left(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(-1);
    return g_next_left(result, name, volume, pitch);
}

void *__cdecl on_right(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(1);
    return g_next_right(result, name, volume, pitch);
}

void *create_item(void *dialog)
{
    const char *values[VALUE_COUNT] = {OPTION_AUTOMATIC.get(),
                                       same_words<"English">.get(),
                                       same_words<"Français">.get(),
                                       same_words<"Deutsch">.get(),
                                       same_words<"Español">.get(),
                                       same_words<"Italiano">.get()};

    const auto allocate = reinterpret_cast<void *(__cdecl *)(size_t)>(0x00822046);

    // Passed by value; the constructor releases the memory.
    item_list list{};
    list.begin = static_cast<void **>(allocate(sizeof(values)));
    void *memory = allocate(ITEM_SIZE);
    if (list.begin == nullptr || memory == nullptr) {
        return nullptr;
    }

    std::memcpy(list.begin, values, sizeof(values));
    list.end = list.begin + VALUE_COUNT;
    list.capacity = list.end;

    using constructor_t = void *(__fastcall *)(void *, void *, void *, int, const char *, item_list, int, int);
    void *item = reinterpret_cast<constructor_t>(0x005A3260)(memory, nullptr, dialog, UNUSED_SELECTOR_ID,
                                                             "data\\packs\\select_btn.dat", list, g_choice + 1, 0x32);

    if (g_start_language >= COUNT) {
        g_start_language = current();
    }

    call_virtual(item, 0x2C, label());
    call_virtual(item, 0x24, 0x13, 0x19A, 0x259, 0x1D);  // Original menus: below "revert to default" at 0x17C
    part<callback_t>(item, 0x48) = on_item_event;
    part<void *>(item, 0x4C) = nullptr;
    call_virtual(item, 0x18, 0);
    call_virtual(item, 0x4C, 0);
    call_virtual(item, 0x34, 0xFFE6823Fu);
    call_virtual(item, 0x38, 0xFFE6D03Fu);
    call_virtual(item, 0x44, 1.25f, 1.25f);
    return item;
}

void push_back(item_list &list, void *item)
{
    reinterpret_cast<add_t>(0x005B6330)(&list, nullptr, &item);
}

// The call that adds "revert to default" as the last row
void __fastcall add_default_row(item_list *list, void *, void **default_row)
{
    g_next_add(list, nullptr, default_row);

    g_item = nullptr;
    if (void *shadow_row = var<void *>(0x00965BE4); shadow_row != nullptr) {
        g_item = create_item(part<void *>(shadow_row, 0x1C));
    }
    if (g_item == nullptr) {
        return;
    }

    push_back(video_items, g_item);
    push_back(*list, g_item);
    if (list->end - list->begin >= 2) {
        std::swap(list->end[-1], list->end[-2]);  // before "revert to default"
    }
}

template <typename Function>
bool chain(uint32_t address, Function hook, Function &next)
{
    if (*reinterpret_cast<const uint8_t *>(address) != 0xE8) {
        return false;
    }
    int32_t distance;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), sizeof(distance));
    next = reinterpret_cast<Function>(address + 5 + static_cast<uint32_t>(distance));
    REDIRECT(static_cast<std::ptrdiff_t>(address), hook);
    return true;
}

bool install_option()
{
    // Around the calls, which other modules may have changed already: the bytes before or after them
    static constexpr uint8_t BEFORE_ADD[] = {0xB9, 0x00, 0x6D, 0x96, 0x00};  // mov ecx, the list
    if (!modern_ini::bytes_match(0x005A94B1, BEFORE_ADD, sizeof(BEFORE_ADD))) {
        log_line("unexpected bytes at 0x005A94B1, no row in the options");
        return false;
    }

    for (const uint32_t address : {0x005A94B6u, 0x005B7225u, 0x005B73AAu, 0x005B74A3u}) {
        if (*reinterpret_cast<const uint8_t *>(address) != 0xE8) {
            log_line("no call at 0x%08X, no row in the options", static_cast<unsigned>(address));
            return false;
        }
    }

    return chain(0x005A94B6, &add_default_row, g_next_add) && chain(0x005B7225, &on_confirm, g_next_confirm) &&
           chain(0x005B73AA, &on_left, g_next_left) && chain(0x005B74A3, &on_right, g_next_right);
}

//------------------------------------------------------------------------------------------- start

// The code of the game that reads its language: WinMain for usm_lt?.usm, 0x0062EF10 for the text pack.
using read_setting_t = uint32_t(__fastcall *)(void *settings, void *, const char *name, uint32_t fallback);
using read_file_t = FileUSM *(__cdecl *)(const char *path, const char *code);
using prepare_table_t = void(__fastcall *)(text_table *table);

constexpr uint32_t FILE_SETTING_CALL = 0x005AC23F;
constexpr uint32_t FILE_READ_CALL = 0x005AC286;
constexpr uint32_t PACK_SETTING_CALL = 0x0062EF5E;
constexpr uint32_t PACK_PREPARE_CALL = 0x0062F02B;

constexpr uint32_t READ_SETTING = 0x0081D010;
constexpr uint32_t READ_FILE = 0x0081C7C0;
constexpr uint32_t PREPARE_TABLE = 0x0060BD30;

uint32_t __fastcall on_read_setting(void *settings, void *, const char *name, uint32_t fallback)
{
    const auto setting = reinterpret_cast<read_setting_t>(READ_SETTING)(settings, nullptr, name, fallback);
    g_setting = setting < COUNT ? setting : english;
    return g_choice != AUTOMATIC ? static_cast<uint32_t>(g_choice) : g_setting;
}

// Follows the first on_read_setting()
FileUSM *__cdecl on_read_file(const char *path, const char *code)
{
    auto *original = reinterpret_cast<read_file_t>(READ_FILE)(path, code);
    const auto language = g_choice != AUTOMATIC ? static_cast<uint32_t>(g_choice) : g_setting;
    auto *file = complete(original, language);
    g_files[language] = file;
    log_line("start: %s, %s %s, %d texts", CODES[language], path, original != nullptr ? "exists" : "is missing",
             file != nullptr ? file->field_C : 0);
    return file;
}

void __fastcall on_prepare_table(text_table *table)
{
    reinterpret_cast<prepare_table_t>(PREPARE_TABLE)(table);
    mod_events::texts(USM_TEXTS_PACK, table->texts, table->count);
    log_line("text pack: %s, %d texts, for example \"%s\"", CODES[current()], table->count,
             table->count > 8 ? table->texts[8] : "");
}

bool leads_to(uint32_t address, uint32_t target)
{
    int32_t distance;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), sizeof(distance));
    return *reinterpret_cast<const uint8_t *>(address) == 0xE8 && address + 5 + static_cast<uint32_t>(distance) == target;
}

bool install_start()
{
    static constexpr struct {
        uint32_t address;
        uint32_t target;
    } CALLS[] = {{FILE_SETTING_CALL, READ_SETTING},
                 {FILE_READ_CALL, READ_FILE},
                 {PACK_SETTING_CALL, READ_SETTING},
                 {PACK_PREPARE_CALL, PREPARE_TABLE}};
    for (const auto &call : CALLS) {
        if (!leads_to(call.address, call.target)) {
            log_line("unexpected bytes at 0x%08X, everything stays as in the original", static_cast<unsigned>(call.address));
            return false;
        }
    }

    REDIRECT(FILE_SETTING_CALL, &on_read_setting);
    REDIRECT(FILE_READ_CALL, &on_read_file);
    REDIRECT(PACK_SETTING_CALL, &on_read_setting);
    REDIRECT(PACK_PREPARE_CALL, &on_prepare_table);
    return true;
}

//------------------------------------------------------------------------------------ fixed buffers

// 0x00633E30 reads two text files of the game, the one below the main menu per language (blfusm?.dat), into memory of
// exactly their size and writes a zero behind it. The French one has 432 bytes, a multiple of 8: the zero hits the
// heap itself and the game crashes a moment later. The others are only lucky.
void *__cdecl allocate_with_zero(size_t size)
{
    using malloc_t = void *(__cdecl *)(size_t);
    return var<malloc_t>(0x0086F358)(size + 1);
}

void repair_text_files()
{
    static constexpr uint8_t CALL_MALLOC[] = {0xFF, 0x15, 0x58, 0xF3, 0x86, 0x00};
    for (const uint32_t address : {0x00633EC7u, 0x00633FE5u}) {
        if (!modern_ini::bytes_match(address, CALL_MALLOC, sizeof(CALL_MALLOC))) {
            log_line("unexpected bytes at 0x%08X, French can crash", static_cast<unsigned>(address));
            continue;
        }
        REDIRECT(static_cast<std::ptrdiff_t>(address), &allocate_with_zero);
        *reinterpret_cast<uint8_t *>(address + 5) = 0x90;
    }
}

// Places where the game copies a text of usm_lt?.usm into a buffer without looking at its length
consteval bool texts_fit()
{
    constexpr struct {
        const char *start_of_key;
        size_t size;
    } LIMITS[] = {{"Mouse", 30},         // 0x00820790
                  {"Gamepad", 30},       // 0x00820840
                  {"OPT_DISPLAY", 20}};  // 0x005A80C6: 50 with " (3440 x 1440 x 32)"
    for (const auto &entry : language_texts::ENTRIES) {
        for (const auto &limit : LIMITS) {
            size_t same = 0;
            while (limit.start_of_key[same] != '\0' && entry.key[same] == limit.start_of_key[same]) {
                ++same;
            }
            if (limit.start_of_key[same] != '\0') {
                continue;
            }
            for (const char *text : entry.text.text) {
                size_t length = 0;
                while (text[length] != '\0') {
                    ++length;
                }
                if (length >= limit.size) {
                    return false;
                }
            }
        }
    }
    return true;
}
static_assert(texts_fit());

//------------------------------------------------------------------------------------------ voices

// The sound banks with speech have the language in their name: *_EN.WBK. Only the English ones exist here, another
// language would be without any voice.
bool keep_voices()
{
    for (const char *suffix : {"FR", "GR", "SP", "IT"}) {
        const std::string path = modern_ini::exe_dir() + "data\\Sound\\pc\\CITY_ARENA\\*_" + suffix + ".WBK";
        WIN32_FIND_DATAA found;
        if (const HANDLE search = FindFirstFileA(path.c_str(), &found); search != INVALID_HANDLE_VALUE) {
            FindClose(search);
            return false;
        }
    }

    struct place {
        uint32_t address;
        uint8_t original[6];
        uint8_t changed[6];
        size_t size;
    };
    static constexpr place PLACES[] = {
        {0x0054CD7D, {0xA1, 0x30, 0xB4, 0x96, 0x00}, {0x31, 0xC0, 0x90, 0x90, 0x90}, 5},              // xor eax, eax
        {0x0054CF17, {0xA1, 0x30, 0xB4, 0x96, 0x00}, {0x31, 0xC0, 0x90, 0x90, 0x90}, 5},
        {0x0054D006, {0x8B, 0x15, 0x30, 0xB4, 0x96, 0x00}, {0x31, 0xD2, 0x90, 0x90, 0x90, 0x90}, 6},  // xor edx, edx
        {0x0054D32D, {0x8B, 0x15, 0x30, 0xB4, 0x96, 0x00}, {0x31, 0xD2, 0x90, 0x90, 0x90, 0x90}, 6},
    };
    for (const auto &p : PLACES) {
        if (!modern_ini::bytes_match(p.address, p.original, p.size)) {
            log_line("unexpected bytes at 0x%08X, voices as in the original", static_cast<unsigned>(p.address));
            return false;
        }
    }
    for (const auto &p : PLACES) {
        std::memcpy(reinterpret_cast<void *>(p.address), p.changed, p.size);
    }
    return true;
}

}  // namespace

namespace language {

const char *renew(const char *text)
{
    if (g_renewed.empty() || text == nullptr || *text == '\0') {
        return text;
    }
    const auto found = g_renewed.find(text);
    return found != g_renewed.end() ? found->second : text;
}

}  // namespace language

void language_patch()
{
    g_log = modern_ini::get_int(SECTION, "Log", 0) != 0;
    repair_text_files();  // always, the game can be set to French without us
    if (modern_ini::get_int(SECTION, "Enabled", 1) == 0) {
        log_line("ready: language as in the original, from Enabled=0");
        return;
    }

    g_choice = parse(modern_ini::get_string(SECTION, "Language", "auto"));
    if (!install_start()) {
        log_line("ready: language as in the original, from the setting of the game");
        return;
    }

    const bool voices = keep_voices();
    const bool option = modern_ini::get_int(SECTION, "MenuEntry", 1) != 0 && install_option();
    log_line("ready: language %s, from %s; english voices %s, row in the options %s",
             g_choice != AUTOMATIC ? CODES[g_choice] : "auto", g_choice != AUTOMATIC ? "usm_modern.ini" : "the setting of the game",
             voices ? "kept" : "not forced", option ? "on" : "off");
}

bool language::choose_setting(const char *code)
{
    return choose(nullptr, parse(code) + 1);
}
