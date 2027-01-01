#include "aeps.h"
#include "modern/test_copy.h"
#include "app.h"
#include "common.h"
#include "cursor.h"
#include "cut_scene.h"
#include "debug_struct.h"
#include "entity_handle_manager.h"
#include "femanager.h"
#include "fileusm.h"
#include "func_wrapper.h"
#include "frontendmenusystem.h"
#include "game.h"
#include "game_settings.h"
#include "gamepadinput.h"
#include "igofrontend.h"
#include "igozoomoutmap.h"
#include "ini_parser.h"
#include "input_action.h"
#include "input_mgr.h"
#include "inputsettings.h"
#include "link_system.h"
#include "mstring.h"
#include "nal_system.h"
#include "nfl_driver.h"
#include "nfl_system.h"
#include "ngl.h"
#include "os_developer_options.h"
#include "os_file.h"
#include "pausemenusystem.h"
#include "rumble_manager.h"
#include "settings.h"
#include "timer.h"
#include "tl_system.h"
#include "variables.h"
#include "vtbl.h"
#include "window_manager.h"

#include "input.h"

#include <ctime>
#include <corecrt_startup.h>

#include <cassert>
#include <cstdio>

#include <dinput.h>
#include <direct.h>

#include <float.h>

#include <dsound.h>

#include <dxdiag.h>


void register_class_and_create_window(LPCSTR lpClassName, LPCSTR lpWindowName, int X, int Y, int a5, int a6, WNDPROC a7,
                                      HINSTANCE hInstance, int a9, DWORD dwStyle);

void sub_76F320()
{
    if constexpr (1) {
        struct Vtbl {
            int empty[7];
            void(__fastcall *field_1C)(void *, void *, int, int, int);
        };

        auto address = get_vtbl(nglGetMeshFileDirectory());

        if (bit_cast<std::ptrdiff_t>(address) != 0x008B8180) {
            sp_log("Invalid address of vtable = 0x%08X", address);

            set_vtbl(nglGetMeshFileDirectory(), 0x008B8180);

            address = get_vtbl(nglGetMeshFileDirectory());
        }

        Vtbl *vtbl = CAST(vtbl, address);

        vtbl->field_1C(nglGetMeshFileDirectory(), nullptr, 1, 1, 1);  // 0x008B8180 -> sub_560770
    } else {
        CDECL_CALL(0x0076F320);
    }
}

bool sub_5A3AA0(const char *a1, char *a2)
{
    bool(__cdecl * func)(const char *a1, char *a2) = CAST(func, 0x005A3AA0);
    return func(a1, a2);
}

static bool &ALLOW_ERROR_POPUPS = var<bool>(0x00922A30);

void sub_597720(LPCSTR lpText)
{
    char Dest[2048];
    char Format[2056];

    sprintf(Dest, "%s\n", lpText);
    OutputDebugStringA(Dest);

    {
        mString v1{Dest};
        CDECL_CALL(0x0051AB90, &v1);
    }

    sprintf(Format, "Error: \r\n%s", Dest);
    CDECL_CALL(0x005975C0, Format, 1, 1);
    if (ALLOW_ERROR_POPUPS) {
        MessageBoxA(window_manager::instance()->field_4, lpText, "Error", 0x11010u);
    }

    link_system::send_command();
    _flushall();
    exit(-1);
}

LONG __stdcall TopLevelExceptionFilter(EXCEPTION_POINTERS *pExceptionInfo)
{
    return (LONG)STDCALL(0x00597830, pExceptionInfo);
}

void sub_81E130(int *a1)
{
    CDECL_CALL(0x0081E130, a1);
}

void sub_81C1A0()
{
    CDECL_CALL(0x0081C1A0);
}

void init_assert_handler()
{
    CDECL_CALL(0x005BC9B0);
}

void sub_5C9EA0()
{
    CDECL_CALL(0x005C9EA0);
}

//@orig
//0x0081BD80
void create_directory(const char *str)
{
    if constexpr (1) {
        char Dest[260];

        strncpy(Dest, str, 260u);
        if (Dest[0]) {
            auto *v1 = Dest;
            char v2;
            do {
                if (*v1 == '\\') {
                    *v1 = 0;
                    mkdir(Dest);
                    *v1 = '\\';
                }
                v2 = (v1++)[1];
            } while (v2);
        }

        mkdir(Dest);
    } else {
        CDECL_CALL(0x0081BD80, str);
    }
}

//@orig
//0x005B2240
void replace_if_find(char *begin, char *end, const char &a3, const char &a4)
{
    if constexpr (0) {
        for (auto *i = begin; i != end; ++i) {
            if (*i == a3) {
                *i = a4;
            }
        }
    } else {
        std::replace(begin, end, a3, a4);
    }
}

//@orig
//0x005948B0
void parse_cmd(const char *str)
{
    TRACE("parse_cmd");

    if constexpr (1) {
        char Dest[1024]{};
        strncpy(Dest, str, 1023u);
        for (auto *i = strtok(Dest, " "); i != nullptr; i = strtok(nullptr, " ")) {
            if (strnicmp(i, "pack", strlen(i)) == 0 || strnicmp(i, "repack", strlen(i)) == 0) {
                g_is_the_packer = true;
            } else if (strnicmp(i, "smokelevel", strlen(i)) == 0 || strnicmp(i, "runlevel", strlen(i)) == 0) {
                strcpy(g_scene_name, strtok(nullptr, " "));
                if (strnicmp(i, "smokelevel", strlen(i)) == 0) {
                    os_developer_options::instance->set_flag(75, true);
                }

                os_developer_options::instance->set_flag(76, true);
            } else if (strnicmp(i, "smoketest", strlen(i)) == 0) {
                os_developer_options::instance->set_flag(75, true);
            } else if (strnicmp(i, "-entityids", strlen(i))) {
                if (strlen(i) > 2 && strnicmp(i, "-f", 2u) == 0) {
                    mString v13{i};

                    auto v2 = v13.find({2}, '=');
                    auto v3 = v2;
                    if (v2 != -1) {
                        mString v16 = v13.slice(2, v2);

                        mString v17 = v13.slice(v3 + 1, v13.size());

                        if (v16.size() && v17.size() == 1) {
                            if (*v17.c_str() == '1') {
                                os_developer_options::instance->set_flag(v16, true);
                            } else if (*v17.c_str() == '0') {
                                os_developer_options::instance->set_flag(v16, false);
                            }
                        }
                    }

                } else if (strlen(i) > 2 && strnicmp(i, "-i", 2u) == 0) {
                    mString v15{i};

                    auto v4 = v15.find({2}, '=');
                    if (v4 != -1) {
                        mString v20 = v15.slice(2, v4);

                        mString v21 = v15.slice(v4 + 1, v15.size());

                        if (v20.size() && v21.size()) {
                            auto v7 = atoi(v21.c_str());
                            os_developer_options::instance->set_int(v20, v7);
                        }
                    }

                } else if (strlen(i) > 2 && strnicmp(i, "-s", 2u) == 0) {
                    char v22[260]{};
                    copy_str(v22, i, 260u);

                    char v11 = ' ';
                    char v12 = '#';
                    replace_if_find(v22, &v22[strlen(v22)], v12, v11);
                    mString v14{v22};

                    auto v8 = v14.find({2}, '=');
                    if (v8 != -1) {
                        mString v19 = v14.slice(2, v8);

                        mString v18 = v14.slice(v8 + 1, v14.size());

                        if (v19.size() && v18.size()) {
                            os_developer_options::instance->set_string(v19, v18);
                        }
                    }
                }
            }
        }
    } else {
        CDECL_CALL(0x005948B0, str);
    }
}

