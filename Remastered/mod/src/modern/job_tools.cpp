#include "job_tools.h"

#include "controller.h"
#include "controller_ini.h"
#include "menu_shared.h"
#include "pad_names.h"
#include "rich_text.h"
#include "side_jobs_texts.h"

#include "../game.h"
#include "../mission_stack_manager.h"
#include "../mstring.h"
#include "../resource_key.h"
#include "../resource_manager.h"
#include "../resource_pack_slot.h"
#include "../resource_pack_streamer.h"
#include "../resource_partition.h"
#include "../string_hash.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <utility>

extern "C" {
extern float modern_render_fov;
extern float modern_render_aspect;
}

namespace job_tools {

namespace {

struct writer_t {
    SRWLOCK lock{};
    HANDLE wake = nullptr;
    bool failed = false;
    std::map<std::string, std::string> added;  // file -> text
    std::map<std::string, std::string> whole;
};
writer_t g_writer;
bool g_log = false;

void write_waiting()
{
    AcquireSRWLockExclusive(&g_writer.lock);
    const auto added = std::exchange(g_writer.added, {});
    const auto whole = std::exchange(g_writer.whole, {});
    ReleaseSRWLockExclusive(&g_writer.lock);

    static const std::string dir = modern_ini::exe_dir();
    for (const auto &[name, text] : added) {
        if (FILE *file = std::fopen((dir + name).c_str(), "a")) {
            std::fwrite(text.data(), 1, text.size(), file);
            std::fclose(file);
        }
    }
    for (const auto &[name, text] : whole) {
        const auto path = dir + name;
        const auto fresh = path + ".new";
        if (FILE *file = std::fopen(fresh.c_str(), "w")) {
            const bool complete = std::fwrite(text.data(), 1, text.size(), file) == text.size();
            if (std::fclose(file) == 0 && complete) {
                MoveFileExA(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
        }
    }
}

DWORD WINAPI write_thread(void *)
{
    while (WaitForSingleObject(g_writer.wake, INFINITE) == WAIT_OBJECT_0) {
        write_waiting();
    }
    return 0;
}

void wake_writer()
{
    if (g_writer.wake == nullptr && !g_writer.failed) {
        g_writer.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        const HANDLE thread = (g_writer.wake != nullptr ? CreateThread(nullptr, 0, write_thread, nullptr, 0, nullptr) : nullptr);
        g_writer.failed = thread == nullptr;
        if (thread != nullptr) {
            CloseHandle(thread);
        }
    }
    if (g_writer.failed) {
        write_waiting();
    } else {
        SetEvent(g_writer.wake);
    }
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    va_list args;
    va_start(args, format);
    write_log("Jobs", format, args);
    va_end(args);
}

}  // namespace

void append_file(const char *name, const std::string &text)
{
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.added[name].append(text);
    ReleaseSRWLockExclusive(&g_writer.lock);
    wake_writer();
}

void replace_file(const char *name, std::string text)
{
    AcquireSRWLockExclusive(&g_writer.lock);
    g_writer.whole[name] = std::move(text);
    ReleaseSRWLockExclusive(&g_writer.lock);
    wake_writer();
}

void write_log(const char *section, const char *format, va_list args)
{
    char line[512];
    const int start = std::snprintf(line, sizeof(line), "%10lu [%s] ", GetTickCount(), section);
    std::vsnprintf(line + start, sizeof(line) - static_cast<size_t>(start), format, args);
    append_file("usm_modern.log", std::string{line} + "\n");
}

void log_shared()
{
    g_log = true;
}

// ---------------------------------------------------------------------------------------------
// Access to the game

float dot(vec3 a, vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

float length(vec3 a)
{
    return std::sqrt(dot(a, a));
}

float flat(vec3 a)
{
    return std::hypot(a.x, a.z);
}

int dice(int sides)
{
    return std::rand() % std::max(sides, 1);
}

float between(float low, float high)
{
    return low + (high - low) * static_cast<float>(dice(10001)) * 0.0001f;
}

uint32_t world()
{
    return var<uint32_t>(0x0095C770);
}

uint32_t hero()
{
    return world() != 0 && mem<int>(world() + 0x238) > 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

uint32_t matrix_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) & 0x10000000) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    return mem<uint32_t>(entity + 0x14);
}

vec3 position_of(uint32_t entity)
{
    return mem<vec3>(matrix_of(entity) + 0x30);
}

// Script variables, see crimes.cpp
float *variable(uint32_t pointer, uint32_t offset)
{
    const auto owner = var<uint32_t>(pointer);
    const auto block = owner == 0 ? 0 : mem<uint32_t>(owner + 4);
    return block == 0 ? nullptr : &mem<float>(block + offset);
}

static int shared(uint32_t offset)
{
    const auto *value = variable(0x00965EF0, offset);
    return value != nullptr ? static_cast<int>(*value) : -1;
}

static constexpr uint32_t MISSION_STATUS = 0x84;
static constexpr uint32_t ENABLE_EVENTS = 0x1FC;
static constexpr uint32_t NEXT_EVENT_TIME = 0x2E4;
static constexpr uint32_t TRICK_RACE_RUNNING = 0x378;
static constexpr uint32_t TOUR_ACTIVE = 0x630;

bool city_is_there()
{
    return variable(0x00965EEC, 0) != nullptr && variable(0x00965EF0, 0) != nullptr;
}

bool is_free_roam(uint32_t missions)
{
    return shared(MISSION_STATUS) == 0 && shared(ENABLE_EVENTS) == 1 && shared(TOUR_ACTIVE) == 0 && shared(TRICK_RACE_RUNNING) == 0 &&
           mem<uint8_t>(missions + 0x80) == 0 && mem<int>(missions + 0xF0) == -1 && mem<uint32_t>(missions + 0x3C) == 0 &&
           mem<uint32_t>(missions + 0x40) == 0 && hero() != 0;
}

// --- Rays

bool ray(vec3 from, vec3 to, hit_t &hit)
{
    if (var<uint32_t>(0x00960070) == 0 || var<uint32_t>(0x00960064) == 0) {
        return false;
    }
    uint32_t region = 0;
    uint32_t box = 0;
    hit.entity = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, var<uint32_t>(0x00960070), var<uint32_t>(0x00960064), &hit.point, &hit.normal, &region,
                       &hit.entity, &box, false);
}

bool ray_down(vec3 from, float depth, hit_t &hit)
{
    return ray(from, {from.x, from.y - depth, from.z}, hit);
}

bool is_free_between(vec3 from, vec3 to)
{
    hit_t hit;
    return !ray(from, to, hit);
}

bool is_flat(vec3 middle, float reach)
{
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * PI / 4;
        hit_t hit;
        if (!ray_down({middle.x + std::cos(angle) * reach, middle.y + 2, middle.z + std::sin(angle) * reach}, 4, hit) ||
            std::abs(hit.point.y - middle.y) > 0.3f) {
            return false;
        }
    }
    return true;
}

