#include "patch_order.h"

#include "patch_registry.h"

#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

struct group_t {
    std::string name;
    std::string behind;  // of a mod: the group it was put behind
    std::string owner;   // for the list of patches: "base:suits_patch"
    patch_order::function run = nullptr;
};

std::vector<group_t> g_groups;

}  // namespace

namespace patch_order {

void add(const char *name, function run)
{
    g_groups.push_back({name, "", std::string{"base:"} + name, run});
}

bool add_after(const char *name, const char *after, function run, const char *owner)
{
    group_t group{name, after != nullptr ? after : "", std::string{owner} + ":" + name, run};
    if (after == nullptr) {
        g_groups.push_back(group);
        return true;
    }
    for (size_t i = 0; i < g_groups.size(); ++i) {
        if (g_groups[i].name == after) {
            for (++i; i < g_groups.size() && g_groups[i].behind == after; ++i) {
            }
            g_groups.insert(std::next(g_groups.begin(), static_cast<std::ptrdiff_t>(i)), group);
            return true;
        }
    }
    g_groups.push_back(group);
    return false;
}

void run_all()
{
    static std::vector<group_t> s_running;  // the registry keeps pointers to the names
    s_running = g_groups;
    for (const auto &group : s_running) {
        patch_registry::set_owner(group.owner.c_str());
        group.run();
        if (patch_registry::wanted()) {
            patch_registry::compare();
        }
    }
    patch_registry::set_owner("later");
}

}  // namespace patch_order
