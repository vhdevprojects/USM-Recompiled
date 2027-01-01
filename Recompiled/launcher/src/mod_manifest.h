#pragma once

// Reads mod.json and mods\enabled.txt. No dependencies, so it can be tested without the game.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace mod_manifest {

// A small part of JSON is enough: objects with texts, numbers, true and false, objects inside of them. The result is flat,
// {"dll": {"win32": "a.dll"}} becomes "dll.win32" = "a.dll". Lists are refused. // comments are allowed.
class reader {
public:
    explicit reader(const std::string &text) : m_text(text) {}

    bool read(std::map<std::string, std::string> &values, std::string &error)
    {
        if (this->m_text.compare(0, 3, "\xEF\xBB\xBF") == 0) {
            this->m_at = 3;
        }
        const bool ok = this->object("", values, 0) && (this->space(), this->m_at == this->m_text.size());
        if (!ok) {
            int line = 1;
            for (size_t i = 0; i < this->m_at && i < this->m_text.size(); ++i) {
                line += this->m_text[i] == '\n' ? 1 : 0;
            }
            error = "line " + std::to_string(line) + ": " + (this->m_error.empty() ? "not understood" : this->m_error);
        }
        return ok;
    }

private:
    void space()
    {
        while (this->m_at < this->m_text.size()) {
            const char c = this->m_text[this->m_at];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++this->m_at;
            } else if (this->m_text.compare(this->m_at, 2, "//") == 0) {
                this->m_at = std::min(this->m_text.find('\n', this->m_at), this->m_text.size());
            } else {
                break;
            }
        }
    }

    bool next(char c)
    {
        this->space();
        if (this->m_at < this->m_text.size() && this->m_text[this->m_at] == c) {
            ++this->m_at;
            return true;
        }
        return false;
    }

    bool fail(const char *why)
    {
        if (this->m_error.empty()) {
            this->m_error = why;
        }
        return false;
    }

    bool text(std::string &out)
    {
        out.clear();
        if (!this->next('"')) {
            return this->fail("\" expected");
        }
        while (this->m_at < this->m_text.size() && this->m_text[this->m_at] != '"') {
            char c = this->m_text[this->m_at++];
            if (c == '\n') {
                return this->fail("text without an end");
            }
            if (c == '\\' && this->m_at < this->m_text.size()) {
                c = this->m_text[this->m_at++];
                if (c == 'n') {
                    c = '\n';
                } else if (c == 't') {
                    c = '\t';
                } else if (c != '"' && c != '\\' && c != '/') {
                    return this->fail("unknown \\ sign, write \\\\ for a backslash");
                }
            }
            out += c;
        }
        return this->next('"') || this->fail("text without an end");
    }

    bool object(const std::string &prefix, std::map<std::string, std::string> &values, int depth)
    {
        if (depth > 4 || !this->next('{')) {
            return this->fail("{ expected");
        }
        if (this->next('}')) {
            return true;
        }
        do {
            std::string key;
            if (!this->text(key) || !this->next(':')) {
                return this->fail(": expected");
            }
            this->space();
            const char c = this->m_at < this->m_text.size() ? this->m_text[this->m_at] : '\0';
            if (c == '{') {
                if (!this->object(prefix + key + ".", values, depth + 1)) {
                    return false;
                }
            } else if (c == '"') {
                if (!this->text(values[prefix + key])) {
                    return false;
                }
            } else {
                const size_t start = this->m_at;
                while (this->m_at < this->m_text.size() && std::string{"+-.0123456789abcdefghijklmnopqrstuvwxyzE"}.find(this->m_text[this->m_at]) != std::string::npos) {
                    ++this->m_at;
                }
                if (start == this->m_at) {
                    return this->fail("value expected");
                }
                values[prefix + key] = this->m_text.substr(start, this->m_at - start);
            }
        } while (this->next(','));
        return this->next('}') || this->fail(", or } expected");
    }

    const std::string &m_text;
    size_t m_at = 0;
    std::string m_error;
};

struct version {
    int part[3]{};
};

