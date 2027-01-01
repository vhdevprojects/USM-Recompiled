#include "vrr.h"

#include "controller_ini.h"
#include "settings_reload.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

enum class choice { automatic, on, off };

choice g_choice = choice::automatic;
bool g_active = false;
int g_rate = 0;  // Hz of the display in its present mode
int g_most = 0;  // pictures per second while VRR is used
DWORD g_checked = 0;
HMONITOR g_monitor = nullptr;
bool g_front = false;
std::string g_said;

enum class answer { unknown, disabled, enabled };

void log_line(const char *format, ...)
{
    char text[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (g_said == text) {
        return;
    }
    g_said = text;
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Vrr] %s\n", GetTickCount(), text);
        std::fclose(file);
    }
}

// NVIDIA's public interface (NVAPI): NvAPI_Disp_GetVRRInfo. Only reads
answer ask_nvidia(const char *display)
{
    using query_t = void *(__cdecl *)(uint32_t);
    using init_t = int(__cdecl *)();
    using id_t = int(__cdecl *)(const char *, uint32_t *);
    struct vrr_info {
        uint32_t version;
        uint32_t flags;  // bit 0: VRR is enabled for this display
        uint32_t reserved[4];
    };
    using vrr_t = int(__cdecl *)(uint32_t, vrr_info *);
    static id_t s_id = nullptr;
    static vrr_t s_vrr = nullptr;
    static bool s_tried = false;
    if (!s_tried) {
        s_tried = true;
        char path[MAX_PATH]{};
        const auto length = GetSystemDirectoryA(path, MAX_PATH - 16);
        if (length == 0 || length >= MAX_PATH - 16) {
            return answer::unknown;
        }
        std::strcat(path, "\\nvapi.dll");
        const auto module = LoadLibraryA(path);
        const auto query = module != nullptr ? reinterpret_cast<query_t>(reinterpret_cast<void *>(GetProcAddress(module, "nvapi_QueryInterface"))) : nullptr;
        const auto init = query != nullptr ? reinterpret_cast<init_t>(query(0x0150E828)) : nullptr;
        if (init != nullptr && init() == 0) {
            s_id = reinterpret_cast<id_t>(query(0xAE457190));
            s_vrr = reinterpret_cast<vrr_t>(query(0xDF8FDA57));
        }
    }
    uint32_t id = 0;
    vrr_info info{};
    info.version = sizeof(info) | 1u << 16;
    if (s_id == nullptr || s_vrr == nullptr || s_id(display, &id) != 0 || s_vrr(id, &info) != 0) {
        return answer::unknown;
    }
    return (info.flags & 1) != 0 ? answer::enabled : answer::disabled;
}

// What the display itself says it can do (EDID): FreeSync over HDMI, HDMI VRR or its plain range
std::string range_of(const char *display)
{
    DISPLAY_DEVICEA monitor{};
    monitor.cb = sizeof(monitor);
    for (DWORD i = 0;; ++i) {
        if (EnumDisplayDevicesA(display, i, &monitor, EDD_GET_DEVICE_INTERFACE_NAME) == 0) {
            return "no range";
        }
        if ((monitor.StateFlags & DISPLAY_DEVICE_ACTIVE) != 0) {
            break;
        }
    }
    // \\?\DISPLAY#MODEL#INSTANCE#{...}
    std::string path = std::strlen(monitor.DeviceID) > 4 ? monitor.DeviceID + 4 : "";
    if (const auto end = path.find("#{"); end != std::string::npos) {
        path.erase(end);
    }
    std::replace(path.begin(), path.end(), '#', '\\');
    path = "SYSTEM\\CurrentControlSet\\Enum\\" + path + "\\Device Parameters";
    uint8_t edid[1024]{};
    DWORD size = sizeof(edid);
    if (RegGetValueA(HKEY_LOCAL_MACHINE, path.c_str(), "EDID", RRF_RT_REG_BINARY, nullptr, edid, &size) != ERROR_SUCCESS || size < 128) {
        return "no range";
    }
    char text[80];
    std::string result;
    for (DWORD block = 128; block + 128 <= size; block += 128) {
        if (edid[block] != 2) {
            continue;
        }
        const DWORD end = block + std::min<DWORD>(edid[block + 2], 127);
        for (DWORD i = block + 4; i < end; i += (edid[i] & 31u) + 1) {
            const uint8_t *data = edid + i;
            const int length = data[0] & 31;
            if (data[0] >> 5 != 3 || length < 3 || i + static_cast<DWORD>(length) >= end) {
                continue;
            }
            const uint32_t vendor = data[1] | data[2] << 8 | data[3] << 16;
            if (vendor == 0xC45DD8 && length >= 10 && (data[9] & 63) != 0) {
                std::snprintf(text, sizeof(text), "HDMI VRR %d-%d Hz ", data[9] & 63, (data[9] >> 6) << 8 | data[10]);
                result += text;
            } else if (vendor == 0x00001A && length >= 7 && data[6] != 0) {
                std::snprintf(text, sizeof(text), "FreeSync %d-%d Hz ", data[6], data[7]);
                result += text;
            }
        }
    }
    if (result.empty()) {
        for (int i = 54; i < 126; i += 18) {
            if (edid[i] == 0 && edid[i + 1] == 0 && edid[i + 3] == 0xFD) {
                std::snprintf(text, sizeof(text), "a range of %d-%d Hz ", edid[i + 5], edid[i + 6] + ((edid[i + 4] & 2) != 0 ? 255 : 0));
                result = text;
            }
        }
    }
    if (result.empty()) {
        return "no range";
    }
    result.pop_back();
    return result;
}

