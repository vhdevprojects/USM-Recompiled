#include "own_folder.h"

#include "code_patch.h"
#include "controller_ini.h"
#include "test_copy.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

#include "func_wrapper.h"
#include "utility.h"

namespace {

constexpr uint32_t FIND_FOLDER = 0x0081BE00;  // Documents + folder of the game
constexpr uint32_t KEY_FORMAT = 0x008EB9E8;   // "Software\%s\%s"
constexpr const char *OWN_FORMAT = "Software\\%s\\%s Remastered";

bool __cdecl find_folder(const char *folder, const char *, char *out, unsigned int size)
{
    const std::string path = modern_ini::exe_dir() + "userdata\\" + folder;
    if (path.size() >= size) {
        return false;
    }
    std::strcpy(out, path.c_str());
    return true;
}

}  // namespace

void own_folder_patch()
{
    if (test_copy_active() || GetFileAttributesA((modern_ini::exe_dir() + "userdata\\own_folder.txt").c_str()) == INVALID_FILE_ATTRIBUTES) {
        return;
    }
    SET_JUMP(FIND_FOLDER, find_folder);
    // push 0x008EB9E8 in front of the call of sprintf
    for (const uint32_t at : {0x0081CCD2u, 0x0081CE27u}) {
        const uint8_t before[] = {0x68, 0xE8, 0xB9, 0x8E, 0x00};
        if (std::memcmp(reinterpret_cast<const void *>(at), before, sizeof(before)) == 0) {
            code_patch::pointer(at + 1, OWN_FORMAT);
        }
    }
}
