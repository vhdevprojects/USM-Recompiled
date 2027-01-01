#include "forwards.h"

#include "console.h"
#include "game.h"
#include "utility.h"

#include "src/utility/trace.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <dinput.h>
#include <windows.h>


#define TEXT_START 0x00401000
#define TEXT_END 0x00988000

// The patched range spans .text, .rdata and .data, which all have different
// protections, so the original protection has to be saved for every region.
struct saved_region {
    void *base;
    SIZE_T size;
    DWORD protect;
};

static saved_region saved_regions[64];
static size_t saved_region_count = 0;

BOOL restore_text_perms()
{
    BOOL result = TRUE;
    while (saved_region_count > 0) {
        const auto &region = saved_regions[--saved_region_count];

        DWORD unused = 0;
        if (!VirtualProtect(region.base, region.size, region.protect, &unused)) {
            result = FALSE;
        }
    }

    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);

    return result;
}

BOOL set_text_to_writable()
{
    uintptr_t address = TEXT_START;
    while (address < TEXT_END) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (saved_region_count == std::size(saved_regions) ||
            VirtualQuery(bit_cast<void *>(address), &mbi, sizeof(mbi)) == 0) {
            restore_text_perms();
            return FALSE;
        }

        const auto region_end = bit_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        const SIZE_T size = std::min<uintptr_t>(region_end, TEXT_END) - address;

        auto &region = saved_regions[saved_region_count];
        region.base = bit_cast<void *>(address);
        region.size = size;
        if (!VirtualProtect(region.base, size, PAGE_EXECUTE_READWRITE, &region.protect)) {
            restore_text_perms();
            return FALSE;
        }

        ++saved_region_count;
        address += size;
    }

    return TRUE;
}

BOOL install_patches()
{
    sp_log("Installing patches\n");

    sp_log("Patches have been installed\n");

    return TRUE;
}

static constexpr uint32_t NOP = 0x90;

void set_nop(ptrdiff_t address, size_t num_bytes)
{
    usm_patch_note(static_cast<uint32_t>(address), 5, static_cast<uint32_t>(num_bytes), 0);
    for (size_t i = 0u; i < num_bytes; ++i) {
        *bit_cast<uint8_t *>(static_cast<size_t>(address) + i) = NOP;
    }
}

#define REDIRECT_WITH_NOP(addr, my_func)                                       \
    {                                                                          \
        *(uint8_t *)addr = 0xE8;                                               \
        *(uint32_t *)((uint8_t *)(addr + 1)) = ((uint32_t)my_func) - addr - 5; \
        *(uint8_t *)(addr + 5) = NOP;                                          \
        sp_log("Patched function sub_%08X with %s", addr, #my_func);           \
    }

#define MOVE(addr, my_func)                                         \
    {                                                               \
        *bit_cast<uint8_t *>(addr) = 0xB9;                          \
        *(uint32_t *)((uint8_t *)(addr + 1)) = ((uint32_t)my_func); \
        *bit_cast<uint8_t *>(addr + 5) = NOP;                       \
    }

extern int __stdcall myWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd);

void redirect_winmain()
{
    REDIRECT(0x00822556, myWinMain);
}

HANDLE __stdcall HookCreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                                 LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition,
                                 DWORD dwFlagsAndAttributes, HANDLE hTemplateFile)
{
    //sp_log("HookCreateFileA %s, return_address = 0x%08X", lpFileName, getReturnAddress);

    return CreateFileA(lpFileName,
                       dwDesiredAccess,
                       dwShareMode,
                       lpSecurityAttributes,
                       dwCreationDisposition,
                       dwFlagsAndAttributes,
                       hTemplateFile);
}

BOOL __stdcall HookReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead, LPDWORD lpNumberOfBytesRead,
                            LPOVERLAPPED lpOverlapped)
{
    //sp_log("HookReadFile 0x%08X, return_address = 0x%08X", hFile, getReturnAddress);

    return ReadFile(hFile, lpBuffer, nNumberOfBytesToRead, lpNumberOfBytesRead, lpOverlapped);
}

