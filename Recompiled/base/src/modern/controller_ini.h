#pragma once

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "ini_store.h"
#include "quality.h"

// Small helpers for usm_modern.ini (next to USM.exe). A missing file or key yields the default.
namespace modern_ini {

inline std::string exe_dir()
{
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    std::string result{path};
    const auto pos = result.find_last_of("\\/");
    return pos == std::string::npos ? std::string{} : result.substr(0, pos + 1);
}

inline std::string ini_path()
{
    return exe_dir() + "usm_modern.ini";
}

inline std::string get_string(const char *section, const char *key, const char *def)
{
    if (std::string changed; ini_store::find(section, key, changed)) {
        quality::fill(section, key, changed);  // "auto" = by the quality preset
        return changed;
    }

    char buffer[512]{};
    const bool preset = quality::knows(section, key);
    GetPrivateProfileStringA(section, key, preset ? "" : def, buffer, sizeof(buffer), ini_path().c_str());

    std::string result{buffer};
    // Comments behind a value are not removed by Windows.
    const auto comment = result.find(';');
    if (comment != std::string::npos) {
        result.erase(comment);
    }

    while (!result.empty() && (result.back() == ' ' || result.back() == '\t')) {
        result.pop_back();
    }

    if (preset) {
        quality::fill(section, key, result);
    }
    return result;
}

inline int get_int(const char *section, const char *key, int def)
{
    const auto text = get_string(section, key, "");
    return text.empty() ? def : std::atoi(text.c_str());
}

inline float get_float(const char *section, const char *key, float def)
{
    const auto text = get_string(section, key, "");
    return text.empty() ? def : static_cast<float>(std::atof(text.c_str()));
}

inline bool bytes_match(unsigned long address, const unsigned char *expected, size_t size)
{
    return std::memcmp(reinterpret_cast<const void *>(address), expected, size) == 0;
}

}  // namespace modern_ini