bool is_usable(vec3 position)
{
    const auto terrain = world() != 0 ? mem<uint32_t>(world() + 0x1AC) : 0;
    const auto region = terrain != 0 ? tcall<uint32_t>(0x0052DFF0, terrain, &position, 0u) : 0;
    if (region == 0 || (mem<uint32_t>(region + 0x50) & 0x10) == 0 || (mem<uint32_t>(region + 0x50) & 0x40101) != 0) {
        return false;  // not loaded, locked or an interior
    }
    const auto options = var<uint32_t>(0x0096858C);
    const bool limited = var<bool>(0x00921D78) && options != 0 && tcall<bool>(0x005B87E0, options, 0x7A);
    return !limited || ccall<uint32_t>(0x00532FF0, &position) != 0;
}

// --- Camera

bool get_camera(camera_t &c)
{
    const auto camera = var<uint32_t>(0x00959A70);
    if (camera == 0 || mem<uint32_t>(camera + 0x14) == 0) {
        return false;
    }
    const auto m = matrix_of(camera);
    c.right = mem<vec3>(m);
    c.up = mem<vec3>(m + 0x10);
    c.forward = mem<vec3>(m + 0x20);
    c.position = mem<vec3>(m + 0x30);
    const auto screen = ui::screen_size();
    const bool patched = std::abs(modern_render_fov - 1.0f) > 0.0001f || std::abs(modern_render_aspect - 1.0f) > 0.0001f;
    const float fov = patched ? modern_render_fov : var<float>(0x0095FC5C);
    c.tan_x = std::tan(std::clamp(fov, 0.1f, 3.0f) * 0.5f);
    c.tan_y = c.tan_x / (patched ? std::max(modern_render_aspect, 0.1f) : 4.0f / 3);
    return screen.x > 0;
}

bool project(const camera_t &c, vec3 point, vec2 &out)
{
    const auto way = point - c.position;
    const float z = dot(way, c.forward);
    out = {dot(way, c.right), dot(way, c.up)};
    if (z < 0.2f) {
        return false;
    }
    out = {out.x / (z * c.tan_x), out.y / (z * c.tan_y)};
    return true;
}

bool in_picture(vec3 point, float border)
{
    camera_t c;
    vec2 at;
    return get_camera(c) && project(c, point, at) && std::abs(at.x) < border && std::abs(at.y) < border + 0.2f;
}