unsigned int hook_controlfp(unsigned int, unsigned int)
{
    return {};
}

static void *HookVTableFunction(void *pVTable, void *fnHookFunc, int nOffset)
{
    intptr_t ptrVtable = *((intptr_t *)pVTable);  // Pointer to our chosen vtable
    intptr_t ptrFunction =
        ptrVtable +
        sizeof(intptr_t) *
            nOffset;  // The offset to the function (remember it's a zero indexed array with a size of four bytes)
    intptr_t ptrOriginal = *((intptr_t *)ptrFunction);  // Save original address

    // Edit the memory protection so we can modify it
    MEMORY_BASIC_INFORMATION mbi;
    VirtualQuery((LPCVOID)ptrFunction, &mbi, sizeof(mbi));
    VirtualProtect(mbi.BaseAddress, mbi.RegionSize, PAGE_EXECUTE_READWRITE, &mbi.Protect);

    // Overwrite the old function with our new one
    *((intptr_t *)ptrFunction) = (intptr_t)fnHookFunc;

    // Restore the protection
    VirtualProtect(mbi.BaseAddress, mbi.RegionSize, mbi.Protect, &mbi.Protect);

    // Return the original function address incase we want to call it
    return (void *)ptrOriginal;
}

uint32_t keys[256];

void GetDeviceStateHandleKeyboardInput(LPVOID lpvData)
{
    BYTE *keysCurrent = (BYTE *)lpvData;

    for (auto i = 0u; i < 256u; ++i) {
        if (keysCurrent[i] != 0) {
            ++keys[i];
        } else {
            keys[i] = 0;
        }
    }
}


typedef int(__stdcall *GetDeviceState_ptr)(IDirectInputDevice8 *, DWORD, LPVOID);
GetDeviceState_ptr GetDeviceStateOriginal = nullptr;

