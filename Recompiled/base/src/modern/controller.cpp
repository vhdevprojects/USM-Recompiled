// Native gamepad support.
//
// The PC version still contains the console input layer: pc_joypad_device::poll (0x0058E5C0) asks
// 0x0081D240 once per poll for a structure with the layout of the original Xbox pad (analog buttons
// 0..255, sticks +-32767) which is filled from the keyboard and mouse bindings. Menus, movies and the
// player controller only see this structure. The real pad is merged there, so everything gets
// genuine analog values and keyboard and mouse keep working at the same time.

#include "controller.h"
#include "test_copy.h"

#include "controller_ini.h"
#include "feedback.h"
#include "pad_bindings.h"
#include "pad_combo.h"
#include "pad_effects.h"
#include "pad_menu.h"
#include "pad_reports.h"
#include "pad_switch.h"
#include "photo.h"
#include "ini_store.h"
#include "settings_reload.h"
#include "wall_stick.h"

#include <windows.h>

#include <hidsdi.h>
#include <setupapi.h>
#include <xinput.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>

namespace {

constexpr auto *SECTION = "Controller";

//----------------------------------------------------------------------------------------- helpers

bool g_log = false;

void pad_log(const char *format, ...)
{
    if (!g_log) {
        return;
    }

    static const std::string path = modern_ini::exe_dir() + "usm_modern_controller.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double now_seconds()
{
    static const double period = []() {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return 1.0 / static_cast<double>(frequency.QuadPart);
    }();

    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) * period;
}

std::string lower(std::string text)
{
    for (auto &c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    return text;
}

//--------------------------------------------------------------------------------------- settings

using namespace pad_bindings;

struct settings_t {
    bool use_xinput = true;
    bool use_sony = true;
    bool use_nintendo = true;
    bool nintendo_labels = false;
    bool pause_on_disconnect = true;
    int auto_wall = -1;  // -1: while the dodge button is bound, 0: never, 1: always
    bool only_when_focused = true;
    bool swap_sticks = false;
    bool circle_back_in_menus = true;
    float left_deadzone = 0.12f;
    float right_deadzone = 0.12f;
    float outer_deadzone = 0.03f;
    float trigger_deadzone = 0.05f;
    float left_curve = 1.0f;
    float right_curve = 1.0f;
    float camera_x = 1.0f;
    float camera_y = 1.0f;
    bool invert_x = false;
    bool invert_y = false;
    int vibration = 1;
    float vibration_strength = 1.0f;
    feedback_settings feedback{};
    pad_effect_settings effects{};
    layout_t layout = layout_t::classic;
    table_t custom{};
    table_t table{};  // in use
    uint32_t bindings[ACTION_COUNT]{};
} g_settings;

void save_setting(const char *key, const std::string &value)
{
    ini_store::set(SECTION, key, value);
}

// Everything that follows from the layout. Call with the lock held as soon as the worker runs.
void use_table(const table_t &table)
{
    g_settings.table = table;
    for (int i = 0; i < ACTION_COUNT; ++i) {
        g_settings.bindings[i] = mask_of(table.of[i]);
    }

    auto &effects = g_settings.effects;
    effects.swing_left = (g_settings.bindings[ACTION_WEB_SWING] & SOURCE_L2) != 0;
    effects.swing_right = (g_settings.bindings[ACTION_WEB_SWING] & SOURCE_R2) != 0;
    effects.shoot_left = (g_settings.bindings[ACTION_WEB_SHOOT] & SOURCE_L2) != 0;
    effects.shoot_right = (g_settings.bindings[ACTION_WEB_SHOOT] & SOURCE_R2) != 0;
}

const char *layout_name(layout_t layout)
{
    return layout == layout_t::classic ? "classic" : layout == layout_t::modern ? "modern" : "custom";
}

void load_layout()
{
    // The classic layout before it got a dodge: R1 had no function there. Own layouts were made from it, a line that is
    // missing in them still means the same.
    table_t before = preset(layout_t::classic);
    before.of[ACTION_CAMERA_LOCK_R] = parse("r1");
    before.of[ACTION_DODGE] = {};

    table_t lines;
    for (int i = 0; i < ACTION_COUNT; ++i) {
        const auto standard = format(before.of[i]);
        std::string unknown;
        lines.of[i] = parse(modern_ini::get_string(SECTION, action_key(i), standard.c_str()), &unknown);
        if (!unknown.empty()) {
            pad_log("unknown button '%s' for %s", unknown.c_str(), action_key(i));
        }
    }

    // Files from before the layouts existed only have the lines.
    const auto name = lower(modern_ini::get_string(SECTION, "Layout", ""));
    const bool own = name == "custom" || (name.empty() && lines != before && lines != preset(layout_t::classic));
    if (!own && lines == before) {
        lines = preset(layout_t::classic);  // an own layout begins with it
    }
    g_settings.layout = own ? layout_t::custom : name == "modern" ? layout_t::modern : layout_t::classic;
    g_settings.custom = lines;
    use_table(own ? lines : preset(g_settings.layout));
}

void load_settings(bool first)
{
    using namespace modern_ini;

    g_log = g_log || get_int(SECTION, "Log", 0) != 0;

    // The worker has started with these.
    if (first) {
        const auto device = lower(get_string(SECTION, "Device", "auto"));
        const bool every = device != "xinput" && device != "dualsense" && device != "switch" && device != "none";
        g_settings.use_xinput = every || device == "xinput";
        g_settings.use_sony = every || device == "dualsense";
        g_settings.use_nintendo = every || device == "switch";
    }

    g_settings.nintendo_labels = lower(get_string(SECTION, "SwitchLayout", "position")) == "label";
    g_settings.pause_on_disconnect = get_int(SECTION, "PauseOnDisconnect", 1) != 0;
    const auto wall = lower(get_string(SECTION, "WallStick", "auto"));
    g_settings.auto_wall = wall == "0" || wall == "off" ? 0 : wall == "1" || wall == "on" ? 1 : -1;

    g_settings.only_when_focused = get_int(SECTION, "OnlyWhenFocused", 1) != 0;
    g_settings.swap_sticks = get_int(SECTION, "SwapSticks", 0) != 0;
    g_settings.circle_back_in_menus = get_int(SECTION, "CircleBackInMenus", 1) != 0;

    g_settings.left_deadzone = std::clamp(get_float(SECTION, "LeftDeadzone", 0.12f), 0.0f, 0.9f);
    g_settings.right_deadzone = std::clamp(get_float(SECTION, "RightDeadzone", 0.12f), 0.0f, 0.9f);
    g_settings.outer_deadzone = std::clamp(get_float(SECTION, "OuterDeadzone", 0.03f), 0.0f, 0.09f);
    g_settings.trigger_deadzone = std::clamp(get_float(SECTION, "TriggerDeadzone", 0.05f), 0.0f, 0.9f);
    g_settings.left_curve = std::clamp(get_float(SECTION, "LeftCurve", 1.0f), 0.25f, 4.0f);
    g_settings.right_curve = std::clamp(get_float(SECTION, "RightCurve", 1.0f), 0.25f, 4.0f);

    g_settings.camera_x = std::clamp(get_float(SECTION, "CameraSensitivityX", 1.0f), 0.1f, 5.0f);
    g_settings.camera_y = std::clamp(get_float(SECTION, "CameraSensitivityY", 1.0f), 0.1f, 5.0f);
    g_settings.invert_x = get_int(SECTION, "InvertCameraX", 0) != 0;
    g_settings.invert_y = get_int(SECTION, "InvertCameraY", 0) != 0;

    g_settings.vibration = get_int(SECTION, "Vibration", 1);
    g_settings.vibration_strength = std::clamp(get_float(SECTION, "VibrationStrength", 1.0f), 0.0f, 3.0f);

    auto strength = [](const char *key, float def) { return std::clamp(get_float(SECTION, key, def), 0.0f, 2.0f); };
    g_settings.feedback.hit = strength("HitVibration", g_settings.feedback.hit);
    g_settings.feedback.landing = strength("LandingVibration", g_settings.feedback.landing);
    g_settings.feedback.web = strength("WebVibration", g_settings.feedback.web);
    g_settings.feedback.swing = strength("SwingVibration", g_settings.feedback.swing);

    auto &effects = g_settings.effects;
    effects.trigger_strength = std::clamp(get_int(SECTION, "AdaptiveTriggers", effects.trigger_strength), 0, 8);
    effects.light_bar = get_int(SECTION, "LightBar", 1) != 0;
    effects.light_brightness = std::clamp(get_float(SECTION, "LightBarBrightness", 1.0f), 0.0f, 1.0f);
    effects.improved_rumble = get_int(SECTION, "DualSenseRumble", 1) == 2;
    load_layout();
}

//---------------------------------------------------------------------------------------- devices

constexpr int XINPUT_SLOTS = XUSER_MAX_COUNT;
constexpr int HID_SLOTS = 4;
constexpr int SLOT_COUNT = XINPUT_SLOTS + HID_SLOTS;

struct slot_t {
    bool connected = false;
    pad_state state{};
    double last_activity = 0.0;
};

bool g_section_ready = false;
CRITICAL_SECTION g_section;
slot_t g_slots[SLOT_COUNT];
int g_active_slot = -1;

enum class hid_kind { dualsense, dualshock4, nintendo };

// for gamepad_last_used: model in the HID slots and activity of the test script
hid_kind g_hid_kind[HID_SLOTS]{};
double g_script_activity = -1000.0;

// Written by the game thread, read by the worker.
float g_rumble = 0.0f;
double g_rumble_time = -1000.0;
double g_heartbeat = -1000.0;
pad_mixer g_mixer;

struct section_lock {
    section_lock() { EnterCriticalSection(&g_section); }
    ~section_lock() { LeaveCriticalSection(&g_section); }
    section_lock(const section_lock &) = delete;
    section_lock &operator=(const section_lock &) = delete;
};

bool is_active_input(const pad_state &state)
{
    return state.buttons != 0 || state.l2 > 0.2f || state.r2 > 0.2f || std::abs(state.lx) > 0.3f ||
           std::abs(state.ly) > 0.3f || std::abs(state.rx) > 0.3f || std::abs(state.ry) > 0.3f;
}

void publish(int slot, const pad_state &state)
{
    const double now = now_seconds();
    section_lock lock;
    auto &target = g_slots[slot];
    target.connected = true;
    target.state = state;
    if (is_active_input(state)) {
        target.last_activity = now;
    }
}

void publish_disconnect(int slot)
{
    section_lock lock;
    g_slots[slot] = {};
}

// Exactly one device feeds the game. The same physical pad may show up twice (for example a DualSense
// and its virtual Xbox twin made by ViGEm): both are active at the same time then and the current
// one is kept. A different device takes over only while the current one is idle.
// Call with the lock held.
int select_slot()
{
    static constexpr double TAKEOVER = 0.3;

    // HID pads first: native data beats an emulated copy
    static constexpr int ORDER[SLOT_COUNT]{4, 5, 6, 7, 0, 1, 2, 3};

    int best = -1;
    if (g_active_slot >= 0 && g_slots[g_active_slot].connected) {
        best = g_active_slot;
        const double limit = g_slots[best].last_activity + TAKEOVER;
        double latest = limit;
        for (const int i : ORDER) {
            if (i != g_active_slot && g_slots[i].connected && g_slots[i].last_activity > latest) {
                best = i;
                latest = g_slots[i].last_activity;
            }
        }
    } else {
        double latest = -1.0;
        for (const int i : ORDER) {
            if (g_slots[i].connected && g_slots[i].last_activity > latest + (best >= 0 ? TAKEOVER : 0.0)) {
                best = i;
                latest = g_slots[i].last_activity;
            }
        }
    }

    g_active_slot = best;
    return best;
}

//----------------------------------------------------------------------------------------- xinput

struct xinput_api {
    DWORD(WINAPI *get_state)(DWORD, XINPUT_STATE *) = nullptr;
    DWORD(WINAPI *set_state)(DWORD, XINPUT_VIBRATION *) = nullptr;

    void load()
    {
        char directory[MAX_PATH]{};
        const auto length = GetSystemDirectoryA(directory, MAX_PATH);
        if (length == 0 || length >= MAX_PATH) {
            return;
        }

        for (const char *name : {"xinput1_4.dll", "xinput9_1_0.dll"}) {
            const auto path = std::string{directory} + "\\" + name;
            const HMODULE module = LoadLibraryA(path.c_str());
            if (module == nullptr) {
                continue;
            }

            const auto get = GetProcAddress(module, "XInputGetState");
            const auto set = GetProcAddress(module, "XInputSetState");
            std::memcpy(&get_state, &get, sizeof(get_state));
            std::memcpy(&set_state, &set, sizeof(set_state));
            if (get_state != nullptr) {
                pad_log("%s loaded", name);
                return;
            }
        }

        pad_log("XInput not available");
    }
};

pad_state convert_xinput(const XINPUT_GAMEPAD &pad)
{
    static constexpr struct {
        WORD xinput;
        uint32_t pad;
    } BUTTONS[]{{XINPUT_GAMEPAD_A, PAD_CROSS},
                {XINPUT_GAMEPAD_B, PAD_CIRCLE},
                {XINPUT_GAMEPAD_X, PAD_SQUARE},
                {XINPUT_GAMEPAD_Y, PAD_TRIANGLE},
                {XINPUT_GAMEPAD_LEFT_SHOULDER, PAD_L1},
                {XINPUT_GAMEPAD_RIGHT_SHOULDER, PAD_R1},
                {XINPUT_GAMEPAD_LEFT_THUMB, PAD_L3},
                {XINPUT_GAMEPAD_RIGHT_THUMB, PAD_R3},
                {XINPUT_GAMEPAD_START, PAD_START},
                {XINPUT_GAMEPAD_BACK, PAD_BACK},
                {XINPUT_GAMEPAD_DPAD_UP, PAD_UP},
                {XINPUT_GAMEPAD_DPAD_DOWN, PAD_DOWN},
                {XINPUT_GAMEPAD_DPAD_LEFT, PAD_LEFT},
                {XINPUT_GAMEPAD_DPAD_RIGHT, PAD_RIGHT}};

    pad_state result{};
    for (const auto &button : BUTTONS) {
        if ((pad.wButtons & button.xinput) != 0) {
            result.buttons |= button.pad;
        }
    }

    auto axis = [](SHORT value) { return std::max(-1.0f, static_cast<float>(value) / 32767.0f); };
    result.l2 = static_cast<float>(pad.bLeftTrigger) / 255.0f;
    result.r2 = static_cast<float>(pad.bRightTrigger) / 255.0f;
    result.lx = axis(pad.sThumbLX);
    result.ly = axis(pad.sThumbLY);
    result.rx = axis(pad.sThumbRX);
    result.ry = axis(pad.sThumbRY);
    return result;
}

//-------------------------------------------------------------------- Sony and Nintendo (HID)

struct hid_pad {
    HANDLE handle = INVALID_HANDLE_VALUE;
    std::string path;
    sony_model model = sony_model::dualsense;
    bool nintendo = false;
    switch_session session{};  // only for Nintendo
    bool bluetooth = false;
    bool writable = false;
    DWORD output_size = 0;
    std::vector<uint8_t> input;
    OVERLAPPED read{};
    HANDLE read_event = nullptr;
    HANDLE write_event = nullptr;
    uint8_t sequence = 0;
    pad_output sent{};          // what the pad shows at the moment
    bool light_ready = false;   // the start animation of the DualSense is over
    double next_write = 0.0;

    bool is_open() const { return handle != INVALID_HANDLE_VALUE; }

    bool open(const std::string &device_path)
    {
        writable = true;
        HANDLE file = CreateFileA(device_path.c_str(),
                                  GENERIC_READ | GENERIC_WRITE,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_FLAG_OVERLAPPED,
                                  nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            writable = false;
            file = CreateFileA(device_path.c_str(),
                               GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr,
                               OPEN_EXISTING,
                               FILE_FLAG_OVERLAPPED,
                               nullptr);
        }

        if (file == INVALID_HANDLE_VALUE) {
            return false;
        }

        HIDD_ATTRIBUTES attributes{};
        attributes.Size = sizeof(attributes);
        PHIDP_PREPARSED_DATA preparsed = nullptr;
        HIDP_CAPS caps{};
        const bool answers = HidD_GetAttributes(file, &attributes) != FALSE;
        nintendo = answers && switch_identify(attributes.VendorID, attributes.ProductID);
        const bool usable = answers &&
                            (nintendo || sony_identify(attributes.VendorID, attributes.ProductID, model)) &&
                            HidD_GetPreparsedData(file, &preparsed) &&
                            HidP_GetCaps(preparsed, &caps) == HIDP_STATUS_SUCCESS && caps.UsagePage == 1 &&
                            (caps.Usage == 4 || caps.Usage == 5) && caps.InputReportByteLength >= 10;
        if (preparsed != nullptr) {
            HidD_FreePreparsedData(preparsed);
        }

        if (!usable) {
            CloseHandle(file);
            return false;
        }

        handle = file;
        sent = {};
        light_ready = false;
        next_write = 0.0;
        path = device_path;
        bluetooth = nintendo ? path.find("vid&0002057e") != std::string::npos : caps.InputReportByteLength != 64;
        output_size = caps.OutputReportByteLength;
        input.assign(caps.InputReportByteLength, 0);
        if (read_event == nullptr) {
            read_event = CreateEventA(nullptr, TRUE, FALSE, nullptr);
            write_event = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        }

        session.begin(bluetooth, now_seconds());
        pad_log("%s connected via %s%s", name(),
                bluetooth ? "Bluetooth" : "USB",
                writable ? "" : " (without vibration)");

        if (!begin_read()) {
            close();
            return false;
        }

        return true;
    }

    hid_kind kind() const
    {
        return nintendo ? hid_kind::nintendo : model == sony_model::dualshock4 ? hid_kind::dualshock4 : hid_kind::dualsense;
    }

    const char *name() const
    {
        return nintendo ? "Switch Pro Controller" : model == sony_model::dualsense ? "DualSense" : "DualShock 4";
    }

    bool begin_read()
    {
        ResetEvent(read_event);
        read = {};
        read.hEvent = read_event;
        return ReadFile(handle, input.data(), static_cast<DWORD>(input.size()), nullptr, &read) ||
               GetLastError() == ERROR_IO_PENDING;
    }

    // Call when read_event is signalled. Returns false when the device is gone.
    bool finish_read(pad_state &state, bool &valid)
    {
        DWORD count = 0;
        if (!GetOverlappedResult(handle, &read, &count, FALSE)) {
            return false;
        }

        if (nintendo) {
            const bool ready = session.ready();
            valid = session.parse(now_seconds(), input.data(), count, g_settings.nintendo_labels, state);
            if (!ready && session.ready()) {
                pad_log("%s is ready", name());
            }
        } else {
            valid = sony_parse_report(model, bluetooth, input.data(), count, state);
        }
        return begin_read();
    }

    // Sends the state if it differs from the last one.
    void show(const pad_output &output, double now)
    {
        if (nintendo) {
            uint8_t request[switch_session::REPORT_SIZE];
            if (!is_open() || !writable || now < next_write) {
                return;
            }

            const size_t size = session.next_report(now, output.strong, output.weak, request);
            if (size != 0 && !write(request, size, 100)) {
                next_write = now + 1.0;
            }

            return;
        }

        if (!is_open() || !writable || output_size == 0 || output == sent || now < next_write) {
            return;
        }

        uint8_t report[78];
        if (output.light && !light_ready && model == sony_model::dualsense) {
            if (!write(report, sony_build_light_setup(bluetooth, sequence++, report), 100)) {
                next_write = now + 1.0;
                return;
            }

            light_ready = true;
        }

        // A pad that does not answer must not hold up the input of the others.
        if (write(report, sony_build_output(model, bluetooth, output, sequence++, report), 100)) {
            sent = output;
            next_write = now + (bluetooth ? 0.015 : 0.008);
        } else {
            next_write = now + 1.0;
        }
    }

    // Trigger effects and colour survive the end of the game, so they are taken back. Runs while the DLL is
    // unloaded: the worker is gone already, no locks and no memory of its own.
    void reset_at_exit()
    {
        if (nintendo) {
            uint8_t request[switch_session::REPORT_SIZE];
            for (int step = 0; is_open() && writable; ++step) {
                const size_t size = session.end_report(step, request);
                if (size == 0 || !write(request, size, 50)) {
                    break;
                }
            }

            return;
        }

        if (!is_open() || !writable || output_size == 0 || sent == pad_output{}) {
            return;
        }

        pad_output output{};
        output.triggers = sent.triggers;
        output.light = sent.light;
        output.blue = 64;
        uint8_t report[78];
        write(report, sony_build_output(model, bluetooth, output, sequence++, report), 50);
        sent = {};
    }

    bool write(const uint8_t *report, size_t size, DWORD timeout)
    {
        // Windows wants the size of the largest output report of the device (547 bytes over Bluetooth).
        uint8_t buffer[1024]{};
        const DWORD length = std::max<DWORD>(output_size, static_cast<DWORD>(size));
        if (length > sizeof(buffer)) {
            return false;
        }

        std::memcpy(buffer, report, size);

        OVERLAPPED request{};
        ResetEvent(write_event);
        request.hEvent = write_event;
        DWORD count = 0;
        if (WriteFile(handle, buffer, length, nullptr, &request)) {
            return true;
        }

        if (GetLastError() != ERROR_IO_PENDING) {
            return false;
        }

        if (WaitForSingleObject(write_event, timeout) != WAIT_OBJECT_0) {
            CancelIoEx(handle, &request);
        }

        // The buffer has to stay alive until the request is finished.
        return GetOverlappedResult(handle, &request, &count, TRUE) != FALSE;
    }

    void close()
    {
        if (!is_open()) {
            return;
        }

        DWORD count = 0;
        if (CancelIoEx(handle, &read)) {
            GetOverlappedResult(handle, &read, &count, TRUE);
        }

        CloseHandle(handle);
        handle = INVALID_HANDLE_VALUE;
        path.clear();
    }
};

std::vector<std::string> list_hid_paths()
{
    std::vector<std::string> result;

    GUID guid;
    HidD_GetHidGuid(&guid);
    const HDEVINFO info = SetupDiGetClassDevsA(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (info == INVALID_HANDLE_VALUE) {
        return result;
    }

    SP_DEVICE_INTERFACE_DATA data{};
    data.cbSize = sizeof(data);
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(info, nullptr, &guid, i, &data); ++i) {
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailA(info, &data, nullptr, 0, &size, nullptr);
        if (size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A)) {
            continue;
        }

        std::vector<DWORD> buffer(size / sizeof(DWORD) + 1, 0);
        auto *detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_A *>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (!SetupDiGetDeviceInterfaceDetailA(info, &data, detail, size, nullptr, nullptr)) {
            continue;
        }

        // Do not touch foreign devices: USB "vid_054c", Bluetooth "vid&0002054c"; Nintendo has 057e
        std::string path = lower(static_cast<const char *>(detail->DevicePath));
        const auto contains = [&](const char *part) { return path.find(part) != std::string::npos; };
        if ((g_settings.use_sony && (contains("vid_054c") || contains("vid&0002054c"))) ||
            (g_settings.use_nintendo && (contains("vid_057e") || contains("vid&0002057e")))) {
            result.push_back(path);
        }
    }

    SetupDiDestroyDeviceInfoList(info);
    return result;
}

//----------------------------------------------------------------------------------------- worker

hid_pad g_hid[HID_SLOTS];

void reset_pads_at_exit()
{
    for (auto &pad : g_hid) {
        pad.reset_at_exit();
    }
}

pad_output wanted_output(double now)
{
    // Stop when the game no longer polls (loading, crash, focus lost) or never ends the effect.
    const bool alive = now - g_heartbeat <= 0.5;
    const float rumble = now - g_rumble_time > 5.0 ? 0.0f : g_rumble;
    const float strength = g_settings.vibration == 0 ? 0.0f : g_settings.vibration_strength;
    return g_mixer.render(now, g_settings.effects, rumble, strength, alive);
}

DWORD WINAPI worker(LPVOID)
{
    static xinput_api xinput;
    auto &hid = g_hid;

    if (g_settings.use_xinput) {
        xinput.load();
    }

    bool xinput_connected[XINPUT_SLOTS]{};
    double next_xinput = 0.0;
    double next_scan = 0.0;
    int next_probe = 0;
    double next_probe_time = 0.0;
    int xinput_slot = -1;
    WORD xinput_motors[2]{};

    auto send_xinput = [&](int slot, WORD strong, WORD weak) {
        if (slot >= 0 && xinput.set_state != nullptr && xinput_connected[slot]) {
            XINPUT_VIBRATION vibration{};
            vibration.wLeftMotorSpeed = strong;
            vibration.wRightMotorSpeed = weak;
            xinput.set_state(static_cast<DWORD>(slot), &vibration);
        }

        xinput_motors[0] = strong;
        xinput_motors[1] = weak;
    };

    for (;;) {
        double now = now_seconds();

        if ((g_settings.use_sony || g_settings.use_nintendo) && now >= next_scan) {
            next_scan = now + 2.0;
            bool free_slot = std::any_of(std::begin(hid), std::end(hid), [](const hid_pad &p) { return !p.is_open(); });
            if (free_slot) {
                for (const auto &path : list_hid_paths()) {
                    if (std::any_of(std::begin(hid), std::end(hid), [&](const hid_pad &p) { return p.path == path; })) {
                        continue;
                    }

                    for (auto &pad : hid) {
                        if (!pad.is_open()) {
                            if (pad.open(path)) {
                                section_lock lock;
                                g_hid_kind[&pad - hid] = pad.kind();
                            }

                            break;
                        }
                    }
                }
            }
        }

        if (xinput.get_state != nullptr && now >= next_xinput) {
            next_xinput = now + 0.004;

            // Asking for a missing pad is slow, so only one of them is probed every half second.
            int probe = -1;
            if (now >= next_probe_time) {
                next_probe_time = now + 0.5;
                probe = next_probe;
                next_probe = (next_probe + 1) % XINPUT_SLOTS;
            }

            for (int i = 0; i < XINPUT_SLOTS; ++i) {
                if (!xinput_connected[i] && i != probe) {
                    continue;
                }

                XINPUT_STATE state{};
                if (xinput.get_state(static_cast<DWORD>(i), &state) == ERROR_SUCCESS) {
                    if (!xinput_connected[i]) {
                        pad_log("XInput controller %d connected", i + 1);
                        xinput_connected[i] = true;
                    }

                    publish(i, convert_xinput(state.Gamepad));
                } else if (xinput_connected[i]) {
                    pad_log("XInput controller %d disconnected", i + 1);
                    xinput_connected[i] = false;
                    publish_disconnect(i);
                }
            }
        }

        // The effects follow the active device.
        int slot;
        pad_output output;
        {
            section_lock lock;
            slot = g_active_slot;
            output = wanted_output(now);
        }

        const int new_xinput = slot < XINPUT_SLOTS ? slot : -1;
        if (new_xinput != xinput_slot) {
            if (xinput_motors[0] != 0 || xinput_motors[1] != 0) {
                send_xinput(xinput_slot, 0, 0);
            }

            xinput_slot = new_xinput;
        }

        const WORD strong = static_cast<WORD>(output.strong * 257);
        const WORD weak = static_cast<WORD>(output.weak * 257);
        if (xinput_slot >= 0 && (strong != xinput_motors[0] || weak != xinput_motors[1])) {
            send_xinput(xinput_slot, strong, weak);
        }

        for (int i = 0; i < HID_SLOTS; ++i) {
            if (slot == XINPUT_SLOTS + i) {
                hid[i].show(output, now);
            } else if (hid[i].is_open()) {
                // no longer in use: motors and triggers off, the colour stays
                pad_output idle = hid[i].sent;
                idle.strong = 0;
                idle.weak = 0;
                idle.left = {};
                idle.right = {};
                hid[i].show(idle, now);
            }
        }

        HANDLE events[HID_SLOTS];
        int owners[HID_SLOTS]{};
        DWORD count = 0;
        for (int i = 0; i < HID_SLOTS; ++i) {
            if (hid[i].is_open()) {
                events[count] = hid[i].read_event;
                owners[count] = i;
                ++count;
            }
        }

        const bool any_xinput =
            std::any_of(std::begin(xinput_connected), std::end(xinput_connected), [](bool b) { return b; });
        const DWORD timeout = any_xinput ? 4 : 20;
        if (count == 0) {
            Sleep(timeout);
            continue;
        }

        if (WaitForMultipleObjects(count, events, FALSE, timeout) == WAIT_FAILED) {
            Sleep(timeout);
        }

        for (DWORD i = 0; i < count; ++i) {
            if (WaitForSingleObject(events[i], 0) != WAIT_OBJECT_0) {
                continue;
            }

            auto &pad = hid[owners[i]];
            pad_state state{};
            bool valid = false;
            if (!pad.finish_read(state, valid)) {
                pad_log("%s disconnected", pad.name());
                pad.close();
                publish_disconnect(XINPUT_SLOTS + owners[i]);
            } else if (valid) {
                publish(XINPUT_SLOTS + owners[i], state);
            }
        }
    }
}

void start_worker()
{
    static bool started = false;
    if (started) {
        return;
    }

    started = true;
    if (!g_settings.use_xinput && !g_settings.use_sony && !g_settings.use_nintendo) {
        return;
    }

    if (const HANDLE thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr); thread != nullptr) {
        CloseHandle(thread);
        std::atexit(reset_pads_at_exit);
    }
}

