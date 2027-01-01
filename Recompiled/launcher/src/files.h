#pragma once

// Small helpers for files: whole texts, the ini of the game, paths in UTF-8.

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <chrono>
#include <thread>
#include <string>
#include <system_error>

namespace files {

namespace fs = std::filesystem;

inline fs::path path(const std::string &text) { return fs::path{std::u8string(text.begin(), text.end())}; }

inline std::string text_of(const fs::path &p)
{
    const auto t = p.generic_u8string();
    return {t.begin(), t.end()};
}

inline bool exists(const std::string &p)
{
    std::error_code e;
    return fs::exists(path(p), e);
}

inline bool read(const std::string &p, std::string &out)
{
    std::ifstream file(path(p), std::ios::binary);
    out.assign(std::istreambuf_iterator<char>(file), {});
    return file.is_open();
}

// The complete new file first, then it takes the place of the old one
inline bool write(const std::string &p, const std::string &text)
{
    const auto fresh = p + ".new";
    {
        std::ofstream file(path(fresh), std::ios::binary);
        if (!file.write(text.data(), static_cast<std::streamsize>(text.size())) || !file.flush()) {
            return false;
        }
    }
    std::error_code e;
    fs::rename(path(fresh), path(p), e);
    return !e;
}

// The player's copy of USM.exe. It cannot run in the folder of the 64 bit version, so it does not lie there under a name one can start.
// Folders made before 0.9.1 have it as USM.exe until the first game that knows the new place is built.
constexpr const char *EXE_PLACE = "userdata/original.bin";

inline std::string exe_in(const std::string &game) { return exists(game + EXE_PLACE) ? EXE_PLACE : "USM.exe"; }

// usm_modern.ini: only the value is changed, comments and order stay
class ini {
public:
    explicit ini(std::string file) : m_file(std::move(file)) { read(this->m_file, this->m_text); }

    std::string get(const std::string &section, const std::string &key, const std::string &standard) const
    {
        size_t from = 0;
        size_t to = 0;
        return this->find(section, key, from, to) && to > from ? this->m_text.substr(from, to - from) : standard;
    }

    bool set(const std::string &section, const std::string &key, const std::string &value)
    {
        size_t from = 0;
        size_t to = 0;
        const std::string line_end = this->m_text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
        if (this->find(section, key, from, to)) {
            this->m_text.replace(from, to - from, value);
        } else if (from != 0) {  // the section is there: directly below its name
            this->m_text.insert(from, key + "=" + value + line_end);
        } else {
            this->m_text += line_end + "[" + section + "]" + line_end + key + "=" + value + line_end;
        }
        return write(this->m_file, this->m_text);
    }

private:
    static bool same(const std::string &a, const std::string &b)
    {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
    }

    // False: from = begin of the section behind its name, 0 = no such section
    bool find(const std::string &section, const std::string &key, size_t &from, size_t &to) const
    {
        const auto &t = this->m_text;
        bool inside = false;
        size_t start = 0;
        for (size_t at = 0; at < t.size();) {
            auto end = t.find('\n', at);
            end = end == std::string::npos ? t.size() : end;
            auto last = end;
            while (last > at && (t[last - 1] == '\r' || t[last - 1] == ' ' || t[last - 1] == '\t')) {
                --last;
            }
            if (last > at && t[at] == '[') {
                inside = same(t.substr(at, last - at), "[" + section + "]");
                start = inside && start == 0 ? std::min(end + 1, t.size()) : start;
            } else if (inside && last > at && t[at] != ';') {
                if (const auto equal = t.find('=', at); equal < last) {
                    auto name = equal;
                    while (name > at && t[name - 1] == ' ') {
                        --name;
                    }
                    if (same(t.substr(at, name - at), key)) {
                        from = equal + 1;
                        while (from < last && t[from] == ' ') {
                            ++from;
                        }
                        const auto comment = t.find(';', from);
                        to = std::min(last, comment);
                        while (to > from && (t[to - 1] == ' ' || t[to - 1] == '\t')) {
                            --to;
                        }
                        return true;
                    }
                }
            }
            at = end + 1;
        }
        from = start;
        return false;
    }

    std::string m_file;
    std::string m_text;
};

// A virus scanner may hold a fresh file for a moment. what() sets the error code; tried again for about 6 seconds
template <typename F>
void patiently(std::error_code &e, const F &what)
{
    for (int i = 0; i < 40; ++i) {
        e.clear();
        what();
        if (!e || e == std::errc::no_space_on_device || e == std::errc::no_such_file_or_directory) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
    }
}

}  // namespace files
