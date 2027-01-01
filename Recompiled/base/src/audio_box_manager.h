#pragma once

#include "float.hpp"
#include "variable.h"

namespace audio_box_manager {
extern void create_inst();

extern void frame_advance(Float a1);

extern void delete_inst();
}  // namespace audio_box_manager

extern Var<int> s_holds;
