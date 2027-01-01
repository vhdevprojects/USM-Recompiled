#pragma once

#include "float.hpp"

namespace ambient_audio_manager {

extern void create_inst();

extern void delete_inst();

extern void frame_advance(Float a1);

extern void reset();
}  // namespace ambient_audio_manager