#include <dxerr8.h>

//@orig
//0x0081E2D0
void create_sound_ifc(HWND a1)
{
    if constexpr (0) {
        HRESULT hr = -1;
        if (g_directSound != nullptr ||
            (hr = DirectSoundCreate8(&IID_IDirectSound8, &g_directSound, nullptr), g_directSound != nullptr)) {
            IDirectSound8_SetCooperativeLevel(g_directSound, a1, DISCL_NONEXCLUSIVE);
        }

        if (FAILED(hr)) {
            char tempstr[512]{};
            sprintf(tempstr, "DirectSound8Create error: %s - %s", DXGetErrorString8(hr), DXGetErrorDescription8(hr));
            MessageBox(nullptr, tempstr, "Error", MB_OK | MB_ICONINFORMATION);
        }
    } else {
        CDECL_CALL(0x0081E2D0, a1);
    }

    assert(g_directSound != nullptr);
}

void sub_581780()
{
    _controlfp(0x300u, 0x300u);
    _controlfp(_PC_24, _MCW_PC);
}

static bool &byte_965BF7 = var<bool>(0x00965BF7);

void sub_5BCA60(int a1, int a2)
{
    if constexpr (1) {
        static auto &dword_9680A0 = var<int (*)(int, int, int)>(0x009680A0);
        static int &dword_9682CC = var<int>(0x009682CC);

        if (dword_9680A0 != nullptr) {
            dword_9680A0(a1, a2, dword_9682CC);
        }
    } else {
        CDECL_CALL(0x005BCA60, a1, a2);
    }
}

void sub_5BCA80(int a1)
{
    if constexpr (1) {
        static auto &dword_9680A4 = var<int(__cdecl *)(int, int)>(0x009680A4);

        static auto &dword_9682D8 = var<int>(0x009682D8);

        if (dword_9680A4 != nullptr) {
            sp_log("dword_9680A4 = 0x%08X", dword_9680A4);

            dword_9680A4(a1, dword_9682D8);
        }
    } else {
        CDECL_CALL(0x005BCA80, a1);
    }
}

static auto &byte_88CC68 = var<char[1]>(0x0088CC68);

//@orig
//0x005941A0
LRESULT __stdcall WindowProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    if constexpr (1) {
        LRESULT result;

        if (Msg <= WM_KEYUP) {
            if (Msg != WM_KEYUP) {
                switch (Msg) {
                case WM_DESTROY: {
                    ClipCursor(nullptr);
                    PostQuitMessage(0);
                    return 0;
                }
                case WM_CLOSE: {
                    if (byte_965BF7) {
                        byte_922994 = true;
                        dword_922908 = 2;
                        g_cursor->sub_5B0D70();
                        g_cursor->field_120 = true;
                    }

                    return 0;
                }
                case WM_ACTIVATEAPP: {
                    if (byte_965BF9 == (wParam != 0)) {
                        return DefWindowProcA(hWnd, Msg, wParam, lParam);
                    }

                    byte_965BF9 = (wParam != 0);
                    if (os_developer_options::instance != nullptr &&
                        os_developer_options::instance->get_flag(static_cast<os_developer_options::flags_t>(117))) {
                        byte_965BF9 = true;
                    }

                    if (g_game_ptr == nullptr || !byte_965BF9) {
                        return DefWindowProcA(hWnd, Msg, wParam, lParam);
                    }

                    g_timer->sub_582180();
                    return DefWindowProcA(hWnd, Msg, wParam, lParam);
                }
                case WM_SETCURSOR: {
                    if (!hCursor) {
                        return DefWindowProcA(hWnd, Msg, wParam, lParam);
                    }

                    SetCursor(hCursor);
                    return 0;
                }
                case WM_KEYDOWN: {
                    g_cursor->sub_5B0D70();
                    sub_5BCA60(1, byte_88CC68[(uint16_t)wParam]);
                    result = DefWindowProcA(hWnd, Msg, wParam, lParam);
                    break;
                }
                default:
                    return DefWindowProcA(hWnd, Msg, wParam, lParam);
                }

                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }

            sub_5BCA60(0, byte_88CC68[static_cast<uint16_t>(wParam)]);

            if (g_femanager.m_pause_menu_system != nullptr && g_femanager.m_pause_menu_system->m_index != -1) {
            LABEL_24:

                auto *pause_menu_system = g_femanager.m_pause_menu_system;
                pause_menu_system->HandleMessage(WM_KEYUP, wParam, lParam);

                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }

            if (g_femanager.m_fe_menu_system != nullptr && g_femanager.m_fe_menu_system->m_index != -1) {
                if (g_femanager.m_pause_menu_system->m_index == -1) {
                    auto *frontend_menu_system = g_femanager.m_fe_menu_system;
                    frontend_menu_system->HandleMessage(WM_KEYUP, wParam, lParam);

                    return DefWindowProcA(hWnd, Msg, wParam, lParam);
                }
                goto LABEL_24;
            }

            return DefWindowProcA(hWnd, Msg, wParam, lParam);
        }

        if (Msg > WM_SYSCOMMAND) {
            switch (Msg) {
            case WM_MOUSEMOVE:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
            case WM_MOUSEWHEEL: {
                if (g_femanager.m_pause_menu_system != nullptr && g_femanager.m_pause_menu_system->m_index != -1) {
                    goto LABEL_43;
                }

                if (g_femanager.m_fe_menu_system != nullptr && g_femanager.m_fe_menu_system->m_index != -1) {
                    if (g_femanager.m_pause_menu_system->m_index == -1) {
                        auto *frontend_menu_system = g_femanager.m_fe_menu_system;

                        auto *vtbl = bit_cast<void *(*)[10]>(frontend_menu_system->m_vtbl);

                        void(__fastcall * func)(void *, void *edx, int, WPARAM, LPARAM) = CAST(func, (*vtbl)[9]);
                        //assert(bit_cast<std::intptr_t>(func) == 0x0060B6E0);
                        func(frontend_menu_system, nullptr, Msg, wParam, lParam);

                    } else {
                    LABEL_43:

                        auto *pause_menu_system = g_femanager.m_pause_menu_system;

                        auto *vtbl = bit_cast<void *(*)[10]>(pause_menu_system->m_vtbl);

                        void(__fastcall * func)(void *, void *edx, int, WPARAM, LPARAM) = CAST(func, (*vtbl)[9]);
                        //assert(bit_cast<std::intptr_t>(func) == 0x0060B6E0);

                        func(pause_menu_system, nullptr, Msg, wParam, lParam);
                    }
                }

                if (g_femanager.IGO != nullptr) {
                    auto v6 = g_femanager.IGO->field_44;
                    if (v6->sub_55F320())
                        v6->sub_638AD0(Msg, wParam, lParam);
                }
                break;
            }
            default:
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }
            return DefWindowProcA(hWnd, Msg, wParam, lParam);
        }

        if (Msg == WM_SYSCOMMAND) {
            if ((wParam & 0xFFF0) == SC_KEYMENU || (wParam & 0xFFF0) == SC_SCREENSAVE ||
                (wParam & 0xFFF0) == SC_MONITORPOWER) {
                return 0;
            }

            return DefWindowProcA(hWnd, Msg, wParam, lParam);
        }

        switch (Msg) {
        case WM_CHAR:
            sub_5BCA80(wParam);
            result = DefWindowProcA(hWnd, Msg, wParam, lParam);
            break;
        case WM_SYSKEYDOWN:
            sub_5BCA60(1, byte_88CC68[(uint16_t)wParam]);
            result = DefWindowProcA(hWnd, Msg, wParam, lParam);
            break;
        case WM_SYSKEYUP:
            sub_5BCA60(0, byte_88CC68[(uint16_t)wParam]);
            result = DefWindowProcA(hWnd, Msg, wParam, lParam);
            break;
        case WM_SYSCHAR:
            if (wParam != 121) {
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }
            result = 0;
            break;
        default:
            return DefWindowProcA(hWnd, Msg, wParam, lParam);
        }
        return result;
    } else {
        return (LRESULT)STDCALL(0x005941A0, hWnd, Msg, wParam, lParam);
    }
}

