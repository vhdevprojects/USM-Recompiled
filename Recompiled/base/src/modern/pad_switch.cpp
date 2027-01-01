#include "pad_switch.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

// Reports to the pad
static constexpr uint8_t REPORT_COMMAND = 0x01;  // counter, vibration, subcommand
static constexpr uint8_t REPORT_RUMBLE = 0x10;   // counter, vibration
static constexpr uint8_t REPORT_USB = 0x80;      // only with a cable

// Reports from the pad
static constexpr uint8_t REPORT_REPLY = 0x21;
static constexpr uint8_t REPORT_FULL = 0x30;
static constexpr uint8_t REPORT_SIMPLE = 0x3F;
static constexpr uint8_t REPORT_USB_REPLY = 0x81;

static constexpr uint8_t COMMAND_MODE = 0x03;
static constexpr uint8_t COMMAND_READ = 0x10;
static constexpr uint8_t COMMAND_LIGHT = 0x30;
static constexpr uint8_t COMMAND_VIBRATION = 0x48;

static constexpr uint32_t FACTORY_ADDRESS = 0x603D;
static constexpr uint8_t FACTORY_SIZE = 18;
static constexpr uint32_t USER_ADDRESS = 0x8010;
static constexpr uint8_t USER_SIZE = 22;

static constexpr size_t BLUETOOTH_SIZE = 49;
static constexpr uint8_t NEUTRAL[4]{0x00, 0x01, 0x40, 0x40};

bool switch_identify(uint16_t vendor, uint16_t product)
{
    return vendor == 0x057E && product == 0x2009;
}

// Amplitude 0 .. 1 -> 0 .. 95 on the logarithmic scale of the pad. The scale itself goes up to 100, more than that is said
// to harm the motors.
static int rumble_level(float amplitude)
{
    amplitude = std::clamp(amplitude, 0.0f, 1.0f) * 0.9f;
    if (amplitude < 0.01f) {
        return 0;
    }

    // Below that nothing can be felt.
    amplitude = std::max(amplitude, 0.12f);
    const float level = amplitude > 0.23f ? std::log2(amplitude * 8.7f) * 32.0f : std::log2(amplitude * 17.0f) * 16.0f;
    return std::clamp(static_cast<int>(std::lround(level)), 0, 95);
}

void switch_encode_rumble(float strong, float weak, uint8_t (&out)[4])
{
    static constexpr int HIGH_FREQUENCY = 0x0074;
    static constexpr int LOW_FREQUENCY = 0x3D;

    const int high = rumble_level(weak);
    const int low = rumble_level(strong);
    if (high == 0 && low == 0) {
        std::memcpy(out, NEUTRAL, sizeof(NEUTRAL));
        return;
    }

    out[0] = static_cast<uint8_t>(HIGH_FREQUENCY & 0xFF);
    out[1] = static_cast<uint8_t>((high * 2) | (HIGH_FREQUENCY >> 8));
    out[2] = static_cast<uint8_t>(LOW_FREQUENCY | ((low & 1) != 0 ? 0x80 : 0));
    out[3] = static_cast<uint8_t>(0x40 + low / 2);
}

void switch_session::begin(bool bluetooth, double now)
{
    *this = {};
    m_bluetooth = bluetooth;
    m_last_full = now;
    go_to(bluetooth ? STEP_FACTORY : STEP_HANDSHAKE, now);
}

void switch_session::go_to(int step, double now)
{
    m_step = step;
    m_tries = 0;
    m_next_try = now;
}

size_t switch_session::subcommand(uint8_t id, const uint8_t *data, size_t size, uint8_t *out)
{
    out[0] = REPORT_COMMAND;
    out[1] = m_counter++ & 0x0F;
    std::memcpy(out + 2, NEUTRAL, 4);
    std::memcpy(out + 6, NEUTRAL, 4);
    out[10] = id;
    std::memcpy(out + 11, data, size);
    return m_bluetooth ? BLUETOOTH_SIZE : REPORT_SIZE;
}