//------------------------------------------------------------------------------------ test script

// Lines "time_ms key value", see usm_modern_testscript.txt. The clock starts with the first poll.
struct script_t {
    struct event_t {
        double time;
        std::string name;
        float value;
    };

    std::vector<event_t> events;
    size_t next = 0;
    double start = -1.0;
    double last_step = -1.0;
    pad_state state{};
    bool loaded = false;

    static bool is_axis(const std::string &name)
    {
        return name == "lx" || name == "ly" || name == "rx" || name == "ry";
    }

    void load(const std::string &file_name)
    {
        std::ifstream file{file_name};
        if (!file) {
            pad_log("test script '%s' not found", file_name.c_str());
            return;
        }

        std::string line;
        double previous = 0.0;
        for (int number = 1; std::getline(file, line); ++number) {
            const auto comment = line.find_first_of("#;");
            if (comment != std::string::npos) {
                line.erase(comment);
            }

            std::istringstream stream{lower(line)};
            std::string time_text;
            std::string name;
            std::string value_text;
            if (!(stream >> time_text)) {
                continue;
            }

            stream >> name >> value_text;
            const bool relative = time_text[0] == '+';
            char *end = nullptr;
            const double time = std::strtod(time_text.c_str(), &end) / 1000.0 + (relative ? previous : 0.0);
            const bool known = is_axis(name) || find_source(name) != 0 || name == "end" || name == "shot";
            if (*end != '\0' || !known || (value_text.empty() && name != "end")) {
                pad_log("test script line %d not understood: %s", number, line.c_str());
                continue;
            }

            previous = time;
            if (name == "shot") {
                events.push_back({time, name + " " + value_text, 0.0f});
            } else if (value_text.starts_with("tap")) {
                double hold = 0.1;
                if (value_text.size() > 4 && value_text[3] == ':') {
                    hold = std::atof(value_text.c_str() + 4) / 1000.0;
                }

                events.push_back({time, name, 1.0f});
                events.push_back({time + hold, name, 0.0f});
            } else {
                events.push_back({time, name, static_cast<float>(std::atof(value_text.c_str()))});
            }
        }

        std::stable_sort(
            events.begin(), events.end(), [](const event_t &a, const event_t &b) { return a.time < b.time; });
        loaded = true;
        pad_log("test script '%s': %u events", file_name.c_str(), static_cast<unsigned>(events.size()));
    }

