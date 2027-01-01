#pragma once

#include "float.hpp"
#include "simple_timer.h"
#include "variable.h"

struct entity;

struct traffic_signal_mgr {
    traffic_signal_mgr();

    static void frame_advance(Float a1);

    static void switch_to_next_state();

    static void add_traffic_light(entity *a1, bool a2);

    static simple_timer &m_state_timer;
};