size_t switch_session::next_report(double now, uint8_t strong, uint8_t weak, uint8_t *out)
{
    std::memset(out, 0, REPORT_SIZE);

    if (m_step == STEP_RUN) {
        // Another program may have changed the mode, and after the standby the pad starts anew.
        if (now - m_last_full > 2.0) {
            m_last_full = now;
            m_full_reports = false;
            go_to(m_bluetooth ? STEP_FACTORY : STEP_HANDSHAKE, now);
            return 0;
        }

        // The pad stops on its own after a moment, so a lasting vibration is repeated. The end is sent twice.
        const bool changed = strong != m_strong || weak != m_weak;
        const bool active = strong != 0 || weak != 0;
        if (now < m_next_rumble || (!changed && (m_repeat_rumble <= 0.0 || now < m_repeat_rumble))) {
            return 0;
        }

        m_strong = strong;
        m_weak = weak;
        m_next_rumble = now + (m_bluetooth ? 0.030 : 0.012);
        m_repeat_rumble = active || changed ? now + 0.050 : 0.0;

        uint8_t side[4];
        switch_encode_rumble(static_cast<float>(strong) / 255.0f, static_cast<float>(weak) / 255.0f, side);
        out[0] = REPORT_RUMBLE;
        out[1] = m_counter++ & 0x0F;
        std::memcpy(out + 2, side, 4);
        std::memcpy(out + 6, side, 4);
        return m_bluetooth ? BLUETOOTH_SIZE : REPORT_SIZE;
    }

    if (now < m_next_try) {
        return 0;
    }

    // Without an answer the next step follows anyway: copies of the pad do not know every command.
    static constexpr int TRIES = 4;
    if (m_tries >= TRIES || (m_step == STEP_USB_ONLY && m_tries > 0)) {
        go_to(m_step + 1, now);
        if (m_step == STEP_RUN) {
            m_last_full = now;
        }
        return 0;
    }

    ++m_tries;
    m_next_try = now + (m_step <= STEP_USB_ONLY ? 0.06 : 0.12);

    static constexpr uint8_t ON[]{0x01};
    static constexpr uint8_t FULL[]{REPORT_FULL};
    auto read = [&](uint32_t address, uint8_t size) {
        const uint8_t data[]{static_cast<uint8_t>(address), static_cast<uint8_t>(address >> 8), 0, 0, size};
        return subcommand(COMMAND_READ, data, sizeof(data), out);
    };

    switch (m_step) {
    case STEP_HANDSHAKE:
    case STEP_HANDSHAKE_2:
        out[0] = REPORT_USB;
        out[1] = 0x02;
        return REPORT_SIZE;
    case STEP_SPEED:
        out[0] = REPORT_USB;
        out[1] = 0x03;
        return REPORT_SIZE;
    case STEP_USB_ONLY:  // is never answered
        out[0] = REPORT_USB;
        out[1] = 0x04;
        return REPORT_SIZE;
    case STEP_FACTORY:
        return read(FACTORY_ADDRESS, FACTORY_SIZE);
    case STEP_USER:
        return read(USER_ADDRESS, USER_SIZE);
    case STEP_VIBRATION:
        return subcommand(COMMAND_VIBRATION, ON, sizeof(ON), out);
    case STEP_LIGHT:
        return subcommand(COMMAND_LIGHT, ON, sizeof(ON), out);
    default:
        return subcommand(COMMAND_MODE, FULL, sizeof(FULL), out);
    }
}

size_t switch_session::end_report(int step, uint8_t *out)
{
    std::memset(out, 0, REPORT_SIZE);
    if (step == 0) {
        out[0] = REPORT_RUMBLE;
        out[1] = m_counter++ & 0x0F;
        std::memcpy(out + 2, NEUTRAL, 4);
        std::memcpy(out + 6, NEUTRAL, 4);
        return m_bluetooth ? BLUETOOTH_SIZE : REPORT_SIZE;
    }

    if (step == 1 && m_bluetooth) {
        static constexpr uint8_t SIMPLE[]{REPORT_SIMPLE};
        return subcommand(COMMAND_MODE, SIMPLE, sizeof(SIMPLE), out);
    }

    if (step == 1) {
        out[0] = REPORT_USB;
        out[1] = 0x05;  // the pad may use Bluetooth again
        return REPORT_SIZE;
    }

    return 0;
}

// Two values of 12 bits in three bytes
static void unpack(const uint8_t *data, int &first, int &second)
{
    first = data[0] | (data[1] & 0x0F) << 8;
    second = data[1] >> 4 | data[2] << 4;
}

void switch_session::read_stick(const uint8_t *data, bool left)
{
    // left: above the centre, centre, below; right: centre, below, above
    int values[3][2];
    for (int i = 0; i < 3; ++i) {
        unpack(data + 3 * i, values[i][0], values[i][1]);
    }

    for (int i = 0; i < 2; ++i) {
        axis_t axis;
        axis.above = values[left ? 0 : 2][i];
        axis.center = values[left ? 1 : 0][i];
        axis.below = values[left ? 2 : 1][i];
        // An empty memory consists of ones.
        if (axis.center > 1000 && axis.center < 3100 && axis.below > 500 && axis.above > 500 && axis.below <= axis.center &&
            axis.center + axis.above <= 4095) {
            m_axes[(left ? 0 : 2) + i] = axis;
        }
    }
}

float switch_session::value(const axis_t &axis, int raw)
{
    const int distance = raw - axis.center;
    const int range = distance < 0 ? axis.below : axis.above;
    return std::clamp(static_cast<float>(distance) / static_cast<float>(range), -1.0f, 1.0f);
}