// ---------------------------------------------------------------------------------------------
// Packs

static uint32_t stack_manager()
{
    return var<uint32_t>(0x0096851C);
}

bool stack_is_busy()
{
    return tcall<int>(0x005BB640, stack_manager()) != 0;
}

resource_pack_slot *slot_of(const char *pack)
{
    auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
    if (partition == nullptr) {
        return nullptr;
    }
    const string_hash wanted{pack};
    for (auto *slot : partition->get_pack_slots()) {
        if (slot != nullptr && slot->get_name_key().m_hash == wanted) {
            return slot;
        }
    }
    return nullptr;
}

bool any_pack(const packs_t &packs)
{
    return std::any_of(packs.begin(), packs.end(), [](const pack_t &p) { return p.pushed; });
}

pack_state load_packs(packs_t &packs)
{
    if (stack_is_busy()) {
        return pack_state::working;
    }
    for (auto &pack : packs) {
        if (pack.pushed || pack.skipped) {
            continue;
        }
        resource_pack_location location{};
        const resource_key key{string_hash{pack.name.c_str()}, RESOURCE_KEY_TYPE_PACK};
        auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
        if (partition == nullptr || slot_of(pack.name.c_str()) != nullptr ||
            !resource_manager::get_pack_file_stats(key, &location, nullptr, nullptr) ||
            !partition->has_room_for_slot(static_cast<int>(location.loc.m_size))) {
            log_line("pack %s: missing, in use or no room", pack.name.c_str());
            if (pack.optional) {
                pack.skipped = true;
                continue;
            }
            return pack_state::failed;
        }
        const mString name{pack.name.c_str()};
        reinterpret_cast<mission_stack_manager *>(stack_manager())->push_mission_pack(name, name, -1, false);
        pack.pushed = true;
        return pack_state::working;
    }
    for (const auto &pack : packs) {
        if (pack.skipped) {
            continue;
        }
        const auto *slot = slot_of(pack.name.c_str());
        if (slot == nullptr || !slot->is_pack_ready()) {
            log_line("pack %s was not loaded", pack.name.c_str());
            return pack_state::failed;
        }
    }
    return pack_state::done;
}

bool unload_packs(packs_t &packs)
{
    if (!any_pack(packs)) {
        packs.clear();
        return true;
    }
    if (stack_is_busy()) {
        return false;
    }
    for (auto pack = packs.rbegin(); pack != packs.rend(); ++pack) {
        if (!pack->pushed) {
            continue;
        }
        const auto *slot = slot_of(pack->name.c_str());
        if (slot == nullptr) {
            pack->pushed = false;
            continue;
        }
        const auto &slots = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION)->get_pack_slots();
        if (slots.empty() || slots.back() != slot) {
            static DWORD s_last = 0;
            if (GetTickCount() - s_last > 5000) {
                s_last = GetTickCount();
                log_line("something lies above %s, waiting", pack->name.c_str());
            }
            return false;
        }
        tcall<void>(0x005D22F0, stack_manager());
        pack->pushed = false;
        return false;
    }
    return false;
}

void unload_packs_now(packs_t &packs)
{
    auto *partition = resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
    for (int i = 0; i < 24 && any_pack(packs) && partition != nullptr; ++i) {
        partition->get_streamer()->flush(game::render_empty_list);
        unload_packs(packs);
    }
    if (partition != nullptr) {
        partition->get_streamer()->flush(game::render_empty_list);
    }
    if (any_pack(packs)) {
        log_line("a pack is left on the stack");
    }
    packs.clear();
}

bool mission_waits(void *missions, void *result)
{
    // Asked directly: crimes.cpp would think that one of its crimes starts. The game's own events have to wait.
    using get_script_t = bool(__fastcall *)(void *, void *, void *);
    auto *next = variable(0x00965EF0, NEXT_EVENT_TIME);
    const auto *clock = variable(0x00965EEC, 4);
    if (next == nullptr || clock == nullptr) {
        return false;
    }
    const auto address = reinterpret_cast<uint32_t>(missions);
    const auto forced = mem<uint8_t>(address + 0x80);
    const float old = *next;
    *next = *clock + 100000.0f;
    const bool found = reinterpret_cast<get_script_t>(0x005E13D0)(missions, nullptr, result);
    *next = std::max(old, *clock + 20);
    if (!found) {
        return false;
    }
    mem<uint8_t>(address + 0x80) = forced;
    const auto *name = mem<const char *>(reinterpret_cast<uint32_t>(result) + 8);
    if (name != nullptr && _strnicmp(name, "ca0", 3) == 0) {
        return false;  // only scenery (vendors, single passers-by and cars), it can wait until the job is over
    }
    log_line("%s wants to start", name != nullptr ? name : "a script");
    return true;
}

