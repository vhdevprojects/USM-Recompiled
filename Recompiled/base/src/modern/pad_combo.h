#pragma once

#include <cstdint>

// Two or more buttons that mean something different together than alone (L3 + R3: photo mode). Each of them is held
// back for a moment after it was pressed: either the others follow, then nobody sees the single buttons, or it is
// passed on. No dependency on the game or Windows, so it can be tested on its own.
class pad_combo
{
public:
    static constexpr double WINDOW = 0.12;  // seconds between the first and the last button
    static constexpr double TAP = 0.05;     // a button that was let go before is passed on for this long

    void set(uint32_t buttons) { m_mask = buttons; }

    uint32_t mask() const { return m_mask; }

    // True from the moment the last button is pressed until all of them are let go
    bool fired() const { return m_fired; }

    // The buttons without those that are held back. Several calls per picture do no harm.
    uint32_t filter(uint32_t buttons, double now)
    {
        const uint32_t held = buttons & m_mask;
        uint32_t result = buttons & ~m_mask;
        if (m_mask == 0) {
            return buttons;
        }
        if (m_fired) {
            m_fired = held != 0;
            if (!m_fired) {
                m_passed = 0;
                m_down = 0;
            }
            return result;
        }

        uint32_t waiting = 0;
        for (int i = 0; i < 32; ++i) {
            const uint32_t bit = 1u << i;
            if ((m_mask & bit) == 0) {
                continue;
            }
            if ((held & bit) != 0) {
                if ((m_down & bit) == 0) {
                    m_since[i] = now;
                    m_passed &= ~bit;
                    m_tap[i] = 0;
                }
                if ((m_passed & bit) == 0) {
                    waiting |= bit;
                }
            } else if ((m_down & bit) != 0 && (m_passed & bit) == 0) {
                m_tap[i] = now + TAP;
            }
        }
        m_down = held;

        if (waiting == m_mask) {
            m_fired = true;
            return result;
        }

        for (int i = 0; i < 32; ++i) {
            const uint32_t bit = 1u << i;
            if ((waiting & bit) != 0 && now - m_since[i] >= WINDOW) {
                m_passed |= bit;
            }
            if ((held & m_passed & bit) != 0 || now < m_tap[i]) {
                result |= bit;
            }
        }
        return result;
    }

private:
    uint32_t m_mask = 0;
    uint32_t m_down = 0;
    uint32_t m_passed = 0;
    bool m_fired = false;
    double m_since[32]{};
    double m_tap[32]{};
};
