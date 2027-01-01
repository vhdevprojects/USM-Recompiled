#pragma once

#include "float.hpp"

struct link_system {
    static bool use_link_system();

    static void send_command();

    static void frame_advance(Float);
};