inline bool read_version(const std::string &text, version &out)
{
    const char *p = text.c_str();
    for (int i = 0; i < 3; ++i) {
        char *end = nullptr;
        if (*p < '0' || *p > '9') {
            return false;
        }
        out.part[i] = static_cast<int>(std::strtol(p, &end, 10));
        p = end;
        if (*p == '\0') {
            return true;
        }
        if (*p++ != '.') {
            return false;
        }
    }
    return false;
}

// Same first number, and not older
inline bool fits(const version &have, const version &needed)
{
    if (have.part[0] != needed.part[0]) {
        return false;
    }
    return have.part[1] != needed.part[1] ? have.part[1] > needed.part[1] : have.part[2] >= needed.part[2];
}

// Something a mod makes on the PC of the player before the game starts, from the data of his own game:
//   "setup": {"program": "tools/make.exe", "in": "data/packs/pc/", "out": "built/city.bin", "write": "write @in @out", "fresh": "fresh @in @out",
//             "seconds": 25, "space_mb": 145, "text": {"en": "...", "fr": "...", "de": "...", "es": "...", "it": "..."}}
// program and out lie in the folder of the mod, in lies in data/ of the game. The program runs in the folder of the mod.
// write: makes OUT.new and renames it, says "progress N", 0 = done. fresh: quick, 0 = OUT is there and fits
struct setup_step {
    std::string program;
    std::string in;
    std::string out;
    std::string write;
    std::string fresh;
    double seconds = 10;
    double mega = 0;
    std::map<std::string, std::string> text;  // by language
};

// "warm_up": the same entries. Runs after "setup" and only makes the first start quicker: it may fail, nothing is said then. Its program decides by "fresh" alone
// whether there is anything to do, also after a failure

// What the graphics of a mod need. Not enough: the launcher says so and tells the game, which then leaves the new graphics of the mod out
//   "needs": {"vulkan": "1.3", "features": "descriptorIndexing samplerAnisotropy", "graphics_mb": 3000, "dxvk": true}
struct graphics_needs {
    std::string vulkan;
    std::string features;  // names of Vulkan
    double memory_mb = 0;
    bool dxvk = false;
    bool any() const { return !this->vulkan.empty() || !this->features.empty() || this->memory_mb > 0 || this->dxvk; }
};

// "native": {"off_when": {"file": "usm_modern.ini", "section": "Look", "key": "Graphics", "is": "0", "old_key": "Style", "old_is": "0"}}
// With that value in the settings the player does not want the new graphics of the mod. old_key: decides as long as key is not in the file
struct off_when {
    std::string file;
    std::string section;
    std::string key;
    std::string is;
    std::string old_key;
    std::string old_is;
};

// A path inside of a folder: no way out, no drive
inline bool stays_inside(const std::string &path)
{
    if (path.empty() || path.front() == '/' || path.find_first_of("\\:*?\"<>| ") != std::string::npos) {
        return false;
    }
    for (size_t from = 0; from < path.size();) {
        const auto to = std::min(path.find('/', from), path.size());
        const auto part = path.substr(from, to - from);
        if (part.empty() || part == "." || part == "..") {
            return false;
        }
        from = to + 1;
    }
    return true;
}

struct manifest {
    std::string id;
    std::string name;
    std::string version;
    std::string base;      // needed version of the base
    std::string dll;       // empty = content only
    std::string base_abi;  // only for mods that are built together with the base
    std::string code;      // places it changes in the game, for the translator
    std::string funcs;     // functions in the DLL, for the translator
    std::string content;   // "content": "textures world/cars", folders and files without which the mod is not whole. The launcher does not switch it on then
    std::string exe;       // checksum of the USM.exe its places belong to
    int priority = 100;    // a larger one wins
    setup_step setup;      // program empty = none
    setup_step warm_up;
    graphics_needs needs;
    off_when off;
};

