#include "pad_reports.h"

#include <algorithm>
#include <cstring>

bool sony_identify(uint16_t vendor, uint16_t product, sony_model &model)
{
    if (vendor != 0x054C) {
        return false;
    }

    switch (product) {
    case 0x05C4:  // DualShock 4
    case 0x09CC:  // DualShock 4 (CUH-ZCT2)
    case 0x0BA0:  // wireless adaptor
        model = sony_model::dualshock4;
        return true;
    case 0x0CE6:  // DualSense
    case 0x0DF2:  // DualSense Edge
        model = sony_model::dualsense;
        return true;
    default:
        return false;
    }
}

static float stick_axis(uint8_t value)
{
    return std::clamp((static_cast<float>(value) - 128.0f) / 127.0f, -1.0f, 1.0f);
}

static float trigger_axis(uint8_t value)
{
    return static_cast<float>(value) / 255.0f;
}

static uint32_t face_buttons(uint8_t value)
{
    static constexpr uint32_t HAT[16]{PAD_UP,
                                      PAD_UP | PAD_RIGHT,
                                      PAD_RIGHT,
                                      PAD_RIGHT | PAD_DOWN,
                                      PAD_DOWN,
                                      PAD_DOWN | PAD_LEFT,
                                      PAD_LEFT,
                                      PAD_LEFT | PAD_UP};

    uint32_t result = HAT[value & 0x0F];
    result |= (value & 0x10) != 0 ? PAD_SQUARE : 0u;
    result |= (value & 0x20) != 0 ? PAD_CROSS : 0u;
    result |= (value & 0x40) != 0 ? PAD_CIRCLE : 0u;
    result |= (value & 0x80) != 0 ? PAD_TRIANGLE : 0u;
    return result;
}

static uint32_t shoulder_buttons(uint8_t value)
{
    // 0x04 and 0x08 are the digital variants of the triggers
    uint32_t result = 0;
    result |= (value & 0x01) != 0 ? PAD_L1 : 0u;
    result |= (value & 0x02) != 0 ? PAD_R1 : 0u;
    result |= (value & 0x10) != 0 ? PAD_BACK : 0u;
    result |= (value & 0x20) != 0 ? PAD_START : 0u;
    result |= (value & 0x40) != 0 ? PAD_L3 : 0u;
    result |= (value & 0x80) != 0 ? PAD_R3 : 0u;
    return result;
}

static uint32_t extra_buttons(uint8_t value)
{
    uint32_t result = 0;
    result |= (value & 0x01) != 0 ? PAD_GUIDE : 0u;
    result |= (value & 0x02) != 0 ? PAD_TOUCH : 0u;
    return result;
}

bool sony_parse_report(sony_model model, bool bluetooth, const uint8_t *data, size_t size, pad_state &out)
{
    if (size < 10) {
        return false;
    }

    const uint8_t *body = nullptr;
    bool dualsense_layout = false;  // triggers in front of the buttons
    if (data[0] == 0x01) {
        body = data + 1;
        // The simple Bluetooth report of the DualSense has the layout of the DualShock 4.
        dualsense_layout = model == sony_model::dualsense && !bluetooth;
    } else if (model == sony_model::dualsense && bluetooth && data[0] == 0x31) {
        body = data + 2;
        dualsense_layout = true;
    } else if (model == sony_model::dualshock4 && bluetooth && data[0] == 0x11) {
        body = data + 3;
    } else {
        return false;
    }

    if (static_cast<size_t>(body - data) + (dualsense_layout ? 10 : 9) > size) {
        return false;
    }

    out = {};
    out.lx = stick_axis(body[0]);
    out.ly = -stick_axis(body[1]);
    out.rx = stick_axis(body[2]);
    out.ry = -stick_axis(body[3]);
    if (dualsense_layout) {
        out.l2 = trigger_axis(body[4]);
        out.r2 = trigger_axis(body[5]);
        out.buttons = face_buttons(body[7]) | shoulder_buttons(body[8]) | extra_buttons(body[9]);
    } else {
        out.buttons = face_buttons(body[4]) | shoulder_buttons(body[5]) | extra_buttons(body[6]);
        out.l2 = trigger_axis(body[7]);
        out.r2 = trigger_axis(body[8]);
    }

    return true;
}

uint32_t sony_crc32(uint8_t seed, const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    auto step = [&crc](uint8_t byte) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i) {
            crc = (crc >> 1) ^ ((crc & 1u) != 0 ? 0xEDB88320u : 0u);
        }
    };

    step(seed);
    for (size_t i = 0; i < size; ++i) {
        step(data[i]);
    }

    return ~crc;
}