// ---------------------------------------------------------------------------------------------
// Figures and props

uint32_t find(uint32_t handle)
{
    return handle != 0 ? tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle)) : 0;
}

uint32_t create(const char *pack, const char *name, vec3 at)
{
    auto *slot = slot_of(pack);
    if (slot == nullptr || !slot->is_pack_ready()) {
        return 0;
    }
    const string_hash hash{name};
    resource_manager::push_resource_context(slot);
    uint32_t entity = 0;
    const resource_key key{hash, RESOURCE_KEY_TYPE_ENTITY};
    if (resource_manager::get_resource(key, nullptr, nullptr) != nullptr) {
        entity = tcall<uint32_t>(0x005E0D40, world() + 0x74, hash, 0x82000u);
    }
    resource_manager::pop_resource_context();
    if (entity == 0) {
        log_line("%s cannot be created", name);
        return 0;
    }
    const vec3 nowhere{-999, -999, -999};
    tcall<void>(0x0048C600, entity, &nowhere);
    const auto handle = mem<uint32_t>(entity + 0x1C);
    script_call{}.entity(handle).vector(at).run(SET_POSITION);
    if (std::strcmp(name, "itm_shopbaga") == 0) {
        // Six colours, without the lock another one in every picture
        script_call{}.entity(handle).number(static_cast<float>(dice(6))).run(IFL_LOCK);
    }
    return handle;
}

void remove(uint32_t &handle)
{
    if (const auto entity = find(handle); entity != 0) {
        if (mem<uint32_t>(entity + 0x20) != 0) {
            script_call{}.entity(handle).entity(0).run(SET_PARENT);
        }
        tcall<void>(0x005D6F70, world() + 0x74, entity);
    }
    handle = 0;
}

static void turn(actor_t &a)
{
    script_call{}.entity(a.handle).vector({std::sin(a.yaw), 0, std::cos(a.yaw)}).run(SET_XZ_FACING);
}

bool create(actor_t &a, const figure_kind &kind, vec3 ground, float yaw)
{
    a = {};
    a.kind = &kind;
    a.handle = create(kind.pack, kind.entity, {ground.x, ground.y + kind.soles, ground.z});
    if (a.handle == 0) {
        return false;
    }
    a.yaw = a.wanted_yaw = yaw;
    script_call{}.entity(a.handle).number(1).run(SET_IMMOBILE);
    turn(a);
    return true;
}

void play(actor_t &a, const char *animation, bool loop)
{
    a.wanted = animation;
    a.wanted_loop = loop;
}

// The way of ai_auditor::puppet_play_anim, one step per picture
void move(actor_t &a, float dt)
{
    if (a.handle == 0) {
        return;
    }
    if (const float off = std::remainder(a.wanted_yaw - a.yaw, 2 * PI); std::abs(off) > 0.05f) {
        a.yaw += std::clamp(off, -4 * dt, 4 * dt);
        turn(a);
    }

    if (a.stage == 0 && a.wanted != a.playing) {
        a.stage = a.in_service ? 1 : 2;
        a.again = false;
        a.tries = 0;
    }
    if (a.stage == 1) {
        if (!script_call{}.entity(a.handle).run(POP_MACHINE, a.again)) {
            a.again = true;
            return;
        }
        script_call{}.entity(a.handle).text("puppet_inode").text("puppet_generic_in_service").number(0).run(SET_PARAM_INT);
        a.in_service = false;
        a.again = false;
        a.stage = 2;
        return;
    }
    if (a.stage == 2) {
        if (a.wanted == nullptr) {  // back to its own behaviour
            a.playing = nullptr;
            a.stage = 0;
            return;
        }
        script_call call;
        if (!call.entity(a.handle).text("puppet_generic").run(PUSH_MACHINE, a.again)) {
            a.again = true;
            return;
        }
        a.again = false;
        if (call.result < 0.5f) {
            if (++a.tries > 60) {
                log_line("%s does not play %s", a.kind->entity, a.wanted);
                a.playing = a.wanted;
                a.stage = 0;
            }
            return;
        }
        const auto set = [&a](const char *name, const char *value) {
            script_call{}.entity(a.handle).text("puppet_inode").text(name).text(value).run(SET_PARAM_HASH);
        };
        script_call{}.entity(a.handle).text("puppet_inode").text("puppet_generic_in_service").number(1).run(SET_PARAM_INT);
        set("als_category", a.wanted);
        set("switch_state", a.wanted_loop ? "generic_play_anim_loop" : "generic_play_anim_once");
        a.in_service = true;
        a.playing = a.wanted;
        a.stage = 0;
    }
}