void sub_79DFF0()
{
    CDECL_CALL(0x0079DFF0);
}

void sub_81C230()
{
    CDECL_CALL(0x0081C230);
}

void sub_81D700()
{
    CDECL_CALL(0x0081D700);
}

void sub_81E300()
{
    CDECL_CALL(0x0081E300);
}

//0x0081C5A0
void free_file(FileUSM *file)
{
    if (file != nullptr) {
        free(file->field_0);
        free(file->field_4);
        free(file);
    }
}

void sub_4DDEC0()
{
    CDECL_CALL(0x004DDEC0);
}

//@orig
//0x0060BBA0
void bink_set_sound_system()
{
    CDECL_CALL(0x0060BBA0);
    //BinkSetSoundSystem(BinkOpenDirectSound, pUnkOuter());
}

//@orig
//0x0081BE00
bool get_path(const char *a1, const char *a2, char *out, unsigned int str_len)
{
    if (test_copy_active()) {
        return (bool)CDECL_CALL(0x0081BE00, a1, a2, out, str_len);
    }

    if constexpr (1) {
        char Buffer[260]{};

        char v12[260]{};

        char v8[260]{};

        if (GetSystemDirectoryA(Buffer, 260u)) {
            Buffer[259] = '\0';

            char Dest[268];
            std::sprintf(Dest, "%s\\shell32.dll", Buffer);
            auto hModule = LoadLibraryA(Dest);

            if (hModule != nullptr) {
                auto *SHGetFolderPathA = bit_cast<HRESULT(__stdcall *)(HWND, int, HANDLE, DWORD, LPSTR)>(
                    GetProcAddress(hModule, "SHGetFolderPathA"));
                if (SHGetFolderPathA != nullptr && SHGetFolderPathA(nullptr, 5, nullptr, 0, v12) >= 0) {
                    sprintf(v8, "%s\\%s", v12, a1);
                    if (strlen(v8) >= str_len) {
                        return false;
                    }

                    strcpy(out, v8);
                }

                FreeLibrary(hModule);
            }
        }

        if (&v12[strlen(v12) + 1] == &v12[1]) {
            if (strlen(a2) >= str_len) {
                return false;
            }

            strcpy(out, a2);
        }

        return true;
    } else {
        return (bool)CDECL_CALL(0x0081BE00, a1, a2, out, str_len);
    }
}

bool sub_586FA0(unsigned char a1)
{
    bool result;

    switch (a1) {
    case 224:
    case 228:
    case 231:
    case 232:
    case 233:
    case 236:
    case 241:
    case 242:
    case 246:
    case 249:
    case 252:
        result = true;
        break;
    default:
        result = false;
        break;
    }

    return result;
}

