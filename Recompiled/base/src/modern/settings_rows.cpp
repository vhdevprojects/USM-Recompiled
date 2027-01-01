// The table of the settings pages: only what players really want to choose, about as much as other big games offer.
// Everything else (strength of single effects, distances, seconds, tests, logs) has a good value in usm_modern.ini and is
// changed there. Before adding a line: would a player miss it? How a line is built: settings_menu.h

#include "settings_menu.h"

#include "controller.h"
#include "controller_ini.h"
#include "ini_store.h"
#include "ini_text.h"
#include "quality.h"
#include "settings_reload.h"
#include "variable.h"

#if __has_include("pad_bindings.h")
#include "pad_bindings.h"
#define HAS_PAD_BINDINGS 1
#endif

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace settings;
using modern_ini::get_int;
using modern_ini::get_string;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    using func_t = R(__cdecl *)(Args...);
    return reinterpret_cast<func_t>(address)(args...);
}

int whole(const std::string &text) { return static_cast<int>(std::lround(std::atof(text.c_str()))); }

// ---------------------------------------------------------------------------------------------
// Settings of the game (registry). The functions are those the options of the game call, see the handler 0x005A4080.

int read_original(const char *name, int standard)
{
    const auto store = var<uint32_t>(0x00965ABC);
    return store != 0 ? tcall<int>(0x0081D010, store, name, standard) : standard;
}

// The game cuts off instead of rounding when it stores the value again. The volumes are stored as 0 to 10, the mouse speed as percent.
float part_of_one(const std::string &percent)
{
    return std::min((static_cast<float>(whole(percent)) + 0.5f) / 100, 1.0f);
}

std::string sound_volume() { return std::to_string(read_original("Settings\\GameSoundVolume", 10) * 10); }
void set_sound_volume(const std::string &v) { ccall<void>(0x00582740, part_of_one(v)); }
std::string music_volume() { return std::to_string(read_original("Settings\\MusicVolume", 10) * 10); }
void set_music_volume(const std::string &v) { ccall<void>(0x005827C0, part_of_one(v)); }

std::string sound_mode() { return std::to_string(read_original("Settings\\SoundMode", 2)); }
void set_sound_mode(const std::string &v) { ccall<void>(0x00582500, whole(v)); }

// The names stand in the texts of the game, as in its own dialog (0x005A7DA2)
std::vector<item> sound_modes()
{
    std::vector<item> result;
    const auto manager = var<uint32_t>(0x009682E0);
    const auto table = manager != 0 ? mem<uint32_t>(manager + 0x7C) : 0;
    for (int i = 0; i < 3; ++i) {
        const char *text = table != 0 && mem<uint32_t>(table) != 0 ? mem<const char *>(mem<uint32_t>(table) + (0xF1 + static_cast<uint32_t>(i)) * 4) : nullptr;
        result.push_back({std::to_string(i), text != nullptr ? text : std::to_string(i + 1)});
    }
    return result;
}

std::string mouse_speed() { return std::to_string(read_original("Settings\\Sensitivity", 50)); }
void set_mouse_speed(const std::string &v) { ccall<void>(0x00582800, part_of_one(v)); }

std::string mouse_invert_x() { return std::to_string(read_original("Settings\\InvertCameraH", 0)); }
std::string mouse_invert_y() { return std::to_string(read_original("Settings\\InvertCameraV", 0)); }

void set_mouse_invert(uint32_t function, const std::string &v)
{
    const auto manager = var<uint32_t>(0x009682E0);
    if (manager != 0 && mem<uint32_t>(manager + 0xC0) != 0) {
        ccall<void>(function, whole(v));
    }
}

void set_mouse_invert_x(const std::string &v) { set_mouse_invert(0x00582550, v); }
void set_mouse_invert_y(const std::string &v) { set_mouse_invert(0x00582590, v); }

// ---------------------------------------------------------------------------------------------
// Values made of several keys

std::string resolution()
{
    return get_string("Render", "Width", "0") + "x" + get_string("Render", "Height", "0");
}

void set_resolution(const std::string &v)
{
    const auto x = v.find('x');
    if (x != std::string::npos) {
        ini_store::set("Render", "Width", v.substr(0, x));
        ini_store::set("Render", "Height", v.substr(x + 1));
    }
}

struct mode {
    int width, height, rate;
};

const std::vector<mode> &modes()
{
    static const auto s_modes = [] {
        std::vector<mode> list;
        DEVMODEA m{};
        m.dmSize = sizeof(m);
        for (DWORD i = 0; EnumDisplaySettingsA(nullptr, i, &m) != 0; ++i) {
            if (m.dmBitsPerPel == 32 && m.dmPelsWidth >= 800 && m.dmPelsHeight >= 600) {
                list.push_back({static_cast<int>(m.dmPelsWidth), static_cast<int>(m.dmPelsHeight), static_cast<int>(m.dmDisplayFrequency)});
            }
        }
        return list;
    }();
    return s_modes;
}

std::vector<item> resolutions()
{
    std::vector<item> result{{"0x0", tr<"As the desktop", "Comme le bureau", "Wie der Desktop", "Como el escritorio", "Come il desktop">()}};
    if (resolution() == "-1x-1") {  // only in the ini
        result.push_back({"-1x-1", tr<"From the game's settings", "Réglage du jeu", "Einstellung des Spiels", "Ajuste del juego", "Impostazione del gioco">()});
    }
    std::vector<std::pair<int, int>> sizes;
    for (const auto &m : modes()) {
        sizes.emplace_back(m.width, m.height);
    }
    std::sort(sizes.begin(), sizes.end());
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    for (const auto &[w, h] : sizes) {
        result.push_back({std::to_string(w) + "x" + std::to_string(h), std::to_string(w) + " x " + std::to_string(h)});
    }
    return result;
}

