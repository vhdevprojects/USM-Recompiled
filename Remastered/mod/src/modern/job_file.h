#pragma once

// Reads a job of a player: jobs\<id>\job.ini, described in JOBS-FORMAT.md. Every number and text is checked here, so that
// custom_jobs.cpp can rely on them. No dependencies, so it can be tested without the game.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace job_file {

struct point {
    float x = 0;
    float y = 0;
    float z = 0;
};

enum class kind { go, race, collect, fight, deliver, wait };
enum class day { any, day, night };

// Order as in custom_jobs.cpp
inline constexpr std::array<const char *, 9> PEOPLE = {"man", "woman", "businessman", "jogger", "owner", "vendor", "student", "worker", "child"};
inline constexpr std::array<const char *, 6> ITEMS = {"briefcase", "shopping", "purse", "moneybag", "balloon", "balloon_spidey"};
inline constexpr std::array<const char *, 20> ENEMIES = {
    "rollers_thug", "rollers_gunner", "rollers_tough", "rollers_tough_gunner", "rollers_boss",
    "yancy_thug",   "yancy_gunner",   "yancy_tough",   "yancy_tough_gunner",   "yancy_boss",
    "diecaste_thug", "diecaste_gunner", "diecaste_tough", "diecaste_tough_gunner", "diecaste_boss",
    "meihua_thug",  "meihua_gunner",  "meihua_tough",  "meihua_tough_gunner",  "meihua_boss"};
inline constexpr int NOBODY = -1;

inline constexpr size_t MOST_STEPS = 12, MOST_POINTS = 40, MOST_THINGS = 20, MOST_WAVES = 6, MOST_KINDS = 6;
inline constexpr int MOST_PER_WAVE = 8, MOST_TOKENS = 10;
inline constexpr size_t MOST_NAME = 40, MOST_TEXT = 80, MOST_SPEECH = 240, MOST_FILE = 64 * 1024, MOST_ID = 24;

struct step {
    kind type = kind::go;
    int line = 0;
    std::vector<point> points;  // Place is the only one
    float radius = 0;
    float seconds = 0;          // 0 = no limit; wait: how long
    std::string text;           // empty = the standard one
    int item = 0;               // of ITEMS
    int receiver = 0;           // of PEOPLE or NOBODY
    std::vector<std::vector<int>> waves;  // of ENEMIES, one entry for each enemy
};

struct job {
    std::string id;
    std::string name, author, intro, done, failed;  // Windows-1252
    bool any_hero = false;
    bool repeat = true;
    point start;
    int giver = 0;  // of PEOPLE or NOBODY
    int tokens = 5;
    day when = day::any;
    std::vector<step> steps;
};

inline bool is_id(const std::string &id)
{
    return !id.empty() && id.size() <= MOST_ID &&
           std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

namespace detail {

inline std::string lower(std::string text)
{
    for (auto &c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

inline std::string trimmed(const std::string &text)
{
    const auto first = text.find_first_not_of(" \t\r");
    return first == std::string::npos ? std::string{} : text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

inline std::vector<std::string> split(const std::string &text, char at)
{
    std::vector<std::string> parts;
    size_t from = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == at) {
            parts.push_back(trimmed(text.substr(from, i - from)));
            from = i + 1;
        }
    }
    return parts;
}

// UTF-8 (or what is none, byte by byte) to the letters the fonts of the game have, everything else becomes a question mark
inline std::string to_1252(const std::string &text)
{
    constexpr std::pair<uint32_t, uint8_t> OTHERS[] = {{0x20AC, 0x80}, {0x201A, 0x82}, {0x201E, 0x84}, {0x2026, 0x85}, {0x0160, 0x8A}, {0x0152, 0x8C},
                                                       {0x017D, 0x8E}, {0x2018, 0x91}, {0x2019, 0x92}, {0x201C, 0x93}, {0x201D, 0x94}, {0x2022, 0x95},
                                                       {0x2013, 0x96}, {0x2014, 0x97}, {0x0161, 0x9A}, {0x0153, 0x9C}, {0x017E, 0x9E}, {0x0178, 0x9F}};
    std::string out;
    for (size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i]);
        const size_t more = first >= 0xF0 ? 3 : (first >= 0xE0 ? 2 : (first >= 0xC2 ? 1 : 0));
        bool good = more > 0 && i + more < text.size() && first < 0xF5;
        uint32_t code = first & (0x3Fu >> more);
        for (size_t k = 1; good && k <= more; ++k) {
            const auto next = static_cast<unsigned char>(text[i + k]);
            good = (next & 0xC0) == 0x80;
            code = code << 6 | (next & 0x3F);
        }
        if (!good) {
            out += first < 0x20 ? ' ' : static_cast<char>(first);
            ++i;
            continue;
        }
        i += more + 1;
        if (code >= 0xA0 && code < 0x100) {
            out += static_cast<char>(code);
            continue;
        }
        const auto *other = std::find_if(std::begin(OTHERS), std::end(OTHERS), [code](const auto &o) { return o.first == code; });
        out += other != std::end(OTHERS) ? static_cast<char>(other->second) : '?';
    }
    return out;
}

inline bool read_number(const std::string &text, float low, float high, float &value)
{
    // Only plain numbers: strtof alone would take "nan", "inf" and "0x10" as well
    if (text.empty() || text.size() > 16 || text.find_first_not_of("0123456789.-+") != std::string::npos) {
        return false;
    }
    char *end = nullptr;
    const float number = std::strtof(text.c_str(), &end);
    if (end == nullptr || *end != '\0' || !std::isfinite(number) || number < low || number > high) {
        return false;
    }
    value = number;
    return true;
}

inline std::string short_number(float value)
{
    char text[24];
    std::snprintf(text, sizeof(text), "%g", static_cast<double>(value));
    return text;
}

template <size_t N>
int index_of(const std::array<const char *, N> &names, const std::string &name)
{
    for (size_t i = 0; i < N; ++i) {
        if (name == names[i]) {
            return static_cast<int>(i);
        }
    }
    return -2;
}

template <size_t N>
std::string list_of(const std::array<const char *, N> &names)
{
    std::string all;
    for (const auto *name : names) {
        all += (all.empty() ? "" : ", ") + std::string{name};
    }
    return all;
}

}  // namespace detail