void sub_5952D0()
{
    TRACE("sub_5952D0");

    if constexpr (0) {
        operator delete(dword_965C24[0]);
        operator delete(dword_965C24[1]);
        operator delete(dword_965C24[2]);
        operator delete(dword_965C24[3]);
        operator delete(dword_965C24[4]);
        operator delete(dword_965C24[5]);
        operator delete(dword_965C24[6]);
        operator delete(dword_965C24[7]);
        operator delete(dword_965C24[8]);
        operator delete(dword_965C24[9]);
        operator delete(dword_965C24[10]);
        operator delete(dword_965C24[11]);
        operator delete(dword_965C24[12]);
        operator delete(dword_965C24[13]);

        Input::instance->reset_devices(true);

        struct {
            char field_0[16];
            int field_10[8];
            int field_30;
            bool field_34;
            int field_38;
            bool field_3C;
            int field_40;
            int field_44;
        } v29;

        VALIDATE_SIZE(v29, 0x48);

        static constexpr decltype(v29) input_value[18] = {
            {"Forward", {0, 0, 0, 0, 0, 0, 0, 0}, 65553, false, 65736, false, 196612, 0},
            {"Backward", {0, 0, 0, 0, 0, 0, 0, 0}, 65567, false, 65744, false, 196611, 0},
            {"TurnLeft", {0, 0, 0, 0, 0, 0, 0, 0}, 65566, false, 65739, false, 196610, 0},
            {"TurnRight", {0, 0, 0, 0, 0, 0, 0, 0}, 65568, false, 65741, false, 196609, 0},
            {"Jump", {0, 0, 0, 0, 0, 0, 0, 0}, 0x10000 + DIK_SPACE, false, 65535, false, 196629, 0},
            {"StickToWalls", {0, 0, 0, 0, 0, 0, 0, 0}, 65569, false, 65578, false, 196630, 0},
            {"Punch", {0, 0, 0, 0, 0, 0, 0, 0}, 0x10000 + DIK_Q, false, 65565, false, 196631, 0},
            {"Kick", {0, 0, 0, 0, 0, 0, 0, 0}, 0x10000 + DIK_E, false, 65592, false, 196632, 0},
            {"ThrowWeb", {0, 0, 0, 0, 0, 0, 0, 0}, 131082, false, 65582, false, 65535, 0},
            {"BlackButton", {0, 0, 0, 0, 0, 0, 0, 0}, 131081, false, 65583, false, 65535, 0},
            {"CameraUp", {0, 0, 0, 0, 0, 0, 0, 0}, 65608, false, 65737, false, 65535, 0},
            {"CameraDown", {0, 0, 0, 0, 0, 0, 0, 0}, 65616, false, 65745, false, 65535, 0},
            {"CameraLeft", {0, 0, 0, 0, 0, 0, 0, 0}, 65611, false, 65535, false, 65535, 0},
            {"CameraRight", {0, 0, 0, 0, 0, 0, 0, 0}, 65613, false, 65535, false, 65535, 0},
            {"CameraCenter", {0, 0, 0, 0, 0, 0, 0, 0}, 0x10000 + 48, false, 65535, false, 65535, 0},
            {"Pause", {0, 0, 0, 0, 0, 0, 0, 0}, 65537, true, 65535, false, 65535, 0},
            {"BackButton", {0, 0, 0, 0, 0, 0, 0, 0}, 65586, false, 65535, false, 65535, 0},
            {"ScreenShot", {0, 0, 0, 0, 0, 0, 0, 0}, 65623, false, 65535, false, 65535, 0}};

        //0x00922940
        static constexpr InputAction input_actions[18] = {InputAction::Forward,
                                                          InputAction::Backward,
                                                          InputAction::TurnLeft,
                                                          InputAction::TurnRight,
                                                          InputAction::Jump,
                                                          InputAction::StickToWalls,
                                                          InputAction::Punch,
                                                          InputAction::Kick,
                                                          InputAction::ThrowWeb,
                                                          InputAction::BlackButton,
                                                          InputAction::CameraUp,
                                                          InputAction::CameraDown,
                                                          InputAction::CameraLeft,
                                                          InputAction::CameraRight,
                                                          InputAction::CameraCenter,
                                                          InputAction::Pause,
                                                          InputAction::BackButton,
                                                          InputAction::ScreenShot};

        for (auto i = 0u; i < std::size(input_actions); ++i) {
            auto &v22 = input_actions[i];

            v29 = input_value[i];

            char Dest[264];
            sprintf(Dest, "Controls\\Player%d\\%s1", 1, v29.field_0);

            uint32_t v0 = (v29.field_34 ? v29.field_30 : g_settings->sub_81D010(Dest, v29.field_30));

            const uint16_t v23 = v0;

            sprintf(Dest, "Controls\\Player%d\\%s2", 1, v29.field_0);
            uint32_t v1 = (v29.field_3C ? v29.field_38 : g_settings->sub_81D010(Dest, v29.field_38));

            const uint16_t v27 = v1;

            sprintf(Dest, "Controls\\Player%d\\%s3", 1, v29.field_0);
            uint32_t v2 = g_settings->sub_81D010(Dest, 0);
            if (v2 == 0 && Input::instance->sub_820080() > 0) {
                v2 = v29.field_40;
            }

            const uint16_t v28 = v2;

            InputType v4 = static_cast<InputType>(HIWORD(v0));
            sp_log("%d, %d, %d", v4, v0, v23);

            g_inputSettingsInGame->field_18.set(v22, 0, v4, v23);

            InputType v5 = static_cast<InputType>(HIWORD(v1));
            g_inputSettingsInGame->field_18.set(v22, 1u, v5, v27);

            InputType v6 = static_cast<InputType>(HIWORD(v2));
            g_inputSettingsInGame->field_18.set(v22, 2u, v6, v28);

            if (v22 == InputAction::Pause) {
                g_inputSettingsMenu->field_18.set(InputAction::Kick, 0, v4, v23);
                g_inputSettingsMenu->field_18.set(InputAction::Kick, 1u, v5, v27);
                g_inputSettingsMenu->field_18.set(InputAction::Kick, 2u, v6, v28);
            }

            if (v22 == InputAction::Forward && v4 == InputType::Key && v23 != 200) {
                g_inputSettingsMenu->field_18.set_key(v22, 1u, v23);
            } else {
                uint16_t v8;
                if (v22 == InputAction::Backward && v4 == InputType::Key) {
                    v8 = v23;
                    if (v23 != 208) {
                        g_inputSettingsMenu->field_18.set_key(v22, 1u, v23);
                    }

                } else {
                    v8 = v23;
                }

                if ((v22 == InputAction::TurnLeft && v4 == InputType::Key && v8 != 203) ||
                    (v22 == InputAction::TurnRight && v4 == InputType::Key && v8 != 205)) {
                    g_inputSettingsMenu->field_18.set_key(v22, 1u, v23);
                }
            }

            if (v22 == InputAction::Pause) {
                if (v4 == InputType::Joy && v23 != 21 && v23 != 24) {
                    g_inputSettingsMenu->field_18.set(InputAction::Pause, 1u, InputType::Joy, v23);
                }

                if (v22 == InputAction::Pause) {
                    if (v5 == InputType::Joy && v23 != 21 && v27 != 24) {
                        g_inputSettingsMenu->field_18.set(InputAction::Pause, 1u, InputType::Joy, v27);
                    }

                    if (v22 == InputAction::Pause && v6 == InputType::Joy && v23 != 21 && v28 != 24) {
                        g_inputSettingsMenu->field_18.set(InputAction::Pause, 1u, InputType::Joy, v28);
                    }
                }
            }

            const char *v10;
            auto *v9 = Input::instance->get_string(v4, v23);
            if (v9 != nullptr || (v9 = Input::instance->get_string(v5, v27)) != nullptr ||
                (v9 = Input::instance->get_string(v6, v28)) != nullptr) {
                v10 = v9;
            } else {
                v10 = get_msg(g_fileUSM, "NONE");
            }

            auto *v12 = static_cast<char *>(operator new(255u));

            if (v10 != nullptr) {
                v9 = v10;
            }

            sprintf(v12, "\"%s\"", v9);
            if (strlen(v12) == 3 && sub_586FA0(v12[1])) {
                auto v13 = v12[1] - ' ';

                v12[1] = v13;

            } else if (strlen(v12) == 3) {
                unsigned char v14 = v12[1];
                if (v14 > '`' && v14 < '{') {
                    auto v13 = toupper(v14);
                    v12[1] = v13;
                }
            }

            switch (v22) {
            case InputAction::Jump:
                dword_965C24[GamepadInput::Cross] = v12;
                break;
            case InputAction::StickToWalls:
                dword_965C24[GamepadInput::Circle] = v12;
                break;
            case InputAction::Punch:
                dword_965C24[GamepadInput::Square] = v12;
                break;
            case InputAction::Kick:
                dword_965C24[GamepadInput::Triangle] = v12;
                break;
            case InputAction::BlackButton:
                dword_965C24[GamepadInput::L2] = v12;
                break;
            case InputAction::ThrowWeb:
                dword_965C24[GamepadInput::R2] = v12;
                break;
            case InputAction::Pause:
                dword_965C24[GamepadInput::Start] = v12;
                break;
            case InputAction::BackButton:
                dword_965C24[GamepadInput::Select] = v12;
                break;
            case InputAction::CameraCenter:
                dword_965C24[GamepadInput::R3] = v12;
                break;
            case InputAction::Forward:
                dword_965C24[GamepadInput::Forward] = v12;
                break;
            case InputAction::TurnLeft:
                dword_965C24[GamepadInput::Left] = v12;
                break;
            case InputAction::TurnRight:
                dword_965C24[GamepadInput::Right] = v12;
                break;
            default:
                break;
            }
        }

        sub_5828B0();

        g_inputSettingsMenu->field_18.set_key(InputAction::Jump, 0, DIK_RETURN);
        g_inputSettingsMenu->field_18.set_key(InputAction::Kick, 0, DIK_ESCAPE);
        g_inputSettingsMenu->field_18.set_key(InputAction::Pause, 0, DIK_SPACE);
        g_inputSettingsMenu->field_18.set_key(InputAction::Forward, 0, DIK_UP);
        g_inputSettingsMenu->field_18.set_key(InputAction::Backward, 0, DIK_DOWN);
        g_inputSettingsMenu->field_18.set_key(InputAction::TurnLeft, 0, DIK_LEFT);
        g_inputSettingsMenu->field_18.set_key(InputAction::TurnRight, 0, DIK_RIGHT);

        *g_inputSettings2 = *g_inputSettingsInGame;
        g_inputSettings2->field_18.find_and_clear(InputType::Mouse, 9);
        g_inputSettings2->field_18.find_and_clear(InputType::Mouse, 10);

        *g_inputSettings4 = *g_inputSettingsInGame;
        g_inputSettings4->field_18.find_and_clear(InputType::Key);
        g_inputSettings4->field_18.set_key(InputAction::Jump, 3u, DIK_RETURN);
        g_inputSettings4->field_18.set_key(InputAction::Kick, 3u, DIK_ESCAPE);
        g_inputSettings4->field_18.set_key(InputAction::Pause, 3u, DIK_SPACE);
        g_inputSettings4->field_18.set_key(InputAction::Forward, 3u, DIK_UP);
        g_inputSettings4->field_18.set_key(InputAction::Backward, 3u, DIK_DOWN);
        g_inputSettings4->field_18.set_key(InputAction::TurnLeft, 3u, DIK_LEFT);
        g_inputSettings4->field_18.set_key(InputAction::TurnRight, 3u, DIK_RIGHT);
        g_inputSettings4->field_18.find_and_clear(InputType::Mouse, 9);
        g_inputSettings4->field_18.find_and_clear(InputType::Mouse, 10);
    } else {
        CDECL_CALL(0x005952D0);
    }
}

