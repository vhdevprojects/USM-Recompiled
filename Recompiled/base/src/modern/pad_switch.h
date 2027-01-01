#pragma once

#include "pad_reports.h"

#include <cstddef>
#include <cstdint>

// Nintendo Switch Pro Controller: start sequence, input and vibration of its HID protocol.
// No dependency on the game or Windows, so it can be tested on its own. Not yet tested with a real pad.

extern bool switch_identify(uint16_t vendor, uint16_t product);

class switch_session
{
public:
    static constexpr size_t REPORT_SIZE = 64;

    void begin(bool bluetooth, double now);

    // Next report for the pad (buffer of REPORT_SIZE bytes), 0 = nothing to send. strong, weak: 0 .. 255
    size_t next_report(double now, uint8_t strong, uint8_t weak, uint8_t *out);

    // labels: false = buttons by place (B is where cross is), true = by name (A is cross as on an Xbox pad).
    // Returns true when out was filled.
    bool parse(double now, const uint8_t *data, size_t size, bool labels, pad_state &out);

    // Motors off and back to the state before begin(). step 0, 1, ... until 0 is returned
    size_t end_report(int step, uint8_t *out);

    // The start sequence is over and full reports arrive
    bool ready() const { return m_step == STEP_RUN && m_full_reports; }

private:
    enum step_t {
        STEP_HANDSHAKE,
        STEP_SPEED,
        STEP_HANDSHAKE_2,
        STEP_USB_ONLY,
        STEP_FACTORY,
        STEP_USER,
        STEP_VIBRATION,
        STEP_LIGHT,
        STEP_MODE,
        STEP_RUN,
    };

    struct axis_t {
        int center = 2048;
        int below = 1400;
        int above = 1400;
    };

    void go_to(int step, double now);
    size_t subcommand(uint8_t id, const uint8_t *data, size_t size, uint8_t *out);
    void read_stick(const uint8_t *data, bool left);
    static float value(const axis_t &axis, int raw);

    bool m_bluetooth = false;
    int m_step = STEP_HANDSHAKE;
    int m_tries = 0;
    double m_next_try = 0.0;
    double m_last_full = 0.0;
    bool m_full_reports = false;
    uint8_t m_counter = 0;
    axis_t m_axes[4]{};  // left x, y, right x, y

    double m_next_rumble = 0.0;
    double m_repeat_rumble = 0.0;
    uint8_t m_strong = 0;
    uint8_t m_weak = 0;
};

// Four bytes for one side of the pad, strengths 0 .. 1
extern void switch_encode_rumble(float strong, float weak, uint8_t (&out)[4]);