    void apply(const event_t &event)
    {
        pad_log("test script %.0f ms: %s = %.2f", event.time * 1000.0, event.name.c_str(), static_cast<double>(event.value));

        const float axis = std::clamp(event.value, -1.0f, 1.0f);
        if (event.name.starts_with("shot ")) {
            test_copy_shot(event.name.c_str() + 5);
        } else if (event.name == "end") {
            state = {};
        } else if (event.name == "lx") {
            state.lx = axis;
        } else if (event.name == "ly") {
            state.ly = axis;
        } else if (event.name == "rx") {
            state.rx = axis;
        } else if (event.name == "ry") {
            state.ry = axis;
        } else {
            const auto source = find_source(event.name);
            if (source == SOURCE_L2) {
                state.l2 = std::max(axis, 0.0f);
            } else if (source == SOURCE_R2) {
                state.r2 = std::max(axis, 0.0f);
            } else if (event.value > 0.5f) {
                state.buttons |= source;
            } else {
                state.buttons &= ~source;
            }
        }
    }

    // Returns false when the script is not (or no longer) in control.
    bool update()
    {
        if (!loaded) {
            return false;
        }

        const double now = now_seconds();
        if (start < 0.0) {
            start = now;
            pad_log("test script started");
        }

        // Several places ask for the state within one frame, all of them have to see the same events.
        if (now - last_step < 0.01) {
            return true;
        }

        last_step = now;

        // At most one change per input within one poll, otherwise a tap shorter than a frame would vanish.
        std::vector<std::string> changed;
        while (next < events.size() && now - start >= events[next].time) {
            const auto &event = events[next];
            if (std::find(changed.begin(), changed.end(), event.name) != changed.end()) {
                break;
            }

            changed.push_back(event.name);
            apply(event);
            ++next;
            if (event.name == "end") {
                loaded = false;
                pad_log("test script finished");
                return false;
            }
        }

        return true;
    }
} g_script;