//@orig
//0x0081C2A0
bool CheckDirectXVersionViaDxDiag(uint32_t a1, uint32_t a2, char a3)
{
    TRACE("CheckDirectXVersionViaDxDiag");

    if constexpr (0) {
        bool bGotDirectXVersion = false;

        uint32_t dwDirectXVersionMajor{};
        uint32_t dwDirectXVersionMinor{};
        int cDirectXVersionLetter{};

        char Buffer[260]{};
        assert(GetSystemDirectoryA(Buffer, 260u));

        Buffer[259] = '\0';
        char Dest[268]{};
        sprintf(Dest, "%s\\ole32.dll", Buffer);

        assert(GetModuleHandleA(Dest));

        auto ole32_dll = LoadLibrary(Dest);
        assert(ole32_dll);

        auto co_initialize = bit_cast<HRESULT(__stdcall *)(void *)>(GetProcAddress(ole32_dll, "CoInitialize"));
        auto co_create_instance = bit_cast<HRESULT(__stdcall *)(const IID &, LPUNKNOWN, DWORD, const IID &, LPVOID *)>(
            GetProcAddress(ole32_dll, "CoCreateInstance"));
        auto co_uninitialize = bit_cast<void(__stdcall *)()>(GetProcAddress(ole32_dll, "CoUninitialize"));

        assert(co_initialize && co_create_instance && co_uninitialize);

#if 0
        auto hr = CoInitialize(nullptr);
#else
        auto hr = co_initialize(nullptr);
#endif

        bool bCleanupCOM = SUCCEEDED(hr);
        IDxDiagProvider *pDxDiagProvider = nullptr;

#if 0
        hr = CoCreateInstance(CLSID_DxDiagProvider, nullptr, CLSCTX_INPROC_SERVER, IID_IDxDiagProvider, (LPVOID *)&pDxDiagProvider);
#else
        hr = co_create_instance(
            CLSID_DxDiagProvider, nullptr, CLSCTX_INPROC_SERVER, IID_IDxDiagProvider, (LPVOID *)&pDxDiagProvider);
#endif

        if (SUCCEEDED(hr)) {
            DXDIAG_INIT_PARAMS dxDiagInitParam;
            ZeroMemory(&dxDiagInitParam, sizeof(DXDIAG_INIT_PARAMS));
            dxDiagInitParam.dwSize = sizeof(DXDIAG_INIT_PARAMS);
            dxDiagInitParam.dwDxDiagHeaderVersion = DXDIAG_DX9_SDK_VERSION;
            dxDiagInitParam.bAllowWHQLChecks = false;
            dxDiagInitParam.pReserved = nullptr;

            hr = IDxDiagProvider_Initialize(pDxDiagProvider, &dxDiagInitParam);
            if (SUCCEEDED(hr)) {
                IDxDiagContainer *pDxDiagRoot = nullptr;
                IDxDiagContainer *pDxDiagSystemInfo = nullptr;

                hr = IDxDiagProvider_GetRootContainer(pDxDiagProvider, &pDxDiagRoot);
                if (SUCCEEDED(hr)) {
                    hr = IDxDiagContainer_GetChildContainer(pDxDiagRoot, L"DxDiag_SystemInfo", &pDxDiagSystemInfo);
                    if (SUCCEEDED(hr)) {
                        bool bSuccessGettingMajor = false;
                        bool bSuccessGettingMinor = false;
                        bool bSuccessGettingLetter = false;

                        VARIANT var{};
                        VariantInit(&var);

                        hr = IDxDiagContainer_GetProp(pDxDiagSystemInfo, L"dwDirectXVersionMajor", &var);
                        if (SUCCEEDED(hr) && var.vt == VT_UI4) {
                            dwDirectXVersionMajor = var.ulVal;
                            bSuccessGettingMajor = true;
                        }

                        VariantClear(&var);

                        hr = IDxDiagContainer_GetProp(pDxDiagSystemInfo, L"dwDirectXVersionMinor", &var);
                        if (SUCCEEDED(hr) && var.vt == VT_UI4) {
                            dwDirectXVersionMinor = var.ulVal;
                            bSuccessGettingMinor = true;
                        }

                        VariantClear(&var);
                        hr = IDxDiagContainer_GetProp(pDxDiagSystemInfo, L"szDirectXVersionLetter", &var);
                        if (SUCCEEDED(hr) && var.vt == VT_BSTR && SysStringLen(var.bstrVal)) {
                            cDirectXVersionLetter = tolower(var.bstrVal[0]);
                            bSuccessGettingLetter = true;
                        }

                        VariantClear(&var);
                        if (bSuccessGettingMajor && bSuccessGettingMinor && bSuccessGettingLetter) {
                            bGotDirectXVersion = true;
                        }

                        assert(bGotDirectXVersion);

                        IDxDiagContainer_Release(pDxDiagSystemInfo);
                    }

                    IDxDiagContainer_Release(pDxDiagRoot);
                }
            }

            IDxDiagProvider_Release(pDxDiagProvider);
        }

        if (bCleanupCOM) {
#if 0
            CoUninitialize();
#else
            co_uninitialize();
#endif
        }

        auto ValidateVersion = [](auto version, auto a1) -> bool {
            sp_log("%d %d", version, a1);
            sp_log("%c %c", version, a1);
            return (version >= a1);
        };

#if 1
        return bGotDirectXVersion &&
               (ValidateVersion(dwDirectXVersionMajor, a1) && ValidateVersion(dwDirectXVersionMinor, a2) &&
                ValidateVersion(cDirectXVersionLetter, a3));
#else
        return (bGotDirectXVersion && (dwDirectXVersionMajor > a1 || dwDirectXVersionMajor == a1) &&
                (dwDirectXVersionMinor > a2 || dwDirectXVersionMinor == a2) && cDirectXVersionLetter >= a3);

#endif
    } else {
        bool(__cdecl * func)(unsigned int a1, unsigned int a2, char a3) = CAST(func, 0x0081C2A0);
        return func(a1, a2, a3);
    }
}