// platform: "win32", also for the 64 bit game, the DLL is translated like the game. A code mod for other platforms only is refused.
// Without "id" the name of the folder counts.
inline bool read_manifest(const std::string &text, const char *platform, manifest &out, std::string &error, const std::string &folder = {})
{
    std::map<std::string, std::string> v;
    if (!reader{text}.read(v, error)) {
        return false;
    }
    out.id = v["id"];
    if (out.id.empty()) {
        for (const char c : folder) {
            out.id += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        }
    }
    bool good = !out.id.empty() && out.id.size() <= 32;
    for (const char c : out.id) {
        good = good && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    }
    version check;
    if (!good) {
        error = "\"id\" needs 1 to 32 characters of a-z, 0-9 and _";
        return false;
    }
    if (!read_version(v["version"], check)) {
        error = "\"version\" is missing or not like \"1.0.0\"";
        return false;
    }
    if (!v["base"].empty() && !read_version(v["base"], check)) {
        error = "\"base\" (needed version of the base) is not like \"1.0\"";
        return false;
    }
    out.name = v["name"].empty() ? out.id : v["name"];
    out.version = v["version"];
    out.base = v["base"];
    out.base_abi = v["base_abi"];
    if (v.count("priority") != 0) {
        out.priority = std::atoi(v["priority"].c_str());
    }
    bool has_code = v.count("dll") != 0;
    for (const auto &entry : v) {
        has_code = has_code || entry.first.compare(0, 4, "dll.") == 0;
    }
    if (has_code) {
        out.dll = v["dll"].empty() ? v[std::string{"dll."} + platform] : v["dll"];
        if (out.dll.empty()) {
            error = std::string{"has no DLL for this platform, \"dll\": {\""} + platform + "\": \"name.dll\"}";
            return false;
        }
    }
    for (const std::string name : {"setup.", "warm_up."}) {
        if (v[name + "program"].empty()) {
            continue;
        }
        auto &s = name == "setup." ? out.setup : out.warm_up;
        s = {v[name + "program"], v[name + "in"], v[name + "out"], v[name + "write"], v[name + "fresh"], std::atof(v[name + "seconds"].c_str()), std::atof(v[name + "space_mb"].c_str()), {}};
        for (const char *language : {"en", "fr", "de", "es", "it"}) {
            s.text[language] = v[name + "text." + language];
        }
        if (!stays_inside(s.program) || !stays_inside(s.out) || !stays_inside(s.in) || s.in.compare(0, 5, "data/") != 0 || s.write.empty() || s.fresh.empty()) {
            error = "\"" + name.substr(0, name.size() - 1) + "\": a path leaves the folder, or an entry is missing";
            return false;
        }
    }
    out.needs = {v["needs.vulkan"], v["needs.features"], std::atof(v["needs.graphics_mb"].c_str()), v["needs.dxvk"] == "true"};
    const std::string off = "native.off_when.";
    out.off = {v[off + "file"], v[off + "section"], v[off + "key"], v[off + "is"], v[off + "old_key"], v[off + "old_is"]};
    if (!out.off.file.empty() && (!stays_inside(out.off.file) || out.off.file.find('/') != std::string::npos)) {
        error = "\"off_when\": the file has to be beside the game";
        return false;
    }
    out.code = v["code"];
    out.content = v["content"];
    out.funcs = v["funcs"];
    out.exe = v["exe"];
    for (const auto &file : {out.dll, out.code, out.funcs}) {
        if (file.find_first_of("\\/:, |") != std::string::npos) {
            error = "its files have to be in the folder of the mod, names without spaces and commas";
            return false;
        }
    }
    return true;
}

// Lines "id=1" or "id=0", # = comment. Who is not in the list is on, so a new folder works at once.
inline std::map<std::string, bool> read_enabled(const std::string &text)
{
    std::map<std::string, bool> result;
    std::string line;
    const auto take = [&] {
        std::string clean;
        for (const char c : line) {
            if (c == '#') {
                break;
            }
            if (c != ' ' && c != '\t' && c != '\r') {
                clean += c;
            }
        }
        if (const auto equal = clean.find('='); equal != std::string::npos && equal > 0) {
            result[clean.substr(0, equal)] = clean.substr(equal + 1) != "0";
        }
        line.clear();
    };
    for (const char c : text) {
        if (c == '\n') {
            take();
        } else {
            line += c;
        }
    }
    take();
    return result;
}

}  // namespace mod_manifest
