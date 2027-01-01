// Health discs of a sensible size.
//
// With every new wave of a combat tour, and in the street crimes, the script of the mission lets a disc with a cross fall
// down on the hero (make_health_here). It takes the model of the tokens of the city for it, in full size: 3.3 m. Who stands
// still collects it at once and hardly sees it. Who moves away in that moment, for example with a finishing attack, has it
// standing in the middle of the fight, often right before the camera.
//
// All these scripts have the same routine and it is the only one that creates "tokens" by create_entity(str,str); the
// tokens of the city come from their own manager. So the disc gets its size right after it was made. The radius in which it is
// collected belongs to the script and stays.
#include "health_disc.h"

#include "controller_ini.h"

#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t CREATE_CALL = 0x005E0E3E;   // in the function behind create_entity(str,str)
constexpr uint32_t CREATE = 0x005E0A10;        // makes an entity out of its file
constexpr uint32_t SET_RENDER_SCALE = 0x004B8E10;
constexpr uint32_t TOKENS = 0x16AB71B4;        // hash of "tokens"

float g_size = 0.35f;

uint32_t __fastcall create(uint32_t manager, uint32_t, uint32_t kind, uint32_t name, const void *at, void *text, uint32_t flags, void *list)
{
    const auto made = reinterpret_cast<uint32_t(__fastcall *)(uint32_t, uint32_t, uint32_t, uint32_t, const void *, void *, uint32_t, void *)>(CREATE)(manager, 0, kind, name, at, text, flags, list);
    if (made != 0 && kind == TOKENS) {
        const float scale[3]{g_size, g_size, g_size};
        reinterpret_cast<void(__fastcall *)(uint32_t, uint32_t, const float *)>(SET_RENDER_SCALE)(made, 0, scale);
    }
    return made;
}

}  // namespace

void health_disc_patch()
{
    g_size = std::clamp(modern_ini::get_float("HealthDisc", "Size", 0.35f), 0.1f, 1.0f);
    if (g_size > 0.99f) {
        return;
    }
    // call 0x005E0A10, and the start of the function that sets the size
    const uint8_t call[]{0xE8, 0xCD, 0xFB, 0xFF, 0xFF, 0x8B, 0xF0};
    if (std::memcmp(reinterpret_cast<const void *>(CREATE_CALL), call, sizeof(call)) != 0) {
        std::printf("[HealthDisc] other program, left alone\n");
        return;
    }
    REDIRECT(CREATE_CALL, create);
}
