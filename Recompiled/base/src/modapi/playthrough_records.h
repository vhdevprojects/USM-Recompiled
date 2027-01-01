#pragma once

// Records a mod keeps per savegame slot, each one marked with the number of its playthrough (mod_events::playthrough_of). The slot stays the key,
// so older files still fit. A record of another playthrough is never thrown away: it moves to a key of its own (KEPT and higher) and comes back when
// a savegame of that playthrough stands in the slot again. A record needs "uint32_t playthrough = 0".
// No dependencies, so it can be tested without the game.

#include <cstdint>
#include <map>
#include <utility>

namespace playthrough_records {

constexpr int KEPT = 1000;

constexpr int key_of(int slot, uint32_t playthrough) { return KEPT + static_cast<int>(playthrough) * 10 + slot; }

// Numbers a file of records may contain
constexpr bool is_key(int number) { return (number >= 0 && number < 100) || number >= KEPT; }

// The record of the slot goes aside unless it belongs to this playthrough. first = playthrough a record without a number belongs to.
template <typename R>
void put_aside(std::map<int, R> &records, int slot, uint32_t playthrough, uint32_t first)
{
    const auto it = records.find(slot);
    if (playthrough == 0 || it == records.end()) {
        return;
    }
    if (it->second.playthrough == 0) {
        it->second.playthrough = first != 0 ? first : playthrough;
    }
    if (it->second.playthrough != playthrough) {
        const auto key = key_of(slot, it->second.playthrough);
        records[key] = std::move(it->second);
        records.erase(slot);
    }
}

// A savegame of this playthrough stands in the slot: afterwards records[slot] is its record, a new one if there was none.
// 0 = not known, then everything stays. True if the record has changed.
template <typename R>
bool take(std::map<int, R> &records, int slot, uint32_t playthrough, uint32_t first)
{
    if (playthrough == 0) {
        return false;
    }
    put_aside(records, slot, playthrough, first);
    if (records.count(slot) != 0) {
        return false;
    }
    auto &record = records[slot];
    if (const auto old = records.find(key_of(slot, playthrough)); old != records.end()) {
        record = std::move(old->second);
        records.erase(old);
    }
    record.playthrough = playthrough;
    return true;
}

// The running playthrough was saved into another slot or for the first time
template <typename R>
void put(std::map<int, R> &records, int slot, R record, uint32_t playthrough, uint32_t first)
{
    put_aside(records, slot, playthrough, first);
    record.playthrough = playthrough;
    records[slot] = std::move(record);
}

}  // namespace playthrough_records
