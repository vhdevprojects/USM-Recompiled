#pragma once

// The groups of patches of base and mods in one order. A group often continues a call that an earlier one has taken over, so
// the order decides who sees a step, a picture or a key first. The base brings its list from patches.cpp, a mod puts its own
// groups behind one of them.
namespace patch_order {

using function = void (*)();

void add(const char *name, function run);

// Behind the group "after", but also behind everything that was put there before. null = at the end.
// False = there is no such group, the new one stands at the end then.
bool add_after(const char *name, const char *after, function run, const char *owner);

void run_all();

}  // namespace patch_order