vec3 head_of(const actor_t &a)
{
    const auto entity = find(a.handle);
    return entity != 0 ? position_of(entity) + vec3{0, a.kind->head, 0} : vec3{};
}

// Some figures have no part for sounds (+0x38); the voice of the game (0x006D1504) uses it without a check and crashes
static bool can_speak(const actor_t &a)
{
    const auto figure = find(a.handle);
    return figure != 0 && mem<uint32_t>(figure + 0x38) != 0;
}

void say(const actor_t &a, const char *line)
{
    if (can_speak(a)) {
        script_call{}.entity(a.handle).text(line).number(0).number(2).run(SAY_FILE);
    }
}

void say_group(const actor_t &a, const char *group)
{
    if (can_speak(a)) {
        script_call{}.entity(a.handle).text(group).number(0).number(2).run(SAY_GAB);
    }
}

// ---------------------------------------------------------------------------------------------
// Keys

bool key_down(int key)
{
    return key != 0 && (GetAsyncKeyState(key) & 0x8000) != 0;
}

bool is_foreground()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

int parse_key(const std::string &text)
{
    if (text.empty()) {
        return 0;
    }
    if ((text[0] == 'F' || text[0] == 'f') && text.size() > 1) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    if (text.size() == 1 && std::isalpha(static_cast<unsigned char>(text[0])) != 0) {
        return std::toupper(static_cast<unsigned char>(text[0]));
    }
    return 0;
}

std::string key_name(int key)
{
    if (key >= VK_F1 && key <= VK_F24) {
        return "F" + std::to_string(key - VK_F1 + 1);
    }
    return std::string(1, static_cast<char>(key));
}

talk_keys read_talk_keys()
{
    talk_keys keys;
    keys.key = parse_key(modern_ini::get_string("SideJobs", "Key", "T"));
    keys.pad = modern_ini::get_string("SideJobs", "Pad", "dpad_up");
    if (keys.pad == "none" || keys.pad == "0") {
        keys.pad.clear();
    }
    return keys;
}

bool talk_is_down(const talk_keys &keys)
{
    return key_down(keys.key) || (!keys.pad.empty() && gamepad_button_down(keys.pad.c_str()));
}

// A pad symbol is drawn as a small word: the font of the game has none for the D-pad
std::string talk_name(const talk_keys &keys)
{
    gamepad_usage usage{};
    if (keys.pad.empty() || !gamepad_last_used(usage) || usage.idle_seconds > 20) {
        return key_name(keys.key);
    }
    return pad_button_name(keys.pad.c_str(), menu_shared::current_style(true));
}

// ---------------------------------------------------------------------------------------------
// Drawing

static std::vector<rich_text::paragraph> to_words(const char *text)
{
    std::vector<rich_text::paragraph> result(1);
    const std::string all = text;
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find(' ', at), all.size());
        if (end > at) {
            rich_text::piece piece;
            piece.text = all.substr(at, end - at);
            piece.space = !result[0].empty();
            result[0].push_back(piece);
        }
        at = end + 1;
    }
    return result;
}

vec2 to_screen(const ui::canvas &p, vec3 point, bool &inside, float &angle)
{
    camera_t c;
    vec2 at;
    if (!get_camera(c)) {
        inside = false;
        return {-1000, -1000};
    }
    const bool front = project(c, point, at);
    inside = front && std::abs(at.x) < 0.94f && std::abs(at.y) < 0.9f;
    angle = 0;
    if (!inside) {
        if (!front) {
            const auto way = point - c.position;
            at = {dot(way, c.right), std::min(dot(way, c.up), 0.0f)};
        }
        const float size = std::max(std::hypot(at.x, at.y), 0.001f);
        const float scale = std::min(0.88f / std::max(std::abs(at.x) / size, 0.001f), 0.72f / std::max(std::abs(at.y) / size, 0.001f));
        at = {at.x / size * scale, at.y / size * scale};
        angle = std::atan2(at.x, at.y);
    }
    return {(at.x * 0.5f + 0.5f) * p.width, (0.5f - at.y * 0.5f) * p.height};
}

ui::text_style over_picture(float size)
{
    return {size * 0.12f, ui::INK, ui::TILT, size * 0.04f};
}

