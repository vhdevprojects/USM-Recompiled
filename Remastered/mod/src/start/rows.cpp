// Settings pages and quality presets: the lines and keys of this mod. Without it they are not there. The pages and how a line is built:
// src/modern/settings_menu.h. Only what players really want to choose, everything else is in usm_modern.ini.

#include "modern/controller_ini.h"
#include "modern/difficulty.h"
#include "modern/ini_store.h"
#include "modern/language.h"
#include "modern/look_hdr.h"
#include "modern/quality.h"
#include "modern/render_choice.h"
#include "modern/settings_menu.h"
#include "modern/settings_reload.h"
#include "modern/suits.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>

namespace {

using namespace settings;
using modern_ini::get_int;
using modern_ini::get_string;

int whole(const std::string &text) { return static_cast<int>(std::lround(std::atof(text.c_str()))); }

std::string standard_value(const char *section, const char *key, const char *without_preset)
{
    std::string value = without_preset;
    quality::standard(section, key, value);
    return value;
}

void store(const char *section, const char *key, const std::string &value)
{
    ini_store::set(section, key, quality::to_store(section, key, value));
}

std::string crowd() { return get_string("Crowd", "TrafficScale", "2.0"); }

std::string crowd_standard() { return standard_value("Crowd", "TrafficScale", "2.0"); }

bool has_crowd() { return get_int("Crowd", "Enabled", 1) != 0; }

void set_crowd(const std::string &v)
{
    store("Crowd", "TrafficScale", v);
    store("Crowd", "PedestrianScale", v);
}

// ---- graphics: Remastered or Original, and the style

using render_choice::renderer;

// Without the new renderer (32 bit version, or it could not start) Remastered is the look of look.cpp
bool has_renderer() { return render_choice::state() != renderer::none; }

bool has_old_look() { return render_choice::shown_style() != 0 && (!has_renderer() || render_choice::state() == renderer::failed); }

std::string graphics() { return render_choice::remastered() ? "1" : "0"; }

void set_graphics(const std::string &v)
{
    render_choice::choose_remastered(whole(v) != 0);
    if (render_choice::waits_for_restart()) {
        notify(tr<"Remastered is there after a restart of the game", "Remastered sera actif après un redémarrage du jeu", "Remastered kommt nach einem Neustart des Spiels", "Remastered se activa al reiniciar el juego", "Remastered si attiva dopo il riavvio del gioco">());
    }
}

std::string graphics_style() { return std::to_string(render_choice::style()); }

void set_graphics_style(const std::string &v) { render_choice::choose_style(whole(v)); }

void graphics_changed()
{
    reload::look();
    render_choice::refresh();
}

const char *not_original()
{
    return render_choice::remastered() ? nullptr : tr<"Only with Graphics: Remastered. The original has no such setting.", "Seulement avec Graphismes : Remastered. L'original n'a pas ce réglage.", "Nur mit Grafik: Remastered. Das Original hat diese Einstellung nicht.", "Solo con Gráficos: Remastered. El original no tiene este ajuste.", "Solo con Grafica: Remastered. L'originale non ha questa opzione.">();
}

// The value in the ini stays, but "on" is only shown where it can be true
std::string hdr() { return look_hdr::possible() == look_hdr::chance::yes && get_int("Hdr", "Enabled", 0) != 0 ? "1" : "0"; }

void set_hdr(const std::string &v) { ini_store::set("Hdr", "Enabled", v); }

const char *no_hdr()
{
    switch (look_hdr::possible()) {
    case look_hdr::chance::not_here:
        return tr<"Not available in this version.", "Pas disponible dans cette version.", "In dieser Version nicht verfügbar.", "No disponible en esta versión.", "Non disponibile in questa versione.">();
    case look_hdr::chance::windows_off:
        return tr<"HDR is off in Windows for this screen.", "HDR est désactivé dans Windows pour cet écran.", "HDR ist in Windows für diesen Bildschirm aus.", "HDR está desactivado en Windows para esta pantalla.", "HDR è disattivato in Windows per questo schermo.">();
    default:
        return nullptr;
    }
}

const char *not_comic()
{
    const char *why = not_original();
    return why != nullptr || render_choice::style() != render_choice::STYLE_MODERN ? why : tr<"Not with Style: Modern.", "Pas avec Style : Modern.", "Nicht mit Stil: Modern.", "No con Estilo: Modern.", "Non con Stile: Modern.">();
}

const char *not_verse()
{
    const char *why = not_original();
    return why != nullptr || render_choice::style() == render_choice::STYLE_VERSE ? why : tr<"Only with Style: Spider-Verse.", "Seulement avec Style : Spider-Verse.", "Nur mit Stil: Spider-Verse.", "Solo con Estilo: Spider-Verse.", "Solo con Stile: Spider-Verse.">();
}

const char *not_printed()
{
    const char *why = not_original();
    const int style = render_choice::style();
    return why != nullptr || style == render_choice::STYLE_VERSE || style == render_choice::STYLE_SIXTIES ? why : tr<"Only with Style: Spider-Verse or Sixties.", "Seulement avec Style : Spider-Verse ou Années 60.", "Nur mit Stil: Spider-Verse oder Sechziger.", "Solo con Estilo: Spider-Verse o Años 60.", "Solo con Stile: Spider-Verse o Anni 60.">();
}

// The ink lines of the old look belong to Modern as well
const char *no_ink() { return has_old_look() ? not_original() : not_comic(); }

const char *no_renderer()
{
    if (render_choice::state() == renderer::failed) {
        static std::string s_text;
        s_text = tr<"The new graphics could not start on this computer.", "Les nouveaux graphismes n'ont pas pu démarrer sur cet ordinateur.", "Die neue Grafik konnte auf diesem Rechner nicht starten.", "Los gráficos nuevos no pudieron iniciarse en este equipo.", "La nuova grafica non è riuscita ad avviarsi su questo computer.">();
        if (const std::string why = render_choice::why_failed(); !why.empty()) {
            s_text += " (" + why + ")";
        }
        return s_text.c_str();
    }
    return not_original();
}

// The strength is known to the new renderer only
const char *no_strength() { return render_choice::state() == renderer::failed ? no_renderer() : not_comic(); }

std::string motion() { return get_int("Menu", "Motion", 1) != 0 || get_int("Hud", "Motion", 1) != 0 ? "1" : "0"; }

void set_motion(const std::string &v)
{
    ini_store::set("Menu", "Motion", v);
    ini_store::set("Hud", "Motion", v);
}

std::string level() { return std::to_string(difficulty::chosen_level()); }

void set_level(const std::string &v) { difficulty::choose_level(whole(v)); }

bool has_levels() { return get_int("Difficulty", "Enabled", 1) != 0; }

std::vector<item> levels()
{
    std::vector<item> result;
    for (int i = 0; i < difficulty::LEVEL_COUNT; ++i) {
        result.push_back({std::to_string(i), difficulty::name(i)});
    }
    return result;
}

bool has_dodge() { return get_int("Dodge", "Enabled", 1) != 0; }

bool has_people() { return get_int("People", "Enabled", 1) != 0; }

bool has_crimes() { return get_int("Crimes", "Enabled", 1) != 0; }

// Seconds until the next crime, random between the two
struct rate {
    const char *id;
    const char *least;
    const char *most;
};

constexpr rate RATES[] = {{"rare", "120", "240"}, {"normal", "30", "75"}, {"often", "15", "35"}};

std::string crime_rate()
{
    const int most = get_int("Crimes", "WaitMax", 75);
    return most > 120 ? "rare" : most < 50 ? "often" : "normal";
}

void set_crime_rate(const std::string &v)
{
    for (const auto &r : RATES) {
        if (v == r.id) {
            ini_store::set("Crimes", "WaitMin", r.least);
            ini_store::set("Crimes", "WaitMax", r.most);
        }
    }
}

constexpr auto OFF = words<"Off", "Non", "Aus", "No", "No">;

constexpr auto ORIGINAL = words<"Original", "Original", "Original", "Original", "Originale">;

constexpr option ZERO_OFF[] = {{"0", OFF}};

constexpr option GRAPHICS[] = {{"1", same_words<"Remastered">}, {"0", ORIGINAL}};

constexpr option STYLES[] = {{"1", same_words<"Modern">}, {"2", same_words<"Spider-Verse">}, {"3", same_words<"Noir">},
                             {"4", words<"Sixties", "Années 60", "Sechziger", "Años 60", "Anni 60">}};

constexpr option PEOPLE[] = {{"0", words<"None", "Aucune", "Keine", "Ninguna", "Nessuna">},
                             {"1", words<"Few", "Peu", "Wenige", "Pocas", "Poche">},
                             {"2", words<"Normal", "Normal", "Normal", "Normal", "Normale">},
                             {"3", words<"Many", "Beaucoup", "Viele", "Muchas", "Molte">}};

constexpr option CARS[] = {{"0", words<"None", "Aucune", "Keine", "Ninguno", "Nessuna">},
                           {"1", words<"Few", "Peu", "Wenige", "Pocos", "Poche">},
                           {"2", words<"Normal", "Normal", "Normal", "Normal", "Normale">},
                           {"3", words<"Many", "Beaucoup", "Viele", "Muchos", "Molte">}};

constexpr option THREE_STEPS[] = {{"0", words<"Low", "Basse", "Niedrig", "Baja", "Bassa">},
                                  {"1", words<"Medium", "Moyenne", "Mittel", "Media", "Media">},
                                  {"2", words<"High", "Haute", "Hoch", "Alta", "Alta">}};

constexpr option REFLECTIONS[] = {{"1", words<"Simple", "Simples", "Einfach", "Simples", "Semplici">},
                                  {"2", words<"Full", "Complets", "Voll", "Completos", "Completi">}};

constexpr option DISTANCES[] = {{"0", words<"Near", "Près", "Nah", "Cerca", "Vicino">},
                                {"1", words<"Medium", "Moyenne", "Mittel", "Media", "Media">},
                                {"2", words<"Far", "Loin", "Weit", "Lejos", "Lontano">}};

constexpr option SMOOTHINGS[] = {{"0", OFF},
                                 {"1", words<"Standard", "Standard", "Standard", "Estándar", "Standard">},
                                 {"2", words<"Very fine", "Très fin", "Sehr fein", "Muy fino", "Molto fine">}};

constexpr option RAINS[] = {{"0", words<"Light", "Légère", "Leicht", "Ligera", "Leggera">}, {"1", words<"Full", "Complète", "Voll", "Completa", "Completa">}};

constexpr option CROWDS[] = {{"1.0", ORIGINAL},
                             {"1.25", words<"A little more", "Un peu plus", "Etwas mehr", "Algo más", "Un po' di più">},
                             {"1.5", words<"More", "Plus", "Mehr", "Más", "Di più">},
                             {"2.0", words<"Many", "Beaucoup", "Viel", "Mucho", "Molto">}};

constexpr option ZERO_OR_FULL[] = {{"0", OFF}, {"100", words<"On", "Oui", "An", "Sí", "Sì">}};

constexpr option CRIME_RATES[] = {{"rare", words<"Rare", "Rares", "Selten", "Pocos", "Rari">},
                                  {"normal", words<"Normal", "Normal", "Normal", "Normal", "Normale">},
                                  {"often", words<"Often", "Fréquents", "Oft", "Frecuentes", "Frequenti">}};

constexpr option FIXED_TIMES[] = {{"-1", words<"Changes", "Variable", "Wechselt", "Cambia", "Variabile">},
                                  {"0", words<"Day", "Jour", "Tag", "Día", "Giorno">},
                                  {"3", words<"Evening", "Soir", "Abend", "Tarde", "Sera">},
                                  {"1", words<"Night", "Nuit", "Nacht", "Noche", "Notte">},
                                  {"2", words<"Rain", "Pluie", "Regen", "Lluvia", "Pioggia">}};

constexpr option SPEED_FEEL[] = {{"0", OFF},
                                 {"50", words<"Little", "Faible", "Wenig", "Poca", "Poco">},
                                 {"100", words<"Normal", "Normale", "Normal", "Normal", "Normale">},
                                 {"200", words<"Strong", "Forte", "Stark", "Fuerte", "Forte">}};

constexpr option BATTLE_DAMAGE[] = {{"auto", words<"Automatic", "Automatique", "Automatisch", "Automático", "Automatico">},
                                      {"early", words<"Automatic, sooner", "Automatique, plus tôt", "Automatisch, früher", "Automático, antes", "Automatico, prima">},
                                    {"0", OFF},
                                    {"1", words<"Always light", "Toujours léger", "Immer leicht", "Siempre leve", "Sempre lieve">},
                                    {"2", words<"Always medium", "Toujours moyen", "Immer mittel", "Siempre medio", "Sempre medio">},
                                    {"3", words<"Always heavy", "Toujours lourd", "Immer schwer", "Siempre grave", "Sempre grave">}};

constexpr option CORNERS[] = {{"0", words<"Bottom right", "En bas à droite", "Unten rechts", "Abajo a la derecha", "In basso a destra">},
                              {"1", words<"Bottom left", "En bas à gauche", "Unten links", "Abajo a la izquierda", "In basso a sinistra">},
                              {"2", words<"Top right", "En haut à droite", "Oben rechts", "Arriba a la derecha", "In alto a destra">},
                              {"3", words<"Top left", "En haut à gauche", "Oben links", "Arriba a la izquierda", "In alto a sinistra">}};

constexpr option ASPECTS[] = {{"0", words<"Whole screen", "Tout l'écran", "Ganzer Bildschirm", "Toda la pantalla", "Tutto lo schermo">},
                              {"1.33", same_words<"4:3">},
                              {"1.78", same_words<"16:9">},
                              {"2.37", same_words<"21:9">}};

constexpr option BOSSES[] = {{"0", words<"Beaten ones", "Déjà vaincus", "Nur besiegte", "Ya vencidos", "Già battuti">},
                                       {"1", words<"All", "Tous", "Alle", "Todos", "Tutti">}};

void give_tokens()
{
    const int got = suits::cheat_tokens(100);
    notify(got > 0 ? tr<"100 tokens added", "100 jetons ajoutés", "100 Marken gutgeschrieben", "100 fichas añadidas", "100 gettoni aggiunti">()
                             : tr<"Load a game first", "Charge d'abord une partie", "Lade erst einen Spielstand", "Carga antes una partida", "Carica prima una partita">());
}

// Settings of the new renderer: not there in the 32 bit version, grey with Original
// 0 was "off" for a short time: slower than simple and with wrong wet streets
std::string reflections() { return std::to_string(std::max(get_int("Remastered", "Reflections", 2), 1)); }

#define NEW_ROW(...) only_if(blocked_if(__VA_ARGS__, &no_renderer), &has_renderer)

constexpr row ROWS[] = {
    behind("", with_list(with_values(choice(GAME, nullptr, nullptr, "1", ZERO_OFF, words<"Difficulty", "Difficulté", "Schwierigkeit", "Dificultad", "Difficoltà">,
                                 words<"Belongs to the savegame. In the main menu it changes the one \"Continue\" loads.", "Liée à la sauvegarde. Dans le menu principal, celle que \"Continuer\" charge.", "Gehört zum Spielstand. Im Hauptmenü ist es der, den \"Fortsetzen\" lädt.", "Pertenece a la partida. En el menú principal, la que carga \"Continuar\".", "Appartiene al salvataggio. Nel menu principale, quello caricato da \"Continua\".">),
                          &level, &set_level, &has_levels),
              &levels)),
    behind("Texts", choice(GAME, "Look", "TimeOfDay", "-1", FIXED_TIMES, words<"Time of day", "Moment de la journée", "Tageszeit", "Hora del día", "Ora del giorno">,
           words<"Changes: day and night pass slowly, with rain now and then. Otherwise the city stays as chosen.", "Variable : jour et nuit passent lentement, parfois avec de la pluie. Sinon la ville reste comme choisi.", "Wechselt: Tag und Nacht vergehen langsam, ab und zu regnet es. Sonst bleibt die Stadt wie gewählt.", "Cambia: el día y la noche pasan despacio, a veces con lluvia. Si no, la ciudad queda como elijas.", "Variabile: giorno e notte passano lentamente, a volte con pioggia. Altrimenti la città resta come scelto.">, RESTART)),
    with_values(choice(GAME, nullptr, nullptr, "normal", CRIME_RATES, words<"Crimes in the city", "Crimes en ville", "Verbrechen in der Stadt", "Crímenes en la ciudad", "Crimini in città">,
                       words<"How often fights, robberies and chases happen.", "Fréquence des bagarres, vols et poursuites.", "Wie oft Schlägereien, Überfälle und Verfolgungen geschehen.", "Con qué frecuencia hay peleas, robos y persecuciones.", "Quanto spesso ci sono risse, rapine e inseguimenti.">, NOW, &reload::crimes),
                &crime_rate, &set_crime_rate, &has_crimes),
    only_if(toggle(GAME, "Dodge", "SpiderSense", true, words<"Spider sense", "Sens d'araignée", "Spinnensinn", "Sentido arácnido", "Senso di ragno">,
           words<"Lines around the head before a blow lands.", "Des lignes autour de la tête avant un coup.", "Linien um den Kopf, bevor ein Schlag trifft.", "Líneas en la cabeza antes de un golpe.", "Linee intorno alla testa prima di un colpo.">, RESTART),
            &has_dodge),
    toggle(GAME, "SpeedFeel", "GoodRelease", true, words<"Good release", "Bon lâcher", "Guter Absprung", "Buen despegue", "Buon rilascio">,
           words<"Let go of the web on the way up for a little extra speed.", "Lâche la toile en remontant pour gagner un peu de vitesse.", "Lass das Netz im Aufschwung los, das gibt etwas mehr Tempo.", "Suelta la telaraña al subir para ganar algo de velocidad.", "Lascia la ragnatela mentre sali per un po' di velocità in più.">, NOW, &reload::speed_feel),
    toggle(GAME, "SpiderMoves", "Enabled", true, words<"Spider-Man: new moves", "Spider-Man : nouveaux mouvements", "Spider-Man: neue Bewegungen", "Spider-Man: nuevos movimientos", "Spider-Man: nuove mosse">,
           words<"Runs up and along walls, tricks in the air, hero landing. Off: as in the original.", "Court sur les murs, figures en l'air, atterrissage héroïque. Désactivé : comme dans l'original.", "Rennt Wände hoch und entlang, Tricks in der Luft, Heldenlandung. Aus: wie im Original.", "Corre por las paredes, trucos en el aire, aterrizaje heroico. Desactivado: como en el original.", "Corre sui muri, acrobazie in aria, atterraggio da eroe. Disattivato: come nell'originale.">, RESTART),
    behind("Spider-Man: new moves", toggle(GAME, "SpiderMoves", "FlowingAttacks", true, words<"Flowing attacks", "Attaques fluides", "Fließende Angriffe", "Ataques fluidos", "Attacchi fluidi">,
           words<"Punches and kicks leap to an enemy further away. The stick chooses which one.", "Les coups bondissent vers un ennemi plus éloigné. Le stick choisit lequel.", "Schläge und Tritte springen auch zu Gegnern, die weiter weg stehen. Der Stick bestimmt, zu wem.", "Los golpes saltan hasta un enemigo más lejano. El stick elige a cuál.", "I colpi balzano verso un nemico più lontano. La levetta sceglie quale.">, RESTART)),
    toggle(GAME, "Motion", "Enabled", true, words<"Smooth movement", "Mouvements fluides", "Weiche Bewegungen", "Movimientos fluidos", "Movimenti fluidi">,
           words<"Softer changes between moves, feet that stay where they stand, coats and webs that swing. The control stays the same.", "Transitions plus douces, pieds bien ancrés, manteaux et toiles qui ondulent. Les commandes ne changent pas.", "Weichere Übergänge, Füße bleiben stehen, Mäntel und Netze schwingen mit. Die Steuerung bleibt gleich.", "Transiciones más suaves, pies firmes, abrigos y telarañas que ondean. El control no cambia.", "Passaggi più morbidi, piedi ben fermi, cappotti e ragnatele che ondeggiano. I comandi non cambiano.">, NOW, &reload::motion),
    behind("Smooth movement", toggle(GAME, "Motion", "RelaxedIdle", true, words<"Relaxed stance", "Posture détendue", "Lockerer Stand", "Postura relajada", "Posa rilassata">,
           words<"Crouched only after a fight or a swing, then he stands at ease. Off: always crouched.", "Accroupi seulement après un combat ou un balancement, puis il se détend. Désactivé : toujours accroupi.", "Geduckt nur nach Kampf und Schwung, danach steht er locker da. Aus: immer geduckt.", "Agachado solo tras pelear o balancearse, luego se relaja. Desactivado: siempre agachado.", "Accovacciato solo dopo una lotta o un'oscillazione, poi si rilassa. Disattivato: sempre accovacciato.">, NOW, &reload::motion)),
    behind("Smooth movement", toggle(GAME, "Motion", "WalkToRun", true, words<"From walking to running", "De la marche à la course", "Vom Gehen ins Rennen", "De andar a correr", "Dalla camminata alla corsa">,
           words<"First steps before he runs, and again when he slows down. The speed stays the same.", "Quelques pas avant de courir, et de même en ralentissant. La vitesse ne change pas.", "Erste Schritte, bevor er rennt, und ebenso beim Langsamerwerden. Das Tempo bleibt gleich.", "Primeros pasos antes de correr, y también al frenar. La velocidad no cambia.", "Primi passi prima di correre, e anche quando rallenta. La velocità non cambia.">, NOW, &reload::motion)),
    behind("Smooth movement", toggle(GAME, "Motion", "OnTwos", false, words<"Drawn on twos", "Animé par deux", "Auf Zweien gezeichnet", "Animado a doses", "Animato a due">,
           words<"The hero holds each pose for a moment, as in an animated comic film. A matter of taste.", "Le héros garde chaque pose un instant, comme dans un film d'animation BD. Affaire de goût.", "Der Held hält jede Pose kurz, wie in einem animierten Comicfilm. Geschmackssache.", "El héroe mantiene cada pose un instante, como en una película de animación. Cuestión de gusto.", "L'eroe tiene ogni posa per un attimo, come in un film d'animazione. Questione di gusti.">, NOW, &reload::motion)),
    toggle(GAME, "HitFeel", "Enabled", true, words<"Weight of heavy hits", "Impact des coups forts", "Wucht starker Treffer", "Impacto de los golpes fuertes", "Impatto dei colpi forti">,
           words<"The last blow of a combo stops for a moment, with ink strokes and vibration.", "Le dernier coup d'un combo marque un bref arrêt, avec traits d'encre et vibration.", "Der letzte Schlag einer Kombo hält kurz inne, mit Tuschestrichen und Vibration.", "El último golpe de un combo se detiene un instante, con trazos de tinta y vibración.", "L'ultimo colpo di una combo si ferma un istante, con tratti d'inchiostro e vibrazione.">, NOW, &reload::hit_feel),
    toggle(GAME, "HitFeel", "Words", true, words<"Comic words", "Mots de BD", "Comic-Wörter", "Palabras de cómic", "Parole da fumetto">,
           words<"Rarely a word such as WHAM! when the last enemy goes down.", "Rarement un mot comme WHAM! quand le dernier ennemi tombe.", "Selten ein Wort wie WHAM!, wenn der letzte Gegner fällt.", "Rara vez una palabra como WHAM! al caer el último enemigo.", "Di rado una parola come WHAM! quando cade l'ultimo nemico.">, NOW, &reload::hit_feel),
    toggle(GAME, "Symbiote", "Enabled", true, words<"Venom and Carnage: new moves", "Venom et Carnage : nouveaux mouvements", "Venom und Carnage: neue Bewegungen", "Venom y Carnage: nuevos movimientos", "Venom e Carnage: nuove mosse">,
           words<"Venom slams down and hungers, Carnage leaps in rhythm and dashes. Off: both move as in the original.", "Venom s'écrase au sol et a faim, Carnage bondit en rythme et fonce. Désactivé : comme dans l'original.", "Venom schlägt auf und bekommt Hunger, Carnage springt im Rhythmus und stößt vor. Aus: beide wie im Original.", "Venom cae con fuerza y pasa hambre, Carnage salta con ritmo y embiste. Desactivado: como en el original.", "Venom si schianta e ha fame, Carnage balza a ritmo e scatta. Disattivato: come nell'originale.">, NOW, &reload::symbiote),
    toggle(GAME, "Suits", "Scenes", true, words<"Costume in cutscenes too", "Costume aussi dans les scènes", "Kostüm auch in Szenen", "Traje también en escenas", "Costume anche nelle scene">,
           words<"Off: cutscenes show the original look.", "Désactivé : les scènes montrent l'original.", "Aus: Szenen zeigen das Original.", "Desactivado: las escenas muestran el original.", "Disattivato: le scene mostrano l'originale.">, NOW, &reload::suits),
    choice(GAME, "BattleDamage", "Level", "auto", BATTLE_DAMAGE, words<"Battle damage", "Dégâts du costume", "Kampfschäden", "Daños del traje", "Danni al costume">,
           words<"The costume tears as health goes down. Sooner: after the first hits already.", "Le costume se déchire quand la santé baisse. Plus tôt : dès les premiers coups.", "Der Anzug reißt, wenn die Gesundheit sinkt. Früher: schon nach den ersten Treffern.", "El traje se rompe al bajar la salud. Antes: ya con los primeros golpes.", "Il costume si strappa quando la salute cala. Prima: già dopo i primi colpi.">, NOW, &reload::battle_damage),
    behind("Frame rate limit", blocked_if(with_values(toggle(SCREEN, "Hdr", "Enabled", false, words<"HDR", "HDR", "HDR", "HDR", "HDR">,
           words<"Brighter lights on an HDR screen. Needs HDR in Windows and the borderless window.", "Lumières plus vives sur un écran HDR. Exige HDR dans Windows et la fenêtre sans bordure.", "Hellere Lichter auf HDR-Bildschirmen. Braucht HDR in Windows und das randlose Fenster.", "Luces más vivas en pantallas HDR. Requiere HDR en Windows y ventana sin bordes.", "Luci più vive su schermi HDR. Richiede HDR in Windows e la finestra senza bordi.">, RESTART), &hdr, &set_hdr), &no_hdr)),
    behind("", with_waits(with_values(choice(PICTURE, "Look", "Graphics", "1", GRAPHICS, words<"Graphics", "Graphismes", "Grafik", "Gráficos", "Grafica">,
           words<"Remastered: the renewed city, figures and light. Original: the graphics of 2005.", "Remastered : ville, personnages et lumière renouvelés. Original : les graphismes de 2005.", "Remastered: erneuerte Stadt, Figuren und Licht. Original: die Grafik von 2005.", "Remastered: ciudad, figuras y luz renovadas. Original: los gráficos de 2005.", "Remastered: città, figure e luce rinnovate. Originale: la grafica del 2005.">,
           NOW, &graphics_changed),
                &graphics, &set_graphics),
              &render_choice::waits_for_restart)),
    behind("View distance", with_standard(with_values(choice(PICTURE, nullptr, nullptr, "2", CROWDS, words<"Traffic and pedestrians", "Circulation et passants", "Verkehr und Passanten", "Tráfico y peatones", "Traffico e passanti">,
                                     words<"How busy the streets are. Less is faster.", "Animation des rues. Moins = plus rapide.", "Wie belebt die Straßen sind. Weniger ist schneller.", "Lo animadas que están las calles. Menos es más rápido.", "Quanto sono animate le strade. Meno è più veloce.">, RESTART),
                              &crowd, &set_crowd, &has_crowd),
                  &crowd_standard)),
    only_if(choice(PICTURE, "Look", "Shadows", "100", ZERO_OR_FULL, words<"Shadows of the city", "Ombres de la ville", "Schatten der Stadt", "Sombras de la ciudad", "Ombre della città">,
                   words<"Shadows of houses and figures. Off: only the simple ones of the original, which is faster.", "Ombres des bâtiments et personnages. Non : celles, simples, de l'original, plus rapide.", "Schatten von Häusern und Figuren. Aus: nur die einfachen des Originals, das ist schneller.", "Sombras de edificios y figuras. No: solo las simples del original, más rápido.", "Ombre di edifici e figure. No: solo quelle semplici dell'originale, più veloce.">, RESTART, &reload::look),
            &has_old_look),
    heading(PICTURE, words<"Style", "Style", "Stil", "Estilo", "Stile">),
    blocked_if(with_values(choice(PICTURE, "Look", "Style", "1", STYLES, words<"Style", "Style", "Stil", "Estilo", "Stile">,
           words<"Modern: clear light. Spider-Verse: ink in bright colours. Noir: grey washes. Sixties: an old printed comic. F8 changes it.", "Modern : lumière nette. Spider-Verse : encre et couleurs vives. Noir : lavis gris. Années 60 : vieille BD imprimée. F8 change.", "Modern: klares Licht. Spider-Verse: Tusche in kräftigen Farben. Noir: graue Lavierung. Sechziger: alter gedruckter Comic. F8 wechselt.", "Modern: luz clara. Spider-Verse: tinta y colores vivos. Noir: aguadas grises. Años 60: cómic impreso antiguo. F8 cambia.", "Modern: luce nitida. Spider-Verse: china e colori vivi. Noir: acquerello grigio. Anni 60: vecchio fumetto stampato. F8 cambia.">,
           NOW, &graphics_changed),
                &graphics_style, &set_graphics_style),
               &not_original),
    only_if(blocked_if(number(PICTURE, "Look", "Strength", "100", 0, 100, 5, "%", ZERO_OFF, words<"Strength", "Intensité", "Stärke", "Intensidad", "Intensità">,
           words<"How much of the comic style is laid over the picture.", "Quelle part du style BD est posée sur l'image.", "Wie viel vom Comic-Stil über dem Bild liegt.", "Cuánto del estilo cómic se aplica a la imagen.", "Quanto stile fumetto viene steso sull'immagine.">, NOW, &graphics_changed), &no_strength), &has_renderer),
    blocked_if(number(PICTURE, "Look", "Dots", "100", 0, 100, 5, "%", ZERO_OFF, words<"Printing dots", "Points de trame", "Rasterpunkte", "Puntos de impresión", "Punti di stampa">,
           words<"As in a printed comic. Less is calmer for the eyes.", "Comme dans une BD imprimée. Moins, c'est plus reposant.", "Wie im gedruckten Comic. Weniger ist ruhiger für die Augen.", "Como en un cómic impreso. Menos cansa menos la vista.", "Come in un fumetto stampato. Meno è più riposante.">, NOW, &graphics_changed), &not_printed),
    blocked_if(number(PICTURE, "Look", "Offset", "100", 0, 100, 5, "%", ZERO_OFF, words<"Shifted colours", "Couleurs décalées", "Farbversatz", "Colores desplazados", "Colori sfalsati">,
           words<"Colours that do not quite meet, as in cheap print. Less is calmer for the eyes.", "Des couleurs un peu décalées, comme une impression bon marché. Moins, c'est plus reposant.", "Farben, die nicht ganz aufeinander liegen, wie im billigen Druck. Weniger ist ruhiger für die Augen.", "Colores que no encajan del todo, como una impresión barata. Menos cansa menos la vista.", "Colori non perfettamente allineati, come una stampa economica. Meno è più riposante.">, NOW, &graphics_changed), &not_verse),
    blocked_if(number(PICTURE, "Look", "Ink", "100", 0, 100, 5, "%", ZERO_OFF, words<"Ink lines", "Traits d'encre", "Tuschelinien", "Líneas de tinta", "Linee d'inchiostro">,
           words<"Drawn outlines around houses and figures.", "Contours dessinés autour des bâtiments et personnages.", "Gezeichnete Umrisse um Häuser und Figuren.", "Contornos dibujados en edificios y figuras.", "Contorni disegnati attorno a edifici e figure.">, NOW, &graphics_changed), &no_ink),
    heading(PICTURE, words<"Details of Remastered", "Détails de Remastered", "Einzelheiten von Remastered", "Detalles de Remastered", "Dettagli di Remastered">, &has_renderer),
    NEW_ROW(choice(PICTURE, "Remastered", "People", "3", PEOPLE, words<"People in the scenery", "Personnes dans le décor", "Menschen in der Kulisse", "Personas en el decorado", "Persone nello scenario">,
           words<"On squares and behind windows. Who walks the streets is set by Traffic and pedestrians.", "Sur les places et derrière les fenêtres. Les rues dépendent de Circulation et passants.", "Auf Plätzen und hinter Fenstern. Wer durch die Straßen geht, bestimmt Verkehr und Passanten.", "En plazas y tras las ventanas. Las calles dependen de Tráfico y peatones.", "Nelle piazze e dietro le finestre. Le strade dipendono da Traffico e passanti.">, NOW, &render_choice::refresh)),
    NEW_ROW(choice(PICTURE, "Remastered", "Cars", "3", CARS, words<"Cars in the scenery", "Voitures dans le décor", "Autos in der Kulisse", "Coches en el decorado", "Auto nello scenario">,
           words<"Parked and far away. What drives in the streets is set by Traffic and pedestrians.", "Garées et au loin. La circulation dépend de Circulation et passants.", "Geparkt und in der Ferne. Was auf den Straßen fährt, bestimmt Verkehr und Passanten.", "Aparcados y a lo lejos. Lo que circula depende de Tráfico y peatones.", "Parcheggiate e lontane. Il traffico dipende da Traffico e passanti.">, NOW, &render_choice::refresh)),
    NEW_ROW(with_values(choice(PICTURE, "Remastered", "Reflections", "2", REFLECTIONS, words<"Reflections", "Reflets", "Spiegelungen", "Reflejos", "Riflessi">,
           words<"Simple: windows and puddles only show the surroundings, without people and cars. Faster.", "Simples : vitres et flaques sans personnes ni voitures. Plus rapide.", "Einfach: Fenster und Pfützen zeigen nur die Umgebung, ohne Menschen und Autos. Schneller.", "Simples: ventanas y charcos sin personas ni coches. Más rápido.", "Semplici: finestre e pozzanghere senza persone né auto. Più veloce.">, NOW, &render_choice::refresh), &reflections, nullptr)),
    NEW_ROW(choice(PICTURE, "Remastered", "Shadows", "1", THREE_STEPS, words<"Shadows", "Ombres", "Schatten", "Sombras", "Ombre">,
           words<"How fine the shadows of houses, people and cars are.", "Finesse des ombres des bâtiments, personnes et voitures.", "Wie fein die Schatten von Häusern, Menschen und Autos sind.", "Detalle de las sombras de edificios, personas y coches.", "Quanto sono fini le ombre di edifici, persone e auto.">, NOW, &render_choice::refresh)),
    NEW_ROW(choice(PICTURE, "Remastered", "Distance", "2", DISTANCES, words<"Detail in the distance", "Détails au loin", "Details in der Ferne", "Detalles a lo lejos", "Dettagli in lontananza">,
           words<"How early small and far things are left out and figures get simpler.", "À partir de quand les petites choses lointaines disparaissent et les personnages se simplifient.", "Ab wann Kleines in der Ferne wegfällt und Figuren einfacher werden.", "Cuándo se omiten cosas pequeñas y lejanas y se simplifican las figuras.", "Da quando le cose piccole e lontane spariscono e le figure si semplificano.">, NOW, &render_choice::refresh)),
    NEW_ROW(choice(PICTURE, "Remastered", "Smoothing", "1", SMOOTHINGS, words<"Smooth edges", "Bords lissés", "Kantenglättung", "Bordes suaves", "Bordi levigati">,
           words<"Smoothed over time, thin lines stop flickering. Very fine: drawn larger as well, for fast graphics cards.", "Lissage dans le temps, les lignes fines ne scintillent plus. Très fin : image calculée plus grande, pour cartes rapides.", "Über die Zeit geglättet, dünne Linien flimmern nicht. Sehr fein: zusätzlich größer berechnet, für schnelle Grafikkarten.", "Suavizado en el tiempo, las líneas finas no parpadean. Muy fino: además se calcula más grande, para tarjetas rápidas.", "Levigati nel tempo, le linee sottili non sfarfallano. Molto fine: calcolati anche più grandi, per schede veloci.">, NOW, &render_choice::refresh)),
    NEW_ROW(toggle(PICTURE, "Remastered", "Rooms", true, words<"Rooms behind windows", "Pièces derrière les fenêtres", "Räume hinter Fenstern", "Habitaciones tras las ventanas", "Stanze dietro le finestre">,
           words<"Furnished rooms behind the glass. Off: plain glass.", "Des pièces meublées derrière les vitres. Non : verre simple.", "Eingerichtete Zimmer hinter dem Glas. Aus: einfaches Glas.", "Cuartos amueblados tras el cristal. No: cristal liso.", "Stanze arredate dietro il vetro. No: vetro semplice.">, NOW, &render_choice::refresh)),
    NEW_ROW(choice(PICTURE, "Remastered", "Rain", "1", RAINS, words<"Rain", "Pluie", "Regen", "Lluvia", "Pioggia">,
           words<"Light: few drops and no rings in the puddles. Whether it rains is up to the weather.", "Légère : peu de gouttes, pas d'ondes dans les flaques. La météo décide s'il pleut.", "Leicht: wenige Tropfen, keine Ringe in den Pfützen. Ob es regnet, bestimmt das Wetter.", "Ligera: pocas gotas y sin ondas en los charcos. Si llueve lo decide el tiempo.", "Leggera: poche gocce, niente cerchi nelle pozzanghere. Se piove lo decide il meteo.">, NOW, &render_choice::refresh)),
    behind("Turn back behind the hero", choice(CAMERA, "SpeedFeel", "Speed", "100", SPEED_FEEL, words<"Sense of speed", "Sensation de vitesse", "Tempogefühl", "Sensación de velocidad", "Senso di velocità">,
           words<"A wider view, wind and a softer edge when you are fast. Does not make you faster.", "Vue plus large, vent et bord plus doux à grande vitesse. Ne te rend pas plus rapide.", "Weiteres Bild, Wind und weicher Rand bei hohem Tempo. Macht nicht schneller.", "Vista más amplia, viento y borde más suave al ir rápido. No te hace más rápido.", "Vista più ampia, vento e bordo più morbido quando vai veloce. Non ti rende più veloce.">, NOW, &reload::speed_feel)),
    behind("", number(DISPLAY, "Hud", "Scale", "1.0", 0.5f, 2, 0.05f, "x", words<"Size", "Taille", "Größe", "Tamaño", "Dimensione">,
           words<"Size of everything on the screen during the game.", "Taille de tout l'affichage en jeu.", "Größe aller Anzeigen im Spiel.", "Tamaño de todo lo que se ve al jugar.", "Dimensione di tutto ciò che appare in gioco.">, NOW, &reload::hud)),
    number(DISPLAY, "Hud", "Opacity", "1.0", 0.1f, 1, 0.05f, "", words<"Opacity", "Opacité", "Deckkraft", "Opacidad", "Opacità">,
           words<"Less lets the city shine through.", "Moins laisse voir la ville.", "Weniger lässt die Stadt durchscheinen.", "Menos deja ver la ciudad.", "Meno lascia vedere la città.">, NOW, &reload::hud),
    choice(DISPLAY, "Hud", "MaxAspect", "0", ASPECTS, words<"Area on wide screens", "Zone sur écran large", "Bereich auf breiten Bildschirmen", "Zona en pantallas anchas", "Area su schermi larghi">,
           words<"Keeps the displays nearer to the middle of very wide screens.", "Garde l'affichage plus près du centre sur les écrans très larges.", "Holt die Anzeigen auf sehr breiten Bildschirmen näher zur Mitte.", "Acerca la interfaz al centro en pantallas muy anchas.", "Tiene l'HUD più vicino al centro su schermi molto larghi.">, NOW, &reload::hud),
    choice(DISPLAY, "Hud", "MapCorner", "0", CORNERS, words<"Corner of the small map", "Coin du petit plan", "Ecke der kleinen Karte", "Esquina del minimapa", "Angolo della minimappa">,
           words<"Where the small map stands.", "Emplacement du petit plan.", "Wo die kleine Karte steht.", "Dónde está el minimapa.", "Dove si trova la minimappa.">, NOW, &reload::hud),
    toggle(DISPLAY, "Hud", "MapRotate", true, words<"Small map turns", "Le petit plan tourne", "Kleine Karte dreht sich", "El minimapa gira", "La minimappa ruota">,
           words<"With the camera. Off: north is always up.", "Avec la caméra. Désactivé : le nord reste en haut.", "Mit der Kamera. Aus: Norden ist immer oben.", "Con la cámara. Desactivado: el norte siempre arriba.", "Con la telecamera. Disattivato: il nord è sempre in alto.">, NOW, &reload::hud),
    with_values(toggle(DISPLAY, nullptr, nullptr, true, words<"Movement in HUD and menus", "Mouvement de l'ATH et des menus", "Bewegung in Anzeige und Menüs", "Movimiento en interfaz y menús", "Movimento in HUD e menu">,
                       words<"Short animations and shaking on hits. Off is calmer.", "Courtes animations et secousses aux coups. Désactivé, c'est plus calme.", "Kurze Animationen und Wackeln bei Treffern. Aus ist ruhiger.", "Animaciones cortas y sacudidas con los golpes. Desactivado es más tranquilo.", "Brevi animazioni e scosse ai colpi. Disattivato è più tranquillo.">, NOW,
                       [] { reload::hud(); reload::menus(); }),
                &motion, &set_motion),
    behind("Output", only_if(toggle(SOUND, "People", "Voices", true, words<"Voices of passers-by", "Voix des passants", "Stimmen der Passanten", "Voces de los peatones", "Voci dei passanti">,
           words<"Unused recordings of the original, English only.", "Enregistrements inutilisés de l'original, en anglais.", "Ungenutzte Aufnahmen des Originals, nur auf Englisch.", "Grabaciones sin usar del original, solo en inglés.", "Registrazioni inutilizzate dell'originale, solo in inglese.">, RESTART),
            &has_people)),
    behind("Unlock", toggle(CHEATS, "Suits", "UnlockAll", false, words<"All costumes", "Tous les costumes", "Alle Kostüme", "Todos los trajes", "Tutti i costumi">,
               words<"No tokens and no feats needed. Off again: only what you have really unlocked.", "Ni jetons ni exploits. Désactivé : seulement ce que tu as vraiment débloqué.", "Ohne Marken und Leistungen. Wieder aus: nur, was du wirklich freigeschaltet hast.", "Sin fichas ni hazañas. Al desactivar: solo lo que has desbloqueado de verdad.", "Senza gettoni né imprese. Disattivato: solo ciò che hai davvero sbloccato.">, NOW, &reload::suits)),
    behind("Whole gallery", choice(CHEATS, "Arena", "AllBosses", "0", BOSSES, words<"Bosses in the arena", "Boss dans l'arène", "Bosse in der Arena", "Jefes en la arena", "Boss nell'arena">,
               words<"All also shows those the story has not reached yet.", "Tous montre aussi ceux que l'histoire n'a pas encore atteints.", "Alle zeigt auch die, zu denen die Story noch nicht kam.", "Todos muestra también los que la historia no alcanzó.", "Tutti mostra anche quelli non ancora raggiunti.">, NOW, &reload::arena)),
    toggle(CHEATS, "Carnage", "Force", false, words<"Carnage at once", "Carnage tout de suite", "Carnage sofort", "Matanza desde ya", "Carnage subito">,
               words<"Playable before the end of the story too.", "Jouable même avant la fin de l'histoire.", "Auch vor dem Ende der Story spielbar.", "Jugable también antes del final de la historia.", "Giocabile anche prima della fine della storia.">, RESTART),
    action(CHEATS, words<"Give 100 tokens", "Donner 100 jetons", "100 Marken geben", "Dar 100 fichas", "Dai 100 gettoni">,
               words<"For the savegame that is being played.", "Pour la partie en cours.", "Für den Spielstand, der gerade läuft.", "Para la partida en curso.", "Per la partita in corso.">, &give_tokens),
};

// What the presets set, see quality.cpp: low, medium, high, ultra, read at the start only
constexpr quality::entry PRESETS[] = {
    {"Look", "Temporal",               {"0",    "1",    "1",    "1"},    true},   // smooth edges: video memory
    {"Look", "Shadows",                {"0",    "100",  "100",  "100"},  true},    // 0 = those of the game. The maps are made at the start
    {"Look", "SoftLight",              {"0",    "100",  "100",  "100"},  false},
    {"Look", "LightShafts",            {"0",    "100",  "100",  "100"},  true},
    {"Look", "WetStreets",             {"0",    "100",  "100",  "100"},  false},
    // The new renderer, the same as levels_of() there: changes at once
    {"Remastered", "Reflections",      {"1",    "1",    "2",    "2"},    false},
    {"Remastered", "Shadows",          {"0",    "1",    "1",    "2"},    false},
    {"Remastered", "Distance",         {"0",    "1",    "2",    "2"},    false},
    {"Remastered", "Smoothing",        {"1",    "1",    "1",    "2"},    false},
    {"Remastered", "Rooms",            {"1",    "1",    "1",    "1"},    false},
    {"Remastered", "Rain",             {"1",    "1",    "1",    "1"},    false},
    {"Remastered", "People",           {"1",    "2",    "3",    "3"},    false},
    {"Remastered", "Cars",             {"1",    "2",    "3",    "3"},    false},
    // Real figures: they drive and walk, so they cost time in every step. High and Ultra are the values of the long tests.
    {"Crowd", "PedestrianScale",       {"1.25", "1.5",  "2.0",  "2.0"},  true},
    {"Crowd", "TrafficScale",          {"1.25", "1.5",  "2.0",  "2.0"},  true},
    {"Crowd", "PedestrianRadius",      {"60",   "65",   "75",   "75"},   true},
    {"Crowd", "TrafficRadius",         {"100",  "110",  "120",  "120"},  true},
    {"Crowd", "MaxPedestrians",        {"20",   "30",   "45",   "45"},   true},
    {"Crowd", "MaxCars",               {"45",   "60",   "80",   "80"},   true},
    // Beyond them cars and people are only drawn
    {"Crowd", "FarCarDistance",        {"250",  "350",  "450",  "600"},  false},
    {"Crowd", "FarPedestrianDistance", {"100",  "140",  "180",  "250"},  false},
    {"Crowd", "MaxFarCars",            {"250",  "450",  "700",  "1000"}, false},
    {"Crowd", "MaxFarPedestrians",     {"80",   "150",  "250",  "400"},  false},
    {"Crowd", "MaxFarDrawn",           {"100",  "180",  "260",  "380"},  false},
};

}  // namespace

void add_rows()
{
    settings::add(ROWS);
    settings::on_change("Controller", "Prompts", &reload::menus);
    quality::add(PRESETS, std::size(PRESETS), [] {
        reload::look();
        reload::crowd();
        render_choice::refresh();
    });
    render_choice::refresh();
}