// Keys of the quality preset: a value that is the one of the preset is stored as "auto" and follows it later on.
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

std::vector<item> quality_presets()
{
    const auto name = [](const std::string &level) {
        return level == "deck"     ? std::string{"Steam Deck"}
               : level == "low"    ? tr<"Low", "Basse", "Niedrig", "Baja", "Bassa">()
               : level == "medium" ? tr<"Medium", "Moyenne", "Mittel", "Media", "Media">()
               : level == "high"   ? tr<"High", "Haute", "Hoch", "Alta", "Alta">()
                                   : tr<"Ultra", "Ultra", "Ultra", "Ultra", "Ultra">();
    };
    std::vector<item> result{{"auto", std::string{"Auto ("} + name(quality::automatic_level()) + ")"}};
    if (quality::deck_offered()) {
        result.push_back({"deck", name("deck")});
    }
    for (const char *level : {"low", "medium", "high", "ultra"}) {
        result.push_back({level, name(level)});
    }
    if (quality::can_be_custom()) {
        result.push_back({"custom", tr<"Custom", "Personnalisée", "Eigene", "Propia", "Personale">()});
    }
    return result;
}

// Buildings, fine details and figures belong together. The steps are those of the quality presets (Low to Ultra).
struct view_step {
    const char *buildings;
    const char *details;
    const char *figures;
};
constexpr view_step VIEW_STEPS[] = {{"1.0", "1.0", "1.0"}, {"2.0", "2.0", "1.25"}, {"3.0", "4.0", "1.5"}, {"4.0", "8.0", "2.0"}};
constexpr int VIEW_STEP_COUNT = static_cast<int>(std::size(VIEW_STEPS));

std::string step_of_distance(const std::string &buildings)
{
    return std::to_string(std::clamp(whole(buildings), 1, VIEW_STEP_COUNT));
}

std::string view_distance() { return step_of_distance(get_string("Render", "DrawDistanceScale", "1.0")); }
std::string view_distance_standard() { return step_of_distance(standard_value("Render", "DrawDistanceScale", "2.0")); }

void set_view_distance(const std::string &v)
{
    const auto &step = VIEW_STEPS[std::clamp(whole(v), 1, VIEW_STEP_COUNT) - 1];
    store("Render", "DrawDistanceScale", step.buildings);
    store("Render", "LodScale", step.details);
    store("Render", "EntityDistanceScale", step.figures);
}

// ---------------------------------------------------------------------------------------------
// Controller: one row for both directions, both sticks

std::string stick_speed() { return get_string("Controller", "CameraSensitivityX", "1.0"); }

void set_stick_speed(const std::string &v)
{
    ini_store::set("Controller", "CameraSensitivityX", v);
    ini_store::set("Controller", "CameraSensitivityY", v);
}

std::string dead_zone()
{
    return std::to_string(std::lround(modern_ini::get_float("Controller", "LeftDeadzone", 0.12f) * 100));
}

void set_dead_zone(const std::string &v)
{
    char text[16];
    std::snprintf(text, sizeof(text), "%.2f", static_cast<double>(whole(v)) / 100);
    ini_store::set("Controller", "LeftDeadzone", text);
    ini_store::set("Controller", "RightDeadzone", text);
}

std::string vibration()
{
    return get_int("Controller", "Vibration", 1) == 0 ? "0" : get_string("Controller", "VibrationStrength", "1.0");
}

void set_vibration(const std::string &v)
{
    ini_store::set("Controller", "VibrationStrength", v);
    // Whoever chooses a strength wants to feel it, whatever the savegame says
    ini_store::set("Controller", "Vibration", v == "0" ? "0" : "2");
}

// ---------------------------------------------------------------------------------------------
// Buttons of the controller and their presets

#ifdef HAS_PAD_BINDINGS

std::string button_preset()
{
    const auto layout = gamepad_layout();
    return layout == pad_bindings::layout_t::classic ? "classic" : layout == pad_bindings::layout_t::modern ? "modern" : "custom";
}

void set_button_preset(const std::string &v)
{
    using pad_bindings::layout_t;
    gamepad_set_layout(v == "classic" ? layout_t::classic : v == "modern" ? layout_t::modern : layout_t::custom);
}

std::vector<item> button_presets()
{
    return {{"classic", tr<"Classic", "Classique", "Klassisch", "Clásico", "Classico">()},
            {"modern", tr<"Modern", "Moderne", "Modern", "Moderno", "Moderno">()},
            {"custom", tr<"Own", "Personnel", "Eigene", "Propio", "Personale">()}};
}

template <int A>
std::string binding()
{
    return pad_bindings::format(gamepad_table().of[A]);
}

template <int A>
std::string binding_standard()
{
    return pad_bindings::format(pad_bindings::preset(gamepad_layout()).of[A]);
}

template <int A>
void set_binding(const std::string &v)
{
    auto table = gamepad_table();
    table.of[A] = pad_bindings::parse(v);
    gamepad_set_table(table);
}

