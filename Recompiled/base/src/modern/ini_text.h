#pragma once

// Changes single values in the text of an ini file. Comments, order, line ends and everything else stay as they are.
// No dependencies, so it can be tested without the game.

#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace ini_text {

struct change {
    std::string section;
    std::string key;
    std::string value;
};

inline bool same(const std::string &a, const std::string &b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

inline std::string trimmed(const std::string &text)
{
    const auto first = text.find_first_not_of(" \t");
    return first == std::string::npos ? std::string{} : text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

// Like Windows only the first section with the name and the first key in it count.
inline void apply_change(std::string &text, const change &c)
{
    const std::string line_end = text.find("\r\n") != std::string::npos || text.find('\n') == std::string::npos ? "\r\n" : "\n";
    bool inside = false;
    bool found = false;
    size_t insert_at = 0;  // behind the last key of the section
    for (size_t at = 0; at < text.size();) {
        const size_t stop = text.find('\n', at);
        const size_t next = stop == std::string::npos ? text.size() : stop + 1;
        size_t end = stop == std::string::npos ? text.size() : stop;
        if (end > at && text[end - 1] == '\r') {
            --end;
        }

        const auto line = text.substr(at, end - at);
        const auto content = trimmed(line);
        if (!content.empty() && content[0] == '[') {
            if (inside) {
                break;
            }
            const auto close = content.find(']');
            inside = close != std::string::npos && same(trimmed(content.substr(1, close - 1)), c.section);
            if (inside) {
                found = true;
                insert_at = next;
            }
        } else if (inside && !content.empty() && content[0] != ';') {
            const auto equals = line.find('=');
            if (equals != std::string::npos) {
                insert_at = next;
                if (same(trimmed(line.substr(0, equals)), c.key)) {
                    auto from = line.find_first_not_of(" \t", equals + 1);
                    from = from == std::string::npos ? line.size() : from;
                    auto to = line.find(';', from);
                    to = to == std::string::npos ? line.size() : to;
                    while (to > from && (line[to - 1] == ' ' || line[to - 1] == '\t')) {
                        --to;
                    }
                    text.replace(at + from, to - from, c.value);
                    return;
                }
            }
        }
        at = next;
    }

    std::string added = c.key + "=" + c.value + line_end;
    if (!found) {
        insert_at = text.size();
        added = (text.empty() ? "" : line_end) + "[" + c.section + "]" + line_end + added;
    }
    if (insert_at == text.size() && !text.empty() && text.back() != '\n') {
        added = line_end + added;
    }
    text.insert(insert_at, added);
}

inline void apply_changes(std::string &text, const std::vector<change> &changes)
{
    for (const auto &c : changes) {
        apply_change(text, c);
    }
}

}  // namespace ini_text
