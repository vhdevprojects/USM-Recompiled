#pragma once

// Background of the main menu: the city of the game, taken apart into layers by distance. The camera drifts slowly
// through them, windows go on and off. Files: mods\menu\city_day*.umc, city_evening*.umc, city_night*.umc, chosen by
// the clock of the PC. Settings: usm_modern.ini, section [Menu], City and CityTime.
namespace menu_city {

// Between menu_canvas::begin() and end(). False: switched off or no file, nothing was drawn.
bool draw(float width, float height, double now, bool motion);

// Once per picture, whatever is shown: frees the pictures some seconds after the menu was left.
void idle();

}  // namespace menu_city