#define BINDING(action, key, standard, ...) \
    with_standard(with_values(button(CONTROLLER, "Controller", key, standard, __VA_ARGS__, nullptr),                          \
                              &binding<pad_bindings::action>, &set_binding<pad_bindings::action>),                        \
                  &binding_standard<pad_bindings::action>)

constexpr auto MODERN_HELP = words<"Classic: the original, R1 dodges. Modern: circle dodges, L1 grabs, R1 shoots webs, walls hold by themselves. Own: choose below.", "Classique : l'original, R1 esquive. Moderne : rond esquive, L1 saisit, R1 tire la toile, accroche seule aux murs. Personnel : au choix plus bas.", "Klassisch: Original, R1 weicht aus. Modern: Kreis weicht aus, L1 greift, R1 schießt Netze, Wände halten von selbst. Eigene: unten wählen.", "Clásico: el original, R1 esquiva. Moderno: círculo esquiva, L1 agarra, R1 lanza telarañas, te pegas solo a la pared. Propio: elige abajo.", "Classico: l'originale, R1 schiva. Moderno: cerchio schiva, L1 afferra, R1 lancia ragnatele, presa automatica ai muri. Personale: scegli sotto.">;

#else

// Without the layouts of the controller module: straight with the keys of [Controller]

constexpr const char *ACTIONS[] = {"Jump", "Punch", "Kick", "StickToWalls", "WebShoot", "WebSwing", "CameraLockL", "CameraLockR",
                                   "CameraCenter", "L3", "Pause", "BackButton", "DPadUp", "DPadDown", "DPadLeft", "DPadRight"};

struct preset {
    const char *id;
    language::phrase name;
    const char *buttons[std::size(ACTIONS)];
};

constexpr preset PRESETS[] = {
    {"classic", words<"Classic", "Classique", "Klassisch", "Clásico", "Classico">,
     {"cross", "square", "triangle", "circle", "l2", "r2", "l1", "r1", "r3", "l3", "options", "create", "dpad_up", "dpad_down", "dpad_left", "dpad_right"}},
    // Webs with R1 and swinging with R2, the right lock moves to L2
    {"modern", words<"Modern", "Moderne", "Modern", "Moderno", "Moderno">,
     {"cross", "square", "triangle", "circle", "r1", "r2", "l1", "l2", "r3", "l3", "options", "create", "dpad_up", "dpad_down", "dpad_left", "dpad_right"}},
};

std::string button_preset()
{
    for (const auto &p : PRESETS) {
        bool same = true;
        for (size_t i = 0; i < std::size(ACTIONS); ++i) {
            same = same && ini_text::same(get_string("Controller", ACTIONS[i], PRESETS[0].buttons[i]), p.buttons[i]);
        }
        if (same) {
            return p.id;
        }
    }
    return "custom";
}

void set_button_preset(const std::string &v)
{
    for (const auto &p : PRESETS) {
        if (v == p.id) {
            for (size_t i = 0; i < std::size(ACTIONS); ++i) {
                ini_store::set("Controller", ACTIONS[i], p.buttons[i]);
            }
        }
    }
}

std::vector<item> button_presets()
{
    std::vector<item> result;
    for (const auto &p : PRESETS) {
        result.push_back({p.id, p.name.get()});
    }
    if (button_preset() == "custom") {
        result.push_back({"custom", tr<"Own", "Personnel", "Eigene", "Propio", "Personale">()});
    }
    return result;
}

#define BINDING(action, key, standard, ...) button(CONTROLLER, "Controller", key, standard, __VA_ARGS__, &reload::controller)

constexpr auto MODERN_HELP = words<"Sets all buttons at once. Classic is the original, Modern shoots webs with R1.", "Règle toutes les touches. Classique est l'original, Moderne tire la toile avec R1.", "Setzt alle Tasten auf einmal. Klassisch ist das Original, Modern schießt Netze mit R1.", "Ajusta todos los botones. Clásico es el original, Moderno dispara telarañas con R1.", "Imposta tutti i tasti. Classico è l'originale, Moderno spara ragnatele con R1.">;

#endif

// The list of buttons only appears with the preset "Own"
bool has_own_buttons() { return button_preset() == "custom"; }

#define OWN_BUTTON(...) only_if(BINDING(__VA_ARGS__), &has_own_buttons)

// ---------------------------------------------------------------------------------------------
// Game

void set_language(const std::string &v)
{
    if (!language::choose_setting(v.c_str())) {
        notify(tr<"Completely there after a restart of the game", "Complet après un redémarrage du jeu", "Vollständig nach einem Neustart des Spiels", "Completo al reiniciar el juego", "Completa dopo il riavvio del gioco">());
    }
}
std::string chosen_language() { return get_string("Language", "Language", "auto"); }
bool has_languages() { return get_int("Language", "Enabled", 1) != 0; }

// ---------------------------------------------------------------------------------------------
// Names of values

constexpr auto OFF = words<"Off", "Non", "Aus", "No", "No">;
constexpr auto NEVER = words<"Never", "Jamais", "Nie", "Nunca", "Mai">;
constexpr auto ORIGINAL = words<"Original", "Original", "Original", "Original", "Originale">;
constexpr auto UNLIMITED = words<"Unlimited", "Illimité", "Unbegrenzt", "Sin límite", "Illimitato">;

constexpr option ZERO_OFF[] = {{"0", OFF}};
constexpr option ONE_ORIGINAL[] = {{"1", ORIGINAL}};
constexpr option WINDOW_MODES[] = {{"1", words<"Borderless", "Sans bordure", "Randlos", "Sin bordes", "Senza bordi">},
                                   {"0", words<"Fullscreen", "Plein écran", "Vollbild", "Pantalla completa", "Schermo intero">}};