//--------------------------------------------------------------------------------- game interface

// Result of 0x0081D240, same as InputState in pc_joypad_device.h
struct game_pad_state {
    uint32_t packet;
    uint8_t flags;
    uint8_t unused;
    uint8_t jump;            // A, cross
    uint8_t stick_to_walls;  // B, circle
    uint8_t punch;           // X, square
    uint8_t kick;            // Y, triangle
    uint8_t web_shoot;       // black, L2
    uint8_t web_swing;       // white, R2
    uint8_t left_trigger;    // L1
    uint8_t right_trigger;   // R1
    uint8_t padding[2];
    int32_t lx;
    int32_t ly;
    int32_t rx;
    int32_t ry;
};

static_assert(sizeof(game_pad_state) == 0x20 && offsetof(game_pad_state, lx) == 0x10);

struct mapped_state {
    float actions[ACTION_COUNT]{};
    float lx = 0.0f;
    float ly = 0.0f;
    float rx = 0.0f;
    float ry = 0.0f;
};

// The direction stays exact, only the length is changed.
void apply_deadzone(float &x, float &y, float inner, float curve)
{
    const float length = std::sqrt(x * x + y * y);
    if (length <= inner) {
        x = 0.0f;
        y = 0.0f;
        return;
    }

    const float range = 1.0f - g_settings.outer_deadzone - inner;
    const float scaled = std::pow(std::min((length - inner) / std::max(range, 0.01f), 1.0f), curve);
    x *= scaled / length;
    y *= scaled / length;
}

