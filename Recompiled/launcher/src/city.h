#pragma once

// The moving city of the main menu, from the files mods\menu\city_*.umc or mods\<mod>\menu\city_*.umc. Without one: the plain night colour.

#include "canvas.h"

#include <string>

namespace city {

void load(const std::string &mods);  // in the background
void draw(ui::canvas &c, double seconds);
bool is_ready();
void unload();

}  // namespace city
