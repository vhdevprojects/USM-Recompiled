#pragma once

#include <cstddef>
#include <cstdint>

// Device independent gamepad state and the HID report formats of the Sony controllers.
// No dependency on the game, so it can be tested on its own.

enum pad_button : uint32_t {
    PAD_CROSS = 1u << 0,
    PAD_CIRCLE = 1u << 1,
    PAD_SQUARE = 1u << 2,
    PAD_TRIANGLE = 1u << 3,
    PAD_L1 = 1u << 4,
    PAD_R1 = 1u << 5,
    PAD_L3 = 1u << 6,
    PAD_R3 = 1u << 7,
    PAD_START = 1u << 8,
    PAD_BACK = 1u << 9,
    PAD_UP = 1u << 10,
    PAD_DOWN = 1u << 11,
    PAD_LEFT = 1u << 12,
    PAD_RIGHT = 1u << 13,
    PAD_GUIDE = 1u << 14,
    PAD_TOUCH = 1u << 15,
};

struct pad_state {
    uint32_t buttons = 0;
    float l2 = 0.0f;  // 0 .. 1
    float r2 = 0.0f;
    float lx = 0.0f;  // -1 .. 1, up and right are positive
    float ly = 0.0f;
    float rx = 0.0f;
    float ry = 0.0f;
};

enum class sony_model { dualshock4, dualsense };

extern bool sony_identify(uint16_t vendor, uint16_t product, sony_model &model);

extern bool sony_parse_report(sony_model model, bool bluetooth, const uint8_t *data, size_t size, pad_state &out);

// Returns the number of bytes written to out (at least 78 bytes large), strength is 0 .. 255.
extern size_t sony_build_rumble(sony_model model, bool bluetooth, uint8_t strong, uint8_t weak, uint8_t sequence,
                                uint8_t *out);

// Resistance of a DualSense trigger, the bytes as the pad expects them. Default: off.
struct trigger_effect {
    uint8_t data[11]{0x05};

    // Constant resistance from the position (0 .. 9) to the end, strength 1 .. 8
    static trigger_effect resistance(int start, int strength);

    // Pressure point that gives way: start 2 .. 7, end start + 1 .. 8, strength 1 .. 8
    static trigger_effect click(int start, int end, int strength);

    bool operator==(const trigger_effect &) const = default;
};

struct pad_output {
    uint8_t strong = 0;  // motors, 0 .. 255
    uint8_t weak = 0;
    bool triggers = false;  // false: leave the triggers alone
    trigger_effect left{};
    trigger_effect right{};
    bool light = false;  // false: leave the light bar alone
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    bool improved = false;  // DualSense: newer motor emulation (firmware from 2.24), softer and more precise

    bool operator==(const pad_output &) const = default;
};

// Complete output report, same buffer and result as sony_build_rumble.
extern size_t sony_build_output(sony_model model, bool bluetooth, const pad_output &output, uint8_t sequence,
                                uint8_t *out);

// DualSense: ends the light animation of the firmware. To be sent once before the first colour.
extern size_t sony_build_light_setup(bool bluetooth, uint8_t sequence, uint8_t *out);

extern uint32_t sony_crc32(uint8_t seed, const uint8_t *data, size_t size);