HRESULT __stdcall GetDeviceStateHook(IDirectInputDevice8 *self, DWORD cbData, LPVOID lpvData)
{
    HRESULT res = GetDeviceStateOriginal(self, cbData, lpvData);

    printf("cbData %d %d %d\n", int(cbData), sizeof(DIJOYSTATE), sizeof(DIJOYSTATE2));

    //keyboard time babyyy
    if (cbData == 256) {
        GetDeviceStateHandleKeyboardInput(lpvData);
    }

    auto g_state = []() -> game_state {
        if (g_game_ptr != nullptr) {
            return g_game_ptr->get_cur_state();
        }

        return static_cast<game_state>(0);
    }();

    if (g_state != game_state::RUNNING && g_console == nullptr) {
        return res;
    }

    static constexpr struct {
        int key;
        char sym;
    } char_keys[] = {{DIK_A, 'a'}, {DIK_B, 'b'}, {DIK_C, 'c'}, {DIK_D, 'd'}, {DIK_E, 'e'}, {DIK_F, 'f'}, {DIK_G, 'g'},
                     {DIK_H, 'h'}, {DIK_I, 'i'}, {DIK_J, 'j'}, {DIK_K, 'k'}, {DIK_L, 'l'}, {DIK_M, 'm'}, {DIK_N, 'n'},
                     {DIK_O, 'o'}, {DIK_P, 'p'}, {DIK_Q, 'q'}, {DIK_R, 'r'}, {DIK_S, 's'}, {DIK_T, 't'}, {DIK_U, 'u'},
                     {DIK_V, 'v'}, {DIK_W, 'w'}, {DIK_X, 'x'}, {DIK_Y, 'y'}, {DIK_Z, 'z'}};

    static constexpr struct {
        int key;
        char sym;
    } num_keys[] = {{DIK_1, '1'},
                    {DIK_2, '2'},
                    {DIK_3, '3'},
                    {DIK_4, '4'},
                    {DIK_5, '5'},
                    {DIK_6, '6'},
                    {DIK_7, '7'},
                    {DIK_8, '8'},
                    {DIK_9, '9'},
                    {DIK_0, '0'}};

    auto key_is_pressed = [](int i) -> bool {
        auto res = (keys[i] == 2);
        if (res)
            keys[i] = 0;

        return res;
    };

    auto char_key_is_pressed = []() -> char {
        for (auto &k : char_keys) {
            if (keys[k.key] == 2) {
                keys[k.key] = 0;
                return k.sym;
            }
        }

        return 0;
    };

    auto num_key_is_pressed = []() -> char {
        for (auto &k : num_keys) {
            if (keys[k.key] == 2) {
                keys[k.key] = 0;
                return k.sym;
            }
        }

        return 0;
    };

    if (key_is_pressed(DIK_GRAVE)) {
        _kbevcb(KeyEvent::Press, KB_TILDE);
    }

    if (g_console == nullptr) {
        return res;
    }

    if (g_console->isVisible()) {
        if (key_is_pressed(DIK_TAB)) {
            _kbevcb(KeyEvent::Press, KB_TAB);
        } else if (key_is_pressed(DIK_RETURN)) {
            _kbevcb(KeyEvent::Press, KB_RETURN);
        } else if (key_is_pressed(DIK_HOME)) {
            _kbevcb(KeyEvent::Press, KB_HOME);
        } else if (key_is_pressed(DIK_END)) {
            _kbevcb(KeyEvent::Press, KB_END);
        } else if (key_is_pressed(DIK_PGUP)) {
            _kbevcb(KeyEvent::Press, KB_PAGEUP);
        } else if (key_is_pressed(DIK_PGDN)) {
            _kbevcb(KeyEvent::Press, KB_PAGEDOWN);
        } else if (key_is_pressed(DIK_UP)) {
            _kbevcb(KeyEvent::Press, KB_UP);
        } else if (key_is_pressed(DIK_DOWN)) {
            _kbevcb(KeyEvent::Press, KB_DOWN);
        } else if (key_is_pressed(DIK_BACKSPACE)) {
            _kbevcb(KeyEvent::Press, KB_BACKSPACE);
        } else if (key_is_pressed(DIK_MINUS)) {
            _kbchcb('_');
        } else if (key_is_pressed(DIK_SPACE)) {
            _kbchcb(' ');
        } else if (char ch = char_key_is_pressed(); ch != 0) {
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                _kbchcb(toupper(ch));
            } else {
                _kbchcb(ch);
            }
        } else if (char ch = num_key_is_pressed(); ch != 0) {
            if ((GetKeyState(VK_SHIFT) & 0x8000)) {
                if (ch == '9') {
                    _kbchcb('(');
                } else if (ch == '0') {
                    _kbchcb(')');
                }
            } else {
                _kbchcb(ch);
            }
        }
    }

    if (g_console->isVisible()) {
        memset(lpvData, 0, cbData);
    }

    //printf("Device State called %08X %d\n", this, cbData);

    return res;
}

typedef HRESULT(__stdcall *GetDeviceData_ptr)(IDirectInputDevice8 *, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);
GetDeviceData_ptr GetDeviceDataOriginal = nullptr;

HRESULT __stdcall GetDeviceDataHook(IDirectInputDevice8 *self, DWORD cbObjectData, LPDIDEVICEOBJECTDATA rgdod,
                                    LPDWORD pdwInOut, DWORD dwFlags)
{
    HRESULT res = GetDeviceDataOriginal(self, cbObjectData, rgdod, pdwInOut, dwFlags);

    printf("data\n");
    if (res == DI_OK) {
        printf("All gud\n");
        for (auto i = 0u; i < *pdwInOut; ++i) {
            if (LOBYTE(rgdod[i].dwData) > 0) {
                if (rgdod[i].dwOfs == DIK_ESCAPE) {
                    printf("Pressed escaped\n");
                    __debugbreak();
                }
            }
        }
    }
    //printf("Device Data called %08X\n", this);

    return res;
}

typedef HRESULT(__stdcall *IDirectInput8CreateDevice_ptr)(IDirectInput8W *, const GUID *, LPDIRECTINPUTDEVICE8W *,
                                                          LPUNKNOWN);
IDirectInput8CreateDevice_ptr createDeviceOriginal = nullptr;

