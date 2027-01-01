#pragma once

// Focus bar of Spider-Man and of Peter without costume, see [Focus] in usm_modern.ini. Not part of the original.
// Hits that land and dodges at the right moment fill it, a part of it heals or pays for a finishing attack.
namespace ui {
class canvas;
}

namespace focus {

void patch();
void reload();

// An enemy is after the player right now: the d-pad belongs to the fight, not to passers-by, races and side jobs.
bool in_fight();

// For hud.cpp: below the health bar. size = [Hud] HealthSize, alpha as for the health bar. Returns the height that is used.
float draw(ui::canvas &canvas, float x, float y, float width, float size, float alpha, bool motion);

}  // namespace focus
