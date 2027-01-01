#include "platform.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <winioctl.h>

#include <cstring>
#include <functional>
#include <map>

namespace {

constexpr const wchar_t *ORIGINAL_KEY = L"Software\\Activision\\Ultimate Spider-Man";
constexpr const wchar_t *OWN_KEY = L"Software\\Activision\\Ultimate Spider-Man Remastered";  // as in own_folder.cpp of the base

std::wstring wide(const std::string &text)
{
    std::wstring out(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()));
    return out;
}

std::string narrow(const std::wstring &text)
{
    std::string out(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    return out;
}

std::wstring path_of(const std::string &path)
{
    auto w = wide(path);
    for (auto &c : w) {
        c = c == L'/' ? L'\\' : c;
    }
    while (w.size() > 3 && w.back() == L'\\') {
        w.pop_back();
    }
    return w;
}

std::string message(DWORD code)
{
    wchar_t text[300]{};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, text, 299, nullptr);
    std::wstring w = text;
    while (!w.empty() && (w.back() == L'\n' || w.back() == L'\r' || w.back() == L'.')) {
        w.pop_back();
    }
    return narrow(w);
}

std::string known_folder(REFKNOWNFOLDERID id)
{
    PWSTR path = nullptr;
    std::string out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path))) {
        out = narrow(path) + "/";
    }
    CoTaskMemFree(path);
    return out;
}

}  // namespace

