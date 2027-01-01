#include "ini_store.h"

#include "controller_ini.h"
#include "ini_text.h"
#include "log.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace {

SRWLOCK g_lock{};  // textures and sound read their settings in threads of their own
std::vector<ini_text::change> g_values;
std::vector<ini_text::change> g_waiting;
bool g_held = false;
bool g_failed = false;

struct guard {
    guard() { AcquireSRWLockExclusive(&g_lock); }
    ~guard() { ReleaseSRWLockExclusive(&g_lock); }
    guard(const guard &) = delete;
    guard &operator=(const guard &) = delete;
};

void put(std::vector<ini_text::change> &list, const ini_text::change &c)
{
    for (auto &entry : list) {
        if (ini_text::same(entry.section, c.section) && ini_text::same(entry.key, c.key)) {
            entry.value = c.value;
            return;
        }
    }
    list.push_back(c);
}

bool read_file(const std::string &path, std::string &text)
{
    const HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND;  // it is created then
    }
    const DWORD size = GetFileSize(file, nullptr);
    DWORD done = 0;
    bool ok = size < 4u * 1024 * 1024;
    if (ok) {
        text.resize(size);
        ok = ReadFile(file, text.data(), size, &done, nullptr) != 0 && done == size;
    }
    CloseHandle(file);
    return ok;
}

// The old file stays complete until the new one is on the disk.
bool write_file(const std::string &path, const std::string &text)
{
    const auto part = path + ".tmp";
    const HANDLE file = CreateFileA(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD done = 0;
    bool ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &done, nullptr) != 0 && done == text.size();
    ok = FlushFileBuffers(file) != 0 && ok;
    CloseHandle(file);
    if (ok) {
        ok = ReplaceFileA(path.c_str(), part.c_str(), nullptr, 0, nullptr, nullptr) != 0 ||
             MoveFileExA(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
    }
    if (!ok) {
        DeleteFileA(part.c_str());
    }
    return ok;
}

bool write_changes(const std::vector<ini_text::change> &changes)
{
    const auto path = modern_ini::ini_path();
    const DWORD attributes = GetFileAttributesA(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0) {
        return false;
    }

    std::string text;
    if (!read_file(path, text)) {
        return false;
    }
    const bool wide = text.size() >= 2 && ((static_cast<uint8_t>(text[0]) == 0xFF && static_cast<uint8_t>(text[1]) == 0xFE) ||
                                           (static_cast<uint8_t>(text[0]) == 0xFE && static_cast<uint8_t>(text[1]) == 0xFF));
    if (wide) {
        return std::all_of(changes.begin(), changes.end(), [&](const ini_text::change &c) {
            return WritePrivateProfileStringA(c.section.c_str(), c.key.c_str(), c.value.c_str(), path.c_str()) != 0;
        });
    }

    const auto before = text;
    ini_text::apply_changes(text, changes);
    if (text == before) {
        return true;
    }
    const bool ok = write_file(path, text);
    WritePrivateProfileStringA(nullptr, nullptr, nullptr, path.c_str());  // Windows forgets its copy of the file
    return ok;
}

void write_waiting()
{
    if (g_waiting.empty()) {
        return;
    }
    const bool ok = write_changes(g_waiting);
    if (ok) {
        g_waiting.clear();  // otherwise the next change tries again
    } else if (!g_failed) {
        sp_log("[Settings] usm_modern.ini cannot be written, changes only last for this session");
    }
    g_failed = !ok;
}

}  // namespace

namespace ini_store {

bool find(const char *section, const char *key, std::string &value)
{
    if (section == nullptr || key == nullptr) {
        return false;
    }
    guard lock;
    for (const auto &entry : g_values) {
        if (ini_text::same(entry.section, section) && ini_text::same(entry.key, key)) {
            value = entry.value;
            return true;
        }
    }
    return false;
}

void set(const char *section, const char *key, const std::string &value)
{
    guard lock;
    put(g_values, {section, key, value});
    put(g_waiting, {section, key, value});
    if (!g_held) {
        write_waiting();
    }
}

void hold(bool on)
{
    guard lock;
    g_held = on;
    if (!on) {
        write_waiting();
    }
}

void flush()
{
    guard lock;
    write_waiting();
}

bool write_failed()
{
    guard lock;
    return g_failed;
}

}  // namespace ini_store