constexpr option VIEW_DISTANCES[] = {{"1", ORIGINAL},
                                     {"2", words<"Medium", "Moyenne", "Mittel", "Media", "Media">},
                                     {"3", words<"Far", "Loin", "Weit", "Lejos", "Lontano">},
                                     {"4", words<"Very far", "Très loin", "Sehr weit", "Muy lejos", "Molto lontano">}};
constexpr option FPS[] = {{"30"}, {"40"}, {"60"}, {"75"}, {"90"}, {"100"}, {"120"}, {"144"}, {"165"}, {"180"}, {"240"}, {"360"}, {"0", UNLIMITED}};
constexpr option VRR[] = {{"auto", words<"Automatic", "Automatique", "Automatisch", "Automático", "Automatico">},
                          {"on", words<"On", "Oui", "An", "Sí", "Sì">},
                          {"off", OFF}};
constexpr option CENTER[] = {{"0", words<"At once (original)", "Tout de suite (original)", "Sofort (Original)", "Enseguida (original)", "Subito (originale)">},
                             {"2.5", words<"After a pause", "Après une pause", "Nach einer Pause", "Tras una pausa", "Dopo una pausa">},
                             {"-1", NEVER}};
constexpr option PROMPT_STYLES[] = {{"auto", words<"Automatic", "Automatique", "Automatisch", "Automático", "Automatico">},
                                    {"playstation", same_words<"PlayStation">},
                                    {"xbox", same_words<"Xbox">},
#ifdef HAS_PAD_BINDINGS
                                    {"switch", same_words<"Switch">},
#endif
                                    {"keyboard", words<"Keyboard", "Clavier", "Tastatur", "Teclado", "Tastiera">}};
constexpr option VIBRATION[] = {{"0", OFF},
                                {"0.5", words<"Weak", "Faible", "Schwach", "Débil", "Debole">},
                                {"1.0", words<"Normal", "Normale", "Normal", "Normal", "Normale">},
                                {"1.6", words<"Strong", "Forte", "Stark", "Fuerte", "Forte">},
                                {"2.5", words<"Very strong", "Très forte", "Sehr stark", "Muy fuerte", "Molto forte">}};
constexpr option TRIGGERS[] = {{"0", OFF},
                               {"1", words<"Light", "Légère", "Leicht", "Ligera", "Leggera">},
                               {"3", words<"Medium", "Moyenne", "Mittel", "Media", "Media">},
                               {"6", words<"Strong", "Forte", "Kräftig", "Fuerte", "Forte">}};
constexpr option LANGUAGES[] = {{"auto", words<"As in the game", "Comme dans le jeu", "Wie im Spiel", "Como en el juego", "Come nel gioco">},
                                {"en", same_words<"English">},
                                {"fr", same_words<"Français">},
                                {"de", same_words<"Deutsch">},
                                {"es", same_words<"Español">},
                                {"it", same_words<"Italiano">}};

// ---------------------------------------------------------------------------------------------

