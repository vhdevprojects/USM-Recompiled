// More loaded districts, streaming in the direction of movement, and no simplified buildings inside of
// loaded districts.
//
// The memory map of the amalgapak decides how many districts fit into memory (render.cpp raises it), but the
// game has several tables that are sized for exactly 8 districts. All of them are enlarged here. The patches
// of one feature are applied together or not at all, because half of them would corrupt memory.

#include "districts.h"

#include "entity_handle_manager.h"
#include "func_wrapper.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace {

constexpr float BOX_DISTANCE = 147.0f;
constexpr int TABLE_SIZE = 32;
constexpr size_t REGION_SIZE = 0x134;
constexpr int ENTITIES_ORIGINAL = 0x2800;
constexpr int ENTITIES_ENLARGED = 0x4000;  // a handle has 14 bits for the number of the slot
constexpr int SLOTS_WITHOUT_ENTITIES = 12;
constexpr uint32_t COLLISION_ROOTS = 0x0055BB7E;  // operand of push 12, the tree has 4 levels: 12 * 4^3 actors
constexpr int MAP_REGIONS = 12;

}  // namespace

// Referenced by the naked helpers below.
extern "C" {
[[gnu::used]] unsigned char *modern_districts_extra[DISTRICT_EXTRA_MAX]{};
[[gnu::used]] int modern_districts_extra_count = 0;
[[gnu::used]] float modern_districts_box_sq = 0.0f;
[[gnu::used]] float modern_districts_box_near_sq = BOX_DISTANCE * BOX_DISTANCE;
[[gnu::used]] float modern_districts_box_far_sq = BOX_DISTANCE * BOX_DISTANCE;
[[gnu::used]] float modern_districts_box_limit_sq = BOX_DISTANCE * BOX_DISTANCE;
void modern_districts_check_box(const float *box);
void modern_districts_add_extra(unsigned char *region);
}

namespace {

district_options g_options{};
void (*g_log)(const char *format, ...) = nullptr;

// Same layout as the original at 0x009222F8 (9 entries).
struct loaded_region {
    float min[3];
    float max[3];
    uint16_t index;  // 0xFFFF = free
    uint16_t pad;
};
static_assert(sizeof(loaded_region) == 0x1C);

loaded_region g_loaded_regions[TABLE_SIZE];
uint32_t g_proximity_stacks[TABLE_SIZE];

// Bounding boxes of the districts around the loaded ones, in blocks of four: max x, max z, min x, min z.
constexpr int MAX_BORDERS = 256;
alignas(16) float g_borders[MAX_BORDERS / 4][4][4];

const loaded_region *g_cache = nullptr;
int g_cache_size = 9;

uint8_t *region_at(uint32_t index)
{
    return var<uint8_t *>(0x0095C924) + index * REGION_SIZE;
}

uint32_t region_flags(const uint8_t *region)
{
    return *reinterpret_cast<const uint32_t *>(region + 0x50);
}

uint8_t *terrain()
{
    auto *world = var<uint8_t *>(0x0095C770);
    return (world == nullptr ? nullptr : *reinterpret_cast<uint8_t **>(world + 0x1AC));
}

// ---------------------------------------------------------------------------------------------
// Patches that belong together

struct patch_t {
    uint32_t address;
    uint8_t size;
    uint8_t before[16];
    uint8_t after[16];
};

struct patch_list {
    patch_t items[128];
    int count = 0;
    bool valid = true;

    void bytes(uint32_t address, const void *before, const void *after, size_t size)
    {
        if (count == static_cast<int>(std::size(items)) || size > sizeof(patch_t::before)) {
            valid = false;
            return;
        }

        auto &item = items[count++];
        item.address = address;
        item.size = static_cast<uint8_t>(size);
        std::memcpy(item.before, before, size);
        std::memcpy(item.after, after, size);
    }

    void value(uint32_t address, uint32_t before, uint32_t after)
    {
        this->bytes(address, &before, &after, 4);
    }

