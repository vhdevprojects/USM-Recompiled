#include "motion_data.h"

#include "modapi/mod_loader.h"

#include "controller_ini.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace motion_data {

bool load(const char *name, const part *parts, size_t count)
{
    size_t whole = 0;
    for (size_t i = 0; i < count; ++i) {
        whole += parts[i].bytes;
    }
    const auto path = mod_loader::find_file(std::string{"characters\\moves\\"} + name + ".bin");
    std::vector<uint8_t> data(whole + 1);  // one more than there should be
    uint32_t head[3]{};
    bool ok = false;
    if (FILE *file = std::fopen(path.c_str(), "rb")) {
        ok = std::fread(head, sizeof(head), 1, file) == 1 && std::memcmp(head, "USMM", 4) == 0 && head[1] == whole && std::fread(data.data(), 1, data.size(), file) == whole;
        std::fclose(file);
    }
    uint32_t sum = 2166136261u;
    for (size_t i = 0; ok && i < whole; ++i) {
        sum = (sum ^ data[i]) * 16777619u;
    }
    if (!ok || sum != head[2]) {
        if (FILE *log = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
            std::fprintf(log, "[Moves] %s is missing or damaged, its moves stay off\n", path.c_str());
            std::fclose(log);
        }
        return false;
    }
    const uint8_t *from = data.data();
    for (size_t i = 0; i < count; ++i) {
        std::memcpy(parts[i].to, from, parts[i].bytes);
        from += parts[i].bytes;
    }
    return true;
}

}  // namespace motion_data