bool has_focus()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

// Buttons of the last poll without the bindings, for gamepad_button_down
uint32_t g_pad_sources = 0;

// The same without those that are held back for a combination
pad_combo g_combo;
uint32_t g_pad_clicks = 0;

uint32_t g_held_back = 0;  // gamepad_hold_back
uint32_t g_held_back_down = 0;

// Sticks (lx, ly, rx, ry) and triggers (l2, r2) of the last poll, for gamepad_axes
float g_pad_axes[6]{};

// "Press the button for ..." in a menu
capture g_capture;

// Until when a press of the dodge button counts. A little longer than a frame, so it may come early.
constexpr double DODGE_BUFFER = 0.15;
bool g_dodge_held = false;
double g_dodge_until = -1.0;

// The pad in use is gone (batteries, cable): pauses the game once, as on the consoles.
double g_pause_until = -1.0;

// Call with the lock held.
void watch_disconnect(int slot, double now)
{
    static bool s_in_use = false;
    if (slot >= 0) {
        s_in_use = now - g_slots[slot].last_activity < 60.0;
    } else if (s_in_use) {
        s_in_use = false;
        if (g_settings.pause_on_disconnect && photo_in_normal_play()) {
            pad_log("controller in use disconnected, game paused");
            g_pause_until = now + 0.1;
        }
    }
}

// Input of another module for its test, see gamepad_test_input
bool g_test_input = false;
pad_state g_test_state{};

mapped_state read_pad()
{
    start_worker();

    pad_state pad{};
    if (g_script.update()) {
        // The script may still take pictures and press buttons
        pad = g_test_input && g_script.state.buttons == 0 ? g_test_state : g_script.state;
        section_lock lock;
        select_slot();
        g_heartbeat = now_seconds();
        if (is_active_input(pad)) {
            g_script_activity = g_heartbeat;
        }
    } else if (g_test_input) {
        pad = g_test_state;
        section_lock lock;
        select_slot();
        g_heartbeat = now_seconds();
    } else if (!g_settings.only_when_focused || has_focus()) {
        section_lock lock;
        const int slot = select_slot();
        if (slot >= 0) {
            pad = g_slots[slot].state;
        }

        g_heartbeat = now_seconds();
        watch_disconnect(slot, g_heartbeat);
    }

    if (g_settings.swap_sticks) {
        std::swap(pad.lx, pad.rx);
        std::swap(pad.ly, pad.ry);
    }

    mapped_state result{};
    result.lx = pad.lx;
    result.ly = pad.ly;
    result.rx = pad.rx;
    result.ry = pad.ry;
    apply_deadzone(result.lx, result.ly, g_settings.left_deadzone, g_settings.left_curve);
    apply_deadzone(result.rx, result.ry, g_settings.right_deadzone, g_settings.right_curve);
    result.rx *= g_settings.camera_x;
    result.ry *= g_settings.camera_y;

    auto trigger = [](float value) {
        const float dead = g_settings.trigger_deadzone;
        return value <= dead ? 0.0f : (value - dead) / (1.0f - dead);
    };

    const float l2 = trigger(pad.l2);
    const float r2 = trigger(pad.r2);
    g_pad_sources = (pad.buttons & 0xFFFFu) | (l2 > 0.5f ? SOURCE_L2 : 0u) | (r2 > 0.5f ? SOURCE_R2 : 0u);
    if (g_capture.step(g_pad_sources, now_seconds())) {
        g_pad_sources = 0;
        g_pad_clicks = g_combo.filter(0, now_seconds());
        std::fill(std::begin(g_pad_axes), std::end(g_pad_axes), 0.0f);
        return {};
    }

    g_pad_clicks = g_combo.filter(pad.buttons & 0xFFFFu, now_seconds());
    g_held_back_down = (g_held_back_down | g_held_back) & g_pad_sources;
    const float axes[6] = {result.lx, result.ly, result.rx, result.ry, l2, r2};
    std::copy(std::begin(axes), std::end(axes), g_pad_axes);

    for (int i = 0; i < ACTION_COUNT; ++i) {
        uint32_t sources = g_settings.bindings[i];
        // Web shot on a trigger and another button: together with the swing button only the trigger counts. Otherwise a
        // shot while swinging would be a zip.
        const float swing = std::max({(g_settings.bindings[ACTION_WEB_SWING] & g_pad_clicks) != 0 ? 1.0f : 0.0f,
                                      (g_settings.bindings[ACTION_WEB_SWING] & SOURCE_L2) != 0 ? l2 : 0.0f,
                                      (g_settings.bindings[ACTION_WEB_SWING] & SOURCE_R2) != 0 ? r2 : 0.0f});
        if (i == ACTION_WEB_SHOOT && swing > 0.1f && (sources & (SOURCE_L2 | SOURCE_R2)) != 0) {
            sources &= SOURCE_L2 | SOURCE_R2;
        }

        float value = (sources & g_pad_clicks & ~g_held_back_down) != 0 ? 1.0f : 0.0f;
        if ((sources & SOURCE_L2) != 0) {
            value = std::max(value, l2);
        }

        if ((sources & SOURCE_R2) != 0) {
            value = std::max(value, r2);
        }

        result.actions[i] = value;
    }

    if (now_seconds() < g_pause_until) {
        result.actions[ACTION_PAUSE] = 1.0f;
    }

    return result;
}

// The game cuts off +-7000 of each axis and scales the rest to 0..1 (0x0058E7F0). Adding the amount
// back leaves our radial deadzone as the only one.
int32_t to_game_axis(float value)
{
    static constexpr float GAME_DEADZONE = 7000.0f;

    if (std::abs(value) < 0.0001f) {
        return 0;
    }

    const float raw = GAME_DEADZONE + std::abs(value) * (32767.0f - GAME_DEADZONE);
    return static_cast<int32_t>(value > 0.0f ? raw : -raw);
}

// Keyboard, mouse or pad: the larger deflection wins, per stick.
void merge_stick(int32_t &x, int32_t &y, float pad_x, float pad_y)
{
    const int32_t new_x = to_game_axis(pad_x);
    const int32_t new_y = to_game_axis(pad_y);
    const double old_length = std::hypot(static_cast<double>(x), static_cast<double>(y));
    if (std::hypot(static_cast<double>(new_x), static_cast<double>(new_y)) > old_length) {
        x = new_x;
        y = new_y;
    }
}

bool menu_is_open()
{
    // cleared by pc_joypad_device::poll while the menu bindings are in use
    return *reinterpret_cast<const uint8_t *>(0x00967CE4) == 0;
}

// The look around mode (0x004B5480) moves the camera around the hero: a positive x turns the camera to the right and the
// view to the left, stick up (0x0058E7F0 changes the sign) lowers the view. Every other camera of the hero is only used
// while the stick rests. Here the stick moves the view: right = right, up = up. The two options of the game for an
// inverted camera (0x004B5896) stay for mouse and keys (turn_mouse_view), for the pad they are taken back.
void turn_view_instead(float &x, float &y)
{
    const auto game = *reinterpret_cast<const uint32_t *>(0x009682E0);
    const auto save = game != 0 ? *reinterpret_cast<const uint32_t *>(game + 0xC0) : 0;
    const bool game_x = save != 0 && *reinterpret_cast<const uint8_t *>(save + 0x3AC) != 0;
    const bool game_y = save != 0 && *reinterpret_cast<const uint8_t *>(save + 0x3AD) != 0;
    if (g_settings.invert_x == game_x) {
        x = -x;
    }

    if (g_settings.invert_y == game_y) {
        y = -y;
    }
}

// Before 30 Dec (0.9.2) the mouse turned the view the wrong way round, and the options of the game for an inverted camera were the
// way to get the usual one. Whoever had switched them on for that has it without them now: they are switched off once.
void reset_mouse_invert_once()
{
    static bool s_done = false;
    const auto store = *reinterpret_cast<const uint32_t *>(0x00965ABC);  // settings of the game (registry)
    const auto game = *reinterpret_cast<const uint32_t *>(0x009682E0);
    if (s_done || store == 0 || game == 0 || *reinterpret_cast<const uint32_t *>(game + 0xC0) == 0) {
        return;
    }

    s_done = true;
    if (modern_ini::get_int(SECTION, "MouseViewTurned", 0) != 0) {
        return;
    }

    using read_t = int(__fastcall *)(uint32_t, void *, const char *, int);
    using write_t = void(__cdecl *)(int);
    const auto read = reinterpret_cast<read_t>(0x0081D010);
    if (read(store, nullptr, "Settings\\InvertCameraH", 0) != 0) {
        reinterpret_cast<write_t>(0x00582550)(0);
    }

    if (read(store, nullptr, "Settings\\InvertCameraV", 0) != 0) {
        reinterpret_cast<write_t>(0x00582590)(0);
    }

    save_setting("MouseViewTurned", "1");
}

