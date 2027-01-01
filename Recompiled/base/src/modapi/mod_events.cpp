#include "mod_events.h"

#include "save_lineage.h"
#include "usm_mod_api.h"

#include "modern/controller_ini.h"

#include "utility.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

struct listener_t {
    int order;
    usm_event_fn function;
    void *user;
};

std::vector<listener_t> g_listeners[USM_EVENT_COUNT];

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

uint32_t call_target(uint32_t address)
{
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + mem<uint32_t>(address + 1) : 0;
}

constexpr uint32_t STEP = 0x005D70B8;     // game::frame_advance in the loop of the game
constexpr uint32_t PICTURE = 0x0076E999;  // last call before EndScene
constexpr uint32_t AFTER_LOAD = 0x0057F51C;
constexpr uint32_t AFTER_SAVE = 0x0057D56F;

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
using method_t = int(__fastcall *)(void *, void *);
step_t g_step = nullptr;
void(__cdecl *g_picture)() = nullptr;
method_t g_after_load = nullptr;
method_t g_after_save = nullptr;

bool g_loaded = false;
bool g_saved = false;
bool g_level = false;
bool g_menu = false;
bool g_held = false;

uint32_t game() { return mem<uint32_t>(0x009682E0); }

int __fastcall after_load(void *self, void *)
{
    g_loaded = true;
    return g_after_load(self, nullptr);
}

int __fastcall after_save(void *self, void *)
{
    g_saved = true;
    return g_after_save(self, nullptr);
}

save_lineage::list g_saves;

std::string saves_path() { return modern_ini::exe_dir() + "usm_saves.txt"; }

void read_saves()
{
    if (FILE *file = std::fopen(saves_path().c_str(), "rb")) {
        std::string text(64 * 1024, '\0');
        text.resize(std::fread(text.data(), 1, text.size(), file));
        std::fclose(file);
        g_saves.read(text);
    }
}

void write_saves()
{
    const auto fresh = saves_path() + ".new";
    const auto text = g_saves.text();
    if (FILE *file = std::fopen(fresh.c_str(), "wb")) {
        const bool complete = std::fwrite(text.data(), 1, text.size(), file) == text.size();
        if (std::fclose(file) == 0 && complete) {
            MoveFileExA(fresh.c_str(), saves_path().c_str(), MOVEFILE_REPLACE_EXISTING);
        }
    }
}

bool read_mark(int slot, save_lineage::mark_t &mark)
{
    const auto manager = game() != 0 ? mem<uint32_t>(game() + 0xC0) : 0;
    if (manager == 0 || slot < 0 || slot > 2 || !mem<bool>(manager + 0x4BC + static_cast<uint32_t>(slot))) {
        return false;
    }
    std::memcpy(mark.data(), reinterpret_cast<const void *>(manager + 0x28C + static_cast<uint32_t>(slot) * 0x3C), sizeof(mark));
    return mark != save_lineage::mark_t{};
}

struct {
    int slot = -1;
    save_lineage::mark_t mark{};
    save_lineage::found how{};
} g_looked;  // the answer for a savegame that was not known when somebody asked first

uint32_t look(int slot)
{
    save_lineage::mark_t mark;
    if (!read_mark(slot, mark)) {
        return 0;
    }
    const auto answer = g_saves.look(slot, mark, !g_held);
    if (answer.how != save_lineage::found::exact && !g_held) {
        g_looked = {slot, mark, answer.how};
        write_saves();
    }
    return answer.id;
}

// The slot is only right after the function of the game has finished, so it is read with the next step.
void send_savegame(bool &flag, uint32_t event)
{
    if (!flag) {
        return;
    }
    flag = false;
    if (g_held) {
        return;
    }
    const auto manager = mem<uint32_t>(game() + 0xC0);
    usm_event_save data{};
    data.slot = manager != 0 ? mem<int32_t>(manager + 0x4B8) : -1;
    if (data.slot >= 0 && data.slot < 3) {
        std::memcpy(data.mark, reinterpret_cast<const void *>(manager + 0x28C + static_cast<uint32_t>(data.slot) * 0x3C), sizeof(data.mark));
        save_lineage::mark_t mark;
        std::copy(std::begin(data.mark), std::end(data.mark), mark.begin());
        data.known = 2;
        if (event == USM_EVENT_SAVE_LOADED) {
            look(data.slot);
            auto found = g_saves.loaded(data.slot, mark);
            if (g_looked.slot == data.slot && g_looked.mark == mark) {
                found = g_looked.how;
                g_looked.slot = -1;
            }
            data.known = found == save_lineage::found::exact ? 2 : found == save_lineage::found::continued ? 1 : 0;
        } else {
            g_saves.saved(data.slot, mark);
        }
        if (event == USM_EVENT_SAVE_WRITTEN || data.known != 2) {
            write_saves();
        }
        data.playthrough = g_saves.current();
        mod_events::send(event, &data);
    }
}

