#include "cheats.h"

#include "arena.h"
#include "controller_ini.h"
#include "language.h"
#include "settings_menu.h"
#include "settings_reload.h"
#include "variable.h"

#include <cstdint>

namespace {

struct {
    bool invincible = false;
    bool one_hit = false;
    bool gallery = false;
    bool was_invincible = false;
    bool was_one_hit = false;
} g_cheats;

bool g_installed = false;


template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

void read_values()
{
    using modern_ini::get_int;
    g_cheats.invincible = get_int("Cheats", "Invincible", 0) != 0;
    g_cheats.one_hit = get_int("Cheats", "OneHit", 0) != 0;
    g_cheats.gallery = get_int("Cheats", "Gallery", 0) != 0;
    if (g_installed) {
        var<bool>(0x00960E1C) = g_cheats.gallery;
    }
}

}  // namespace

// The switches are only written when they change, the developer options of the game use them too.
void cheats::step()
{
    if (!g_installed) {
        return;
    }
    const bool fair = arena::is_session();  // its list of best results
    const bool invincible = g_cheats.invincible && !fair;
    const bool one_hit = g_cheats.one_hit && !fair;
    if (invincible || g_cheats.was_invincible) {
        var<bool>(0x0095A6A8) = invincible;
    }
    if (one_hit || g_cheats.was_one_hit) {
        var<bool>(0x0095A6A9) = one_hit;
    }
    g_cheats.was_invincible = invincible;
    g_cheats.was_one_hit = one_hit;
}


void cheats_patch()
{
    using namespace settings;
    // The five codes stand in a table of hash and switch, the last one opens everything.
    g_installed = mem<uint16_t>(0x00579093) == 0x148B && mem<uint32_t>(0x00579096) == 0x00960F48;
    if (!g_installed) {
        return;
    }
    read_values();

    static constexpr row ROWS[] = {
        heading(CHEATS, words<"Unlock", "Débloquer", "Freischalten", "Desbloquear", "Sblocca">),
        toggle(CHEATS, "Cheats", "Gallery", false, words<"Whole gallery", "Toute la galerie", "Ganze Galerie", "Toda la galería", "Tutta la galleria">,
               words<"Characters, covers, concept art and landmarks under Unlockables.", "Personnages, couvertures, croquis et monuments dans les bonus.", "Figuren, Titelbilder, Entwürfe und Wahrzeichen unter Unlockables.", "Personajes, portadas, bocetos y lugares en los extras.", "Personaggi, copertine, bozzetti e luoghi negli extra.">, NOW, &reload::cheats),
        heading(CHEATS, words<"Fights", "Combats", "Kämpfe", "Combates", "Combattimenti">),
        toggle(CHEATS, "Cheats", "Invincible", false, words<"Invincible", "Invincible", "Unverwundbar", "Invencible", "Invincibile">,
               words<"Blows cost no health. Not in the arena.", "Les coups n'enlèvent pas de vie. Pas dans l'arène.", "Treffer kosten keine Lebensenergie. Nicht in der Arena.", "Los golpes no quitan vida. No en la arena.", "I colpi non tolgono vita. Non nell'arena.">, NOW, &reload::cheats),
        toggle(CHEATS, "Cheats", "OneHit", false, words<"Every blow knocks out", "Chaque coup est décisif", "Jeder Treffer besiegt", "Cada golpe derrota", "Ogni colpo mette KO">,
               words<"Can end fights of the story too early. Not in the arena.", "Peut finir trop tôt des combats de l'histoire. Pas dans l'arène.", "Kann Kämpfe der Story zu früh beenden. Nicht in der Arena.", "Puede acabar antes de tiempo combates de la historia. No en la arena.", "Può finire troppo presto scontri della storia. Non nell'arena.">, NOW, &reload::cheats),
    };
    settings::add(ROWS);
}

void reload::cheats()
{
    read_values();
}