// Mouse and camera keys arrive with the same signs as the stick (0x0081D240: right and up are positive) and would move the
// camera instead of the view, too. Turned before the pad is added; the options of the game then really invert.
void turn_mouse_view(game_pad_state &out)
{
    reset_mouse_invert_once();
    // With the dead zone of the game added back (to_game_axis), or it swallows every slow movement of the mouse
    out.rx = to_game_axis(static_cast<float>(-out.rx) / 32767.0f);
    out.ry = to_game_axis(static_cast<float>(-out.ry) / 32767.0f);
}

// The menus have fixed buttons, as shown there, whatever they are bound to in the game: cross confirms. With
// CircleBackInMenus circle and triangle change places. The original uses triangle to go back and circle only to delete a
// letter of a name.
void apply_menu_buttons(float (&actions)[ACTION_COUNT])
{
    const bool swapped = g_settings.circle_back_in_menus;
    const struct {
        action_t action;
        uint32_t button;
    } BUTTONS[]{{ACTION_JUMP, PAD_CROSS},
                {ACTION_KICK, swapped ? PAD_CIRCLE : PAD_TRIANGLE},
                {ACTION_STICK_TO_WALLS, swapped ? PAD_TRIANGLE : PAD_CIRCLE},
                {ACTION_PUNCH, PAD_SQUARE},
                {ACTION_CAMERA_LOCK_L, PAD_L1},
                {ACTION_CAMERA_LOCK_R, PAD_R1},
                {ACTION_WEB_SHOOT, SOURCE_L2},
                {ACTION_WEB_SWING, SOURCE_R2},
                {ACTION_DPAD_UP, PAD_UP},
                {ACTION_DPAD_DOWN, PAD_DOWN},
                {ACTION_DPAD_LEFT, PAD_LEFT},
                {ACTION_DPAD_RIGHT, PAD_RIGHT},
                {ACTION_DODGE, 0u}};
    static bool s_menu = false;
    static uint32_t s_ignored = 0;

    const bool menu = menu_is_open();
    // A button whose meaning changes counts again after it was let go, otherwise leaving a menu with circle would
    // grab a wall. The same for buttons that closed the options or a question.
    if (menu != s_menu) {
        s_menu = menu;
        s_ignored |= g_pad_sources & (PAD_CIRCLE | PAD_TRIANGLE);
    }
    if (pad_menu_after_dialog()) {
        s_ignored |= g_pad_sources & (PAD_CROSS | PAD_CIRCLE | PAD_TRIANGLE);
    }
    s_ignored &= g_pad_sources;

    for (const auto &entry : BUTTONS) {
        if (menu) {
            actions[entry.action] = (g_pad_sources & entry.button & ~s_ignored) != 0 ? 1.0f : 0.0f;
        } else if (s_ignored != 0 && (g_settings.bindings[entry.action] & s_ignored) != 0) {
            actions[entry.action] = 0.0f;
        }
    }
}

void watch_dodge(bool held)
{
    if (held && !g_dodge_held && !photo_is_active()) {
        g_dodge_until = now_seconds() + DODGE_BUFFER;
        pad_log("dodge pressed");
    }

    g_dodge_held = held;
}

void merge_into(game_pad_state &out, mapped_state pad)
{
    auto &actions = pad.actions;
    apply_menu_buttons(actions);
    watch_dodge(actions[ACTION_DODGE] > 0.5f);
    auto analog = [](uint8_t &target, float value) {
        target = std::max(target, static_cast<uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f));
    };

    analog(out.jump, actions[ACTION_JUMP]);
    analog(out.stick_to_walls, actions[ACTION_STICK_TO_WALLS]);
    analog(out.punch, actions[ACTION_PUNCH]);
    analog(out.kick, actions[ACTION_KICK]);
    analog(out.web_shoot, actions[ACTION_WEB_SHOOT]);
    analog(out.web_swing, actions[ACTION_WEB_SWING]);
    analog(out.left_trigger, actions[ACTION_CAMERA_LOCK_L]);
    analog(out.right_trigger, actions[ACTION_CAMERA_LOCK_R]);

    static constexpr struct {
        action_t action;
        uint8_t flag;
    } FLAGS[]{{ACTION_DPAD_UP, 0x01},
              {ACTION_DPAD_DOWN, 0x02},
              {ACTION_DPAD_LEFT, 0x04},
              {ACTION_DPAD_RIGHT, 0x08},
              {ACTION_PAUSE, 0x10},
              {ACTION_BACK, 0x20},
              {ACTION_L3, 0x40},
              {ACTION_CAMERA_CENTER, 0x80}};
    for (const auto &entry : FLAGS) {
        if (actions[entry.action] > 0.5f) {
            out.flags |= entry.flag;
        }
    }

    merge_stick(out.lx, out.ly, pad.lx, pad.ly);
    float rx = pad.rx;
    float ry = pad.ry;
    if (!menu_is_open()) {
        turn_mouse_view(out);
        turn_view_instead(rx, ry);
    }

    merge_stick(out.rx, out.ry, rx, ry);
}

// For the test script: every vibration with its highest values (0 .. 255) and its length
void log_vibration()
{
    static int s_strong = 0;
    static int s_weak = 0;
    static double s_start = -1.0;
    if (!g_log) {
        return;
    }

    const double now = now_seconds();
    pad_output output;
    {
        section_lock lock;
        output = wanted_output(now);
    }

    if (output.strong != 0 || output.weak != 0) {
        if (s_start < 0.0) {
            s_start = now;
            s_strong = s_weak = 0;
        }

        s_strong = std::max<int>(s_strong, output.strong);
        s_weak = std::max<int>(s_weak, output.weak);
    } else if (s_start >= 0.0) {
        pad_log("Vibration: strong %d, weak %d, %.0f ms", s_strong, s_weak, (now - s_start) * 1000.0);
        s_start = -1.0;
    }
}

// For the test script: direction of the view before, while and after the right stick is moved, in degrees.
// Yaw grows to the right, pitch upwards.
void log_view(const mapped_state &pad)
{
    static bool s_turning = false;
    static double s_next = 0.0;
    static double s_end = 0.0;
    static float s_yaw = 0.0f;
    static float s_pitch = 0.0f;
    static float s_turned[2]{};
    static float s_stick[2]{};

    const auto camera = *reinterpret_cast<const uint32_t *>(0x00959A70);
    const auto matrix = camera != 0 ? *reinterpret_cast<const uint32_t *>(camera + 0x14) : 0;
    if (!g_log || matrix == 0) {
        return;
    }

    constexpr float DEGREES = 57.29578f;
    const auto *forward = reinterpret_cast<const float *>(matrix + 0x20);
    const float yaw = std::atan2(forward[0], forward[2]) * DEGREES;
    const float pitch = std::asin(std::clamp(forward[1], -1.0f, 1.0f)) * DEGREES;
    const double now = now_seconds();
    const auto print = [&](const char *when) {
        pad_log("Camera %s: stick %+.2f %+.2f, yaw %.1f, pitch %.1f, turned %+.1f %+.1f%s", when,
                static_cast<double>(pad.rx), static_cast<double>(pad.ry), static_cast<double>(yaw), static_cast<double>(pitch),
                static_cast<double>(s_turned[0]), static_cast<double>(s_turned[1]), photo_is_active() ? ", photo mode" : "");
    };

    const bool moved = std::abs(pad.rx) + std::abs(pad.ry) > 0.1f;
    if (moved && !s_turning) {
        s_turning = true;
        s_turned[0] = s_turned[1] = s_stick[0] = s_stick[1] = 0.0f;
        s_yaw = yaw;
        s_pitch = pitch;
        s_next = now + 0.25;
        print("before");
    }

    if (!s_turning) {
        return;
    }

    s_turned[0] += std::remainder(yaw - s_yaw, 360.0f);
    s_turned[1] += pitch - s_pitch;
    s_yaw = yaw;
    s_pitch = pitch;
    if (moved) {
        s_end = now + 0.1;
        s_stick[0] = pad.rx;
        s_stick[1] = pad.ry;
        if (now >= s_next) {
            s_next = now + 0.25;
            print("turning");
        }
    } else if (now >= s_end) {
        s_turning = false;
        print("after");
        const bool inverted[2]{g_settings.invert_x, g_settings.invert_y};
        for (int i = 0; i < 2; ++i) {
            if (std::abs(s_stick[i]) > 0.5f) {
                const bool right = (s_stick[i] > 0.0f) != inverted[i] ? s_turned[i] > 1.0f : s_turned[i] < -1.0f;
                pad_log("Camera %s: %s", i == 0 ? "left/right" : "up/down", right ? "right" : "WRONG or at the limit");
            }
        }
    }
}