    void pointer(uint32_t address, uint32_t before, const void *after)
    {
        this->value(address, before, reinterpret_cast<uint32_t>(after));
    }

    // Changes the target of a CALL (E8) or JMP (E9).
    template <typename Func>
    void branch(uint32_t address, uint8_t opcode, uint32_t before, Func after)
    {
        uint8_t from[5]{opcode};
        uint8_t to[5]{opcode};
        const uint32_t rel_from = before - address - 5;
        const uint32_t rel_to = reinterpret_cast<uint32_t>(after) - address - 5;
        std::memcpy(from + 1, &rel_from, 4);
        std::memcpy(to + 1, &rel_to, 4);
        this->bytes(address, from, to, 5);
    }

    // Replaces instructions by a call and nops.
    template <typename Func>
    void call_instead(uint32_t address, std::initializer_list<uint8_t> before, Func after)
    {
        uint8_t to[16];
        std::memset(to, 0x90, sizeof(to));
        to[0] = 0xE8;
        const uint32_t rel = reinterpret_cast<uint32_t>(after) - address - 5;
        std::memcpy(to + 1, &rel, 4);
        this->bytes(address, before.begin(), to, before.size());
    }

    bool apply(const char *name)
    {
        for (int i = 0; i < count; ++i) {
            if (std::memcmp(reinterpret_cast<const void *>(items[i].address), items[i].before, items[i].size) != 0) {
                g_log("%s: unexpected bytes at 0x%08X, feature skipped", name, static_cast<unsigned>(items[i].address));
                valid = false;
            }
        }

        if (valid) {
            for (int i = 0; i < count; ++i) {
                std::memcpy(reinterpret_cast<void *>(items[i].address), items[i].after, items[i].size);
            }
        }

        return valid;
    }
};

// ---------------------------------------------------------------------------------------------
// Borders of the loaded area

// 0x0053B910. The original collects the neighbours in an array of 32 on the stack and writes to a buffer of
// that size; both overflow when more than 8 districts are loaded.
void build_borders()
{
    const uint8_t *found[MAX_BORDERS];
    int count = 0;
    auto *the_terrain = terrain();

    for (int i = 0; i < g_cache_size && the_terrain != nullptr; ++i) {
        if (g_cache[i].index == 0xFFFF) {
            continue;
        }

        const auto *region = region_at(g_cache[i].index);
        if ((region_flags(region) & 0x40100) != 0) {
            continue;
        }

        auto *const *regions = *reinterpret_cast<uint8_t ***>(the_terrain);
        const auto *it = *reinterpret_cast<uint16_t *const *>(region + 0x6C);
        const auto *end = *reinterpret_cast<uint16_t *const *>(region + 0x70);
        for (; it != nullptr && it != end; ++it) {
            const auto *neighbour = regions[*it];
            if ((region_flags(neighbour) & 0x40110) != 0 || count == MAX_BORDERS ||
                std::find(found, found + count, neighbour) != found + count) {
                continue;
            }

            float low[3];
            float high[3];
            THISCALL(0x0052C580, *reinterpret_cast<void *const *>(neighbour + 0x64), &low[0], &high[0]);

            auto &block = g_borders[count / 4];
            const int lane = count % 4;
            block[0][lane] = high[0] + 20.0f;
            block[1][lane] = high[2] + 20.0f;
            block[2][lane] = low[0] - 20.0f;
            block[3][lane] = low[2] - 20.0f;
            found[count++] = neighbour;
        }
    }

    const int blocks = (count + 3) / 4;
    for (; count < blocks * 4; ++count) {
        auto &block = g_borders[count / 4];
        const int lane = count % 4;
        block[0][lane] = block[1][lane] = -3.40282347e+38f;
        block[2][lane] = block[3][lane] = 3.40282347e+38f;
    }

    var<void *>(0x00921E44) = g_borders;
    var<int>(0x0095C2F4) = blocks;
}

// ---------------------------------------------------------------------------------------------
// Mission data of the districts

// mission_manager has room for 8 tables (+0x18) and the counter (+0x38) follows directly. All tables are kept
// here, the game sees those of the 8 nearest districts, which are the ones it would have loaded itself.
struct district_table {
    uint8_t *container;
    uint8_t *region;
    float distance;
};

district_table g_tables[TABLE_SIZE];
int g_table_count = 0;
void *g_table_owner = nullptr;
float g_hero_position[3]{};

// Distance from a point to the bounding box of a region: region in eax, position in esi, result in st(0)
[[gnu::naked, gnu::noipa]] float __cdecl region_distance(const uint8_t *, const float *)
{
    asm("push esi\n\t"
        "mov eax, dword ptr [esp + 8]\n\t"
        "mov esi, dword ptr [esp + 12]\n\t"
        "mov ecx, 0x0053A7A0\n\t"
        "call ecx\n\t"
        "pop esi\n\t"
        "ret");
}

bool is_forced_region(const uint8_t *region)
{
    auto *the_terrain = terrain();
    if (the_terrain == nullptr) {
        return false;
    }

    // std::list of regions that missions keep loaded
    auto *head = *reinterpret_cast<uint32_t **>(the_terrain + 0x84);
    if (head != nullptr) {
        for (auto *node = reinterpret_cast<uint32_t *>(head[0]); node != nullptr && node != head;
             node = reinterpret_cast<uint32_t *>(node[0])) {
            if (node[2] == reinterpret_cast<uint32_t>(region)) {
                return true;
            }
        }
    }

    return false;
}

void expose_nearest_tables(void *manager)
{
    auto *tables = reinterpret_cast<uint8_t **>(static_cast<uint8_t *>(manager) + 0x18);
    auto &count = *reinterpret_cast<int *>(static_cast<uint8_t *>(manager) + 0x38);

    if (g_table_count > DISTRICT_SLOTS_ORIGINAL) {
        for (int i = 0; i < g_table_count; ++i) {
            auto &table = g_tables[i];
            table.distance = (is_forced_region(table.region) ? -1.0f : region_distance(table.region, g_hero_position));
        }
        std::stable_sort(g_tables, g_tables + g_table_count, [](const district_table &a, const district_table &b) {
            return a.distance < b.distance;
        });
    }

    const int visible = std::min(g_table_count, DISTRICT_SLOTS_ORIGINAL);
    const auto is_visible = [visible](const uint8_t *container) {
        return std::any_of(g_tables, g_tables + visible, [container](const district_table &table) {
            return table.container == container;
        });
    };

    // The game sorts its array itself, so the order of the remaining ones is left alone.
    int kept = 0;
    for (int i = 0; i < std::min(count, DISTRICT_SLOTS_ORIGINAL); ++i) {
        if (is_visible(tables[i])) {
            tables[kept++] = tables[i];
        }
    }
    for (int i = 0; i < visible && kept < DISTRICT_SLOTS_ORIGINAL; ++i) {
        if (std::find(tables, tables + kept, g_tables[i].container) == tables + kept) {
            tables[kept++] = g_tables[i].container;
        }
    }
    count = kept;
}

// 0x005D1EE0
int __fastcall add_district_table(void *manager, void *, void *mash, uint8_t *region)
{
    if (manager != g_table_owner) {
        g_table_owner = manager;
        g_table_count = 0;
    }

    uint8_t *container = nullptr;
    CDECL_CALL(0x005E4020, &container, mash, 0, 0, 0, 0, 0, 0);
    *reinterpret_cast<uint8_t **>(container + 0x44) = region;

    if (g_table_count < TABLE_SIZE) {
        g_tables[g_table_count++] = {container, region, 0.0f};
    }
    expose_nearest_tables(manager);
    return 0;
}

// 0x005BB080
int __fastcall remove_district_table(void *manager, void *, uint8_t *region)
{
    if (manager == g_table_owner) {
        auto *end = std::remove_if(g_tables, g_tables + g_table_count, [region](const district_table &table) {
            return table.region == region;
        });
        g_table_count = static_cast<int>(end - g_tables);
        expose_nearest_tables(manager);
    }

    return 0;
}

// ---------------------------------------------------------------------------------------------
// Which districts to load

void log_streaming()
{
    static DWORD last = 0;
    const DWORD now = GetTickCount();
    if (now - last < 5000) {
        return;
    }
    last = now;

    int loaded = 0;
    for (int i = 0; i < g_cache_size; ++i) {
        loaded += (g_cache[i].index != 0xFFFF);
    }

    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    g_log("districts loaded: %d, borders: %d, free address space: %u MB",
          loaded,
          var<int>(0x0095C2F4) * 4,
          static_cast<unsigned>(status.ullAvailVirtual >> 20));

    // Fill level of the tables that are shared by all districts and cannot grow
    int entities = 0;
    if (const auto *slots = var<const uint32_t *>(0x0095A0D0); slots != nullptr) {
        for (int i = 0; i < MAX_ENTITIES; ++i) {
            entities += (slots[i * 2] != 0);
        }
    }

    int colliding = 0;
    if (const auto *tree = var<const uint32_t *>(0x0095D418); tree != nullptr) {
        for (int i = 0; i < 65; ++i) {
            colliding += std::popcount(tree[1 + i]);
        }
    }

    g_log("entities: %d of %d, collision tree: %d of %d, proximity blocks: %d and %d",
          entities,
          MAX_ENTITIES,
          colliding,
          var<uint8_t>(COLLISION_ROOTS) * 64,
          var<int>(0x009221D0),
          var<int>(0x009221F4));
}

// terrain::find_ideal_terrain_packs_internal (0x0054EC50) rates the districts by their distance to pos. The
// district of the hero and that of the camera are always first, whatever pos is.
struct ideal_pack {
    uint8_t *pack;
    float score;  // distance of the district
};

// A district that is loaded already stays as long as another one is not clearly nearer. Without this, two districts at
// the same distance take turns in the last slot. The packs that several districts share are left alone.
void prefer_loaded(void *result)
{
    auto *it = *reinterpret_cast<ideal_pack **>(static_cast<uint8_t *>(result) + 4);
    auto *end = *reinterpret_cast<ideal_pack **>(static_cast<uint8_t *>(result) + 8);
    auto *the_terrain = terrain();
    if (it == nullptr || the_terrain == nullptr) {
        return;
    }

    auto *const *regions = *reinterpret_cast<uint8_t ***>(the_terrain);
    const auto count = *reinterpret_cast<const uint32_t *>(the_terrain + 0x0C);
    for (; it != end; ++it) {
        const auto index = it->pack != nullptr ? *reinterpret_cast<const uint32_t *>(it->pack + 0x4C) : count;
        if (index >= count || !(it->score > 50.0f) || !(it->score < 1000.0f)) {
            continue;
        }
        const auto *region = regions[index];
        const auto *own = *reinterpret_cast<uint8_t *const *const *>(region + 0x10C);
        const auto *own_end = *reinterpret_cast<uint8_t *const *const *>(region + 0x110);
        if (own != nullptr && std::find(own, own_end, it->pack) != own_end && THISCALL(0x005320B0, it->pack) != 0) {
            it->score -= g_options.keep;
        }
    }
}

int __fastcall find_ideal_packs(void *self, void *, const float *pos, void *center, void *forced, void *result)
{
    static float last[3]{};
    static float shift[2]{};
    static LARGE_INTEGER last_time{};
    static LARGE_INTEGER frequency{};
    if (frequency.QuadPart == 0) {
        QueryPerformanceFrequency(&frequency);
    }

    float target[3] = {pos[0], pos[1], pos[2]};

    if (g_options.look_ahead > 0.0f) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        const float seconds = static_cast<float>(now.QuadPart - last_time.QuadPart) / static_cast<float>(frequency.QuadPart);
        const float dx = pos[0] - last[0];
        const float dz = pos[2] - last[2];
        const float moved = std::sqrt(dx * dx + dz * dz);

        // Called whenever the hero has moved by 4 m. Teleports and pauses do not count as movement.
        if (seconds > 1.0f || moved > 60.0f || !(seconds > 0.0f)) {
            shift[0] = shift[1] = 0.0f;
        } else if (seconds > 0.01f) {
            const float speed = moved / seconds;
            const float limit = std::min(40.0f + 8.0f * static_cast<float>(g_options.slots - DISTRICT_SLOTS_ORIGINAL),
                                         g_options.look_ahead_max);
            const float ahead = (speed > 8.0f && speed < 200.0f ? std::min(speed * g_options.look_ahead, limit) : 0.0f);
            const float scale = (moved > 0.01f ? ahead / moved : 0.0f);
            shift[0] = (shift[0] + dx * scale) * 0.5f;
            shift[1] = (shift[1] + dz * scale) * 0.5f;
        }

        std::copy_n(pos, 3, last);
        last_time = now;
        target[0] += shift[0];
        target[2] += shift[1];
    }

