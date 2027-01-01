#pragma once

// Which savegame belongs to which playthrough? The savegame of the game has no room for a name and its format stays as it is.
// It only shows a slot and a mark: date and time of saving and the play time. The base keeps a list next to the exe
// (usm_saves.txt), also when no mod is there, so a mod can find what it knows about a playthrough after it was switched off for
// a while, and does not give the tokens of an old playthrough to a new one that was saved over it.
// No dependencies, so it can be tested without the game.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace save_lineage {

using mark_t = std::array<uint32_t, 4>;  // three numbers for date and time, then the play time

struct entry {
    uint32_t id = 0;  // of the playthrough
    int slot = 0;
    mark_t mark{};
};

enum class found {
    exact,      // this savegame was written while the base was watching
    continued,  // the same slot with more play time: played on with the original binkw32.dll or an older version
    unknown     // never seen
};

class list {
public:
    static constexpr size_t PER_SLOT = 12;  // older ones stay for a savegame that was put back

    // The savegame in the slot was loaded. Afterwards current() is its playthrough.
    found loaded(int slot, const mark_t &mark)
    {
        const auto result = this->look(slot, mark);
        this->m_current = result.id;
        return result.how;
    }

    struct answer {
        uint32_t id = 0;
        found how = found::unknown;
    };

    // Whose savegame is it? For the main menu, current() stays. note = false: an unknown one gets no number, the answer is 0 then.
    answer look(int slot, const mark_t &mark, bool note = true)
    {
        const entry *best = nullptr;
        for (auto e = this->m_entries.rbegin(); e != this->m_entries.rend(); ++e) {
            if (e->slot != slot) {
                continue;
            }
            if (e->mark == mark) {
                return {e->id, found::exact};
            }
            if (e->mark[3] <= mark[3] && (best == nullptr || e->mark[3] > best->mark[3])) {
                best = &*e;
            }
        }
        const auto result = best != nullptr ? found::continued : found::unknown;
        const uint32_t id = best != nullptr ? best->id : note ? this->next() : 0;
        if (note) {
            this->put(id, slot, mark);
        }
        return {id, result};
    }

    // "New game": it gets a number with its first savegame
    void started() { this->m_current = 0; }

    void saved(int slot, const mark_t &mark)
    {
        if (this->m_current == 0) {
            this->m_current = this->next();
        }
        this->put(this->m_current, slot, mark);
    }

    uint32_t current() const { return this->m_current; }

    // The first playthrough this list has seen in the slot. What a mod has written about the slot before there were numbers belongs to it.
    uint32_t first(int slot) const
    {
        const auto it = this->m_first.find(slot);
        return it != this->m_first.end() ? it->second : 0;
    }

    std::string text() const
    {
        std::string result = "# Playthrough and savegame: number|slot|date, time and play time. Without this file the mods only know the slot.\n";
        char line[96];
        for (const auto &[slot, id] : this->m_first) {
            std::snprintf(line, sizeof(line), "first|%d|%u\n", slot, static_cast<unsigned>(id));
            result += line;
        }
        for (const auto &e : this->m_entries) {
            std::snprintf(line, sizeof(line), "%u|%d|%x-%x-%x-%x\n", static_cast<unsigned>(e.id), e.slot, static_cast<unsigned>(e.mark[0]),
                          static_cast<unsigned>(e.mark[1]), static_cast<unsigned>(e.mark[2]), static_cast<unsigned>(e.mark[3]));
            result += line;
        }
        return result;
    }

    void read(const std::string &text)
    {
        this->m_entries.clear();
        this->m_first.clear();
        for (size_t at = 0; at < text.size();) {
            const auto end = text.find('\n', at);
            const auto line = text.substr(at, end == std::string::npos ? end : end - at);
            at = end == std::string::npos ? text.size() : end + 1;
            unsigned id = 0;
            unsigned m[4]{};
            entry e;
            if (std::sscanf(line.c_str(), "first|%d|%u", &e.slot, &id) == 2 && id != 0) {
                this->m_first[e.slot] = id;
            } else if (std::sscanf(line.c_str(), "%u|%d|%x-%x-%x-%x", &id, &e.slot, &m[0], &m[1], &m[2], &m[3]) == 6 && id != 0) {
                e.id = id;
                e.mark = {m[0], m[1], m[2], m[3]};
                this->m_entries.push_back(e);
                this->m_first.emplace(e.slot, id);  // the oldest entry stands first
            }
        }
    }

private:
    uint32_t next() const
    {
        uint32_t id = 0;
        for (const auto &[slot, first] : this->m_first) {
            id = first > id ? first : id;
        }
        for (const auto &e : this->m_entries) {
            id = e.id > id ? e.id : id;
        }
        return id + 1;
    }

    void put(uint32_t id, int slot, const mark_t &mark)
    {
        this->m_first.emplace(slot, id);
        size_t count = 0;
        for (size_t i = 0; i < this->m_entries.size();) {
            const auto &e = this->m_entries[i];
            if (e.slot == slot && e.mark == mark) {
                this->m_entries.erase(this->m_entries.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            count += e.slot == slot ? 1 : 0;
            ++i;
        }
        for (size_t i = 0; count >= PER_SLOT && i < this->m_entries.size();) {
            if (this->m_entries[i].slot == slot) {
                this->m_entries.erase(this->m_entries.begin() + static_cast<std::ptrdiff_t>(i));
                --count;
            } else {
                ++i;
            }
        }
        this->m_entries.push_back({id, slot, mark});
    }

    std::vector<entry> m_entries;
    std::map<int, uint32_t> m_first;
    uint32_t m_current = 0;
};

}  // namespace save_lineage