// The state already contains keyboard and mouse, so the effects fit whatever is used.
void watch_player(const game_pad_state &state)
{
    const auto manager = *reinterpret_cast<const uint8_t *const *>(0x009685DC);

    feedback_input input{};
    input.now = now_seconds();
    input.menu = menu_is_open();
    input.vibration = g_settings.vibration != 0 && manager != nullptr &&
                      (*reinterpret_cast<const uint32_t *>(manager + 0x20) & 2u) == 0;
    input.web_shoot = state.web_shoot > 127;
    input.attack = state.punch > 127 || state.kick > 127;

    section_lock lock;
    feedback_step(g_settings.feedback, input, g_mixer);
}

// replaces the call of 0x0081D240 in pc_joypad_device::poll
int __cdecl hook_get_state(uint32_t user, game_pad_state *out)
{
    using function_t = int(__cdecl *)(uint32_t, game_pad_state *);
    const auto result = reinterpret_cast<function_t>(0x0081D240)(user, out);

    // Port 1; the others belong to no player on the PC.
    if (user == 1) {
        const auto pad = read_pad();
        merge_into(*out, pad);
        log_view(pad);
        log_vibration();

        if (g_settings.vibration == 2) {
            // input_mgr::field_20, bit 1: vibration disabled
            if (auto *manager = *reinterpret_cast<uint8_t **>(0x009685DC); manager != nullptr) {
                *reinterpret_cast<uint32_t *>(manager + 0x20) &= ~2u;
            }
        }

        watch_player(*out);
    }

    return result;
}

// InputSettings::get_state (0x00821E90) is asked directly at a few places, bypassing the joypad device.
float original_action_state(void *self, uint32_t action)
{
    using function_t = float(__fastcall *)(void *, void *, uint32_t);
    return reinterpret_cast<function_t>(0x00821E90)(self, nullptr, action);
}

float stick_action(const mapped_state &pad, uint32_t action)
{
    switch (action) {
    case 16:
        return std::max(pad.ly, 0.0f);
    case 17:
        return std::max(-pad.ly, 0.0f);
    case 18:
        return std::max(-pad.lx, 0.0f);
    case 19:
        return std::max(pad.lx, 0.0f);
    default:
        return 0.0f;
    }
}

// run_state (0x00473650): which direction keys are held
float __fastcall hook_action_state_run(void *self, void *, uint32_t action)
{
    return std::max(original_action_state(self, action), stick_action(read_pad(), action));
}

// Windows dialogs of the PC version (options): turned into arrow keys, return and escape there
float __fastcall hook_action_state_dialog(void *self, void *, uint32_t action)
{
    // Fixed buttons as in every menu
    const auto pad = read_pad();
    const auto held = [](uint32_t button) { return (g_pad_sources & button) != 0 ? 1.0f : 0.0f; };
    float value = stick_action(pad, action);
    switch (action) {
    case 4:
        value = held(PAD_CROSS);
        break;
    case 7:
        value = held(g_settings.circle_back_in_menus ? PAD_CIRCLE : PAD_TRIANGLE);
        break;
    case 16:
        value = std::max(value, held(PAD_UP));
        break;
    case 17:
        value = std::max(value, held(PAD_DOWN));
        break;
    case 18:
        value = std::max(value, held(PAD_LEFT));
        break;
    case 19:
        value = std::max(value, held(PAD_RIGHT));
        break;
    default:
        break;
    }

    return std::max(original_action_state(self, action), value);
}

// pc_joypad_device::vibrate(float), strength 0..1
void __fastcall hook_vibrate(void *self, void *, float strength)
{
    if (*reinterpret_cast<const int *>(static_cast<const uint8_t *>(self) + 0x90) != 0) {
        return;
    }

    if (!(strength >= 0.0f)) {
        strength = 0.0f;
    }

    section_lock lock;
    g_rumble = std::min(strength, 1.0f);
    g_rumble_time = now_seconds();
}

bool __fastcall hook_is_vibrator_present(const void *self)
{
    return *reinterpret_cast<const int *>(static_cast<const uint8_t *>(self) + 0x90) == 0;
}

// Callback of EnumDevices for gamepads (0x00821470). The DirectInput view of a pad has a different
// button order on every model and would be added to ours.
BOOL CALLBACK hook_enum_gamepads(const void *, void *)
{
    return FALSE;
}

//---------------------------------------------------------------------------------------- patches

struct call_patch {
    unsigned long address;
    unsigned long original;
    uintptr_t target;
};

void write_relative(unsigned long address, uint8_t opcode, uintptr_t target)
{
    *reinterpret_cast<uint8_t *>(address) = opcode;
    const auto relative = static_cast<uint32_t>(target - address - 5);
    std::memcpy(reinterpret_cast<void *>(address + 1), &relative, sizeof(relative));
}

bool is_call_to(unsigned long address, unsigned long target)
{
    uint8_t expected[5]{0xE8};
    const auto relative = static_cast<uint32_t>(target - address - 5);
    std::memcpy(expected + 1, &relative, sizeof(relative));
    return modern_ini::bytes_match(address, expected, sizeof(expected));
}

}  // namespace

bool gamepad_last_used(gamepad_usage &out)
{
    if (!g_section_ready) {
        return false;
    }

    section_lock lock;
    int slot = -1;
    for (int i = 0; i < SLOT_COUNT; ++i) {
        const auto &entry = g_slots[i];
        if (entry.connected && entry.last_activity > 0.0 &&
            (slot < 0 || entry.last_activity > g_slots[slot].last_activity)) {
            slot = i;
        }
    }

    double latest = g_script_activity;
    out = {};
    if (slot >= 0 && g_slots[slot].last_activity > latest) {
        latest = g_slots[slot].last_activity;

        // The same pad may show up twice (native and as virtual Xbox pad), the one in use decides.
        const int model = g_active_slot >= 0 && g_slots[g_active_slot].connected &&
                                  latest - g_slots[g_active_slot].last_activity < 0.3
                              ? g_active_slot
                              : slot;
        if (model >= XINPUT_SLOTS) {
            const auto kind = g_hid_kind[model - XINPUT_SLOTS];
            out.sony = kind != hid_kind::nintendo;
            out.dualshock4 = kind == hid_kind::dualshock4;
            out.nintendo = kind == hid_kind::nintendo;
        }
    }

    if (latest <= 0.0) {
        return false;
    }

    out.idle_seconds = now_seconds() - latest;
    return true;
}

const char *gamepad_binding(const char *ini_key)
{
    const int action = g_section_ready ? find_action(ini_key) : -1;
    if (action < 0 || g_settings.table.of[action].empty()) {
        return nullptr;
    }

    return source_name(g_settings.table.of[action].front());
}

const char *gamepad_trigger_binding(const char *ini_key)
{
    const int action = g_section_ready ? find_action(ini_key) : -1;
    if (action >= 0) {
        for (const auto source : g_settings.table.of[action]) {
            if (source == SOURCE_L2 || source == SOURCE_R2) {
                return source_name(source);
            }
        }
    }

    return gamepad_binding(ini_key);
}

bool gamepad_action_down(const char *ini_key)
{
    const int action = g_section_ready ? find_action(ini_key) : -1;
    return action >= 0 && (g_settings.bindings[action] & g_pad_sources) != 0;
}

bool gamepad_nintendo_labels()
{
    return g_settings.nintendo_labels;
}

bool gamepad_dodge_down()
{
    return g_section_ready && g_dodge_held;
}

bool gamepad_dodge_pressed()
{
    return g_section_ready && now_seconds() < g_dodge_until;
}

void gamepad_dodge_consume()
{
    g_dodge_until = -1.0;
}

bool gamepad_auto_wall()
{
    if (g_settings.auto_wall >= 0) {
        return g_settings.auto_wall != 0;
    }

    // The keyboard keeps its own key for walls, and in the classic layout walls stay as in the original.
    gamepad_usage usage;
    return g_section_ready && g_settings.layout != layout_t::classic && g_settings.bindings[ACTION_DODGE] != 0 && gamepad_last_used(usage) && usage.idle_seconds < 2.0;
}

layout_t gamepad_layout()
{
    return g_settings.layout;
}

const table_t &gamepad_table()
{
    return g_settings.table;
}