    if (g_options.slots > DISTRICT_SLOTS_ORIGINAL) {
        std::copy_n(pos, 3, g_hero_position);
        if (g_table_owner != nullptr && g_table_owner == var<void *>(0x00968518) &&
            g_table_count > DISTRICT_SLOTS_ORIGINAL) {
            expose_nearest_tables(g_table_owner);
        }
    }

    const int value = THISCALL(0x0054EC50, self, &target[0], center, forced, result);
    if (g_options.keep > 0.0f && center != nullptr) {
        prefer_loaded(result);
    }
    if (g_options.log) {
        log_streaming();
    }
    return value;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// Boxes of the simplified city

// Decides from which distance on a box may be drawn. box = { x, y, z, ... }
extern "C" void modern_districts_check_box(const float *box)
{
    modern_districts_box_limit_sq = modern_districts_box_near_sq;

    for (int i = 0; i < g_cache_size; ++i) {
        const auto &entry = g_cache[i];
        if (entry.index == 0xFFFF || box[0] < entry.min[0] || box[0] > entry.max[0] || box[2] < entry.min[2] ||
            box[2] > entry.max[2]) {
            continue;
        }

        const auto *region = region_at(entry.index);
        if ((region_flags(region) & 0x40110) != 0x10) {
            continue;  // not ready or an interior
        }

        // The districts are not aligned to the axes: test against the oriented box of the region.
        const float point[3] = {box[0], (entry.min[1] + entry.max[1]) * 0.5f, box[2]};
        const auto inside =
            static_cast<uint8_t>(THISCALL(0x0052C440, *reinterpret_cast<void *const *>(region + 0x64), &point[0], 1.0f));
        if (inside != 0) {
            modern_districts_box_limit_sq = modern_districts_box_far_sq;
            return;
        }
    }
}

// fcomp [0x008899E8] with the squared distance in st(0) and the box in esi. ecx is the loop counter. Two values
// stay on the register stack of the FPU, so it is saved for the function call.
[[gnu::naked, gnu::noipa]] static void compare_box_distance()
{
    asm("fst dword ptr [_modern_districts_box_sq]\n\t"
        "fcomp dword ptr [_modern_districts_box_far_sq]\n\t"
        "fnstsw ax\n\t"
        "test ah, 1\n\t"
        "jz 1f\n\t"
        "push ecx\n\t"
        "push edx\n\t"
        "sub esp, 108\n\t"
        "fnsave [esp]\n\t"
        "push esi\n\t"
        "call _modern_districts_check_box\n\t"
        "add esp, 4\n\t"
        "frstor [esp]\n\t"
        "add esp, 108\n\t"
        "pop edx\n\t"
        "pop ecx\n\t"
        "fld dword ptr [_modern_districts_box_sq]\n\t"
        "fcomp dword ptr [_modern_districts_box_limit_sq]\n\t"
        "ret\n"
        "1:\n\t"
        "fld dword ptr [_modern_districts_box_sq]\n\t"
        "fcomp dword ptr [_modern_districts_box_near_sq]\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------
// The spatial queries return their regions in a fixed_vector<region *, 15> without checking its size.

[[gnu::naked, gnu::noipa]] static void append_region_box()
{
    asm("mov ecx, dword ptr [ebx + 0x3C]\n\t"
        "cmp ecx, 15\n\t"
        "jae 1f\n\t"
        "mov dword ptr [ebx + ecx * 4], eax\n\t"
        "inc dword ptr [ebx + 0x3C]\n"
        "1:\n\t"
        "ret");
}

[[gnu::naked, gnu::noipa]] static void append_region_sphere()
{
    asm("mov edx, dword ptr [ebx + 0x3C]\n\t"
        "cmp edx, 15\n\t"
        "jae 1f\n\t"
        "mov dword ptr [ebx + edx * 4], ecx\n\t"
        "inc dword ptr [ebx + 0x3C]\n"
        "1:\n\t"
        "ret");
}

// The same district comes several times, once per cell of the grid.
extern "C" [[gnu::used]] void modern_districts_add_extra(unsigned char *region)
{
    auto &count = modern_districts_extra_count;
    if (count < DISTRICT_EXTRA_MAX &&
        std::find(modern_districts_extra, modern_districts_extra + count, region) == modern_districts_extra + count) {
        modern_districts_extra[count++] = region;
    }
}

// Visitor 0x0055F7A0 collects the loaded regions in view in an array of 9 on the stack of its caller.
[[gnu::naked, gnu::noipa]] static void append_visible_region()
{
    asm("cmp esi, 9\n\t"
        "jae 1f\n\t"
        "mov dword ptr [ecx + esi * 4 + 8], edi\n\t"
        "inc dword ptr [ecx + 4]\n\t"
        "ret\n"
        "1:\n\t"
        "pushad\n\t"
        "push edi\n\t"
        "call _modern_districts_add_extra\n\t"
        "add esp, 4\n\t"
        "popad\n\t"
        "ret");
}

// 0x0052A130 fills an array of 32 entries, its counter follows directly.
[[gnu::naked, gnu::noipa]] static void append_active_brain()
{
    asm("cmp edx, 32\n\t"
        "jae 1f\n\t"
        "mov dword ptr [edx * 4 + 0x0095CB50], ecx\n\t"
        "inc dword ptr [0x0095CBD0]\n"
        "1:\n\t"
        "ret");
}

// entity::add_me_to_region: an entity knows 2 + 7 regions, the counter follows directly. When the list is full,
// the entity is not added to the region either, because it would never be removed from it again.
[[gnu::naked, gnu::noipa]] static void append_entity_region()
{
    asm("mov edx, dword ptr [eax + 0x1C]\n\t"
        "cmp edx, 7\n\t"
        "jae 1f\n\t"
        "mov dword ptr [eax + edx * 4], edi\n\t"
        "inc dword ptr [eax + 0x1C]\n\t"
        "ret\n"
        "1:\n\t"
        "mov dword ptr [esp], 0x004F538B\n\t"
        "ret");
}

// The map in the HUD has room for 12 districts, but shows all loaded ones within 500 m. Keeps the nearest.
static void __cdecl find_map_regions(uint8_t **list, uint8_t *start, const float *pos, float radius, bool loaded_only)
{
    CDECL_CALL(0x00536FA0, list, start, pos, radius, loaded_only);

    auto &count = *reinterpret_cast<int *>(list + 30);
    if (count <= MAP_REGIONS) {
        return;
    }

    struct candidate {
        uint8_t *region;
        float distance;
    };
    candidate found[30];
    int found_count = 0;
    for (int i = 0; i < std::min(count, 30); ++i) {
        // loaded and not an interior, the game skips all others
        if (list[i] != nullptr && (region_flags(list[i]) & 0x40110) == 0x10) {
            found[found_count++] = {list[i], region_distance(list[i], pos)};
        }
    }
    std::stable_sort(found, found + found_count, [](const candidate &a, const candidate &b) {
        return a.distance < b.distance;
    });

    count = std::min(found_count, MAP_REGIONS);
    for (int i = 0; i < count; ++i) {
        list[i] = found[i].region;
    }
}

// ---------------------------------------------------------------------------------------------

// The table of all entities: 10240 slots, 8500 of them taken with 12 districts. Every place that checks a handle has the
// size built in.
static bool enlarge_entity_table()
{
    patch_list patches;
    const auto compare = [&patches](uint32_t address) {
        patches.bytes(address, "\x3D\x00\x28\x00\x00", "\x3D\x00\x40\x00\x00", 5);  // cmp eax, size
    };
    for (const uint32_t address : {0x004CCE4Fu, 0x004CCEF8u, 0x0053F375u, 0x0060155Fu, 0x0060158Fu, 0x006015BEu, 0x006015E3u,
                                   0x006044CCu, 0x0060524Au, 0x00605271u}) {
        compare(address);
    }
    for (uint32_t address = 0x0060160F; address <= 0x006023EF; address += 0x60) {
        compare(address);
    }
    for (uint32_t address = 0x00601643; address <= 0x006023C3; address += 0x60) {
        compare(address);
    }
    patches.bytes(0x004D0F20, "\x68\x00\x40\x01\x00", "\x68\x00\x00\x02\x00", 5);  // push size * 8
    if (var<void *>(0x0095A0D0) != nullptr || !patches.apply("DistrictSlots: table of the entities")) {
        return false;
    }

    MAX_ENTITIES = ENTITIES_ENLARGED;
    return true;
}

static bool enlarge_tables(int slots)
{
    // One spare entry as in the original (9 for 8 districts) and one more for the change of a district.
    const int size = slots + 2;

    for (auto &entry : g_loaded_regions) {
        entry = {{3.40282347e+38f, 3.40282347e+38f, 3.40282347e+38f},
                 {-3.40282347e+38f, -3.40282347e+38f, -3.40282347e+38f},
                 0xFFFF,
                 0};
    }

    patch_list patches;
    const auto *regions = reinterpret_cast<const uint8_t *>(g_loaded_regions);
    const auto *regions_end = reinterpret_cast<const uint8_t *>(g_loaded_regions + size);

    // Cache of the loaded regions
    for (const uint32_t operand : {0x00519A2Cu, 0x00519A4Eu, 0x00519A94u, 0x00519AE6u, 0x005401CBu}) {
        patches.pointer(operand, 0x00922310, regions + 0x18);
    }
    for (const uint32_t operand : {0x00519AA4u, 0x00540203u}) {
        patches.pointer(operand, 0x0092240C, regions_end + 0x18);
    }
    for (const uint32_t operand : {0x00519AB6u, 0x00540216u}) {
        patches.pointer(operand, 0x009222F8, regions);
    }
    patches.pointer(0x00519AFD, 0x00922304, regions + 0x0C);
    for (const uint32_t operand : {0x0052E9F3u, 0x00565CBFu}) {
        patches.pointer(operand, 0x00922300, regions + 0x08);
    }
    for (const uint32_t operand : {0x0052EB4Bu, 0x00565E1Bu}) {
        patches.pointer(operand, 0x009223FC, regions_end + 0x08);
    }
    patches.branch(0x00540243, 0xE9, 0x0053B910, build_borders);

    // Memory for the proximity maps, one per region
    for (const uint32_t operand : {0x005198D8u, 0x005198F3u, 0x0052E713u, 0x0052E72Du, 0x0052E73Du, 0x0053B861u,
                                   0x0053B8A9u, 0x005456CAu}) {
        patches.pointer(operand, 0x0095C928, g_proximity_stacks);
    }
    patches.value(0x00921E40, 8, static_cast<uint32_t>(size));

    // Entity lists, one per region: mov ebx, 9
    patches.value(0x0055544C, 9, static_cast<uint32_t>(size));

    patches.branch(0x0055C2E8, 0xE8, 0x005D1EE0, add_district_table);
    patches.branch(0x00552A63, 0xE8, 0x005BB080, remove_district_table);

    patches.call_instead(0x0052EB3D, {0x8B, 0x4B, 0x3C, 0x89, 0x04, 0x8B, 0xFF, 0x43, 0x3C}, append_region_box);
    patches.call_instead(0x00565E0D, {0x8B, 0x53, 0x3C, 0x89, 0x0C, 0x93, 0xFF, 0x43, 0x3C}, append_region_sphere);

    // fixed_pool of the bit vectors "legos rendered last frame", one per region: 8 entries and not allowed to
    // grow. The 9th district got a null pointer (0x0054FEC0).
    patches.value(0x009222E4, 8, static_cast<uint32_t>(size));
    patches.value(0x009222EC, 0, 1);

    // The only other pools that may not grow: 9 blocks each for the entries of the proximity maps
    patches.value(0x009221D4, 0, 1);
    patches.value(0x009221F8, 0, 1);

    // Tree of the colliding actors of all districts, there is no check for its 12 * 64 leaves. 24 * 64 need
    // 12 of the 16 KB scratch memory when the tree is sorted.
    patches.bytes(0x0055BB7B, "\x6A\x04\x6A\x0C", "\x6A\x04\x6A\x18", 4);

    patches.branch(0x00619729, 0xE8, 0x00536FA0, find_map_regions);
    patches.call_instead(0x0055F7CF, {0x89, 0x7C, 0xB1, 0x08, 0xFF, 0x41, 0x04}, append_visible_region);
    patches.call_instead(0x0052A167,
                         {0x89, 0x0C, 0x95, 0x50, 0xCB, 0x95, 0x00, 0xFF, 0x05, 0xD0, 0xCB, 0x95, 0x00},
                         append_active_brain);
    patches.call_instead(0x004F536E, {0x8B, 0x50, 0x1C, 0x89, 0x3C, 0x90, 0xFF, 0x40, 0x1C}, append_entity_region);

    if (!patches.apply("DistrictSlots")) {
        return false;
    }

    g_cache = g_loaded_regions;
    g_cache_size = size;
    return true;
}

int districts_patch(const district_options &options, void (*log)(const char *format, ...))
{
    g_options = options;
    g_options.slots = std::clamp(options.slots, DISTRICT_SLOTS_ORIGINAL, DISTRICT_SLOTS_MAX);
    g_log = log;
    g_cache = &var<loaded_region>(0x009222F8);
    static_assert(ENTITIES_ENLARGED > ENTITIES_ORIGINAL);
    if (g_options.slots > SLOTS_WITHOUT_ENTITIES && !enlarge_entity_table()) {
        g_log("DistrictSlots: limited to %d", SLOTS_WITHOUT_ENTITIES);
        g_options.slots = SLOTS_WITHOUT_ENTITIES;
    }

    if (g_options.slots > DISTRICT_SLOTS_ORIGINAL) {
        patch_list streaming;
        streaming.branch(0x00552E17, 0xE8, 0x0054EC50, find_ideal_packs);
        if (!streaming.apply("DistrictSlots") || !enlarge_tables(g_options.slots)) {
            g_options.slots = DISTRICT_SLOTS_ORIGINAL;
        }
    } else if (g_options.look_ahead > 0.0f || g_options.log) {
        patch_list streaming;
        streaming.branch(0x00552E17, 0xE8, 0x0054EC50, find_ideal_packs);
        streaming.apply("StreamLookAhead");
    }

    if (g_options.box_distance > BOX_DISTANCE + 1.0f) {
        modern_districts_box_far_sq = g_options.box_distance * g_options.box_distance;
        patch_list boxes;
        boxes.call_instead(0x00535549, {0xD8, 0x1D, 0xE8, 0x99, 0x88, 0x00}, compare_box_distance);
        boxes.apply("HideCityBoxes");
    }

    return g_options.slots;
}