// Comic burst with "!" above the head of the passer-by
static void draw_burst(ui::canvas &p, vec2 at, float size, uint32_t color, const char *text)
{
    constexpr int POINTS = 8;
    for (int layer = 0; layer < 3; ++layer) {
        const float r = size * (layer == 0 ? 1.28f : (layer == 1 ? 1.12f : 0.94f));
        const uint32_t c = layer == 0 ? ui::INK : (layer == 1 ? ui::PAPER : color);
        for (int i = 0; i < POINTS; ++i) {
            const float a = (static_cast<float>(i) + 0.5f) * 2 * PI / POINTS;
            p.symbol(ui::SYM_TRIANGLE, {at.x + std::sin(a) * r * 0.75f, at.y - std::cos(a) * r * 0.75f}, r * 0.42f, c, a);
        }
        p.disc(at, r * 0.8f, c);
    }
    p.text(ui::FONT_TEXT, text, at.x, at.y + size * 0.5f, size * 1.4f, ui::INK, 0.5f);
}

void draw_caller(ui::canvas &p, vec3 head, vec3 hero, float talk_distance, const std::string &key, const char *call)
{
    using namespace side_jobs_texts;
    const float u = p.u;
    const float d = length(head - hero);
    bool inside = false;
    float angle = 0;
    const auto at = to_screen(p, head + vec3{0, 0.35f, 0}, inside, angle);
    if (!inside || d > 130) {
        return;
    }
    const float size = std::clamp(420.0f / (d + 8), 13.0f, 30.0f) * u;
    const float bob = std::abs(std::sin(static_cast<float>(GetTickCount() % 100000) * 0.004f)) * size * 0.3f;
    draw_burst(p, {at.x, at.y - size * 1.4f - bob}, size, ui::YELLOW, "!");
    if (d < talk_distance) {
        const float kw = rich_text::key_width(p, key, 32 * u);
        const float w = kw + p.text_width(ui::FONT_TEXT, TALK.get(), 32 * u) + 46 * u;
        const float x = (p.width - w) * 0.5f;
        const float line = p.height - 190 * u;
        p.box(x, line - 40 * u, w, 56 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.88f));
        p.frame(x, line - 40 * u, w, 56 * u, ui::TILT, 5 * u, ui::INK);
        rich_text::draw_key(p, key, x + 18 * u, line, 32 * u);
        p.text(ui::FONT_TEXT, TALK.get(), x + 28 * u + kw, line, 32 * u, ui::PAPER);
    } else if (d < 40 && call != nullptr) {
        p.text(ui::FONT_TEXT, call, at.x, at.y - size * 3.0f - bob, 24 * u, ui::PAPER, 0.5f, over_picture(24 * u));
    }
}

void draw_target(ui::canvas &p, vec3 point, vec3 hero, uint32_t color, const char *label)
{
    const float u = p.u;
    bool inside = false;
    float angle = 0;
    const auto at = to_screen(p, point, inside, angle);
    const float d = length(point - hero);
    char text[24];
    std::snprintf(text, sizeof(text), "%d m", static_cast<int>(d));
    if (inside) {
        const float bob = std::sin(static_cast<float>(GetTickCount() % 100000) * 0.005f) * 4 * u;
        p.symbol(ui::SYM_GEM, {at.x, at.y - 22 * u + bob}, 19 * u, ui::INK);
        p.symbol(ui::SYM_GEM, {at.x, at.y - 22 * u + bob}, 14 * u, color);
        if (label != nullptr) {
            p.text(ui::FONT_TEXT, label, at.x, at.y - 52 * u + bob, 24 * u, ui::PAPER, 0.5f, over_picture(24 * u));
        }
    } else {
        p.symbol(ui::SYM_ARROW, at, 24 * u, ui::INK, angle);
        p.symbol(ui::SYM_ARROW, at, 18 * u, color, angle);
    }
    if (d > 6) {
        p.text(ui::FONT_NARROW, text, at.x, at.y + (inside ? 20 : 44) * u, 24 * u, ui::PAPER, 0.5f, over_picture(24 * u));
    }
}

void draw_ring(ui::canvas &p, vec3 point, float radius, uint32_t color)
{
    camera_t c;
    vec2 at;
    if (!get_camera(c) || !project(c, point, at) || std::abs(at.x) > 1.2f || std::abs(at.y) > 1.2f) {
        return;
    }
    const float u = p.u;
    const float z = std::max(dot(point - c.position, c.forward), 1.0f);
    const float r = std::clamp(radius / (z * c.tan_y) * 0.5f * p.height, 16 * u, 0.45f * p.height);
    const vec2 m{(at.x * 0.5f + 0.5f) * p.width, (0.5f - at.y * 0.5f) * p.height};
    p.disc(m, r + 4 * u, ui::with_alpha(ui::INK, 0.8f), r - 11 * u);
    p.disc(m, r, ui::with_alpha(color, 0.95f), r - 7 * u);
}