void gamepad_set_layout(layout_t layout)
{
    if (!g_section_ready) {
        return;
    }

    {
        section_lock lock;
        g_settings.layout = layout;
        use_table(layout == layout_t::custom ? g_settings.custom : preset(layout));
    }

    if (layout == layout_t::custom) {
        for (int i = 0; i < ACTION_COUNT; ++i) {
            save_setting(action_key(i), format(g_settings.table.of[i]));
        }
    }

    save_setting("Layout", layout_name(layout));
}

void gamepad_set_table(const table_t &table)
{
    if (!g_section_ready) {
        return;
    }

    {
        section_lock lock;
        g_settings.custom = table;
        g_settings.layout = layout_t::custom;
        use_table(table);
    }

    for (int i = 0; i < ACTION_COUNT; ++i) {
        save_setting(action_key(i), format(table.of[i]));
    }

    save_setting("Layout", layout_name(layout_t::custom));
}

bool gamepad_assign(int action, size_t slot, uint32_t source, on_conflict mode)
{
    table_t table = g_settings.table;
    if (!g_section_ready || !assign(table, action, slot, source, mode)) {
        return false;
    }

    gamepad_set_table(table);
    return true;
}

bool gamepad_unassign(int action, size_t slot)
{
    table_t table = g_settings.table;
    if (!g_section_ready || !remove(table, action, slot)) {
        return false;
    }

    gamepad_set_table(table);
    return true;
}

void gamepad_capture_start(double timeout)
{
    if (g_section_ready) {
        g_capture.start(now_seconds(), timeout);
    }
}

void gamepad_capture_cancel()
{
    g_capture.cancel();
}

capture::state gamepad_capture_state(uint32_t &source)
{
    source = g_capture.source();
    return g_capture.current();
}

void gamepad_log(const char *text)
{
    pad_log("%s", text);
}

void gamepad_reload()
{
    reload::controller();
}

void gamepad_pulse(float strong, float weak, double seconds)
{
    const auto manager = *reinterpret_cast<const uint8_t *const *>(0x009685DC);
    if (!g_section_ready || g_settings.vibration == 0 || manager == nullptr || (*reinterpret_cast<const uint32_t *>(manager + 0x20) & 2u) != 0) {
        return;
    }
    section_lock lock;
    g_mixer.pulse(now_seconds(), strong, weak, seconds);
}

bool gamepad_button_down(const char *name)
{
    return g_section_ready && (g_pad_sources & find_source(name)) != 0;
}

bool gamepad_click_down(const char *name)
{
    return g_section_ready && (g_pad_clicks & find_source(name)) != 0;
}

bool gamepad_set_combination(const std::vector<std::string> &names)
{
    uint32_t buttons = 0;
    for (const auto &name : names) {
        buttons |= find_source(name);
    }

    if (buttons != (PAD_L3 | PAD_R3)) {
        return false;
    }

    g_combo.set(buttons);
    return true;
}

void gamepad_hold_back(const std::vector<std::string> &names)
{
    g_held_back = 0;
    for (const auto &name : names) {
        g_held_back |= find_source(name);
    }
}

bool gamepad_combination_down()
{
    return g_section_ready && g_combo.fired();
}

bool gamepad_get_options(gamepad_options &out)
{
    out.invert_x = g_settings.invert_x;
    out.invert_y = g_settings.invert_y;
    out.vibration = g_settings.vibration == 0 ? 0.0f : g_settings.vibration_strength;
    return g_section_ready;
}

void gamepad_set_options(const gamepad_options &options)
{
    gamepad_options before;
    if (!gamepad_get_options(before)) {
        return;
    }

    g_settings.invert_x = options.invert_x;
    g_settings.invert_y = options.invert_y;
    if (before.invert_x != options.invert_x) {
        save_setting("InvertCameraX", options.invert_x ? "1" : "0");
    }

    if (before.invert_y != options.invert_y) {
        save_setting("InvertCameraY", options.invert_y ? "1" : "0");
    }

    if (std::abs(before.vibration - options.vibration) > 0.001f) {
        if (g_settings.vibration == 0) {
            save_setting("Vibration", "1");
        }

        char text[16]{};
        std::snprintf(text, sizeof(text), "%.2f", static_cast<double>(options.vibration));
        save_setting("VibrationStrength", text);

        section_lock lock;
        g_settings.vibration = std::max(g_settings.vibration, 1);
        g_settings.vibration_strength = std::clamp(options.vibration, 0.0f, 3.0f);
        g_mixer.pulse(now_seconds(), 0.5f, 0.5f, 0.4);  // to feel the difference
    }
}

bool gamepad_axes(float (&sticks)[4], float &l2, float &r2)
{
    if (!g_section_ready) {
        return false;
    }

    std::copy(g_pad_axes, g_pad_axes + 4, sticks);
    l2 = g_pad_axes[4];
    r2 = g_pad_axes[5];
    return true;
}

bool gamepad_circle_is_back()
{
    return g_section_ready && g_settings.circle_back_in_menus;
}

void gamepad_refresh()
{
    if (g_section_ready) {
        read_pad();
    }
}

void gamepad_patch()
{
    pad_menu_patch();
    if (modern_ini::get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }

    load_settings(true);
    InitializeCriticalSection(&g_section);
    g_section_ready = true;

    auto script = modern_ini::get_string(SECTION, "TestScript", "");
    if (!script.empty()) {
        g_log = true;
        const bool absolute = script.find(':') != std::string::npos || script[0] == '\\' || script[0] == '/';
        g_script.load(absolute ? script : modern_ini::exe_dir() + script);
    }

    const call_patch calls[]{
        {0x0058E677, 0x0081D240, reinterpret_cast<uintptr_t>(&hook_get_state)},
        {0x00473B91, 0x00821E90, reinterpret_cast<uintptr_t>(&hook_action_state_run)},
        {0x00473BAA, 0x00821E90, reinterpret_cast<uintptr_t>(&hook_action_state_run)},
        {0x00473BC4, 0x00821E90, reinterpret_cast<uintptr_t>(&hook_action_state_run)},
        {0x005A507D, 0x00821E90, reinterpret_cast<uintptr_t>(&hook_action_state_dialog)},
        {0x005A50B4, 0x00821E90, reinterpret_cast<uintptr_t>(&hook_action_state_dialog)},
        {0x005A50E6, 0x00821E90, reinterpret_cast<uintptr_t>(&hook_action_state_dialog)},
    };

    for (const auto &patch : calls) {
        if (is_call_to(patch.address, patch.original)) {
            write_relative(patch.address, 0xE8, patch.target);
        } else {
            pad_log("unexpected bytes at 0x%08lX, location skipped", patch.address);
        }
    }

    wall_stick_patch();

    // vtable of pc_joypad_device (0x0088EA80)
    {
        // Also with Vibration=0, it can be switched on in the menu.
        auto *vibrate = reinterpret_cast<uint32_t *>(0x0088EAB8);
        auto *present = reinterpret_cast<uint32_t *>(0x0088EAC0);
        if (*vibrate == 0x0058E460 && *present == 0x0058E520) {
            *vibrate = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hook_vibrate));
            *present = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hook_is_vibrator_present));
        } else {
            pad_log("unexpected joypad table, no vibration");
        }
    }

    if (modern_ini::get_int(SECTION, "DisableDirectInputPads", 1) != 0) {
        static constexpr unsigned long CALLBACK_ADDRESS = 0x00821470;
        static constexpr uint8_t EXPECTED[]{0x8B, 0x44, 0x24, 0x04, 0x8B, 0x4C, 0x24, 0x08};
        if (modern_ini::bytes_match(CALLBACK_ADDRESS, EXPECTED, sizeof(EXPECTED))) {
            write_relative(CALLBACK_ADDRESS, 0xE9, reinterpret_cast<uintptr_t>(&hook_enum_gamepads));
        } else {
            pad_log("unexpected bytes at 0x%08lX, DirectInput gamepads stay active", CALLBACK_ADDRESS);
        }
    }

    pad_log("controller support installed, layout %s", layout_name(g_settings.layout));
}

void reload::controller()
{
    if (!g_section_ready) {
        return;
    }
    section_lock lock;
    const bool log = g_log;  // the test script switches it on by itself
    const auto before = g_settings;
    load_settings(false);
    g_log = g_log || log;
    if (g_settings.vibration != 0 && (before.vibration == 0 || std::abs(before.vibration_strength - g_settings.vibration_strength) > 0.001f)) {
        g_mixer.pulse(now_seconds(), 0.5f, 0.5f, 0.4);  // to feel the difference
    }
}

void gamepad_test_input(bool on, float lx, float ly, const char *button)
{
    g_test_input = on;
    g_test_state = {};
    if (on) {
        g_test_state.lx = lx;
        g_test_state.ly = ly;
        g_test_state.buttons = button != nullptr ? find_source(button) & 0xFFFFu : 0u;
    }
}