bool switch_session::parse(double now, const uint8_t *data, size_t size, bool labels, pad_state &out)
{
    // A is on the right, B below, Y on the left, X above.
    const uint32_t a = labels ? PAD_CROSS : PAD_CIRCLE;
    const uint32_t b = labels ? PAD_CIRCLE : PAD_CROSS;
    const uint32_t x = labels ? PAD_SQUARE : PAD_TRIANGLE;
    const uint32_t y = labels ? PAD_TRIANGLE : PAD_SQUARE;

    if (size < 2) {
        return false;
    }

    if (data[0] == REPORT_USB_REPLY) {
        const bool handshake = data[1] == 0x02 && (m_step == STEP_HANDSHAKE || m_step == STEP_HANDSHAKE_2);
        if (handshake || (data[1] == 0x03 && m_step == STEP_SPEED)) {
            go_to(m_step + 1, now);
        }

        return false;
    }

    if (data[0] == REPORT_SIMPLE) {
        if (size < 12) {
            return false;
        }

        static constexpr uint32_t HAT[16]{PAD_UP,   PAD_UP | PAD_RIGHT,  PAD_RIGHT, PAD_RIGHT | PAD_DOWN,
                                          PAD_DOWN, PAD_DOWN | PAD_LEFT, PAD_LEFT,  PAD_LEFT | PAD_UP};
        const uint32_t first[8]{b, a, y, x, PAD_L1, PAD_R1, 0, 0};
        static constexpr uint32_t SECOND[8]{PAD_BACK, PAD_START, PAD_L3, PAD_R3, PAD_GUIDE, PAD_TOUCH, 0, 0};
        out = {};
        for (int i = 0; i < 8; ++i) {
            out.buttons |= (data[1] >> i & 1) != 0 ? first[i] : 0u;
            out.buttons |= (data[2] >> i & 1) != 0 ? SECOND[i] : 0u;
        }

        out.buttons |= HAT[data[3] & 0x0F];
        out.l2 = (data[1] & 0x40) != 0 ? 1.0f : 0.0f;
        out.r2 = (data[1] & 0x80) != 0 ? 1.0f : 0.0f;
        auto axis = [&](int at) {
            return std::clamp(static_cast<float>((data[at] | data[at + 1] << 8) - 32768) / 32767.0f, -1.0f, 1.0f);
        };
        out.lx = axis(4);
        out.ly = -axis(6);
        out.rx = axis(8);
        out.ry = -axis(10);
        return true;
    }

    if ((data[0] != REPORT_FULL && data[0] != REPORT_REPLY) || size < 13) {
        return false;
    }

    if (data[0] == REPORT_REPLY && size >= 15) {
        static constexpr struct {
            int step;
            uint8_t id;
        } EXPECTED[]{{STEP_FACTORY, COMMAND_READ},
                     {STEP_USER, COMMAND_READ},
                     {STEP_VIBRATION, COMMAND_VIBRATION},
                     {STEP_LIGHT, COMMAND_LIGHT},
                     {STEP_MODE, COMMAND_MODE}};
        bool done = std::any_of(std::begin(EXPECTED), std::end(EXPECTED),
                                [&](const auto &e) { return e.step == m_step && e.id == data[14]; });
        if (done && data[14] == COMMAND_READ) {
            const uint32_t address = size >= 20 ? data[15] | static_cast<uint32_t>(data[16]) << 8 : 0;
            const uint8_t *memory = data + 20;
            if (address == FACTORY_ADDRESS && m_step == STEP_FACTORY && size >= 20u + FACTORY_SIZE) {
                read_stick(memory, true);
                read_stick(memory + 9, false);
            } else if (address == USER_ADDRESS && m_step == STEP_USER && size >= 20u + USER_SIZE) {
                // Made by the player on the console, marked with B2 A1
                if (memory[0] == 0xB2 && memory[1] == 0xA1) {
                    read_stick(memory + 2, true);
                }
                if (memory[11] == 0xB2 && memory[12] == 0xA1) {
                    read_stick(memory + 13, false);
                }
            } else {
                done = false;  // answer to an older request
            }
        }

        if (done) {
            go_to(m_step + 1, now);
            m_last_full = now;
        }
    }

    if (data[0] == REPORT_FULL) {
        m_last_full = now;
        m_full_reports = true;
    }

    const uint32_t right[8]{y, x, b, a, 0, 0, PAD_R1, 0};
    static constexpr uint32_t MIDDLE[8]{PAD_BACK, PAD_START, PAD_R3, PAD_L3, PAD_GUIDE, PAD_TOUCH, 0, 0};
    static constexpr uint32_t LEFT[8]{PAD_DOWN, PAD_UP, PAD_RIGHT, PAD_LEFT, 0, 0, PAD_L1, 0};
    out = {};
    for (int i = 0; i < 8; ++i) {
        out.buttons |= (data[3] >> i & 1) != 0 ? right[i] : 0u;
        out.buttons |= (data[4] >> i & 1) != 0 ? MIDDLE[i] : 0u;
        out.buttons |= (data[5] >> i & 1) != 0 ? LEFT[i] : 0u;
    }

    out.r2 = (data[3] & 0x80) != 0 ? 1.0f : 0.0f;
    out.l2 = (data[5] & 0x80) != 0 ? 1.0f : 0.0f;

    int raw[4];
    unpack(data + 6, raw[0], raw[1]);
    unpack(data + 9, raw[2], raw[3]);
    out.lx = value(m_axes[0], raw[0]);
    out.ly = value(m_axes[1], raw[1]);
    out.rx = value(m_axes[2], raw[2]);
    out.ry = value(m_axes[3], raw[3]);
    return true;
}