// Common practice: at least 3 below the highest rate, more at high rates (138 of 144, 224 of 240)
int below(int rate)
{
    return rate - std::max(3, (rate * rate + 1800) / 3600);
}

void check()
{
    const auto window = var<HWND>(0x00971F98);
    g_monitor = MonitorFromWindow(window, window != nullptr ? MONITOR_DEFAULTTONEAREST : MONITOR_DEFAULTTOPRIMARY);
    MONITORINFOEXA info{};
    info.cbSize = sizeof(info);
    DEVMODEA mode{};
    mode.dmSize = sizeof(mode);
    g_active = false;
    if (GetMonitorInfoA(g_monitor, &info) == 0 || EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) == 0) {
        log_line("the display cannot be read, VRR is not used");
        return;
    }
    g_rate = static_cast<int>(mode.dmDisplayFrequency);
    const auto driver = ask_nvidia(info.szDevice);
    g_most = below(g_rate);
    g_active = g_rate >= 40 && (g_choice == choice::on || (g_choice == choice::automatic && driver == answer::enabled));
    char use[80] = "not used";
    if (g_active) {
        std::snprintf(use, sizeof(use), "used, at most %d pictures per second", g_most);
    }
    log_line("display %lux%lu at %d Hz, it reports %s; driver: %s; setting %s: %s", mode.dmPelsWidth, mode.dmPelsHeight, g_rate,
             range_of(info.szDevice).c_str(),
             driver == answer::enabled ? "VRR enabled" : driver == answer::disabled ? "VRR not enabled" : "gives no answer",
             g_choice == choice::automatic ? "auto" : g_choice == choice::on ? "on" : "off", use);
}

void read_choice()
{
    const auto text = modern_ini::get_string("Render", "VRR", "auto");
    g_choice = text == "on" || text == "1" ? choice::on : text == "off" || text == "0" ? choice::off : choice::automatic;
}

}  // namespace

namespace vrr {

void start()
{
    read_choice();
    check();
}

int limit(int wanted)
{
    return !g_active ? wanted : wanted > 0 ? std::min(wanted, g_most) : g_most;
}

void frame()
{
    const auto now = GetTickCount();
    if (now - g_checked < 2000) {
        return;
    }
    g_checked = now;
    const auto window = var<HWND>(0x00971F98);
    if (window == nullptr) {
        return;
    }
    // The driver is asked again only after something can have changed: another display, another mode, back from the control panel
    const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    const bool front = GetForegroundWindow() == window;
    const bool back = front && !g_front;
    g_front = front;
    MONITORINFOEXA info{};
    info.cbSize = sizeof(info);
    DEVMODEA mode{};
    mode.dmSize = sizeof(mode);
    const bool other = GetMonitorInfoA(monitor, &info) != 0 && EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) != 0 &&
                       static_cast<int>(mode.dmDisplayFrequency) != g_rate;
    if (back || other || monitor != g_monitor) {
        check();
    }
}

}  // namespace vrr

void reload::vrr()
{
    read_choice();
    check();
}