HRESULT __stdcall IDirectInput8CreateDeviceHook(IDirectInput8W *self, const GUID *guid, LPDIRECTINPUTDEVICE8W *device,
                                                LPUNKNOWN unk)
{
    //printf("CreateDevice %d %d %d %d %d %d %d\n", *guid, GUID_SysMouse, GUID_SysKeyboard, GUID_SysKeyboardEm, GUID_SysKeyboardEm2, GUID_SysMouseEm, GUID_SysMouseEm2);
    sp_log("Guid = {%08lX-%04hX-%04hX-%02hhX%02hhX-%02hhX%02hhX%02hhX%02hhX%02hhX%02hhX}\n",
           guid->Data1,
           guid->Data2,
           guid->Data3,
           guid->Data4[0],
           guid->Data4[1],
           guid->Data4[2],
           guid->Data4[3],
           guid->Data4[4],
           guid->Data4[5],
           guid->Data4[6],
           guid->Data4[7]);

    HRESULT res = createDeviceOriginal(self, guid, device, unk);

    if (IsEqualGUID(GUID_SysMouse, *guid))
        return res;  // ignore mouse

    if (IsEqualGUID(GUID_SysKeyboard, *guid)) {
        sp_log("Found the keyboard");
    } else {
        sp_log("Hooking something different...maybe a controller");
    }

    if (GetDeviceStateOriginal == nullptr) {
        GetDeviceStateOriginal = (GetDeviceState_ptr)HookVTableFunction((void *)*device, (void *)GetDeviceStateHook, 9);
    }

    if (GetDeviceDataOriginal == nullptr) {
        GetDeviceDataOriginal = (GetDeviceData_ptr)HookVTableFunction((void *)*device, (void *)GetDeviceDataHook, 10);
    }

    return res;
}

typedef HRESULT(__stdcall *DirectInput8Create_ptr)(HINSTANCE hinst, DWORD dwVersion, REFIID riidltf, LPVOID *ppvOut,
                                                   LPUNKNOWN punkOuter);
HRESULT __stdcall HookDirectInput8Create(HINSTANCE hinst, DWORD dwVersion, REFIID riidltf, LPVOID *ppvOut,
                                         LPUNKNOWN punkOuter)
{
    DirectInput8Create_ptr caller = (decltype(caller))*(void **)0x00987944;
    HRESULT res = caller(hinst, dwVersion, riidltf, ppvOut, punkOuter);

    IDirectInput8 *iDir = (IDirectInput8 *)(*ppvOut);

    if (createDeviceOriginal == nullptr) {
        createDeviceOriginal =
            (IDirectInput8CreateDevice_ptr)HookVTableFunction((void *)iDir, (void *)IDirectInput8CreateDeviceHook, 3);
    }

    return res;
}

extern BOOL install_redirects();

BOOL install_hooks()
{
    return set_text_to_writable() && install_redirects() && install_patches() && restore_text_perms();
}

static LONG CALLBACK flush_log_on_exception(EXCEPTION_POINTERS *info)
{
    const auto code = info->ExceptionRecord->ExceptionCode;
    if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_BREAKPOINT || code == EXCEPTION_STACK_OVERFLOW) {
        fflush(stdout);
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD fdwReason, [[maybe_unused]] LPVOID lpvReserved)
{
    //printf("DLLMain %lu 0x%08X\n", fdwReason, (int) lpvReserved);

    if (fdwReason == DLL_PROCESS_ATTACH) {
        char *args = GetCommandLine();
        if (strstr(args, " -log")) {
            // write to a file next to the exe; the handler makes sure the last lines survive a crash
            if (freopen("usm_log.txt", "w", stdout) != nullptr) {
                setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
                g_log_enabled = true;
                AddVectoredExceptionHandler(1, flush_log_on_exception);
            }
        } else if (strstr(args, " -console")) {
            AllocConsole();
            if (!freopen("CONOUT$", "w", stdout)) {
                MessageBoxA(NULL, "Error", "Couldn't allocate console...Closing", 0);
                return FALSE;
            }
            g_log_enabled = true;
        }

        return install_hooks();

    } else if (fdwReason == DLL_PROCESS_DETACH) {
        FreeConsole();
    }

    return TRUE;
}
