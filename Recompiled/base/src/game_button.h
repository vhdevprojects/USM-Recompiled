#pragma once

#include "float.hpp"
#include "input_mgr.h"
#include "commands.h"

#include <cstdint>

inline constexpr auto GBFLAG_PRESSED = 1;
inline constexpr auto GBFLAG_TRIGGERED = 2;
inline constexpr auto GBFLAG_RELEASED = 4;

class game_button {
public:
    enum game_button_trigger_type {};

private:
    int m_trigger_type;
    device_id_t m_device_id;
    game_control_t m_control;
    game_button *m_primary;
    game_button *m_modifier;
    float field_14;
    float field_18;

public:
    float field_1C;

private:
    float field_20;
    float m_tap_timeout;
    float field_28;

public:
    float m_trigger_delay;

private:
    int16_t m_tap_counter;
    int16_t m_flags;

public:
    game_button();

    game_button(game_control_t a2);

    game_button(const game_button &a2);

    game_button(const game_button &a2, const game_button &a3, int a4);

    game_button &operator=(const game_button &a2);

    ~game_button();

    void *operator new(size_t size);

    void operator delete(void *ptr, size_t size);

    bool is_flagged(uint32_t a2) const
    {
        return (a2 & this->m_flags) != 0;
    }

    void clear_flags()
    {
        this->m_flags &= 0x20u;
    }

    void set_flag(uint16_t a2, bool a3)
    {
        if (a3) {
            this->m_flags |= a2;
        } else {
            this->m_flags &= ~a2;
        }
    }

    float sub_55ED50() const;

    float sub_55ED30() const;

    void override(Float a2, Float a3, Float a4);

    void update(Float a2);

    void set_id(device_id_t a2);

    void set_trigger_type(int a2);

    void set_control(game_control_t a2);

    void set_primary(const game_button &a2);

    void set_modifier(const game_button &a2);

    void clear();

    bool is_pressed() const;

    bool is_triggered() const;
};

extern void game_button_patch();