void draw_speech(ui::canvas &p, const char *name, const char *text, const std::string &key, float in)
{
    using namespace side_jobs_texts;
    const bool question = !key.empty();
    const float u = p.u;
    const float alpha = p.alpha;
    p.alpha = alpha * in;
    const float size = 30 * u;
    const float width = std::min(820 * u, p.width * 0.6f);
    const auto body = rich_text::arrange(p, to_words(text), size, width - 72 * u);
    const float h = body.height + (question ? 96 : 52) * u;
    const float x = (p.width - width) * 0.5f;
    const float y = p.height - 150 * u - h + (1 - in) * 40 * u;

    p.misprint(x, y, width, h, ui::TILT_LONG, 7 * u);
    p.panel(x, y, width, h, ui::TILT_LONG, ui::PAPER, false);
    // Tail of the balloon, points to the speaker
    p.symbol(ui::SYM_TRIANGLE, {p.width * 0.5f + 60 * u, y - 12 * u}, 20 * u, ui::INK);
    p.symbol(ui::SYM_TRIANGLE, {p.width * 0.5f + 60 * u, y - 5 * u}, 16 * u, ui::PAPER);
    rich_text::draw(p, body, x + 36 * u, y + 30 * u, ui::INK);

    const ui::text_style lean{0, ui::INK, ui::TILT, 1.5f * u};
    const float tag = p.text_width(ui::FONT_TEXT, name, 24 * u, 1.5f * u) + 32 * u;
    p.box(x + 18 * u, y - 14 * u, tag, 34 * u, ui::TILT, ui::RED);
    p.frame(x + 18 * u, y - 14 * u, tag, 34 * u, ui::TILT, 5 * u, ui::INK);
    p.text(ui::FONT_TEXT, name, x + 34 * u, y + 11 * u, 24 * u, ui::PAPER, 0, lean);

    if (question) {
        const float line = y + h - 26 * u;
        float at = x + 36 * u;
        rich_text::draw_key(p, key, at, line, 28 * u);
        at += rich_text::key_width(p, key, 28 * u) + 12 * u;
        p.text(ui::FONT_TEXT, ACCEPT.get(), at, line, 28 * u, ui::RED_DARK);
        p.text(ui::FONT_NARROW, WALK_AWAY.get(), x + width - 36 * u, line, 24 * u, 0xFF6A6480, 1);
    }
    p.alpha = alpha;
}

void draw_banner(ui::canvas &p, const banner_t &banner, float &y)
{
    const float u = p.u;
    const float alpha = p.alpha;
    const float in = std::clamp(banner.age * 5, 0.0f, 1.0f);
    p.alpha = alpha * std::min(in, std::clamp(banner.left * 3, 0.0f, 1.0f));
    const ui::text_style lean{0, ui::INK, ui::TILT, 1.5f * u};
    // A long text is broken into lines
    const float room = p.width * 0.56f;
    std::vector<std::string> lines(1);
    const auto paragraphs = to_words(banner.text);  // kept: a loop over a part of a temporary would read freed memory
    for (const auto &word : paragraphs[0]) {
        const auto longer = lines.back() + (lines.back().empty() ? "" : " ") + word.text;
        if (!lines.back().empty() && p.text_width(ui::FONT_TEXT, longer.c_str(), 25 * u) > room) {
            lines.push_back(word.text);
        } else {
            lines.back() = longer;
        }
    }
    float widest = 0;
    for (const auto &line : lines) {
        widest = std::max(widest, p.text_width(ui::FONT_TEXT, line.c_str(), 25 * u));
    }
    const float w = std::max({p.text_width(ui::FONT_TEXT, banner.title, 42 * u, 1.5f * u) + 90 * u, widest, 280 * u}) + 72 * u;
    const float h = (banner.text[0] == 0 ? 80 : 108 + 31 * static_cast<float>(lines.size() - 1)) * u;
    const float x = (p.width - w) * 0.5f + (1 - in) * (1 - in) * 80 * u;
    y += 22 * u;
    p.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.88f));
    p.keyline(x, y, w, h, ui::TILT);
    p.text(ui::FONT_TEXT, banner.title, x + w * 0.5f, y + 56 * u, 42 * u, banner.good ? ui::YELLOW : ui::MUTED, 0.5f, lean);
    for (size_t i = 0; i < lines.size(); ++i) {
        p.text(ui::FONT_TEXT, lines[i].c_str(), x + w * 0.5f, y + (90 + 31 * static_cast<float>(i)) * u, 25 * u, ui::PAPER, 0.5f);
    }
    const char *tag = side_jobs_texts::JOB.get();
    const float tw = p.text_width(ui::FONT_TEXT, tag, 22 * u, 1.5f * u) + 28 * u;
    p.box(x + 24 * u, y - 22 * u, tw, 29 * u, ui::TILT, banner.good ? 0xFF1E9E5A : ui::RED);
    p.frame(x + 24 * u, y - 22 * u, tw, 29 * u, ui::TILT, 5 * u, ui::INK);
    p.text(ui::FONT_TEXT, tag, x + 38 * u, y, 22 * u, ui::PAPER, 0, lean);
    p.alpha = alpha;
    y += h + 10 * u;
}