void follow(bool &before, bool now, uint32_t on, uint32_t off)
{
    if (before != now) {
        before = now;
        mod_events::send(now ? on : off);
    }
}

void __fastcall step(uint32_t self, uint32_t, float seconds)
{
    g_step(self, 0, seconds);
    if (game() == 0) {
        return;
    }
    const auto front_end = mem<uint32_t>(0x00937B20);
    follow(g_level, mem<bool>(game() + 0x4D), USM_EVENT_LEVEL_LOADED, USM_EVENT_LEVEL_UNLOADED);
    const bool menu_before = g_menu;
    follow(g_menu, front_end != 0 && reinterpret_cast<bool(__fastcall *)(uint32_t, uint32_t)>(0x0060C230)(front_end, 0), USM_EVENT_MENU_OPENED,
           USM_EVENT_MENU_CLOSED);
    // Every savegame gets its number as early as possible: before a new game takes its slot
    if (g_menu && !g_held) {
        static DWORD s_next = 0;
        if (const auto now = GetTickCount(); static_cast<int>(now - s_next) >= 0) {
            s_next = now + 500;
            for (int slot = 0; slot < 3; ++slot) {
                look(slot);
            }
        }
    }
    if (menu_before && !g_menu && !g_loaded) {
        g_saves.started();  // a savegame that is loaded sets its number afterwards
    }
    send_savegame(g_loaded, USM_EVENT_SAVE_LOADED);
    send_savegame(g_saved, USM_EVENT_SAVE_WRITTEN);
    const usm_event_step data{seconds};
    mod_events::send(USM_EVENT_STEP, &data);
}

void __cdecl picture()
{
    g_picture();
    mod_events::send(USM_EVENT_PICTURE);
}

}  // namespace

namespace mod_events {

bool subscribe(uint32_t event, int order, usm_event_fn function, void *user, const char *)
{
    if (event == 0 || event >= USM_EVENT_COUNT || function == nullptr) {
        return false;
    }
    auto &list = g_listeners[event];
    const auto place = std::find_if(list.begin(), list.end(), [order](const listener_t &l) { return l.order > order; });
    list.insert(place, {order, function, user});
    return true;
}

void send(uint32_t event, const void *data)
{
    for (size_t i = 0; i < g_listeners[event].size(); ++i) {  // one of them may add another one
        const auto listener = g_listeners[event][i];
        listener.function(listener.user, data);
    }
}

void texts(usm_texts_kind kind, const char **lines, int count)
{
    if (lines != nullptr && count > 0) {
        const usm_event_texts data{static_cast<uint32_t>(kind), count, lines};
        send(USM_EVENT_TEXTS, &data);
    }
}

uint32_t playthrough_of(int slot)
{
    return look(slot);
}

uint32_t playthrough_saved(int slot)
{
    save_lineage::mark_t mark;
    if (g_held || !read_mark(slot, mark)) {
        return 0;
    }
    g_saves.saved(slot, mark);
    write_saves();
    return g_saves.current();
}

uint32_t first_playthrough_of(int slot)
{
    return g_saves.first(slot);
}

void hold_savegames(bool on)
{
    g_held = on;
}

void patch()
{
    if (call_target(STEP) == 0 || call_target(PICTURE) == 0 || call_target(AFTER_LOAD) == 0 || call_target(AFTER_SAVE) == 0) {
        return;
    }
    read_saves();
    g_step = reinterpret_cast<step_t>(call_target(STEP));
    g_picture = reinterpret_cast<void(__cdecl *)()>(call_target(PICTURE));
    g_after_load = reinterpret_cast<method_t>(call_target(AFTER_LOAD));
    g_after_save = reinterpret_cast<method_t>(call_target(AFTER_SAVE));
    REDIRECT(STEP, step);
    REDIRECT(PICTURE, picture);
    REDIRECT(AFTER_LOAD, after_load);
    REDIRECT(AFTER_SAVE, after_save);
}

}  // namespace mod_events