int __stdcall myWinMain(HINSTANCE hInstance, [[maybe_unused]] HINSTANCE hPrevInstance, LPSTR lpCmdLine,
                        [[maybe_unused]] int nShowCmd)
{
    if (!test_copy_active() && (!CreateMutexA(nullptr, true, "USM") || GetLastError() == ERROR_ALREADY_EXISTS)) {
        return 0;
    }

    g_settings = new Settings{"Activision", "Ultimate Spider-Man"};

    char v6;
    switch (g_settings->sub_81D010("Settings\\Language", 0)) {
    case 1:
        v6 = 'f';
        break;
    case 2:
        v6 = 'g';
        break;
    case 3:
        v6 = 's';
        break;
    case 4:
        v6 = 'i';
        break;
    default:
        v6 = 'e';
        break;
    }

    char Dest[100];
    sprintf(Dest, "data\\usm_lt%c.usm", v6);

    g_fileUSM = create_usm_file(Dest, nullptr);

    static Var<CHAR[]> DirectoryName{0x0088FAF8};
    ULARGE_INTEGER TotalNumberOfFreeBytes;
    GetDiskFreeSpaceExA(DirectoryName(), nullptr, nullptr, &TotalNumberOfFreeBytes);
    if (TotalNumberOfFreeBytes.QuadPart < 0xA00000) {
        auto *v162 = get_msg(g_fileUSM, "MSGBOX_ERROR");
        auto *v7 = get_msg(g_fileUSM, "MSGBOX_SPACE");

        MessageBoxA(nullptr, v7, v162, 0x10u);
        return 0;
    }

    if (!CheckDirectXVersionViaDxDiag(9, 0, 'c')) {
        auto *v162 = get_msg(g_fileUSM, "MSGBOX_ERROR");
        auto *v7 = get_msg(g_fileUSM, "MSGBOX_DX9");

        MessageBoxA(nullptr, v7, v162, 0x10u);
        return 0;
    }

    static Var<char> byte_965C08 = {0x00965C08};
    byte_965C08() = 1;

    init_assert_handler();

#if 0
    _controlfp(1u, 0x8001Fu);
    sub_581780();
#endif

    static Var<int> dword_965BFC = {0x00965BFC};
    dword_965BFC() = (int)hInstance;

    create_window_handle();

    os_developer_options::os_developer_init();
    ini_parser::parse("game.ini", os_developer_options::instance);

    sub_5C9EA0();

    g_timer = new Timer{30.0, 30.0};

    sub_81C1A0();

    initializeFileHandlers(nullptr);

    Input::create_inst();

    char Str[12];
    g_settings->sub_81CFA0("Settings\\Resolution", "800x600", Str, 10u);

    char *v11 = strtok(Str, "x");
    g_cx = atoi(v11);
    char *v12 = strtok(nullptr, "x");
    g_cy = atoi(v12);

    flt_965BDC = g_cy * 0.011029412 - 5.29;

    g_distance_clipping_enabled = g_settings->sub_81D050("Settings\\DistanceClipping", 0);
    g_distance_clipping = g_settings->sub_81D010("Settings\\Distance", 50);
    g_player_shadows_enabled = g_settings->sub_81D050("Settings\\DetailedShadows", 1);
    g_enable_stencil_shadows = g_player_shadows_enabled;
    ChromeEffect = g_settings->sub_81D050("Settings\\ChromeEffect", 1);

    register_class_and_create_window(
        "Render Window", "Ultimate Spider-Man", 0, 0, g_cx, g_cy, WindowProc, hInstance, 80, 1u);

    ShowWindow(g_appHwnd, 3);

    g_Windowed = 0;
    UpdateWindow(g_appHwnd);
    SetWindowPos(g_appHwnd, nullptr, 0, 0, g_cx, g_cy, 4u);

    create_sound_ifc(g_appHwnd);
    ShowCursor(0);
    os_developer_options::instance->set_int(mString{"ALLOW_SCREENSHOT"}, 1);

    window_manager::instance()->field_4 = g_appHwnd;

    parse_cmd(lpCmdLine);

    if (os_developer_options::instance->get_flag(mString{"HALT_ON_ASSERTS"})) {
        g_debug.field_1 |= 1;
    } else {
        g_debug.field_1 &= 0xFE;
    }

    if (g_is_the_packer || !os_developer_options::instance->get_flag(mString{"SCREEN_ASSERTS"})) {
        g_debug.field_1 &= 0xFD;
    } else {
        g_debug.field_1 |= 2;
    }

    nflInitParams a1;
    a1.field_0[0] = 32;
    a1.field_0[1] = 32;
    a1.field_0[2] = 32;
    a1.field_0[0] = 1024;
    a1.field_0[3] = 3;
    a1.field_0[4] = 0;

    static Var<size_t> dword_965C04 = {0x00965C04};
    dword_965C04() = nflInit(&a1);

    static Var<char *> dword_965C00 = {0x00965C00};
    dword_965C00() = new char[dword_965C04()];

    //EnableLog l{};

    nflStart(dword_965C00());

    int v17 = os_developer_options::instance->get_int(mString{"RANDOM_SEED"});
    if (v17) {
        srand(v17);
    } else {
        auto v18 = time(nullptr);
        srand(v18);
    }

    char v173[260];

    sprintf(v173, "%s\\%s\\Screenshot", "Activision", "Ultimate Spider-Man");
    get_path(v173, "Screenshot", byte_9659B8, 260u);
    create_directory(byte_9659B8);

    char v174[260];
    sprintf(v174, "%s\\%s\\Save", "Activision", "Ultimate Spider-Man");

    static auto &byte_965AD0 = var<char[260]>(0x00965AD0);
    get_path(v174, "Save", byte_965AD0, 260u);
    create_directory(byte_965AD0);

    Input::instance->field_129D0 = 1;

    g_inputSettingsMenu = new InputSettings{};
    g_inputSettingsInGame = new InputSettings{};
    g_inputSettings2 = new InputSettings{};
    g_inputSettings3 = new InputSettings{};
    g_inputSettings4 = new InputSettings{};

    g_inputSettingsInGame->field_18.sub_821E70();

    char Source[260];
    char Type[40];

    for (int i{0}; i < 10; ++i) {
        sprintf(Source, "Controls\\Gamepads\\PadID%d", i + 1);
        g_settings->sub_81CFA0(Source, "00000000-0000-0000-0000-000000000000", Type, 37u);

        Input::instance->parse_pad_id(i, Type);
    }

    Input::instance->initialize(g_appHwnd);

    auto *v30 = get_msg(g_fileUSM, "MouseWheelDown");
    auto *v31 = get_msg(g_fileUSM, "MouseWheelUp");
    auto *v32 = get_msg(g_fileUSM, "MouseAxis");
    auto *v33 = get_msg(g_fileUSM, "MouseBtn");
    auto *v34 = get_msg(g_fileUSM, "MouseMiddle");
    auto *v35 = get_msg(g_fileUSM, "MouseRight");
    auto *v36 = get_msg(g_fileUSM, "MouseLeft");

    Input::instance->set_mouse(v36, v35, v34, v33, v32, v31, v30);

    auto *v38 = get_msg(g_fileUSM, "GamepadBtn");
    auto *v39 = get_msg(g_fileUSM, "GamepadPoV");
    auto *v40 = get_msg(g_fileUSM, "GamepadAxis");
    Input::instance->set_gamepad(v40, v39, v38);

    auto setKey = [](int key, const char *str) -> void {
        auto *v42 = get_msg(g_fileUSM, str);
        Input::instance->set_key(key, v42);
    };

    for (auto &key : Input::keyConstants) {
        setKey(key.first, key.second);
    }

    sub_5952D0();

    InitializeCriticalSection(&g_CriticalSection);

    Input::instance->apply(0, g_inputSettingsMenu);
    Input::instance->set_smooth_axes(true);

    Settings::MouseLook = g_settings->sub_81D010("Settings\\MouseLook", 1) != 0;
    if (Settings::MouseLook) {
        Settings::InvertCameraH = g_settings->sub_81D050("Settings\\InvertCameraH", 0);

        g_inputSettingsInGame->field_18.set_mouse(InputAction::CameraRight, 3, InputMouse::LookRight);
        g_inputSettingsInGame->field_18.set_mouse(InputAction::CameraLeft, 3, InputMouse::LookLeft);

        Settings::InvertCameraV = g_settings->sub_81D050("Settings\\InvertCameraV", 0);
        g_inputSettingsInGame->field_18.set_mouse(InputAction::CameraUp, 3, InputMouse::LookUp);
        g_inputSettingsInGame->field_18.set_mouse(InputAction::CameraDown, 3, InputMouse::LookDown);
    }

    Input::instance->m_sensitivity = g_settings->sub_81D010("Settings\\Sensitivity", 50) * 0.001f + 0.001f;

    Settings::SoundMode = g_settings->sub_81D010("Settings\\SoundMode", 2);
    Settings::GameSoundVolume = g_settings->sub_81D010("Settings\\GameSoundVolume", 10) * 0.1;
    Settings::MusicVolume = g_settings->sub_81D010("Settings\\MusicVolume", 10) * 0.1f;

    if (os_developer_options::instance->get_flag(mString{"EXCEPTION_HANDLER"})) {
        SetUnhandledExceptionFilter(TopLevelExceptionFilter);
    }

    ALLOW_ERROR_POPUPS = os_developer_options::instance->get_flag(mString{"ALLOW_ERROR_POPUPS"});
    if (!ALLOW_ERROR_POPUPS) {
        SetErrorMode(2u);
    }

    static tlSystemCallbacks ngl_callbacks{
        ngl_readfile_callback, ngl_releasefile_callback, 0, 0, ngl_memalloc_callback, ngl_memfree_callback

    };

    tlSetSystemCallbacks(ngl_callbacks);

    nWidth = g_cx;
    nHeight = g_cy;

    nglInit(g_appHwnd);
    nalInit(nullptr);

    g_cursor = new Cursor{L"data\\ump.dat", g_cx, g_cy};
    set_tl_system_directories();

    static nglFrameLockType &g_frame_lock = var<nglFrameLockType>(0x00922920);
    nglSetFrameLock(g_frame_lock);

    auto list_buffer = os_developer_options::instance->get_int(mString{"PCLISTBUFFER"});
    nglSetBufferSize(static_cast<nglBufferType>(0), list_buffer << 10, true);
    auto scratch_buffer = os_developer_options::instance->get_int(mString{"PCSCRATCHBUFFER"});
    nglSetBufferSize(static_cast<nglBufferType>(1), scratch_buffer << 10, true);
    auto v154 = os_developer_options::instance->get_int(mString{"PCSCRATCHINDEXBUFFER"});
    nglSetBufferSize(static_cast<nglBufferType>(2), 2 * v154, true);
    auto v155 = os_developer_options::instance->get_int(mString{"PCSCRATCHVERTEXBUFFER"});
    nglSetBufferSize(static_cast<nglBufferType>(3), v155 << 10, true);

    aeps::Init();

    //application_startup
    {
        entity_handle_manager::create_inst();
        app::create_inst();
        bink_set_sound_system();
        cut_scene::init_stream_scene_anims();
    }

    if (g_is_the_packer) {
        //sub_748E10();
    } else {
        if (!g_master_clock_is_up) {
            timeBeginPeriod(1u);
        }

        auto v163 = timeGetTime();
        float v165 = os_developer_options::instance->get_int(mString{"RUN_LENGTH"});
        bool v164 = (os_developer_options::instance->get_int(mString{"RUN_LENGTH"}) != -1);

        g_timer->sub_582180();

        g_game_ptr->gamefile->field_340.m_invert_camera_horz = Settings::InvertCameraH;
        g_game_ptr->gamefile->field_340.m_invert_camera_vert = Settings::InvertCameraV;
        auto *rumble_ptr = input_mgr::instance->rumble_ptr;
        if (rumble_ptr != nullptr) {
            rumble_ptr->disable_vibration();
        }

        if (!bExit) {
            while (1) {
                MSG Msg;

                auto res = PeekMessageA(&Msg, nullptr, 0, 0, 1u);

                while (res != 0) {
                    if (Msg.message == WM_QUIT) {
                        bExit = true;
                    }

                    TranslateMessage(&Msg);
                    DispatchMessageA(&Msg);
                    res = PeekMessageA(&Msg, nullptr, 0, 0, 1u);
                }

                if (v164 && v165 < 0.0) {
                    break;
                }

                if (bExit) {
                    goto LABEL_94;
                }

                if (byte_965BF9) {
                    if (!g_master_clock_is_up) {
                        timeBeginPeriod(1u);
                    }

                    DWORD v158 = timeGetTime();
                    DWORD v159 = timeGetTime();
                    auto v160 = (double)(v159 - v163);
                    v163 = v159;
                    v165 = v165 - v160 * 0.001;
                    app::instance->tick();
                    DWORD v168 = timeGetTime() - v158;
                    app::instance->m_game->field_278 = v168 * 0.001f;

                    if (g_inputSettingsInGame->field_18.get_state(InputAction::ScreenShot) <= 0.0) {
                        if (!byte_965BF5 && byte_965BF6) {
                            byte_965BF5 = true;
                            byte_965BF6 = false;
                        }

                    } else {
                        byte_965BF6 = true;
                    }

                    if (dword_922908) {
                        if (dword_922908 >= 0 && !byte_965C21) {
                            --dword_922908;
                        }
                    } else if (!byte_965C21) {
                        if (byte_965BF8) {
                            ClipCursor(nullptr);
                            break;
                        }

                        if (sub_5A3AA0("CONFIRMQUIT_MSG", nullptr)) {
                            ClipCursor(nullptr);
                            bExit = true;
                            dword_922908 = -1;
                        } else {
                            g_cursor->field_120 = 0;
                            if (!g_cursor->field_120) {
                                g_cursor->field_114 = 1;
                            }

                            dword_922908 = -1;
                        }
                    }

                    if (bExit) {
                        goto LABEL_94;
                    }
                }
            }

            bExit = true;
        }
    }
LABEL_94:

    if (app::instance != nullptr) {
        auto *vtbl = bit_cast<int (*)[1]>(app::instance->m_vtbl);

        assert((*vtbl)[0] == 0x005E99D0);

        delete app::instance;

        app::instance = nullptr;
    }

    entity_handle_manager::delete_inst();

    sub_732D60(1);

    sub_4DDEC0();

    if (g_cursor != nullptr) {
        auto *vtbl = bit_cast<int (*)[1]>(g_cursor->m_vtbl);

        assert((*vtbl)[0] == 0x005B7BC0);

        delete g_cursor;
    }

    sub_76DF40();
    nalExit();
    sub_77B2F0(1);

    if (g_timer != nullptr) {
        operator delete(g_timer);
    }

    free_file(g_fileUSM);

    sub_81E300();

    if (Input::instance != nullptr) {
        delete Input::instance;
        Input::instance = nullptr;
    }

    sub_81E300();
    releaseFileHandlers();

    delete g_inputSettingsMenu;
    delete g_inputSettingsInGame;
    delete g_inputSettings2;
    delete g_inputSettings3;
    delete g_inputSettings4;
    delete g_settings;

    sub_81C230();

    DestroyWindow(window_manager::instance()->field_4);

    if (window_manager::instance() != nullptr) {
        delete window_manager::instance();
        window_manager::instance() = nullptr;
    }

    if (os_developer_options::instance != nullptr) {
        delete os_developer_options::instance;
        os_developer_options::instance = nullptr;
    }

    sub_79DFF0();

    delete[] dword_965C00();

    return 0;
}