static void append_crc(uint8_t *report)
{
    const uint32_t crc = sony_crc32(0xA2, report, 74);
    for (int i = 0; i < 4; ++i) {
        report[74 + i] = static_cast<uint8_t>(crc >> (8 * i));
    }
}

trigger_effect trigger_effect::resistance(int start, int strength)
{
    start = std::clamp(start, 0, 9);
    const auto level = static_cast<uint32_t>(std::clamp(strength, 1, 8) - 1);

    uint32_t zones = 0;
    uint32_t levels = 0;
    for (int i = start; i < 10; ++i) {
        zones |= 1u << i;
        levels |= level << (3 * i);
    }

    trigger_effect result{};
    result.data[0] = 0x21;
    result.data[1] = static_cast<uint8_t>(zones);
    result.data[2] = static_cast<uint8_t>(zones >> 8);
    for (int i = 0; i < 4; ++i) {
        result.data[3 + i] = static_cast<uint8_t>(levels >> (8 * i));
    }

    return result;
}

trigger_effect trigger_effect::click(int start, int end, int strength)
{
    start = std::clamp(start, 2, 7);
    end = std::clamp(end, start + 1, 8);
    const uint32_t zones = (1u << start) | (1u << end);

    trigger_effect result{};
    result.data[0] = 0x25;
    result.data[1] = static_cast<uint8_t>(zones);
    result.data[2] = static_cast<uint8_t>(zones >> 8);
    result.data[3] = static_cast<uint8_t>(std::clamp(strength, 1, 8) - 1);
    return result;
}

// Header of a DualSense report. Returns the 47 bytes shared by both connections.
static uint8_t *begin_dualsense(bool bluetooth, uint8_t sequence, uint8_t *out)
{
    std::memset(out, 0, 78);
    if (!bluetooth) {
        out[0] = 0x02;
        return out + 1;
    }

    out[0] = 0x31;
    out[1] = static_cast<uint8_t>((sequence & 0x0F) << 4);
    out[2] = 0x10;
    return out + 3;
}

static size_t finish_dualsense(bool bluetooth, uint8_t *out)
{
    if (!bluetooth) {
        return 48;
    }

    append_crc(out);
    return 78;
}

size_t sony_build_light_setup(bool bluetooth, uint8_t sequence, uint8_t *out)
{
    auto *body = begin_dualsense(bluetooth, sequence, out);
    body[38] = 0x02;  // light bar setup is valid
    body[41] = 0x02;  // fade out
    return finish_dualsense(bluetooth, out);
}

size_t sony_build_output(sony_model model, bool bluetooth, const pad_output &output, uint8_t sequence, uint8_t *out)
{
    if (model == sony_model::dualsense) {
        auto *body = begin_dualsense(bluetooth, sequence, out);
        // Haptics off and one of the two ways to run them like motors
        body[0] = 0x02;
        if (output.improved) {
            body[38] |= 0x04;
        } else {
            body[0] |= 0x01;
        }

        // The pad keeps a reduced motor power that another program has set, so it is always set back to full.
        body[1] |= 0x40;
        body[36] = 0;
        body[2] = output.weak;
        body[3] = output.strong;
        if (output.triggers) {
            body[0] |= 0x04 | 0x08;
            std::memcpy(body + 10, output.right.data, sizeof(output.right.data));
            std::memcpy(body + 21, output.left.data, sizeof(output.left.data));
        }

        if (output.light) {
            body[1] |= 0x04;
            body[44] = output.red;
            body[45] = output.green;
            body[46] = output.blue;
        }

        return finish_dualsense(bluetooth, out);
    }

    // DualShock 4: 0x01 motors, 0x02 light bar
    std::memset(out, 0, 78);
    uint8_t *body;
    if (bluetooth) {
        out[0] = 0x11;
        out[1] = 0xC0;
        body = out + 3;
    } else {
        out[0] = 0x05;
        body = out + 1;
    }

    body[0] = 0x01;
    body[3] = output.weak;
    body[4] = output.strong;
    if (output.light) {
        body[0] |= 0x02;
        body[5] = output.red;
        body[6] = output.green;
        body[7] = output.blue;
    }

    if (!bluetooth) {
        return 32;
    }

    append_crc(out);
    return 78;
}

size_t sony_build_rumble(sony_model model, bool bluetooth, uint8_t strong, uint8_t weak, uint8_t sequence, uint8_t *out)
{
    pad_output output{};
    output.strong = strong;
    output.weak = weak;
    return sony_build_output(model, bluetooth, output, sequence, out);
}