namespace platform {

bool draw_glyph(bool condensed, int pixels, uint32_t letter, glyph &out)
{
    static const HDC dc = CreateCompatibleDC(nullptr);
    static std::map<int, HFONT> s_fonts;
    auto &font = s_fonts[pixels * 2 + (condensed ? 1 : 0)];
    if (font == nullptr) {
        font = CreateFontW(-pixels, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                           DEFAULT_PITCH, condensed ? L"Bahnschrift Condensed" : L"Bahnschrift");
    }
    SelectObject(dc, font);
    const MAT2 same{{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    GLYPHMETRICS m{};
    const DWORD size = GetGlyphOutlineW(dc, letter, GGO_GRAY8_BITMAP, &m, 0, nullptr, &same);
    if (size == GDI_ERROR) {
        return false;
    }
    std::vector<uint8_t> data(size);
    if (size > 0) {
        GetGlyphOutlineW(dc, letter, GGO_GRAY8_BITMAP, &m, size, data.data(), &same);
    }
    out.advance = static_cast<float>(m.gmCellIncX);
    out.left = m.gmptGlyphOrigin.x;
    out.top = m.gmptGlyphOrigin.y;
    out.width = size > 0 ? static_cast<int>(m.gmBlackBoxX) : 0;
    out.height = size > 0 ? static_cast<int>(m.gmBlackBoxY) : 0;
    out.alpha.resize(static_cast<size_t>(out.width) * static_cast<size_t>(out.height));
    const size_t line = (static_cast<size_t>(out.width) + 3) & ~size_t{3};
    for (int y = 0; y < out.height; ++y) {
        for (int x = 0; x < out.width; ++x) {
            out.alpha[static_cast<size_t>(y * out.width + x)] = static_cast<uint8_t>(data[static_cast<size_t>(y) * line + static_cast<size_t>(x)] * 255 / 64);
        }
    }
    return true;
}

bool is_from_before(const std::string &file, const std::string &other)
{
    WIN32_FILE_ATTRIBUTE_DATA a{};
    WIN32_FILE_ATTRIBUTE_DATA b{};
    return GetFileAttributesExW(path_of(file).c_str(), GetFileExInfoStandard, &a) != 0 && GetFileAttributesExW(path_of(other).c_str(), GetFileExInfoStandard, &b) != 0
           && CompareFileTime(&a.ftCreationTime, &b.ftLastWriteTime) < 0 && CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) < 0;
}

bool is_link(const std::string &folder)
{
    const DWORD a = GetFileAttributesW(path_of(folder).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

bool unlink_folder(const std::string &link, std::string &error)
{
    if (is_link(link) && RemoveDirectoryW(path_of(link).c_str()) == 0) {  // on a junction this takes away the junction itself
        error = message(GetLastError());
        return false;
    }
    return true;
}

// A junction: works without administrator rights, also for a target on another local drive
bool link_folder(const std::string &target, const std::string &link, std::string &error)
{
    const auto place = path_of(link);
    if (!unlink_folder(link, error)) {
        return false;
    }
    if (CreateDirectoryW(place.c_str(), nullptr) == 0) {
        error = message(GetLastError());
        return false;
    }
    wchar_t full[MAX_PATH]{};
    GetFullPathNameW(path_of(target).c_str(), MAX_PATH, full, nullptr);
    const std::wstring shown = full;
    const std::wstring inner = L"\\??\\" + shown;

    struct data_t {
        DWORD tag;
        WORD length, reserved;
        WORD inner_at, inner_length, shown_at, shown_length;
        wchar_t text[2 * MAX_PATH + 16];
    } data{};
    data.tag = IO_REPARSE_TAG_MOUNT_POINT;
    data.inner_length = static_cast<WORD>(inner.size() * 2);
    data.shown_at = static_cast<WORD>(data.inner_length + 2);
    data.shown_length = static_cast<WORD>(shown.size() * 2);
    std::memcpy(data.text, inner.c_str(), data.inner_length);
    std::memcpy(reinterpret_cast<char *>(data.text) + data.shown_at, shown.c_str(), data.shown_length);
    data.length = static_cast<WORD>(8 + data.inner_length + 2 + data.shown_length + 2);

    const HANDLE folder = CreateFileW(place.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    DWORD done = 0;
    const bool ok = folder != INVALID_HANDLE_VALUE && DeviceIoControl(folder, FSCTL_SET_REPARSE_POINT, &data, data.length + 8u, nullptr, 0, &done, nullptr) != 0;
    if (!ok) {
        error = message(GetLastError());
    }
    if (folder != INVALID_HANDLE_VALUE) {
        CloseHandle(folder);
    }
    if (!ok) {
        RemoveDirectoryW(place.c_str());  // still empty
    }
    return ok;
}

std::string original_saves()
{
    return known_folder(FOLDERID_Documents) + "Activision/Ultimate Spider-Man/Save/";
}

std::vector<std::string> usual_places()
{
    return {known_folder(FOLDERID_ProgramFilesX86) + "Activision/Ultimate Spider-Man/", known_folder(FOLDERID_ProgramFilesX86) + "Activision/",
            "C:/Games/", "D:/Games/", "C:/GOG Games/", "D:/Spiele/", "C:/Spiele/"};
}

std::string original_settings()
{
    std::string text;
    const std::function<void(HKEY, const std::string &, int)> read_key = [&](HKEY key, const std::string &name, int depth) {
        for (DWORD i = 0;; ++i) {
            wchar_t value[256];
            BYTE data[1900];
            DWORD length = 256;
            DWORD size = sizeof(data);
            DWORD kind = 0;
            const auto result = RegEnumValueW(key, i, value, &length, nullptr, &kind, data, &size);
            if (result == ERROR_MORE_DATA) {
                continue;
            }
            if (result != ERROR_SUCCESS) {
                break;
            }
            if (kind == REG_SZ || kind == REG_EXPAND_SZ) {  // the game reads texts of one byte per letter
                const auto letters = narrow({reinterpret_cast<const wchar_t *>(data), size / 2});
                size = static_cast<DWORD>(std::min(letters.size(), sizeof(data)));
                std::memcpy(data, letters.data(), size);
            }
            text += "HKCU\\" + name + "|" + narrow(value) + "|" + std::to_string(kind) + "|";
            for (DWORD b = 0; b < size; ++b) {
                constexpr const char *HEX = "0123456789abcdef";
                text += HEX[data[b] >> 4];
                text += HEX[data[b] & 15];
            }
            text += "\n";
        }
        wchar_t child[256];
        for (DWORD i = 0; depth < 4 && RegEnumKeyW(key, i, child, 256) == ERROR_SUCCESS; ++i) {
            HKEY next = nullptr;
            if (RegOpenKeyExW(key, child, 0, KEY_READ, &next) == ERROR_SUCCESS) {
                read_key(next, name + "\\" + narrow(child), depth + 1);
                RegCloseKey(next);
            }
        }
    };
    for (const auto *place : {OWN_KEY, ORIGINAL_KEY}) {  // those of an earlier Remastered version first
        HKEY key = nullptr;
        if (text.empty() && RegOpenKeyExW(HKEY_CURRENT_USER, place, 0, KEY_READ, &key) == ERROR_SUCCESS) {
            read_key(key, narrow(ORIGINAL_KEY), 0);
            RegCloseKey(key);
        }
    }
    return text.empty() ? text : "# settings the game would keep in the Windows registry: key|name|type|bytes\n" + text;
}

bool game_can_read(const std::string &folder)
{
    const auto text = wide(folder);
    BOOL lost = FALSE;
    char bytes[2000];
    return WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, text.c_str(), -1, bytes, sizeof(bytes), nullptr, &lost) != 0 && lost == FALSE && text.size() < 200;
}

int game_language()
{
    for (const auto *key : {OWN_KEY, ORIGINAL_KEY}) {
        DWORD value = 0;
        DWORD size = sizeof(value);
        if (RegGetValueW(HKEY_CURRENT_USER, (std::wstring{key} + L"\\Settings").c_str(), L"Language", RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS && value < 5) {
            return static_cast<int>(value);
        }
    }
    return -1;
}

void make_starters(const std::string &, const std::string &) {}

bool game_is_running()
{
    const HANDLE lock = OpenMutexA(SYNCHRONIZE, FALSE, "USM");  // the game makes it at its start
    if (lock != nullptr) {
        CloseHandle(lock);
    }
    return lock != nullptr;
}

namespace {

// As CommandLineToArgvW reads it
std::wstring line_of(const std::vector<std::string> &words)
{
    std::wstring line;
    for (const auto &word : words) {
        const auto w = wide(word);
        line += line.empty() ? L"" : L" ";
        if (!w.empty() && w.find_first_of(L" \t\"") == std::wstring::npos) {
            line += w;
            continue;
        }
        line += L'"';
        size_t slashes = 0;
        for (const wchar_t c : w) {
            slashes = c == L'\\' ? slashes + 1 : 0;
            if (c == L'"') {
                line += L'\\';
            }
            line += c;
        }
        line.append(slashes, L'\\');
        line += L'"';
    }
    return line;
}

}  // namespace

bool start_game(const std::string &program, const std::vector<std::string> &arguments, const std::string &wish, std::string &error)
{
    SetEnvironmentVariableA("USM_START", wish.empty() ? nullptr : wish.c_str());
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    PROCESS_INFORMATION process{};
    const auto exe = path_of(program);
    auto words = arguments;
    words.insert(words.begin(), narrow(exe));
    auto line = line_of(words);
    if (CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, exe.substr(0, exe.rfind(L'\\')).c_str(), &start, &process) == 0) {
        error = message(GetLastError());
        return false;
    }
    AllowSetForegroundWindow(process.dwProcessId);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

struct process::inner {
    HANDLE handle = nullptr;
    HANDLE group = nullptr;  // closing it ends everything in it
    ~inner()
    {
        if (this->group != nullptr) {
            CloseHandle(this->group);
        }
        if (this->handle != nullptr) {
            WaitForSingleObject(this->handle, 5000);
            CloseHandle(this->handle);
        }
    }
};

process::process() = default;
process::~process() = default;

bool process::start(const std::vector<std::string> &words, const std::string &folder, const std::map<std::string, std::string> &variables, const std::string &output, std::string &error)
{
    this->m_inner = std::make_unique<inner>();
    auto &in = *this->m_inner;
    in.group = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
    limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(in.group, JobObjectExtendedLimitInformation, &limit, sizeof(limit));

    // Our variables plus those of the launcher
    std::map<std::wstring, std::wstring> all;
    if (wchar_t *block = GetEnvironmentStringsW(); block != nullptr) {
        for (const wchar_t *p = block; *p != 0; p += std::wcslen(p) + 1) {
            const std::wstring one = p;
            if (const auto equal = one.find(L'=', 1); equal != std::wstring::npos) {
                all[one.substr(0, equal)] = one.substr(equal + 1);
            }
        }
        FreeEnvironmentStringsW(block);
    }
    for (const auto &[name, value] : variables) {
        all[wide(name)] = wide(value);
    }
    std::wstring block;
    for (const auto &[name, value] : all) {
        block += name + L"=" + value + L'\0';
    }
    block += L'\0';

    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    HANDLE file = CreateFileW(path_of(output).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = message(GetLastError());
        return false;
    }
    // Only this one handle is passed on, otherwise a program started at the same time would hold the files of the others
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<uint8_t> space(size);
    STARTUPINFOEXW start{};
    start.StartupInfo.cb = sizeof(start);
    start.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    start.StartupInfo.hStdOutput = start.StartupInfo.hStdError = file;
    start.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(space.data());
    InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &size);
    UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &file, sizeof(file), nullptr, nullptr);

    auto list = words;
    const auto exe = path_of(words.front());
    list.front() = narrow(exe);
    auto line = line_of(list);
    PROCESS_INFORMATION made{};
    const bool ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, TRUE,
                                   CREATE_SUSPENDED | CREATE_NO_WINDOW | IDLE_PRIORITY_CLASS | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, block.data(), path_of(folder).c_str(),
                                   &start.StartupInfo, &made) != 0;
    if (!ok) {
        error = message(GetLastError());
    } else {
        AssignProcessToJobObject(in.group, made.hProcess);
        ResumeThread(made.hThread);
        CloseHandle(made.hThread);
        in.handle = made.hProcess;
    }
    DeleteProcThreadAttributeList(start.lpAttributeList);
    CloseHandle(file);
    return ok;
}

bool process::finished(int &code)
{
    DWORD value = 0;
    if (WaitForSingleObject(this->m_inner->handle, 0) != WAIT_OBJECT_0) {
        return false;
    }
    GetExitCodeProcess(this->m_inner->handle, &value);
    code = static_cast<int>(value);
    return true;
}

double free_memory_mb()
{
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof(m);
    GlobalMemoryStatusEx(&m);
    return static_cast<double>(m.ullAvailPhys) / 1e6;
}

void keep_awake(bool on) { SetThreadExecutionState(ES_CONTINUOUS | (on ? ES_SYSTEM_REQUIRED : 0u)); }

}  // namespace platform
