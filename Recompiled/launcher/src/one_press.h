#pragma once

// One press counts once. In the desktop mode of the Steam Deck every button arrives twice: as the pad and as a key of the keyboard (Steam does that).

#include <cstdint>

class one_press {
public:
    enum what { up, down, left, right, confirm, back, count };

    // true: this is the same press again, from the other device. now: when it is handled, stamp: when it was made
    bool again(what w, bool pad, std::uint64_t now, std::uint64_t stamp)
    {
        auto &last = this->m_last[w];
        const auto apart = stamp > last.stamp ? stamp - last.stamp : last.stamp - stamp;
        if (last.known && last.pad != pad && (now - last.done < NEAR || apart < NEAR)) {
            return true;
        }
        last = {true, pad, now, stamp};
        this->m_now = &last;
        return false;
    }

    // What the press started has taken its time, and the second one waited meanwhile
    void done(std::uint64_t now)
    {
        if (this->m_now != nullptr) {
            this->m_now->done = now;
            this->m_now = nullptr;
        }
    }

private:
    static constexpr std::uint64_t NEAR = 250;
    struct press {
        bool known = false;
        bool pad = false;
        std::uint64_t done = 0;
        std::uint64_t stamp = 0;
    };
    press m_last[count];
    press *m_now = nullptr;
};