void draw_order(ui::canvas &p, const char *text, float left_seconds, float &y)
{
    const float u = p.u;
    const int left = std::max(static_cast<int>(std::ceil(left_seconds)), 0);
    char time[16];
    std::snprintf(time, sizeof(time), "%d:%02d", left / 60, left % 60);
    const float middle = p.width * 0.5f;
    const bool hurry = left_seconds < 15;
    const float size = 27 * u;
    const float clock = left_seconds < 0 ? 0 : 86 * u;
    const float w = p.text_width(ui::FONT_TEXT, text, size, 1 * u) + clock + 56 * u;
    const float x = middle - w * 0.5f;
    p.box(x, y, w, 44 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
    if (clock > 0) {
        p.box(x, y, clock, 44 * u, ui::TILT, hurry && (GetTickCount() / 300) % 2 == 0 ? ui::RED : ui::YELLOW);
    }
    p.frame(x, y, w, 44 * u, ui::TILT, 5 * u, ui::INK);
    const ui::text_style lean{0, ui::INK, ui::TILT, 1 * u};
    if (clock > 0) {
        p.text(ui::FONT_TEXT, time, x + clock * 0.5f, y + 32 * u, 28 * u, ui::INK, 0.5f, lean);
    }
    p.text(ui::FONT_TEXT, text, x + clock + 26 * u, y + 32 * u, size, ui::PAPER, 0, lean);
    y += 58 * u;
}

void draw_note(ui::canvas &p, const char *text, float &y)
{
    const float u = p.u;
    p.text(ui::FONT_TEXT, text, p.width * 0.5f, y + 14 * u, 25 * u, ui::PAPER, 0.5f, over_picture(25 * u));
    y += 30 * u;
}

// ---------------------------------------------------------------------------------------------
// Patches

uint32_t call_target(uint32_t address)
{
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), 4);
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + static_cast<uint32_t>(distance) : 0;
}

bool code_is_known()
{
    static constexpr struct {
        uint32_t address;
        uint8_t bytes[8];
    } CODE[] = {
        {0x005E0D40, {0x6A, 0xFF, 0x68, 0x83, 0x45, 0x83, 0x00, 0x64}}, {0x005D6F70, {0x56, 0x8B, 0x74, 0x24, 0x08, 0x8B, 0x06, 0x57}},
        {SET_POSITION, {0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5C, 0x24, 0x14}}, {SET_XZ_FACING, {0x83, 0xEC, 0x58, 0x53, 0x56, 0x57, 0x8B, 0x7C}},
        {SET_IMMOBILE, {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x88, 0x84, 0x01}}, {SET_PARENT, {0x53, 0x56, 0x8B, 0x74, 0x24, 0x0C, 0x8B, 0x8E}},
        {IFL_LOCK, {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x88, 0x84, 0x01}},
        {PUSH_MACHINE, {0x83, 0xEC, 0x10, 0x53, 0x56, 0x57, 0xC7, 0x44}}, {POP_MACHINE, {0x51, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x10, 0x8B}},
        {SET_PARAM_INT, {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x88, 0x84, 0x01}}, {SET_PARAM_HASH, {0x51, 0x8B, 0x44, 0x24, 0x08, 0x8B, 0x88, 0x84}},
        {0x005D22F0, {0x56, 0x57, 0x6A, 0x03, 0x8B, 0xF9, 0xE8, 0xA5}}, {0x005BB640, {0x83, 0x39, 0x00, 0x53, 0x0F, 0x94, 0xC3, 0xE8}},
        {0x00601660, {0x8B, 0x09, 0x85, 0xC9, 0x74, 0x20, 0x8B, 0xC1}}, {0x005C4DD0, {0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x8B, 0x84}},
        {0x0064D280, {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF}},
    };
    bool good = true;
    for (const auto &c : CODE) {
        // A jump at the start is one of our own versions.
        if (!modern_ini::bytes_match(c.address, c.bytes, sizeof(c.bytes)) && mem<uint8_t>(c.address) != 0xE9) {
            log_line("0x%08X: unexpected code", static_cast<unsigned>(c.address));
            good = false;
        }
    }
    return good;
}

}  // namespace job_tools
