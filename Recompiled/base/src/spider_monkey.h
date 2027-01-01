#pragma once

#include "float.hpp"
#include "limited_timer.h"
#include "variable.h"

struct spider_monkey {
    spider_monkey();

    static float state_callback(int a1);

    static float delta_callback(int a1);

    static void on_level_load();

    static void on_level_unload();

    static void start();

    static void stop();

    static void render();

    static void frame_advance(Float a1);

    static bool is_running();

    static inline Var<bool> m_running{0x00959E60};

    static inline Var<float> m_ook_timer{0x00959E64};

    static inline Var<limited_timer> m_clock{0x00959FE4};

    static inline Var<float> m_runtime{0x00959E6C};

    static inline Var<int> m_runtime_text{0x00959E70};
    static inline Var<int> m_runtime_monkey_text{0x00959E74};

    static inline Var<float[120]> m_game_control_state{0x00959C58};

    static inline Var<float[120]> m_game_control_state_last_frame{0x00959A78};
};

extern void spider_monkey_patch();
