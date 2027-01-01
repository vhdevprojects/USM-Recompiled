#pragma once

#include "language.h"

#include <cstddef>
#include <cstdint>

// Everything the page "Moves" (moves_page.cpp) shows. A new move is ONE entry of the table in moves_data.cpp.
namespace moves {

enum person : uint8_t { SPIDER = 1, PETER = 2, VENOM = 4, CARNAGE = 8, SYMBIOTES = VENOM | CARNAGE, HEROES = SPIDER | PETER, ALL = 15 };

enum category : uint8_t { FIGHT, WEB, MOVEMENT, WALLS, SPECIAL, TIPS, CATEGORY_COUNT };

struct entry {
    uint8_t who = ALL;
    category page = FIGHT;
    language::phrase name{};
    language::phrase input{};  // short: what to press. Buttons are marks such as ~jump, see moves_data.cpp
    language::phrase text{};   // what happens, when it works, what it is good for. At most about 230 characters
    int level = 0;             // combat upgrade that is needed: 2 = first, 4 = second, 0 = none
    bool (*when)() = nullptr;  // only shown while this is true, nullptr = always
};

const entry *table(size_t &count);

}  // namespace moves