constexpr row ROWS[] = {
    // ----------------------------------------------------------------------------------- game
    with_values(choice(GAME, "Language", "Language", "auto", LANGUAGES, words<"Texts", "Textes", "Texte", "Textos", "Testi">,
                       words<"All menus and texts. The voices are always English.", "Tous les menus et textes. Les voix restent en anglais.", "Alle Menüs und Texte. Gesprochen wird immer Englisch.", "Todos los menús y textos. Las voces son siempre en inglés.", "Tutti i menu e i testi. Le voci sono sempre in inglese.">),
                &chosen_language, &set_language, &has_languages),

    // ----------------------------------------------------------------------------------- screen
    with_list(with_values(choice(SCREEN, "Render", "Width", "0x0", ZERO_OFF, words<"Resolution", "Résolution", "Auflösung", "Resolución", "Risoluzione">,
                                 words<"Size of the picture in pixels. The one of the desktop is the sharpest.", "Taille de l'image en pixels. Celle du bureau est la plus nette.", "Größe des Bildes in Pixeln. Die des Desktops ist am schärfsten.", "Tamaño de la imagen en píxeles. La del escritorio es la más nítida.", "Dimensione dell'immagine in pixel. Quella del desktop è la più nitida.">, RESTART),
                          &resolution, &set_resolution),
              &resolutions),
    choice(SCREEN, "Render", "Borderless", "1", WINDOW_MODES, words<"Window mode", "Mode d'affichage", "Fenstermodus", "Modo de ventana", "Modalità finestra">,
           words<"Borderless fills the screen too and changes to other programs quickly.", "Sans bordure remplit aussi l'écran et permet de passer vite à d'autres programmes.", "Randlos füllt auch den ganzen Bildschirm und wechselt schnell zu anderen Programmen.", "Sin bordes también llena la pantalla y cambia rápido a otros programas.", "Senza bordi riempie comunque lo schermo e passa rapidamente ad altri programmi.">, RESTART),
    toggle(SCREEN, "Render", "VSync", true, words<"Vertical sync", "Synchronisation verticale", "Vertikale Synchronisation", "Sincronización vertical", "Sincronizzazione verticale">,
           words<"No torn pictures. Off reacts a little faster.", "Pas d'images déchirées. Désactivée, la réaction est un peu plus rapide.", "Keine zerrissenen Bilder. Aus reagiert es etwas schneller.", "Sin imágenes cortadas. Desactivada responde algo más rápido.", "Nessuna immagine spezzata. Disattivata reagisce un po' più in fretta.">, RESTART),
    choice(SCREEN, "Render", "FpsLimit", "120", FPS, words<"Frame rate limit", "Limite d'images par seconde", "Bildrate begrenzen", "Límite de fotogramas", "Limite di fotogrammi">,
           words<"Most pictures per second. Less saves power and keeps the computer quiet.", "Nombre maximal d'images par seconde. Moins = moins de bruit et d'énergie.", "Höchstens so viele Bilder je Sekunde. Weniger spart Strom und hält den Rechner leise.", "Máximo de imágenes por segundo. Menos ahorra energía y ruido.", "Immagini massime al secondo. Meno = meno rumore ed energia.">, NOW, &reload::render),
    choice(SCREEN, "Render", "VRR", "auto", VRR, words<"G-SYNC and FreeSync", "G-SYNC et FreeSync", "G-SYNC und FreeSync", "G-SYNC y FreeSync", "G-SYNC e FreeSync">,
           words<"Keeps the frame rate just below that of the screen. Auto: only if the driver says it is active.", "Garde les images juste sous la fréquence de l'écran. Auto : seulement si le pilote l'indique actif.", "Hält die Bildrate knapp unter der des Bildschirms. Auto: nur wenn der Treiber es als aktiv meldet.", "Mantiene los fotogramas justo por debajo de la pantalla. Auto: solo si el controlador lo indica activo.", "Tiene i fotogrammi appena sotto lo schermo. Auto: solo se il driver lo segnala attivo.">, NOW, &reload::vrr),

    // ----------------------------------------------------------------------------------- graphics
    // Of what the preset sets only the three most wanted lines follow, everything else is in usm_modern.ini
    with_waits(with_list(with_values(choice(PICTURE, nullptr, nullptr, "auto", ZERO_OFF, words<"Quality", "Qualité", "Qualität", "Calidad", "Qualità">,
                                            words<"View distance, details, traffic and light together. Auto fits your computer. Partly after a restart.", "Distance, détails, circulation et lumière. Auto s'adapte à ton ordinateur. En partie après un redémarrage.", "Sichtweite, Details, Verkehr und Licht zusammen. Auto passt zu deinem Rechner. Teils erst nach einem Neustart.", "Distancia, detalles, tráfico y luz a la vez. Auto se ajusta a tu equipo. En parte tras reiniciar.", "Distanza, dettagli, traffico e luce insieme. Auto si adatta al computer. In parte dopo il riavvio.">),
                                     &quality::chosen, &quality::choose),
                         &quality_presets),
               &quality::waits_for_restart),
    with_standard(with_values(choice(PICTURE, nullptr, nullptr, "2", VIEW_DISTANCES, words<"View distance", "Distance d'affichage", "Sichtweite", "Distancia de visión", "Distanza visiva">,
                                     words<"How far houses, details and figures are drawn. Far and more need a fast computer.", "Distance des bâtiments, détails et personnages. À partir de Loin, il faut un ordinateur rapide.", "Wie weit Häuser, Details und Figuren gezeichnet werden. Ab Weit ist ein schneller Rechner nötig.", "Hasta dónde se dibujan edificios, detalles y figuras. Desde Lejos hace falta un equipo rápido.", "Fino a dove si disegnano edifici, dettagli e figure. Da Lontano in su serve un computer veloce.">, RESTART),
                              &view_distance, &set_view_distance),
                  &view_distance_standard),

    // ----------------------------------------------------------------------------------- camera
    number(CAMERA, "Render", "FovScale", "1.0", 0.7f, 1.5f, 0.05f, "x", ONE_ORIGINAL, words<"Field of view", "Champ de vision", "Sichtfeld", "Campo de visión", "Campo visivo">,
           words<"More than 1 shows more of the surroundings, everything looks farther away.", "Plus de 1 montre davantage les alentours, tout semble plus loin.", "Über 1 zeigt mehr von der Umgebung, alles wirkt weiter weg.", "Más de 1 muestra más entorno, todo parece más lejos.", "Oltre 1 mostra più ambiente, tutto sembra più lontano.">, NOW, &reload::render),
    choice(CAMERA, "Camera", "AutoCenterDelay", "0", CENTER, words<"Turn back behind the hero", "Retour derrière le héros", "Zurück hinter den Helden", "Volver tras el héroe", "Ritorno dietro l'eroe">,
           words<"When the camera returns by itself after you have turned it.", "Quand la caméra revient seule après ta rotation.", "Wann die Kamera von selbst zurückkehrt, nachdem du sie gedreht hast.", "Cuándo vuelve sola la cámara tras girarla.", "Quando la telecamera torna da sola dopo che l'hai girata.">, NOW, &reload::camera),
    heading(CAMERA, words<"Mouse", "Souris", "Maus", "Ratón", "Mouse">),
    with_values(number(CAMERA, nullptr, nullptr, "50", 0, 100, 2, "%", words<"Mouse speed", "Vitesse de la souris", "Mausgeschwindigkeit", "Velocidad del ratón", "Velocità del mouse">,
                       words<"How fast the mouse turns the view.", "Vitesse de rotation de la vue avec la souris.", "Wie schnell die Maus den Blick dreht.", "Rapidez con la que el ratón gira la vista.", "Quanto velocemente il mouse gira la vista.">),
                &mouse_speed, &set_mouse_speed),
    with_values(toggle(CAMERA, nullptr, nullptr, false, words<"Mouse: invert left and right", "Souris : inverser gauche/droite", "Maus: links und rechts umkehren", "Ratón: invertir izq./der.", "Mouse: inverti sinistra/destra">,
                       words<"Only for the mouse, the controller has its own line.", "Seulement pour la souris, la manette a sa propre ligne.", "Nur für die Maus, der Controller hat eine eigene Zeile.", "Solo para el ratón, el mando tiene su propia línea.", "Solo per il mouse, il controller ha la sua riga.">),
                &mouse_invert_x, &set_mouse_invert_x),
    with_values(toggle(CAMERA, nullptr, nullptr, false, words<"Mouse: invert up and down", "Souris : inverser haut/bas", "Maus: oben und unten umkehren", "Ratón: invertir arriba/abajo", "Mouse: inverti su/giù">,
                       words<"Only for the mouse, the controller has its own line.", "Seulement pour la souris, la manette a sa propre ligne.", "Nur für die Maus, der Controller hat eine eigene Zeile.", "Solo para el ratón, el mando tiene su propia línea.", "Solo per il mouse, il controller ha la sua riga.">),
                &mouse_invert_y, &set_mouse_invert_y),
    heading(CAMERA, words<"Controller", "Manette", "Controller", "Mando", "Controller">),
    with_values(number(CAMERA, nullptr, nullptr, "1.0", 0.1f, 5, 0.1f, "x", words<"Controller speed", "Vitesse de la manette", "Controller-Geschwindigkeit", "Velocidad del mando", "Velocità del controller">,
                       words<"How fast the right stick turns the view.", "Vitesse de rotation avec le stick droit.", "Wie schnell der rechte Stick den Blick dreht.", "Rapidez con la que el stick derecho gira la vista.", "Quanto velocemente la levetta destra gira la vista.">, NOW, &reload::controller),
                &stick_speed, &set_stick_speed),
    toggle(CAMERA, "Controller", "InvertCameraX", false, words<"Controller: invert left and right", "Manette : inverser gauche/droite", "Controller: links und rechts umkehren", "Mando: invertir izq./der.", "Controller: inverti sinistra/destra">,
           words<"Off as in modern games: stick to the right looks to the right.", "Désactivé comme dans les jeux modernes : stick à droite = regard à droite.", "Aus wie in modernen Spielen: Stick nach rechts schaut nach rechts.", "Desactivado como en los juegos modernos: stick a la derecha mira a la derecha.", "Disattivato come nei giochi moderni: levetta a destra guarda a destra.">, NOW, &reload::controller),
    toggle(CAMERA, "Controller", "InvertCameraY", false, words<"Controller: invert up and down", "Manette : inverser haut/bas", "Controller: oben und unten umkehren", "Mando: invertir arriba/abajo", "Controller: inverti su/giù">,
           words<"Off as in modern games: stick up looks up.", "Désactivé comme dans les jeux modernes : stick en haut = regard en haut.", "Aus wie in modernen Spielen: Stick nach oben schaut nach oben.", "Desactivado como en los juegos modernos: stick arriba mira arriba.", "Disattivato come nei giochi moderni: levetta in su guarda in su.">, NOW, &reload::controller),

    // ----------------------------------------------------------------------------------- controls
    with_list(with_values(choice(CONTROLLER, nullptr, nullptr, "classic", ZERO_OFF, words<"Controller buttons", "Touches de la manette", "Tasten am Controller", "Botones del mando", "Tasti del controller">,
                                 MODERN_HELP, NOW, &reload::controller),
                          &button_preset, &set_button_preset),
              &button_presets),
    action(CONTROLLER, words<"Keys for keyboard and mouse", "Touches du clavier et de la souris", "Belegung von Tastatur und Maus", "Teclas de teclado y ratón", "Tasti di tastiera e mouse">,
           words<"Opens the table of the game with two keys for every action.", "Ouvre le tableau du jeu avec deux touches par action.", "Öffnet die Tabelle des Spiels mit zwei Tasten je Aktion.", "Abre la tabla del juego con dos teclas por acción.", "Apre la tabella del gioco con due tasti per azione.">, &settings_open_key_table),
    choice(CONTROLLER, "Controller", "Prompts", "auto", PROMPT_STYLES, words<"Button symbols", "Symboles des touches", "Tastensymbole", "Símbolos de botones", "Simboli dei tasti">,
           words<"Automatic follows the device you used last.", "Automatique suit le dernier appareil utilisé.", "Automatisch folgt dem zuletzt benutzten Gerät.", "Automático sigue el último dispositivo usado.", "Automatico segue l'ultimo dispositivo usato.">, NOW,
           &reload::prompts),
    with_values(number(CONTROLLER, nullptr, nullptr, "12", 0, 40, 1, "%", words<"Dead zone of the sticks", "Zone morte des sticks", "Totzone der Sticks", "Zona muerta de los sticks", "Zona morta delle levette">,
                       words<"More helps when the hero walks or the camera turns by itself.", "Augmente si le héros marche ou si la caméra tourne toute seule.", "Höher hilft, wenn der Held von allein läuft oder die Kamera sich von allein dreht.", "Más si el héroe camina o la cámara gira sola.", "Di più se l'eroe cammina o la telecamera gira da sola.">, NOW, &reload::controller),
                &dead_zone, &set_dead_zone),
    with_values(choice(CONTROLLER, nullptr, nullptr, "1", VIBRATION, words<"Vibration", "Vibration", "Vibration", "Vibración", "Vibrazione">,
                       words<"The controller answers at once so that you feel the difference.", "La manette répond aussitôt pour que tu sentes la différence.", "Der Controller antwortet sofort, damit du den Unterschied spürst.", "El mando responde al momento para que notes la diferencia.", "Il controller risponde subito così senti la differenza.">, NOW, &reload::controller),
                &vibration, &set_vibration),
    choice(CONTROLLER, "Controller", "AdaptiveTriggers", "3", TRIGGERS, words<"Resistance of the triggers", "Résistance des gâchettes", "Widerstand der Trigger", "Resistencia de los gatillos", "Resistenza dei grilletti">,
           words<"Only DualSense. Swinging pulls evenly, a web shot has a click.", "DualSense seulement. Balancement régulier, tir de toile avec un déclic.", "Nur DualSense. Schwingen zieht gleichmäßig, Netzschuss hat einen Druckpunkt.", "Solo DualSense. El balanceo tira parejo, el disparo tiene un clic.", "Solo DualSense. L'oscillazione tira uniforme, il colpo ha uno scatto.">, NOW, &reload::controller),
    heading(CONTROLLER, words<"Own buttons: press OK, then the new button", "Touches : OK, puis la nouvelle touche", "Eigene Tasten: OK drücken, dann die neue Taste", "Botones propios: OK y luego el botón nuevo", "Tasti personali: OK, poi il nuovo tasto">, &has_own_buttons),
    OWN_BUTTON(ACTION_JUMP, "Jump", "cross", words<"Jump", "Sauter", "Springen", "Saltar", "Salta">,
           words<"If the button already has a meaning, the two are swapped.", "Si la touche sert déjà, les deux sont échangées.", "Hat die Taste schon eine Aufgabe, werden beide getauscht.", "Si el botón ya tiene función, se intercambian.", "Se il tasto ha già una funzione, vengono scambiati.">),
    OWN_BUTTON(ACTION_WEB_SWING, "WebSwing", "r2", words<"Swing", "Se balancer", "Schwingen", "Balancearse", "Oscilla">,
           words<"Swing on a web, as Venom with the tentacles.", "Se balancer sur une toile, ou avec les tentacules de Venom.", "Am Netz schwingen, als Venom mit den Tentakeln.", "Balancearse con la telaraña, o con los tentáculos de Veneno.", "Oscilla con la ragnatela, o con i tentacoli di Venom.">),
    OWN_BUTTON(ACTION_WEB_SHOOT, "WebShoot", "l2", words<"Shoot a web", "Lancer une toile", "Netz schießen", "Lanzar telaraña", "Lancia ragnatela">,
           words<"Tie up enemies and pull yourself along together with Swing.", "Attacher les ennemis, et se tracter avec Se balancer.", "Gegner fesseln, zusammen mit Schwingen ziehst du dich heran.", "Atar enemigos; junto con Balancearse te impulsas.", "Lega i nemici; insieme a Oscilla ti tiri avanti.">),
    OWN_BUTTON(ACTION_PUNCH, "Punch", "square", words<"Punch", "Coup de poing", "Schlagen", "Puñetazo", "Pugno">,
           words<"Fast attack.", "Attaque rapide.", "Schneller Angriff.", "Ataque rápido.", "Attacco rapido.">),
    OWN_BUTTON(ACTION_KICK, "Kick", "triangle", words<"Kick", "Coup de pied", "Treten", "Patada", "Calcio">,
           words<"Strong attack.", "Attaque forte.", "Starker Angriff.", "Ataque fuerte.", "Attacco forte.">),
    OWN_BUTTON(ACTION_STICK_TO_WALLS, "StickToWalls", "circle", words<"Stick to walls / hold", "S'accrocher / saisir", "An Wänden haften / greifen", "Pegarse / agarrar", "Aggrappati / afferra">,
           words<"Climb walls, pick things up.", "Grimper aux murs, ramasser des objets.", "Wände hochklettern, Dinge aufheben.", "Trepar paredes, coger cosas.", "Scala i muri, raccogli oggetti.">),
#ifdef HAS_PAD_BINDINGS
    OWN_BUTTON(ACTION_DODGE, "Dodge", "r1", words<"Dodge", "Esquiver", "Ausweichen", "Esquivar", "Schiva">,
           words<"Avoids blows. At the last moment, time slows down and your next hit is stronger.", "Évite les coups. Au dernier moment, le temps ralentit et ton prochain coup est plus fort.", "Weicht Schlägen aus. Im letzten Moment wird die Zeit langsam und dein nächster Treffer stärker.", "Evita los golpes. En el último momento el tiempo se frena y tu próximo golpe es más fuerte.", "Evita i colpi. All'ultimo momento il tempo rallenta e il colpo successivo è più forte.">),
#endif
    OWN_BUTTON(ACTION_CAMERA_LOCK_L, "CameraLockL", "l1", words<"Lock on, left", "Verrouiller, gauche", "Anvisieren, links", "Fijar, izquierda", "Aggancia, sinistra">,
           words<"Keeps an enemy or the target in view.", "Garde un ennemi ou l'objectif en vue.", "Behält einen Gegner oder das Ziel im Blick.", "Mantiene a la vista un enemigo o el objetivo.", "Tiene in vista un nemico o l'obiettivo.">),
    OWN_BUTTON(ACTION_CAMERA_LOCK_R, "CameraLockR", "none", words<"Lock on, right", "Verrouiller, droite", "Anvisieren, rechts", "Fijar, derecha", "Aggancia, destra">,
           words<"Keeps an enemy or the target in view.", "Garde un ennemi ou l'objectif en vue.", "Behält einen Gegner oder das Ziel im Blick.", "Mantiene a la vista un enemigo o el objetivo.", "Tiene in vista un nemico o l'obiettivo.">),
    OWN_BUTTON(ACTION_CAMERA_CENTER, "CameraCenter", "r3", words<"Centre the camera", "Recentrer la caméra", "Kamera zentrieren", "Centrar la cámara", "Centra la telecamera">,
           words<"Turns the view behind the hero.", "Ramène la vue derrière le héros.", "Dreht den Blick hinter den Helden.", "Gira la vista detrás del héroe.", "Porta la vista dietro l'eroe.">),
    OWN_BUTTON(ACTION_L3, "L3", "l3", words<"Second stick button", "Autre touche de stick", "Zweite Stick-Taste", "Otro botón de stick", "Altro tasto levetta">,
           words<"The button L3 of the original.", "La touche L3 d'origine.", "Die Taste L3 des Originals.", "El botón L3 del original.", "Il tasto L3 dell'originale.">),
    OWN_BUTTON(ACTION_PAUSE, "Pause", "options", words<"Pause", "Pause", "Pause", "Pausa", "Pausa">,
           words<"Opens the pause menu.", "Ouvre le menu pause.", "Öffnet das Pausenmenü.", "Abre el menú de pausa.", "Apre il menu di pausa.">),
    OWN_BUTTON(ACTION_BACK, "BackButton", "create", words<"City map", "Plan de la ville", "Stadtkarte", "Mapa de la ciudad", "Mappa della città">,
           words<"Opens the map.", "Ouvre le plan.", "Öffnet die Karte.", "Abre el mapa.", "Apre la mappa.">),
    OWN_BUTTON(ACTION_DPAD_UP, "DPadUp", "dpad_up", words<"D-pad up", "Croix haut", "Steuerkreuz oben", "Cruceta arriba", "D-pad su">,
           words<"The directions of the menus stay on the d-pad.", "Les directions des menus restent sur la croix.", "Die Richtungen der Menüs bleiben auf dem Steuerkreuz.", "Las direcciones de los menús siguen en la cruceta.", "Le direzioni dei menu restano sul D-pad.">),
    OWN_BUTTON(ACTION_DPAD_DOWN, "DPadDown", "dpad_down", words<"D-pad down", "Croix bas", "Steuerkreuz unten", "Cruceta abajo", "D-pad giù">,
           words<"The directions of the menus stay on the d-pad.", "Les directions des menus restent sur la croix.", "Die Richtungen der Menüs bleiben auf dem Steuerkreuz.", "Las direcciones de los menús siguen en la cruceta.", "Le direzioni dei menu restano sul D-pad.">),
    OWN_BUTTON(ACTION_DPAD_LEFT, "DPadLeft", "dpad_left", words<"D-pad left", "Croix gauche", "Steuerkreuz links", "Cruceta izquierda", "D-pad sinistra">,
           words<"The directions of the menus stay on the d-pad.", "Les directions des menus restent sur la croix.", "Die Richtungen der Menüs bleiben auf dem Steuerkreuz.", "Las direcciones de los menús siguen en la cruceta.", "Le direzioni dei menu restano sul D-pad.">),
    OWN_BUTTON(ACTION_DPAD_RIGHT, "DPadRight", "dpad_right", words<"D-pad right", "Croix droite", "Steuerkreuz rechts", "Cruceta derecha", "D-pad destra">,
           words<"The directions of the menus stay on the d-pad.", "Les directions des menus restent sur la croix.", "Die Richtungen der Menüs bleiben auf dem Steuerkreuz.", "Las direcciones de los menús siguen en la cruceta.", "Le direzioni dei menu restano sul D-pad.">),

    // ----------------------------------------------------------------------------------- sound
    with_values(number(SOUND, nullptr, nullptr, "100", 0, 100, 10, "%", ZERO_OFF, words<"Sounds and voices", "Bruitages et voix", "Geräusche und Stimmen", "Sonidos y voces", "Suoni e voci">,
                       words<"Volume of everything except the music.", "Volume de tout sauf la musique.", "Lautstärke von allem außer der Musik.", "Volumen de todo menos la música.", "Volume di tutto tranne la musica.">),
                &sound_volume, &set_sound_volume),
    with_values(number(SOUND, nullptr, nullptr, "100", 0, 100, 10, "%", ZERO_OFF, words<"Music", "Musique", "Musik", "Música", "Musica">,
                       words<"Volume of the music.", "Volume de la musique.", "Lautstärke der Musik.", "Volumen de la música.", "Volume della musica.">),
                &music_volume, &set_music_volume),
    with_list(with_values(choice(SOUND, nullptr, nullptr, "2", ZERO_OFF, words<"Output", "Sortie", "Ausgabe", "Salida", "Uscita">,
                                 words<"How the sound is spread over your speakers.", "Répartition du son sur tes haut-parleurs.", "Wie der Ton auf deine Lautsprecher verteilt wird.", "Cómo se reparte el sonido en los altavoces.", "Come il suono è distribuito sugli altoparlanti.">),
                          &sound_mode, &set_sound_mode),
              &sound_modes),
};

}  // namespace

void settings_rows()
{
    settings::add(ROWS);
}
