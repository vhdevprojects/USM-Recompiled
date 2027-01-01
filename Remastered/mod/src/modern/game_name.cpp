#include "game_name.h"

#include "code_patch.h"
#include "controller_ini.h"

#include "crt_heap.h"
#include "variable.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

constexpr const char *NAME = "Ultimate Spider-Man Remastered";

bool g_enabled = false;

void log_line(const char *text, uint32_t address)
{
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "[Name] %s 0x%08X\n", text, static_cast<unsigned>(address));
        std::fclose(file);
    }
}

bool replace_all(std::string &text, const std::string &from, const std::string &to)
{
    bool found = false;
    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) {
        text.replace(at, from.size(), to);
        found = true;
    }
    return found;
}

// Stays forever, the game keeps pointers to single texts.
char *keep(const std::string &text)
{
    auto *copy = new char[text.size() + 1];
    std::memcpy(copy, text.c_str(), text.size() + 1);
    return copy;
}

// push offset text -> push offset NAME
void change_push(uint32_t address, uint32_t original)
{
    uint8_t expected[5]{0x68};
    std::memcpy(expected + 1, &original, sizeof(original));
    if (!modern_ini::bytes_match(address, expected, sizeof(expected)) || !code_patch::pointer(address + 1, NAME)) {
        log_line("unexpected bytes, the old name stays at", address);
    }
}

// Credits of the PC version. The game (0x00633E86) reads the file only if this pointer is still empty, so it gets the
// finished text: codes \f and \2 as single characters, zero at the end.
void prepare_credits()
{
    auto &credits = var<char *>(0x0096BA48);
    static constexpr uint8_t READS_POINTER[] = {0xA1, 0x48, 0xBA, 0x96, 0x00, 0x85, 0xC0, 0x0F, 0x85};
    if (!modern_ini::bytes_match(0x00633E86, READS_POINTER, sizeof(READS_POINTER)) || credits != nullptr) {
        log_line("credits stay as in the original,", 0x00633E86);
        return;
    }

    FILE *file = std::fopen((modern_ini::exe_dir() + "data\\packs\\bcfusm.dat").c_str(), "rb");
    if (file == nullptr) {
        return;
    }
    std::string text;
    char buffer[4096];
    for (size_t size; (size = std::fread(buffer, 1, sizeof(buffer), file)) != 0;) {
        text.append(buffer, size);
    }
    std::fclose(file);

    // The second line keeps the big letters inside of the picture. Only the title at the top, further down the comic is meant.
    static const std::string TITLE = "\\f[1]\\2[1.5]ULTIMATE SPIDER-MAN";
    if (text.compare(0, TITLE.size(), TITLE) != 0) {
        return;
    }
    const auto end = text.find('\n');
    if (end == std::string::npos) {
        return;
    }
    text.insert(end + 1, std::string{"\\f[1]\\2[1.5]REMASTERED"} + (text[end - 1] == '\r' ? "\r\n" : "\n"));

    // Any other code is left out, as the game does it.
    std::string result;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '\\') {
            result += text[i];
        } else if (++i < text.size()) {
            if (text[i] == 'f') {
                result += '\f';
            } else if (text[i] == '2') {
                result += '\2';
            }
        }
    }
    credits = keep(result);
}

}  // namespace

namespace game_name {

void add_to_file(const char **lines, int count)
{
    if (!g_enabled || lines == nullptr) {
        return;
    }

    // Copies, the buffer of the file has no room. 466 = no savegame found
    for (int i = 0; i < count; ++i) {
        const char *&line = lines[i];
        if (std::strncmp(line, "466=", 4) != 0 && std::strncmp(line, "MSGBOX_SPACE=", 13) != 0 &&
            std::strncmp(line, "MSGBOX_32BIT=", 13) != 0) {
            continue;
        }

        std::string text{line};
        if (text.find("Remastered") != std::string::npos || text.find("REMASTERED") != std::string::npos) {
            continue;
        }
        const bool changed = replace_all(text, "ULTIMATE SPIDER-MAN", "ULTIMATE SPIDER-MAN REMASTERED") ||
                             replace_all(text, "Ultimate Spider-Man", NAME) ||
                             replace_all(text, "Ultimate Spiderman", NAME) || replace_all(text, "USM.EXE", NAME);
        if (changed) {
            line = keep(text);
        }
    }
}

void add_to(const char **texts, int count)
{
    if (!g_enabled || texts == nullptr) {
        return;
    }

    // Only the title of the credits. The other texts mean the original: its team, its making of.
    static const std::string TITLE = "[1.1]ULTIMATE SPIDER-MAN";
    for (int i = 0; i < count; ++i) {
        const char *text = texts[i];
        const char *found = text != nullptr ? std::strstr(text, TITLE.c_str()) : nullptr;
        if (found == nullptr || found - text > 8) {
            continue;
        }

        std::string longer{text};
        const auto end = static_cast<size_t>(found - text) + TITLE.size();
        if (longer.compare(end, 11, " REMASTERED") != 0) {
            longer.insert(end, " REMASTERED");
            texts[i] = keep(longer);
        }
    }
}

}  // namespace game_name

void game_name_patch()
{
    g_enabled = modern_ini::get_int("Name", "Remastered", 1) != 0;
    if (!g_enabled) {
        return;
    }

    change_push(0x005AC49F, 0x0092290C);  // title of the window, in WinMain
    change_push(0x0076D877, 0x008B7C2C);  // title of the message about the 32 bit display mode, "USM.exe"
    prepare_credits();
}