//0x0081BFB0
void register_class(LPCSTR lpClassName, WNDPROC windowProc, HINSTANCE hInstance, int a4)
{
    static ATOM g_wndClass{};

    if (g_wndClass) {
        UnregisterClassA(lpClassName, hInstance);
    }

#if 0
    WNDCLASSEXA desc;
    memset(&desc, 0, sizeof(desc));
#else
    WNDCLASSEXA desc{};
#endif

    desc.lpfnWndProc = windowProc;
    desc.cbSize = 48;
    desc.style = 64;
    desc.hInstance = hInstance;
    desc.lpszClassName = lpClassName;
    if (a4) {
        desc.hIcon = LoadIconA(hInstance, MAKEINTRESOURCE(a4));
    }

    g_wndClass = RegisterClassExA(&desc);
}

//0x0081C030
void create_window(LPCSTR lpClassName, LPCSTR lpWindowName, HINSTANCE hInstance, DWORD dwExStyle, int p_y, int a6,
                   int a7, DWORD dwStyle)
{
    int w;
    int h;
    DWORD dwStylea;

    int y = p_y;
    int x = dwExStyle;
    [[maybe_unused]] DWORD dwExStylea = 0;
    if ((uint8_t)dwStyle) {
        dwStylea = 0x80000000;
        dwExStylea = 8;
        x = 0;
        y = 0;
        w = GetSystemMetrics(SM_CXSCREEN);
        h = GetSystemMetrics(SM_CYSCREEN);
    } else {
        RECT Rect;
        Rect.left = 0;
        Rect.top = 0;
        dwStylea = 0x80C80000;
        Rect.right = a6;
        Rect.bottom = a7;
        AdjustWindowRectEx(&Rect, 0x80C80000, 0, 0);
        w = Rect.right - Rect.left;
        h = Rect.bottom - Rect.top;

        Var<int> dword_9874D4 = {0x009874D4};
        Var<int> dword_955158 = {0x00955158};
        dword_9874D4() = -Rect.left;
        dword_955158() = -Rect.top;
        if (x == -1) {
            x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
        }

        if (y == -1) {
            y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
        }
    }
    SetLastError(0);

    sp_log("create_window");

    g_appHwnd = CreateWindowA(
        //CreateWindowExA(dwExStylea,
        lpClassName,
        lpWindowName,
        dwStylea,
        x,
        y,
        w,
        h,
        nullptr,
        nullptr,
        hInstance,
        nullptr);
}

