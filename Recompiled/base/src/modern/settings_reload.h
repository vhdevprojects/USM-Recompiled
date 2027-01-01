#pragma once

// Every module reads its values of usm_modern.ini anew here, called by the settings page after a change. Only what can
// change while the game runs is taken over. If the module is switched off, the call does nothing harmful.
namespace reload {

void look();
void render();
void vrr();
void hud();
void camera();
void speed_feel();
void controller();
void prompts();
void menus();       // look and speed of the menus
void menu_repeat();
void daytime();
void crimes();
void travel();
void photo();
void suits();
void battle_damage();
void heroes();
void webs();
void carnage();
void symbiote();
void crowd();
void people();
void liberty();
void arena();
void difficulty();
void rewards();
void cheats();
void hit_feel();
void motion();

}  // namespace reload
