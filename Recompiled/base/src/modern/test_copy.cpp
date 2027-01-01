#include "test_copy.h"

#include "controller_ini.h"
#include "photo.h"
#include "ui_canvas.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>

#include "func_wrapper.h"
#include "utility.h"

namespace {

std::deque<std::wstring> g_shots;
uint32_t g_original_picture = 0;

bool __cdecl own_folder(const char *folder, const char *, char *out, unsigned int size)
{
    const std::string path = modern_ini::exe_dir() + "userdata\\" + folder;
    if (path.size() >= size) {
        return false;
    }
    std::strcpy(out, path.c_str());
    return true;
}

// The lock against a second start in the original WinMain
HANDLE __stdcall create_mutex(LPSECURITY_ATTRIBUTES attributes, BOOL owner, LPCSTR name)
{
    const bool lock = name != nullptr && std::strcmp(name, "USM") == 0;
    const HANDLE result = CreateMutexA(attributes, owner, lock ? nullptr : name);
    if (lock) {
        SetLastError(ERROR_SUCCESS);
    }
    return result;
}

// Called between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_original_picture)();
    auto *dev = ui::device();
    if (g_shots.empty() || dev == nullptr) {
        return;
    }
    static bool busy = false;
    if (busy && photo_save_result() == photo_save::busy) {
        return;
    }
    busy = true;
    photo_save_picture(dev, g_shots.front().c_str());
    g_shots.pop_front();
}

HWND WINAPI create_window(DWORD ex, LPCSTR type, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE module, void *data)
{
    const bool top = parent == nullptr && (style & WS_CHILD) == 0;
    const auto window = CreateWindowExA(top ? ex | WS_EX_NOACTIVATE : ex, type, title, top ? style & ~WS_VISIBLE : style, x, y, w, h, parent, menu, module, data);
    if (top && window != nullptr) {
        SetWindowPos(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | ((style & WS_VISIBLE) != 0 ? SWP_SHOWWINDOW : 0));
    }
    return window;
}

BOOL WINAPI show_window(HWND window, int command)
{
    if (command == SW_HIDE || GetParent(window) != nullptr) {
        return ShowWindow(window, command);
    }
    return SetWindowPos(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

BOOL WINAPI no_foreground(HWND) { return TRUE; }
HWND WINAPI no_focus(HWND) { return nullptr; }

void replace_import(const char *name, void *function)
{
    auto *base = reinterpret_cast<uint8_t *>(GetModuleHandleA(nullptr));
    const auto *head = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
    const auto rva = head->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    const void *old = reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("user32.dll"), name));
    for (const auto *entry = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + rva); rva != 0 && entry->Name != 0; ++entry) {
        for (auto *slot = reinterpret_cast<void **>(base + entry->FirstThunk); *slot != nullptr; ++slot) {
            DWORD protection = 0;
            if (*slot == old && VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &protection)) {
                *slot = function;
                VirtualProtect(slot, sizeof(*slot), protection, &protection);
            }
        }
    }
}

}  // namespace

bool test_copy_in_background()
{
    static const bool background = test_copy_active() && GetEnvironmentVariableA("USM_BACKGROUND", nullptr, 0) != 0;
    return background;
}

bool test_copy_active()
{
    static const bool active = GetEnvironmentVariableA("USM_TEST_COPY", nullptr, 0) != 0;
    return active;
}

void test_copy_shot(const char *name)
{
    if (test_copy_active()) {
        g_shots.emplace_back(name, name + std::strlen(name));
    }
}

void test_copy_patch()
{
    if (!test_copy_active()) {
        return;
    }
    if (test_copy_in_background()) {
        replace_import("CreateWindowExA", reinterpret_cast<void *>(create_window));
        replace_import("ShowWindow", reinterpret_cast<void *>(show_window));
        replace_import("SetForegroundWindow", reinterpret_cast<void *>(no_foreground));
        replace_import("BringWindowToTop", reinterpret_cast<void *>(no_foreground));
        replace_import("SetFocus", reinterpret_cast<void *>(no_focus));
        replace_import("SetActiveWindow", reinterpret_cast<void *>(no_focus));
    }
    SET_JUMP(0x0081BE00, own_folder);
    auto *import = reinterpret_cast<void **>(0x0086F0E4);  // CreateMutexA
    DWORD old = 0;
    if (VirtualProtect(import, sizeof(*import), PAGE_READWRITE, &old)) {
        *import = reinterpret_cast<void *>(create_mutex);
        VirtualProtect(import, sizeof(*import), old, &old);
    }
    const auto at = 0x0076E999u;
    if (*reinterpret_cast<const uint8_t *>(at) == 0xE8) {
        g_original_picture = at + 5 + *reinterpret_cast<const int32_t *>(at + 1);
        REDIRECT(0x0076E999, finish_picture);
    }
}