//0x0081C140
void register_class_and_create_window(LPCSTR lpClassName, LPCSTR lpWindowName, int X, int Y, int a5, int a6,
                                      WNDPROC windowProc, HINSTANCE hInstance, int a9, DWORD dwStyle)
{
    if (g_appHwnd != nullptr) {
        DestroyWindow(g_appHwnd);
        g_appHwnd = nullptr;
    }

    register_class(lpClassName, windowProc, hInstance, a9);
    create_window(lpClassName, lpWindowName, hInstance, X, Y, a5, a6, dwStyle);
}

//@orig
//0x00822840
void initterm(const _PVFV *ppfn, const _PVFV *end)
{
    if constexpr (1) {
        do {
            if (auto pfn = *++ppfn) {
                pfn();
            }

        } while (ppfn < end);

    } else {
        CDECL_CALL(0x00822840, ppfn, end);
    }
}

void start()
{
#ifdef _MSC_VER
    __asm { add esp, 4 }
#else
    __asm("add esp, 4\n");
#endif

    int v22;
    int v3;
    bool v4;
    int v2;

    IMAGE_NT_HEADERS32 *nt_header;

    BOOL v21 = 0;
    auto module_handle = GetModuleHandleA(nullptr);

    uint8_t *module_base = CAST(module_base, module_handle);
    IMAGE_DOS_HEADER *dos_header = CAST(dos_header, module_base);
    if (dos_header->e_magic != IMAGE_DOS_SIGNATURE) {
        goto LABEL_5;
    }

    nt_header = CAST(nt_header, module_base + dos_header->e_lfanew);

    if (nt_header->Signature != IMAGE_NT_SIGNATURE) {
        goto LABEL_5;
    }

    v2 = nt_header->OptionalHeader.Magic;
    if (v2 == 0x10B) {
        if (nt_header->OptionalHeader.NumberOfRvaAndSizes > 14) {
            v3 = 0;
            v4 = nt_header->OptionalHeader.DataDirectory[14].VirtualAddress == 0;
            goto LABEL_10;
        }
    LABEL_5:
        v22 = 0;
        goto LABEL_11;
    }

    if (v2 != 0x20B || nt_header->OptionalHeader.DataDirectory[1].Size <= 14) {
        goto LABEL_5;
    }

    v3 = 0;
    v4 = nt_header[1].Signature == 0;
LABEL_10:
    v3 = !v4;
    v22 = v3;
LABEL_11:
    //ms_exc.registration.TryLevel = 0;

    Var<int (*)(DWORD)> _set_app_type = {0x0086F254};
    _set_app_type()(2);

    static Var<int> dword_987BE0{0x00987BE0};
    static Var<int> dword_987BE4{0x00987BE4};

    dword_987BE0() = -1;
    dword_987BE4() = -1;

    static Var<int> dword_987BD4{0x00987BD4};
    static Var<int> dword_987BD8{0x00987BD8};
    static Var<int> dword_987BDC{0x00987BDC};

    _fmode = dword_987BD8();

    Var<int *(*)(void)> _p__commode{0x0086F240};
    *_p__commode()() = dword_987BD4();

    Var<DWORD> adjust_fdiv{0x0086F2BC};
    dword_987BDC() = adjust_fdiv();
    CDECL_CALL(0x008227B8);

    int (*sub_822858)() = CAST(sub_822858, 0x00822858);
    CDECL_CALL(0x00822858);

    static Var<int> dword_956284{0x00956284};
    if (!dword_956284()) {
        Var<int (*)(DWORD)> _setusermatherr{0x0086F238};

        _setusermatherr()((DWORD)sub_822858);
    }

    auto _setdefaultprecision = []() -> unsigned int {
        return _controlfp(0x10000u, 0x30000u);
    };

    _setdefaultprecision();

    Var<_PVFV> dword_91D934{0x0091D934};
    Var<_PVFV> dword_91D938{0x0091D938};
    initterm(&dword_91D934(), &dword_91D938());

    auto sub_8227FC = []() -> void {
        CDECL_CALL(0x008227FC);
    };

    atexit(sub_8227FC);

    Var<int> dword_987BD0{0x00987BD0};
    auto v19 = dword_987BD0();

    Var<int (*)(int *, char ***, char ***, int, void *)> _getmainargs{0x0086F230};

    int v16;
    char **v17;
    char **v18;
    Var<int> dword_987BCC{0x00987BCC};

    auto v15 = _getmainargs()(&v16, &v17, &v18, dword_987BCC(), &v19);
    if (v15 < 0) {
        auto amsg_exit = [](int a1) -> int {
            //
            return CDECL_CALL(0x008227B2, a1);
        };

        amsg_exit(8);
    }

    _PVFV &dword_91B000 = var<_PVFV>(0x0091B000);
    _PVFV &dword_91D930 = var<_PVFV>(0x0091D930);

    initterm(&dword_91B000, &dword_91D930);

    char *i;
    [[maybe_unused]] char *v20;
    for (i = _acmdln;; ++i) {
        v20 = i;
        auto v6 = *i;
        if ((uint8_t)*i <= ' ' && (!v6 || !v21)) {
            break;
        }

        if (v6 == 34) {
            v21 = !v21;
        }

        Var<int (*)(unsigned int)> ismbblead{0x0086F2B0};
        if (ismbblead()(v6)) {
            v20 = ++i;
        }
    }

    while (*i != '\0' && *i <= ' ') {
        v20 = ++i;
    }

    STARTUPINFOA StartupInfo;
    StartupInfo.dwFlags = 0;
    GetStartupInfoA(&StartupInfo);

    int nShowCmd = (((StartupInfo.dwFlags & 1) != 0) ? StartupInfo.wShowWindow : 10);

    auto v8 = GetModuleHandleA(nullptr);

    int __stdcall (*WinMain)(HINSTANCE, HINSTANCE, LPSTR, int) = CAST(WinMain, 0x005AC1E0);

    auto v9 = WinMain(v8, nullptr, i, nShowCmd);

    if (!v22) {
        exit(v9);
    }

    Var<void (*)()> cexit{0x0086F2B4};

    cexit()();
    //ms_exc.registration.TryLevel = -1;
}