// The first fault with its line, "" = the job is good. "line 12: unknown Type 'figth'"
inline std::string read(const std::string &file, job &result)
{
    using namespace detail;
    if (file.size() > MOST_FILE) {
        return "file is larger than 64 KB";
    }
    if (file.find('\0') != std::string::npos) {
        return "line 1: not a plain text file, save it as UTF-8";
    }

    struct value_t {
        std::string key;  // in small letters
        std::string text;
        int line;
        bool used;
    };
    struct section_t {
        std::string name;
        int line;
        std::vector<value_t> values;
    };
    std::vector<section_t> sections;
    const auto fault = [](int line, const std::string &what) { return "line " + std::to_string(line) + ": " + what; };

    int number = 0;
    for (size_t at = file.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0; at < file.size();) {
        const size_t stop = std::min(file.find('\n', at), file.size());
        const auto line = trimmed(file.substr(at, stop - at));
        at = stop + 1;
        ++number;
        if (line.empty() || line[0] == ';' || line[0] == '#') {
            continue;
        }
        if (line[0] == '[') {
            if (line.back() != ']') {
                return fault(number, "']' is missing");
            }
            const auto name = lower(trimmed(line.substr(1, line.size() - 2)));
            for (const auto &s : sections) {
                if (s.name == name) {
                    return fault(number, "section [" + name + "] is there twice, first in line " + std::to_string(s.line));
                }
            }
            sections.push_back({name, number, {}});
            continue;
        }
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            return fault(number, "neither [Section] nor Key=Value");
        }
        if (sections.empty()) {
            return fault(number, "[Job] has to come first");
        }
        const auto key = lower(trimmed(line.substr(0, equals)));
        for (const auto &v : sections.back().values) {
            if (v.key == key) {
                return fault(number, "'" + key + "' is there twice, first in line " + std::to_string(v.line));
            }
        }
        sections.back().values.push_back({key, trimmed(line.substr(equals + 1)), number, false});
    }

    // --- Reading of single values. The first fault stays.
    std::string wrong;
    const auto fail = [&](int line, const std::string &what) {
        if (wrong.empty()) {
            wrong = fault(line, what);
        }
    };
    const auto value_of = [](section_t &s, const char *key) -> value_t * {
        for (auto &v : s.values) {
            if (v.key == key) {
                v.used = true;
                return v.text.empty() ? nullptr : &v;
            }
        }
        return nullptr;
    };
    const auto text = [&](section_t &s, const char *key, size_t most, std::string &out) {
        if (const auto *v = value_of(s, key)) {
            out = to_1252(v->text);
            if (out.size() > most) {
                fail(v->line, "'" + v->key + "' has " + std::to_string(out.size()) + " letters, at most " + std::to_string(most));
            }
        }
    };
    const auto decimal = [&](section_t &s, const char *key, float low, float high, float standard) {
        float out = standard;
        if (const auto *v = value_of(s, key); v != nullptr && !read_number(v->text, low, high, out)) {
            fail(v->line, "'" + v->key + "' has to be a number from " + short_number(low) + " to " + short_number(high) + ", not '" + v->text.substr(0, 40) + "'");
        }
        return out;
    };
    const auto whole = [&](section_t &s, const char *key, int low, int high, int standard) {
        const float out = decimal(s, key, static_cast<float>(low), static_cast<float>(high), static_cast<float>(standard));
        const auto rounded = static_cast<int>(std::lround(out));
        if (std::abs(out - static_cast<float>(rounded)) > 0.0001f) {
            fail(value_of(s, key)->line, "'" + std::string{key} + "' has to be a whole number");
        }
        return rounded;
    };
    const auto place = [&](const std::string &words, int line, point &out) {
        std::vector<std::string> parts;
        std::string word;
        for (const char c : words + " ") {
            if (c != ' ' && c != '\t' && c != ',') {
                word += c;
            } else if (!word.empty()) {
                parts.push_back(std::exchange(word, {}));
            }
        }
        if (parts.size() != 3 || !read_number(parts[0], -3000, 3000, out.x) || !read_number(parts[1], -100, 600, out.y) ||
            !read_number(parts[2], -3000, 3000, out.z)) {
            fail(line, "a place is three numbers 'x y z' (x and z from -3000 to 3000, y from -100 to 600), not '" + words.substr(0, 60) + "'");
        }
    };
    const auto one_place = [&](section_t &s, const char *key, point &out) {
        if (const auto *v = value_of(s, key)) {
            place(v->text, v->line, out);
        } else {
            fail(s.line, "[" + s.name + "] needs '" + key + "'");
        }
    };
    const auto name = [&](section_t &s, const char *key, const auto &names, bool nobody, int standard) {
        const auto *v = value_of(s, key);
        if (v == nullptr) {
            return standard;
        }
        const auto wanted = lower(v->text);
        if (nobody && wanted == "none") {
            return NOBODY;
        }
        const int found = index_of(names, wanted);
        if (found < 0) {
            fail(v->line, "unknown " + std::string(1, static_cast<char>(std::toupper(key[0]))) + (key + 1) + " '" + v->text.substr(0, 40) + "', possible: " + list_of(names) + (nobody ? ", none" : ""));
        }
        return std::max(found, 0);
    };
    const auto all_used = [&](const section_t &s) {
        for (const auto &v : s.values) {
            if (!v.used) {
                fail(v.line, "unknown or not possible here: '" + v.key.substr(0, 40) + "'");
            }
        }
    };

    // --- [Job]
    if (sections.empty() || sections[0].name != "job") {
        return fault(sections.empty() ? 1 : sections[0].line, "[Job] has to come first");
    }
    auto &head = sections[0];
    text(head, "name", MOST_NAME, result.name);
    if (result.name.empty()) {
        fail(head.line, "[job] needs 'name'");
    }
    text(head, "author", MOST_NAME, result.author);
    text(head, "intro", MOST_SPEECH, result.intro);
    if (result.intro.empty()) {
        fail(head.line, "[job] needs 'intro'");
    }
    text(head, "done", MOST_SPEECH, result.done);
    text(head, "failed", MOST_SPEECH, result.failed);
    result.any_hero = name(head, "hero", std::array<const char *, 2>{"spider", "any"}, false, 0) == 1;
    result.repeat = whole(head, "repeat", 0, 1, 1) != 0;
    result.tokens = whole(head, "tokens", 0, MOST_TOKENS, 5);
    result.when = static_cast<day>(name(head, "timeofday", std::array<const char *, 3>{"any", "day", "night"}, false, 0));
    result.giver = name(head, "giver", PEOPLE, true, 0);
    one_place(head, "start", result.start);
    all_used(head);

    // --- [Step1], [Step2] ...
    std::vector<int> kinds;
    for (size_t i = 1; i < sections.size() && wrong.empty(); ++i) {
        auto &s = sections[i];
        if (s.name != "step" + std::to_string(i)) {
            return fault(s.line, "[Step" + std::to_string(i) + "] is expected here, not [" + s.name.substr(0, 40) + "]");
        }
        if (i > MOST_STEPS) {
            return fault(s.line, "at most " + std::to_string(MOST_STEPS) + " steps");
        }
        step t;
        t.line = s.line;
        if (value_of(s, "type") == nullptr) {
            return fault(s.line, "[" + s.name + "] needs 'type'");
        }
        t.type = static_cast<kind>(name(s, "type", std::array<const char *, 6>{"goto", "race", "collect", "fight", "deliver", "wait"}, false, 0));
        if (!wrong.empty()) {
            break;
        }
        text(s, "text", MOST_TEXT, t.text);
        t.seconds = t.type == kind::wait ? decimal(s, "seconds", 1, 120, 5) : decimal(s, "seconds", 0, 1800, 0);

        if (t.type == kind::race || t.type == kind::collect) {
            const size_t least = t.type == kind::race ? 2 : 1, most = t.type == kind::race ? MOST_POINTS : MOST_THINGS;
            const auto *v = value_of(s, "points");
            if (v == nullptr) {
                fail(s.line, "[" + s.name + "] needs 'points'");
                break;
            }
            for (const auto &part : split(v->text, ';')) {
                if (!part.empty() && wrong.empty()) {
                    place(part, v->line, t.points.emplace_back());
                }
            }
            if (t.points.size() < least || t.points.size() > most) {
                fail(v->line, std::to_string(t.points.size()) + " points, possible are " + std::to_string(least) + " to " + std::to_string(most));
            }
        } else {
            one_place(s, "place", t.points.emplace_back());
        }

        switch (t.type) {
        case kind::go: t.radius = decimal(s, "radius", 2, 50, 5); break;
        case kind::race: t.radius = decimal(s, "radius", 4, 30, 8); break;
        case kind::collect:
            t.radius = decimal(s, "radius", 2, 20, 4);
            t.item = name(s, "item", ITEMS, false, 0);
            break;
        case kind::deliver:
            t.radius = decimal(s, "radius", 2, 20, 4.5f);
            t.item = name(s, "item", ITEMS, false, 0);
            t.receiver = name(s, "to", PEOPLE, true, 0);
            break;
        case kind::wait: t.radius = decimal(s, "radius", 2, 50, 8); break;
        case kind::fight: {
            t.radius = decimal(s, "radius", 2, 12, 5);
            const auto *v = value_of(s, "enemies");
            if (v == nullptr) {
                fail(s.line, "[" + s.name + "] needs 'enemies'");
                break;
            }
            for (const auto &group : split(v->text, ';')) {
                if (group.empty()) {
                    continue;
                }
                auto &wave = t.waves.emplace_back();
                for (const auto &entry : split(group, ',')) {
                    const auto gap = entry.find_first_of(" \t");
                    const auto who = lower(entry.substr(0, gap));
                    const int found = index_of(ENEMIES, who);
                    float count = 1;
                    if (found < 0) {
                        fail(v->line, "unknown enemy '" + who.substr(0, 40) + "', possible: " + list_of(ENEMIES));
                    } else if (gap != std::string::npos && !read_number(trimmed(entry.substr(gap)), 1, static_cast<float>(MOST_PER_WAVE), count)) {
                        fail(v->line, "'" + entry.substr(0, 40) + "': the number behind the enemy has to be 1 to " + std::to_string(MOST_PER_WAVE));
                    } else {
                        wave.insert(wave.end(), static_cast<size_t>(count), found);
                        if (std::find(kinds.begin(), kinds.end(), found) == kinds.end()) {
                            kinds.push_back(found);
                        }
                    }
                }
                if (wave.size() > static_cast<size_t>(MOST_PER_WAVE)) {
                    fail(v->line, std::to_string(wave.size()) + " enemies in one wave, at most " + std::to_string(MOST_PER_WAVE));
                }
            }
            const int waves = whole(s, "waves", 1, static_cast<int>(MOST_WAVES), static_cast<int>(std::max<size_t>(t.waves.size(), 1)));
            if (wrong.empty() && t.waves.size() == 1) {
                t.waves.resize(static_cast<size_t>(waves), std::vector<int>{t.waves[0]});
            } else if (t.waves.size() != static_cast<size_t>(waves) || t.waves.size() > MOST_WAVES) {
                fail(v->line, "'enemies' describes " + std::to_string(t.waves.size()) + " waves, possible are 1 to " + std::to_string(MOST_WAVES) +
                                  ", and 'waves' has to be the same number or left out");
            }
            if (kinds.size() > MOST_KINDS) {
                fail(v->line, "more than " + std::to_string(MOST_KINDS) + " different kinds of enemies in one job");
            }
            break;
        }
        }
        all_used(s);
        result.steps.push_back(std::move(t));
    }
    if (wrong.empty() && result.steps.empty()) {
        fail(head.line, "there is no [Step1]");
    }
    return wrong;
}

}  // namespace job_file
