// Launcher of "Ultimate Spider-Man Recompiled" (Remastered is a mod for it): sets the game folder up once, then continue, load, mods and options. It starts the game and closes.
// USM.exe can still be started directly. Drawing: canvas.cpp, the city: city.cpp, system: platform_*.cpp.

#include "canvas.h"
#include "city.h"
#include "engine.h"
#include "files.h"
#include "host64.h"
#include "add_mod.h"
#include "mods.h"
#include "one_press.h"
#include "platform.h"
#include "setup.h"
#include "test_help.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>
#include <thread>

namespace {

using std::string;

// ---------------------------------------------------------------------------------------------
// Texts: English, French, German, Spanish, Italian

int g_language = 0;

string tr(const char *en, const char *fr, const char *de, const char *es, const char *it)
{
    const char *all[] = {en, fr, de, es, it};
    return all[g_language];
}

// ---------------------------------------------------------------------------------------------
// State

enum class page { main, setup, load, mods, options, make, ask };

// The 64 bit program shows HDR only on Windows, and only with "HDR = 1" in host64.ini beside the game: a lock until it was judged on a real display
bool has_hdr(const string &folder)
{
#ifdef _WIN32
    string text;
    files::read(folder + "host64.ini", text);
    text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r'; }), text.end());
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ("\n" + text + "\n").find("\nhdr=1\n") != string::npos;
#else
    static_cast<void>(folder);
    return false;
#endif
}

struct row {
    string name;
    string below;             // small line of the large cards
    string value;
    std::function<void()> press;
    std::function<void(int)> change;  // left and right
    bool enabled = true;
    uint32_t color = ui::PAPER;       // of the value
    bool problem = false;             // the small line says why it is not possible
};

struct save_t {
    bool there = false;
    std::array<int, 6> date{};  // year, month, day, hour, minute, second
    uint32_t seconds = 0;
};

struct {
    string folder;
    page now = page::main;
    int selected = 0;
    bool after_error = false;  // the game has ended with an error and has started us
    bool once_more = false;    // this build is for places a mod has changed
    bool quit = false;
    bool ready = false;      // the game folder is complete
    string note;             // for a few seconds
    Uint64 note_until = 0;
    float slide = 0;         // of a page that has just opened
    float marker = 0;        // place of the red bar, follows the selected row

    enum { keyboard, xbox, playstation, nintendo } input = keyboard;

    // setup
    string original;
    setup::result checked;
    bool is_checked = false;
    setup::take take = setup::take::missing;
    setup::work work;
    setup::work look;  // new pictures after an update
    std::thread worker;

    // translating
    engine::settings engine;
    engine::state game;      // is the program there, does it fit
    engine::job job;
    Uint64 make_begin = 0;  // the press that started it must not cancel it
    bool start_after = false;
    string wish;             // of the start after it

    bool data_tried = false;       // once per start of the launcher, a failure must not stand in the way of playing
    std::thread graphics_worker;   // asks what the graphics card can do
    std::atomic<bool> graphics_known{false};
    platform::graphics graphics;   // to be read when it is known
    int test_graphics = 0;         // for tests: this answer
    mod_manifest::graphics_needs needs;  // of the switched on mods whose new graphics the player wants
    string asked;                  // for which needs the answer above is

    save_t saves[3];
    int latest = -1;
    mods::base_t base;
    std::vector<mods::entry> mod_list;
    add_mod::work add;  // a mod that is being brought in
    std::thread adder;
} g;

std::mutex g_chosen_lock;
string g_chosen;  // by the dialog of the system, perhaps from another thread
string g_chosen_mod;

SDL_Window *g_window = nullptr;

void note(const string &text)
{
    g.note = text;
    g.note_until = SDL_GetTicks() + 6000;
}

string shown_path(string p)
{
#ifdef _WIN32
    std::replace(p.begin(), p.end(), '/', '\\');
#endif
    while (p.size() > 3 && (p.back() == '/' || p.back() == '\\')) {
        p.pop_back();
    }
    return p;
}

// Capitals, also for the letters with accents (two bytes in UTF-8)
string upper(string t)
{
    for (size_t i = 0; i < t.size(); ++i) {
        const auto c = static_cast<unsigned char>(t[i]);
        if (c >= 'a' && c <= 'z') {
            t[i] = static_cast<char>(c - 32);
        } else if (c == 0xC3 && i + 1 < t.size()) {
            const auto d = static_cast<unsigned char>(t[++i]);
            t[i] = static_cast<char>(d >= 0xA0 && d != 0xB7 && d != 0xBF ? d - 32 : d);
        }
    }
    return t;
}

files::ini settings() { return files::ini{g.folder + "usm_modern.ini"}; }
#ifndef _WIN32
void fit_deck()
{
    std::string board;
    if (const char *test = std::getenv("USM_BOARD"); test != nullptr) {
        board = test;
    } else {
        files::read("/sys/devices/virtual/dmi/id/product_name", board);
    }
    if (board.rfind("Jupiter", 0) != 0 && board.rfind("Galileo", 0) != 0) {
        return;
    }
    if (auto s = settings(); files::exists(g.folder + "usm_modern.ini") && s.get("Quality", "DeckSet", "0") != "2") {
        if (s.get("Quality", "DeckSet", "0") != "1" || s.get("Quality", "Preset", "low") == "low") {
            s.set("Quality", "Preset", "deck");
        }
        if (s.get("Render", "FpsLimit", "120") == "120") {
            s.set("Render", "FpsLimit", "60");
        }
        s.set("Quality", "DeckSet", "2");
    }
}
#endif

void choose_language()
{
    constexpr const char *CODES[] = {"en", "fr", "de", "es", "it"};
    const auto of = [&](const string &code) {
        const auto it = std::find(std::begin(CODES), std::end(CODES), code.substr(0, 2));
        return it != std::end(CODES) ? static_cast<int>(it - std::begin(CODES)) : -1;
    };
    int found = of(settings().get("Language", "Language", "auto"));
    if (found < 0 && g.ready) {
        found = platform::game_language();
    }
    if (found < 0) {
        int count = 0;
        if (SDL_Locale **list = SDL_GetPreferredLocales(&count); list != nullptr) {
            for (int i = 0; i < count && found < 0; ++i) {
                found = of(list[i]->language);
            }
            SDL_free(list);
        }
    }
    g_language = std::max(found, 0);
}

void read_saves()
{
    g.latest = -1;
    for (int i = 0; i < 3; ++i) {
        auto &s = g.saves[i];
        s = {};
        string data;
        if (!files::read(setup::saves_of(g.folder) + "Save" + std::to_string(i), data) || data.size() < 0x3C) {
            continue;
        }
        for (size_t k = 0; k < 6; ++k) {
            uint16_t v = 0;
            std::memcpy(&v, data.data() + k * 2, 2);
            s.date[k] = v;
        }
        std::memcpy(&s.seconds, data.data() + 12, 4);
        s.there = s.date[0] > 2000 && s.date[1] >= 1 && s.date[1] <= 12;
        if (s.there && (g.latest < 0 || s.date > g.saves[g.latest].date)) {
            g.latest = i;
        }
    }
}

string save_text(const save_t &s)
{
    const auto two = [](int v) { return (v < 10 ? "0" : "") + std::to_string(v); };
    const auto &d = s.date;
    const string day = g_language == 0 ? std::to_string(d[0]) + "-" + two(d[1]) + "-" + two(d[2])
                       : g_language == 2 ? two(d[2]) + "." + two(d[1]) + "." + std::to_string(d[0])
                                         : two(d[2]) + "/" + two(d[1]) + "/" + std::to_string(d[0]);
    return day + ", " + two(d[3]) + ":" + two(d[4]) + "      " + std::to_string(s.seconds / 3600) + ":" + two(static_cast<int>(s.seconds / 60 % 60)) + " h";
}

void look_at_game()
{
    g.engine.game = g.folder;
    g.engine.mods = mods::code_of(g.folder, g.mod_list);
    g.engine.steps = mods::steps_of(g.folder, g.mod_list);
    g.needs = mods::needs_of(g.folder, g.mod_list);
    g.game = engine::look(g.engine);
    if (g.game.no_data) {
        g.job.data_step = g.game.first_step;  // for the texts
    }
}

// One line about pictures that are not there. The game starts all the same
string picture_text()
{
    if (!g.look.error.empty()) {
        return tr("Pictures of the mod: ", "Images du mod : ", "Bilder des Mods: ", "Imágenes del mod: ", "Immagini della mod: ") + g.look.error;
    }
    if (g.look.original_older) {
        return tr("The original folder has older pictures than the mod, new ones are missing", "Le dossier d'origine a des images plus anciennes que le mod, les nouvelles manquent",
                  "Der Originalordner hat ältere Bilder als der Mod, neue fehlen", "La carpeta original tiene imágenes más antiguas que el mod, faltan las nuevas",
                  "La cartella originale ha immagini più vecchie della mod, mancano le nuove");
    }
    if (g.look.original_gone || setup::lacks_pictures(g.folder)) {
        return tr("New pictures of the mod may be missing: the original folder is gone", "Des images du mod peuvent manquer : le dossier d'origine n'est plus là",
                  "Neue Bilder des Mods fehlen vielleicht: Der Originalordner ist nicht da", "Pueden faltar imágenes nuevas del mod: la carpeta original ya no está",
                  "Potrebbero mancare nuove immagini della mod: la cartella originale non c'è più");
    }
    return "";
}

#ifdef _WIN32
constexpr const char *LAUNCHER_FILE = "usm-launcher.exe";
#else
constexpr const char *LAUNCHER_FILE = "usm-launcher";
#endif

bool wants_new_graphics() { return g.needs.any(); }

// "Preparing the new city from your game files", as the mod says it. The step that is at work
string step_text()
{
    constexpr const char *CODES[] = {"en", "fr", "de", "es", "it"};
    const auto at = static_cast<size_t>(g.job.data_step.load());
    if (g.engine.steps.empty()) {
        return "";
    }
    const auto &step = g.engine.steps[std::min(at, g.engine.steps.size() - 1)];
    const auto m = std::find_if(g.mod_list.begin(), g.mod_list.end(), [&](const auto &one) { return one.about.id == step.id; });
    if (m == g.mod_list.end()) {
        return "";
    }
    const auto &texts = step.warm_up ? m->about.warm_up.text : m->about.setup.text;
    const auto text = [&](const char *code) { return texts.count(code) != 0 ? texts.at(code) : string{}; };
    return !text(CODES[g_language]).empty() ? text(CODES[g_language]) : !text("en").empty() ? text("en") : m->about.name;
}

bool has_graphics_step()
{
    return std::any_of(g.mod_list.begin(), g.mod_list.end(), [](const auto &m) {
        return m.about.needs.any() && std::any_of(g.engine.steps.begin(), g.engine.steps.end(), [&](const auto &s) { return s.id == m.about.id && !s.warm_up; });
    });
}

// In a process of its own: a driver that crashes or hangs there is an answer too
void ask_for_graphics()
{
    const auto &n = g.needs;
    const auto wish = n.any() ? n.vulkan + "|" + n.features + "|" + std::to_string(static_cast<int>(n.memory_mb)) + (n.dxvk ? "|dxvk" : "|") : string{};
    if (wish == g.asked) {
        return;
    }
    if (g.graphics_worker.joinable()) {
        g.graphics_worker.join();
    }
    g.asked = wish;
    g.graphics = {};
    g.graphics_known = wish.empty();
    if (wish.empty()) {
        return;
    }
    g.graphics_worker = std::thread([folder = g.folder, n] {
        std::error_code e;
        const auto file = files::text_of(std::filesystem::temp_directory_path(e)) + "/usm-graphics-" + std::to_string(SDL_GetTicksNS()) + ".txt";
        const string base = SDL_GetBasePath() != nullptr ? SDL_GetBasePath() : "./";
        platform::graphics answer;
        answer.what = platform::graphics::no_start;
        {
            platform::process p;
            string error;
            int code = 1;
            if (p.start({base + LAUNCHER_FILE, "--check-graphics=" + file, "--folder=" + folder, "--needed=" + std::to_string(static_cast<int>(n.memory_mb)), "--vulkan=" + n.vulkan, "--features=" + n.features, n.dxvk ? "--dxvk" : "--no-dxvk"}, folder, {}, file + ".log", error)) {
                const auto begin = SDL_GetTicks();
                bool ended = p.finished(code);
                while (!ended && SDL_GetTicks() - begin < 30000) {
                    SDL_Delay(10);
                    ended = p.finished(code);
                }
                string text;
                if (ended && code == 0 && files::read(file, text)) {
                    int what = 0;
                    int length = 0;
                    if (SDL_sscanf(text.c_str(), "%d %lf %n", &what, &answer.memory_mb, &length) == 2) {
                        answer.what = static_cast<decltype(answer.what)>(what);
                        answer.name = text.substr(static_cast<size_t>(length));
                    }
                }
            }
        }
        std::filesystem::remove(files::path(file), e);
        std::filesystem::remove(files::path(file + ".log"), e);
        if (g.test_graphics > 0) {
            answer.what = static_cast<decltype(answer.what)>(g.test_graphics);
        }
        g.graphics = answer;
        g.graphics_known = true;
    });
}

string giga(double mb)
{
    if (mb >= 10000) {
        return std::to_string(static_cast<int>(mb / 1000 + 0.5)) + " GB";
    }
    const int tenth = static_cast<int>(mb / 100 + 0.5);
    return std::to_string(tenth / 10) + (g_language == 0 ? "." : ",") + std::to_string(tenth % 10) + " GB";
}

// Why the game starts with the original graphics, though the new ones are wanted. Empty = it does not
string old_graphics_text()
{
    if (!g.graphics_known || !wants_new_graphics()) {
        return "";
    }
    const auto &a = g.graphics;
    const string start = tr("Starts with the original graphics: ", "Démarre avec les graphismes d'origine : ", "Startet mit der Originalgrafik: ", "Se inicia con los gráficos originales: ",
                            "Si avvia con la grafica originale: ");
    switch (a.what) {
    case platform::graphics::no_vulkan:
        return start + tr("this PC has no graphics driver with Vulkan. A new driver from the maker of the card may help", "ce PC n'a pas de pilote graphique avec Vulkan. Un pilote récent du fabricant peut aider",
                          "Dieser PC hat keinen Grafiktreiber mit Vulkan. Ein neuer Treiber vom Hersteller der Karte kann helfen", "este PC no tiene un controlador gráfico con Vulkan. Puede ayudar uno nuevo del fabricante",
                          "questo PC non ha un driver grafico con Vulkan. Può aiutare un driver nuovo del produttore");
    case platform::graphics::too_old:
        return start + a.name + tr(" or its driver is too old for the new ones", " ou son pilote est trop ancien pour les nouveaux", " oder ihr Treiber ist zu alt für die neue", " o su controlador es demasiado antiguo para los nuevos",
                                   " o il suo driver è troppo vecchio per quella nuova");
    case platform::graphics::little_memory:
        return start + tr("the new ones need ", "les nouveaux demandent ", "Die neue braucht ", "los nuevos necesitan ", "quella nuova richiede ") + giga(g.needs.memory_mb) +
               tr(" of graphics memory, this PC has ", " de mémoire graphique, ce PC en a ", " Grafikspeicher, dieser PC hat ", " de memoria gráfica, este PC tiene ", " di memoria grafica, questo PC ne ha ") + giga(a.memory_mb);
    case platform::graphics::no_start:
        return start + tr("the new ones do not start with this graphics driver. A new driver may help", "les nouveaux ne démarrent pas avec ce pilote graphique. Un pilote récent peut aider",
                          "Die neue startet mit diesem Grafiktreiber nicht. Ein neuer Treiber kann helfen", "los nuevos no arrancan con este controlador gráfico. Puede ayudar uno nuevo",
                          "quella nuova non parte con questo driver grafico. Può aiutare un driver nuovo");
    default: break;
    }
    if (g.data_tried && g.game.no_data && has_graphics_step()) {
        return start + tr("this did not work: ", "ceci n'a pas fonctionné : ", "Das hat nicht geklappt: ", "esto no ha funcionado: ", "questo non ha funzionato: ") + step_text();
    }
    return "";
}

// The game does not ask itself how much memory there is. One word for it and one line for its log; the setting of the player stays as it is
void tell_game_about_graphics()
{
    constexpr const char *WHY[] = {"", "", "no graphics driver with Vulkan", "graphics card or driver too old", "not enough graphics memory", "DXVK does not start"};
    if (!old_graphics_text().empty()) {
        const auto what = g.graphics.what;
        SDL_setenv_unsafe("USM_NEW_WORLD", "0", 1);
        SDL_setenv_unsafe("USM_NEW_WORLD_WHY", what > platform::graphics::good ? WHY[what] : "the data could not be prepared", 1);
    } else {
        SDL_unsetenv_unsafe("USM_NEW_WORLD");
        SDL_unsetenv_unsafe("USM_NEW_WORLD_WHY");
    }
}

bool g_space = true;  // looked at when a page is opened, not in each picture
string g_space_text;

// "Needs about 1.8 GB on this drive, free: 120 GB"
void look_at_space()
{
    const double needed = engine::needed_mb(g.engine);
    const double there = engine::free_mb(g.folder);
    g_space = there < 0 || there >= needed;
    g_space_text = there < 0 ? string{}
                             : tr("Needs about ", "Nécessite environ ", "Braucht etwa ", "Necesita unos ", "Richiede circa ") + giga(needed) +
                                   tr(" on this drive, free: ", " sur ce disque, libre : ", " auf diesem Laufwerk, frei: ", " en esta unidad, libre: ", " su questa unità, liberi: ") + giga(there);
}

void look_again()
{
    g.ready = setup::is_done(g.folder);
    read_saves();
    g.base = mods::read_base(g.folder);
    g.mod_list = mods::read_list(g.folder, g.base);
    mods::tell_game(g.folder, g.mod_list);
    if (g.ready) {
        mods::bring_settings(g.folder, g.mod_list);
#ifndef _WIN32
        fit_deck();
#endif
        host64::write(g.folder);
    }
    look_at_game();
    if (g.ready) {
        g.original = setup::original_of(g.folder);
    }
}

void check_original()
{
    g.is_checked = !g.original.empty();
    if (g.is_checked) {
        g.checked = setup::check(g.original, g.folder);
        look_at_space();
    }
}

void open(page p)
{
    g.now = p;
    g.selected = 0;
    g.slide = 1;
    g.marker = -1;
    if (p == page::main || p == page::load) {
        read_saves();
        look_at_game();
    }
    if (p == page::mods) {
        g.note_until = 0;  // it says the same, and lies on the title
        g.base = mods::read_base(g.folder);
        g.mod_list = mods::read_list(g.folder, g.base);
        mods::tell_game(g.folder, g.mod_list);
    }
    if (p == page::setup) {
        g.work.now = setup::step::idle;
        if (g.original.empty()) {
            g.original = setup::original_of(g.folder);
        }
        if (g.original.empty()) {
            if (const auto found = setup::find_originals(g.folder); !found.empty()) {
                g.original = found.front();
            }
        }
        check_original();
    }
}

bool is_making() { return g.now == page::make && g.job.now != engine::step::idle && g.job.now != engine::step::done && g.job.now != engine::step::failed; }

bool is_adding() { return g.add.now == add_mod::step::look || g.add.now == add_mod::step::copy; }

// Nothing can be chosen meanwhile. Translating is different, it can be cancelled
bool is_working() { return g.now == page::setup && g.work.now != setup::step::idle && g.work.now != setup::step::done && g.work.now != setup::step::failed; }

// Mods of others that could not be translated: off, so that the game can be played. The text says which and why
string switch_off_dropped()
{
    string text;
    for (const auto &[id, reason] : g.job.dropped) {
        for (auto &m : g.mod_list) {
            if (m.about.id == id) {
                m.now = mods::state::off;
                text += (text.empty() ? "" : ", ") + m.about.name + " (" + reason.substr(0, 90) + ")";
            }
        }
    }
    if (!text.empty()) {
        mods::write_list(g.folder, g.mod_list);
        look_again();
        text = tr("Switched off, does not work here: ", "Désactivé, ne fonctionne pas ici : ", "Ausgeschaltet, läuft hier nicht: ", "Desactivado, no funciona aquí: ", "Disattivata, non funziona qui: ") + text;
    }
    return text;
}

void begin_making(bool start_after, const string &wish)
{
    if (g.worker.joinable()) {
        g.worker.join();
    }
    g.data_tried = true;
    g.start_after = start_after;
    g.wish = wish;
    look_at_game();
    if (const char *slow = SDL_getenv("USM_TEST_SLOW"); slow != nullptr) {
        SDL_Delay(static_cast<Uint32>(std::atoi(slow)));
    }
    g.once_more = g.game.once_more;
    g.job.cancel = false;
    g.job.part = 0;
    g.job.seconds_left = -1;
    g.job.now = engine::step::check;
    open(page::make);
    g.make_begin = SDL_GetTicks();
    g.worker = std::thread([settings = g.engine] {
        setup::look_for_pictures(g.folder, g.look);
        engine::make(settings, g.job);
    });
}

void back()
{
    if (is_making()) {
        g.job.cancel = true;
    } else if (is_adding()) {
        g.add.cancel = true;
    } else if (g.now != page::main && !is_working()) {
        open(page::main);
    }
}

void make_starters()
{
    if (SDL_getenv("USM_TEST_COPY") == nullptr || SDL_getenv("USM_TEST_STARTERS") != nullptr) {
        platform::make_starters(g.folder, engine::program(g.folder));
    }
}

void start(const string &wish)
{
    if (platform::game_is_running()) {
        note(tr("The game is running already", "Le jeu est déjà lancé", "Das Spiel läuft schon", "El juego ya está abierto", "Il gioco è già avviato"));
        return;
    }
    if (mods::unasked(g.folder, g.mod_list) != nullptr) {  // a mod of somebody else brings a program: not without a yes
        g.wish = wish;
        open(page::ask);
        g.selected = 1;
        return;
    }
    mods::write_wish(g.folder, g.mod_list);
    look_at_game();
    ask_for_graphics();
    if (!g.game.made || (g.game.no_data && !g.data_tried)) {  // first time, other mods or a new version of this package
        begin_making(true, wish);
        return;
    }
    if (g.graphics_worker.joinable()) {  // usually long done
        g.graphics_worker.join();
    }
    tell_game_about_graphics();
    string error;
    make_starters();
    if (platform::start_game(engine::program(g.folder), engine::program_arguments(g.folder), wish, error)) {
        g.quit = true;
    } else {
        note(engine::program(g.folder).substr(g.folder.size()) + ": " + error);
    }
}

void answer(mods::consent said)
{
    if (const auto *m = mods::unasked(g.folder, g.mod_list); m != nullptr && !mods::set_consent(g.folder, *m, said)) {
        open(page::main);
        note(string{mods::CONSENT} + ": " + tr("cannot be written", "écriture impossible", "lässt sich nicht schreiben", "no se puede escribir", "impossibile scrivere"));
        return;
    }
    start(g.wish);
}

void SDLCALL folder_chosen(void *, const char *const *list, int)
{
    if (list != nullptr && list[0] != nullptr) {
        const std::lock_guard lock{g_chosen_lock};
        g_chosen = list[0];
        std::replace(g_chosen.begin(), g_chosen.end(), '\\', '/');
        g_chosen += g_chosen.back() == '/' ? "" : "/";
    }
}

void SDLCALL mod_chosen(void *, const char *const *list, int)
{
    if (list != nullptr && list[0] != nullptr) {
        const std::lock_guard lock{g_chosen_lock};
        g_chosen_mod = list[0];
        std::replace(g_chosen_mod.begin(), g_chosen_mod.end(), '\\', '/');
    }
}

// ---------------------------------------------------------------------------------------------
// Pages

string mods_folder() { return shown_path(g.folder + "mods"); }

void choose_mod()
{
    if (const char *test = SDL_getenv("USM_TEST_CHOOSE"); test != nullptr) {
        mod_chosen(nullptr, &test, 0);
        return;
    }
    const auto start_at = shown_path(files::text_of(files::path(g.folder.substr(0, g.folder.size() - 1)).parent_path()));
    SDL_ShowOpenFolderDialog(mod_chosen, nullptr, g_window, start_at.c_str(), false);
}

void begin_adding(const string &from)
{
    if (is_adding()) {
        return;
    }
    if (g.adder.joinable()) {
        g.adder.join();
    }
    g.add.cancel = false;
    g.add.all = 0;
    g.add.so_far = 0;
    g.add.ids.clear();
    g.add.detail.clear();
    g.add.why = add_mod::problem::none;
    g.add.now = add_mod::step::look;
    g.selected = 0;
    g.adder = std::thread([from] { add_mod::run(from, g.folder, g.add); });
}

string adding_failed()
{
    using add_mod::problem;
    const auto &d = g.add.detail;
    switch (g.add.why) {
    case problem::no_mod: return tr("No mod in this folder. A mod has a file mod.json", "Pas de mod dans ce dossier. Un mod a un fichier mod.json", "In diesem Ordner ist kein Mod. Zu einem Mod gehört eine Datei mod.json", "No hay ningún mod en esta carpeta. Un mod tiene un archivo mod.json", "Nessuna mod in questa cartella. Una mod ha un file mod.json");
    case problem::bad_file: return d;
    case problem::here_already: return tr("This mod is in the right place already", "Ce mod est déjà au bon endroit", "Dieser Mod liegt schon am richtigen Platz", "Este mod ya está en su sitio", "Questa mod è già al suo posto");
    case problem::space: return tr("Not enough space, missing: ", "Pas assez de place, il manque : ", "Zu wenig Platz, es fehlen: ", "No hay espacio suficiente, faltan: ", "Spazio insufficiente, mancano: ") + d;
    case problem::stopped: return tr("Stopped. Choose the folder again to go on from there", "Arrêté. Choisis à nouveau le dossier pour reprendre", "Angehalten. Wähle den Ordner noch einmal, dann geht es dort weiter", "Detenido. Elige la carpeta otra vez para seguir", "Interrotto. Scegli di nuovo la cartella per continuare");
    default: return tr("Copying did not work: ", "La copie a échoué : ", "Das Kopieren hat nicht geklappt: ", "La copia no ha funcionado: ", "La copia non è riuscita: ") + d;
    }
}

string incomplete_text()
{
    for (const auto &m : g.mod_list) {
        if (m.now == mods::state::incomplete && m.wanted) {
            return m.about.name + ": " + tr("not complete, so it is not used. See \"Mods\"", "incomplet, donc pas utilisé. Voir « Mods »", "nicht vollständig und deshalb nicht aktiv. Siehe \"Mods\"", "incompleto, por eso no se usa. Mira \"Mods\"", "incompleta, quindi non usata. Vedi \"Mods\"");
        }
    }
    return "";
}

string off_on(bool on) { return on ? tr("On", "Oui", "An", "Sí", "Sì") : tr("Off", "Non", "Aus", "No", "No"); }

// Mods of others with a program part that are on, for the texts
string foreign_names()
{
    string names;
    for (const auto &m : g.mod_list) {
        if (std::any_of(g.engine.mods.begin(), g.engine.mods.end(), [&](const auto &e) { return e.optional && !e.dll.empty() && e.id == m.about.id; })) {
            names += (names.empty() ? "" : ", ") + m.about.name;
        }
    }
    return names;
}

string once_more_text(const string &names)
{
    return tr("The game has to be prepared once more for this mod: ", "Le jeu doit être préparé encore une fois pour ce mod : ", "Das Spiel muss für diesen Mod noch einmal vorbereitet werden: ",
              "Hay que preparar el juego una vez más para este mod: ", "Il gioco va preparato ancora una volta per questa mod: ") + names;
}

void start_without_foreign()
{
    for (auto &m : g.mod_list) {
        if (std::any_of(g.engine.mods.begin(), g.engine.mods.end(), [&](const auto &e) { return e.optional && !e.dll.empty() && e.id == m.about.id; })) {
            m.now = mods::state::off;
        }
    }
    mods::write_list(g.folder, g.mod_list);
    look_again();
    start(g.latest >= 0 ? "continue" : "");
}

std::vector<row> main_rows()
{
    std::vector<row> r;
    if (!g.ready) {
        r.push_back({tr("Set up game", "Installer le jeu", "Spiel einrichten", "Preparar el juego", "Prepara il gioco"), "", "", [] { open(page::setup); }, {}});
        r.push_back({"Mods", "", "", [] { open(page::mods); }, {}});  // before it is made, so that it is made once
    } else {
        if (g.latest >= 0) {
            r.push_back({tr("Continue", "Continuer", "Fortsetzen", "Continuar", "Continua"), "", "", [] { start("continue"); }, {}});
            r.push_back({tr("Load", "Charger", "Laden", "Cargar", "Carica"), "", "", [] { open(page::load); }, {}});
        }
        if (const auto names = g.after_error ? foreign_names() : ""; !names.empty()) {
            r.push_back({tr("Play without ", "Jouer sans ", "Spielen ohne ", "Jugar sin ", "Gioca senza ") + names.substr(0, 40), "", "", start_without_foreign, {}});
        }
        r.push_back({g.latest >= 0 ? tr("Main menu", "Menu principal", "Hauptmenü", "Menú principal", "Menu principale")
                                   : tr("Start game", "Lancer le jeu", "Spiel starten", "Iniciar el juego", "Avvia il gioco"),
                     "", "", [] { start(""); }, {}});
        r.push_back({"Mods", "", "", [] { open(page::mods); }, {}});
        r.push_back({tr("Options", "Options", "Optionen", "Opciones", "Opzioni"), "", "", [] { open(page::options); }, {}});
    }
    r.push_back({tr("Quit", "Quitter", "Beenden", "Salir", "Esci"), "", "", [] { g.quit = true; }, {}});
    return r;
}

std::vector<row> load_rows()
{
    std::vector<row> r;
    for (int i = 0; i < 3; ++i) {
        const auto &s = g.saves[i];
        r.push_back({tr("Slot", "Emplacement", "Platz", "Ranura", "Slot") + " " + std::to_string(i + 1),
                     s.there ? save_text(s) : tr("Empty", "Vide", "Leer", "Vacía", "Vuoto"),
                     i == g.latest ? tr("Latest", "Dernière", "Neuester", "Última", "Ultimo") : "",
                     [i] { start("load:" + std::to_string(i)); }, {}, s.there});
    }
    return r;
}

// The mod kit is a page for the browser, it lies beside the launcher. Empty = it is missing
string mod_kit()
{
    const string page = g.folder + "modkit/index.html";
    return files::exists(page) ? page : "";
}

void open_mod_kit()
{
    string url = "file://";
    for (const char c : mod_kit()) {
        const auto u = static_cast<unsigned char>(c);
        if (url.size() == 7 && c != '/') {
            url += '/';  // C:/... needs a third one
        }
        if (SDL_isalnum(u) != 0 || SDL_strchr("/:-_.~", c) != nullptr) {
            url += c;
        } else if (c == '\\') {
            url += '/';
        } else {
            char hex[4];
            SDL_snprintf(hex, sizeof(hex), "%%%02X", static_cast<unsigned>(u));
            url += hex;
        }
    }
    if (!SDL_OpenURL(url.c_str())) {
        note(mod_kit() + ": " + SDL_GetError());
    }
}

std::vector<row> mod_rows()
{
    std::vector<row> r;
    if (is_adding()) {
        const auto all = static_cast<double>(g.add.all.load());
        const auto part = all > 0 ? static_cast<int>(static_cast<double>(g.add.so_far.load()) * 100 / all) : 0;
        r.push_back({g.add.cancel ? tr("Stopping ...", "Arrêt ...", "Wird angehalten ...", "Deteniendo ...", "Arresto ...") : tr("Cancel", "Annuler", "Abbrechen", "Cancelar", "Annulla"),
                     tr("The mod is being copied into the folder of the mods ...", "Copie du mod dans le dossier des mods ...", "Der Mod wird in den Mods-Ordner kopiert ...", "Copiando el mod en la carpeta de mods ...", "Copia della mod nella cartella delle mod ..."),
                     std::to_string(part) + " %", [] { g.add.cancel = true; }, {}, !g.add.cancel});
        return r;
    }
    for (size_t i = 0; i < g.mod_list.size(); ++i) {
        const auto &m = g.mod_list[i];
        row x;
        x.name = m.about.name;
        x.below = m.about.version;
        x.value = off_on(m.now == mods::state::on);
        x.enabled = m.can_switch();
        x.color = m.now == mods::state::on ? ui::CYAN : ui::MUTED;
        if (!x.enabled) {
            x.color = ui::YELLOW;
            x.problem = true;
            x.value = m.now == mods::state::incomplete ? tr("Incomplete", "Incomplet", "Unvollständig", "Incompleto", "Incompleta") : tr("Not loaded", "Non chargé", "Nicht geladen", "No cargado", "Non caricato");
            x.below += m.about.version.empty() ? "" : "      ";
            x.below += m.now == mods::state::needs_newer_base && m.about.base.empty()
                           ? tr("Changes the program, needs a newer version of this package", "Modifie le programme, nécessite une version plus récente de ce paquet",
                                "Ändert das Programm, braucht eine neuere Version dieses Pakets", "Cambia el programa, necesita una versión más nueva de este paquete",
                                "Modifica il programma, richiede una versione più recente di questo pacchetto")
                       : m.now == mods::state::needs_newer_base
                           ? tr("Needs base ", "Nécessite la base ", "Braucht Basis ", "Necesita la base ", "Richiede la base ") + m.about.base +
                                 tr(", this is ", ", ici ", ", hier ist ", ", esta es ", ", questa è ") + g.base.version
                       : m.now == mods::state::incomplete
                           ? tr("Not used, missing: ", "Pas utilisé, il manque : ", "Nicht aktiv, es fehlt: ", "No se usa, falta: ", "Non usata, manca: ") + m.detail
                       : m.now == mods::state::same_id
                           ? tr("The same mod is there already: mods/", "Le même mod est déjà là : mods/", "Derselbe Mod ist schon da: mods/", "El mismo mod ya está en: mods/", "La stessa mod è già presente: mods/") + m.detail
                       : m.now == mods::state::other_build
                           ? tr("Belongs to another version of the launcher. Update both", "Va avec une autre version du lanceur. Mets les deux à jour", "Gehört zu einer anderen Version des Launchers. Bitte beide aktualisieren", "Va con otra versión del launcher. Actualiza los dos", "Va con un'altra versione del launcher. Aggiorna entrambi")
                       : m.now == mods::state::other_exe
                           ? tr("Made for another version of USM.exe", "Fait pour une autre version de USM.exe", "Für eine andere Version der USM.exe gemacht",
                                "Hecho para otra versión de USM.exe", "Fatto per un'altra versione di USM.exe")
                           : "mod.json: " + m.detail;
        }
        if (m.now == mods::state::on && mods::has_program(m) && mods::may_run(g.folder, m) == mods::consent::no) {
            x.below += "      " + tr("Its program is not run. Off and on again: you are asked again", "Son programme n'est pas lancé. Désactive puis réactive : on te redemande", "Sein Programm wird nicht gestartet. Aus und wieder an: Du wirst neu gefragt",
                                     "Su programa no se ejecuta. Apaga y enciende: se pregunta otra vez", "Il suo programma non viene avviato. Spegni e riaccendi: ti viene chiesto di nuovo");
        }
        x.press = [i] {
            auto &one = g.mod_list[i];
            if (one.now == mods::state::on && mods::has_program(one) && mods::may_run(g.folder, one) == mods::consent::no) {
                mods::set_consent(g.folder, one, mods::consent::ask);
            }
            one.now = one.now == mods::state::on ? mods::state::off : mods::state::on;
            if (!mods::write_list(g.folder, g.mod_list)) {
                note("mods/enabled.txt: " + tr("cannot be written", "écriture impossible", "lässt sich nicht schreiben", "no se puede escribir", "impossibile scrivere"));
            }
        };
        x.change = [press = x.press](int) { press(); };
        r.push_back(x);
    }
    r.push_back({tr("Add a mod", "Ajouter un mod", "Mod hinzufügen", "Añadir un mod", "Aggiungi una mod"),
                 tr("Choose the folder of a mod, the launcher copies it to the right place", "Choisis le dossier d'un mod, le lanceur le copie au bon endroit", "Ordner eines Mods auswählen, der Launcher kopiert ihn an den richtigen Platz", "Elige la carpeta de un mod, el launcher la copia en su sitio", "Scegli la cartella di una mod, il launcher la copia al posto giusto"),
                 tr("Choose", "Choisir", "Wählen", "Elegir", "Scegli"), choose_mod, {}});
    if (!mod_kit().empty()) {
        r.push_back({tr("Make your own mod", "Créer ton propre mod", "Eigenen Mod machen", "Crear tu propio mod", "Crea la tua mod"),
                     tr("Costumes, webs, pictures, side jobs and code. Opens in your browser", "Costumes, toiles, images, missions et code. S'ouvre dans ton navigateur", "Kostüme, Netze, Bilder, Aufgaben und Code. Öffnet sich im Browser",
                        "Trajes, redes, imágenes, encargos y código. Se abre en tu navegador", "Costumi, ragnatele, immagini, incarichi e codice. Si apre nel browser"),
                     tr("Open", "Ouvrir", "Öffnen", "Abrir", "Apri"), open_mod_kit, {}});
    }
    return r;
}

struct choice {
    string value;
    string name;
};

row ini_row(const string &name, const char *section, const char *key, const char *standard, std::vector<choice> list)
{
    const auto now = settings().get(section, key, standard);
    auto it = std::find_if(list.begin(), list.end(), [&](const choice &c) { return c.value == now; });
    if (it == list.end()) {
        list.push_back({now, now});
        it = list.end() - 1;
    }
    row r;
    r.name = name;
    r.value = it->name;
    const int at = static_cast<int>(it - list.begin());
    r.change = [=](int by) {
        const int count = static_cast<int>(list.size());
        settings().set(section, key, list[static_cast<size_t>((at + by + count) % count)].value);
        choose_language();
    };
    r.press = [change = r.change] { change(1); };
    return r;
}

std::vector<row> option_rows()
{
    const std::vector<choice> switches{{"0", off_on(false)}, {"1", off_on(true)}};
    std::vector<row> r;

    // Resolution: two keys, 0 and 0 = as the desktop
    std::vector<std::array<int, 2>> sizes{{0, 0}};
    int count = 0;
    if (SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(SDL_GetDisplayForWindow(g_window), &count); modes != nullptr) {
        for (int i = 0; i < count; ++i) {
            const std::array<int, 2> s{static_cast<int>(static_cast<float>(modes[i]->w) * modes[i]->pixel_density),
                                       static_cast<int>(static_cast<float>(modes[i]->h) * modes[i]->pixel_density)};
            if (s[0] >= 800 && s[1] >= 600 && std::find(sizes.begin(), sizes.end(), s) == sizes.end()) {
                sizes.push_back(s);
            }
        }
        SDL_free(modes);
    }
    std::sort(sizes.begin(), sizes.end());
    const std::array<int, 2> now{SDL_atoi(settings().get("Render", "Width", "0").c_str()), SDL_atoi(settings().get("Render", "Height", "0").c_str())};
    if (std::find(sizes.begin(), sizes.end(), now) == sizes.end()) {
        sizes.push_back(now);
    }
    row size;
    size.name = tr("Resolution", "Résolution", "Auflösung", "Resolución", "Risoluzione");
    size.value = now[0] == 0 ? tr("As the desktop", "Comme le bureau", "Wie der Desktop", "Como el escritorio", "Come il desktop")
                 : now[0] < 0 ? tr("From the game's settings", "Réglage du jeu", "Einstellung des Spiels", "Ajuste del juego", "Impostazione del gioco")
                              : std::to_string(now[0]) + " x " + std::to_string(now[1]);
    size.change = [sizes, now](int by) {
        const int n = static_cast<int>(sizes.size());
        const int at = static_cast<int>(std::find(sizes.begin(), sizes.end(), now) - sizes.begin());
        const auto &s = sizes[static_cast<size_t>((at + by + n) % n)];
        auto ini = settings();
        ini.set("Render", "Width", std::to_string(s[0]));
        ini.set("Render", "Height", std::to_string(s[1]));
    };
    size.press = [change = size.change] { change(1); };
    r.push_back(size);

    r.push_back(ini_row(tr("Window mode", "Mode d'affichage", "Fenstermodus", "Modo de ventana", "Modalità finestra"), "Render", "Borderless", "1",
                        {{"1", tr("Borderless", "Sans bordure", "Randlos", "Sin bordes", "Senza bordi")},
                         {"0", tr("Full screen", "Plein écran", "Vollbild", "Pantalla completa", "Schermo intero")}}));
    r.push_back(ini_row(tr("Vertical sync", "Synchronisation verticale", "Vertikale Synchronisation", "Sincronización vertical", "Sincronizzazione verticale"), "Render",
                        "VSync", "1", switches));
    std::vector<choice> rates;
    for (const char *rate : {"30", "60", "90", "120", "144", "165", "240"}) {
        rates.push_back({rate, rate});
    }
    rates.push_back({"0", tr("Unlimited", "Illimité", "Unbegrenzt", "Sin límite", "Illimitato")});
    r.push_back(ini_row(tr("Frame rate limit", "Limite d'images par seconde", "Bildrate begrenzen", "Límite de imágenes", "Limite di fotogrammi"), "Render", "FpsLimit", "120",
                        rates));
    r.push_back(ini_row(tr("Quality", "Qualité", "Qualität", "Calidad", "Qualità"), "Quality", "Preset", "auto",
                        {{"auto", "Auto"},
                         {"deck", "Steam Deck"},
                         {"low", tr("Low", "Basse", "Niedrig", "Baja", "Bassa")},
                         {"medium", tr("Medium", "Moyenne", "Mittel", "Media", "Media")},
                         {"high", tr("High", "Haute", "Hoch", "Alta", "Alta")},
                         {"ultra", "Ultra"}}));
    if (std::any_of(g.mod_list.begin(), g.mod_list.end(), [](const mods::entry &m) { return m.about.id == "remastered" && m.now == mods::state::on; })) {
        if (has_hdr(g.folder)) {
            r.push_back(ini_row("HDR", "Hdr", "Enabled", "0", switches));
        } else {  // the value in the ini stays as it is
            row hdr;
            hdr.name = "HDR";
            hdr.value = tr("Not available in this version", "Pas disponible dans cette version", "In dieser Version nicht verfügbar", "No disponible en esta versión", "Non disponibile in questa versione");
            hdr.enabled = false;
            r.push_back(hdr);
        }
    }
    r.push_back(ini_row(tr("Language", "Langue", "Sprache", "Idioma", "Lingua"), "Language", "Language", "auto",
                        {{"auto", tr("As in the game", "Comme dans le jeu", "Wie im Spiel", "Como en el juego", "Come nel gioco")},
                         {"en", "English"},
                         {"fr", "Français"},
                         {"de", "Deutsch"},
                         {"es", "Español"},
                         {"it", "Italiano"}}));
    return r;
}

void begin_setup()
{
    if (g.worker.joinable()) {
        g.worker.join();
    }
    g.work.now = setup::step::files;
    g.worker = std::thread([original = g.original, take = g.take] { setup::run(original, g.folder, take, g.work); });
}

string unknown_edition()
{
    return tr("This edition of USM.exe is not known yet. The set-up works with one edition of the PC version only.",
              "Cette édition de USM.exe n'est pas encore connue. L'installation ne fonctionne qu'avec une seule édition de la version PC.",
              "Diese Ausgabe der USM.exe ist noch nicht bekannt. Das Einrichten geht nur mit einer Ausgabe der PC-Version.",
              "Esta edición de USM.exe aún no se conoce. La preparación solo funciona con una edición de la versión para PC.",
              "Questa edizione di USM.exe non è ancora nota. La preparazione funziona solo con un'edizione della versione PC.");
}

std::vector<row> setup_rows()
{
    std::vector<row> r;
    row source;
    source.name = tr("Folder of the original game", "Dossier du jeu original", "Ordner des Originalspiels", "Carpeta del juego original", "Cartella del gioco originale");
    source.below = g.original.empty() ? tr("Choose the folder with USM.exe", "Choisis le dossier contenant USM.exe", "Wähle den Ordner mit der USM.exe",
                                           "Elige la carpeta con USM.exe", "Scegli la cartella con USM.exe")
                                      : shown_path(g.original);
    source.value = tr("Choose", "Choisir", "Wählen", "Elegir", "Scegli");
    source.press = [] {
        const auto start_at = shown_path(g.original.empty() ? g.folder : g.original);
        SDL_ShowOpenFolderDialog(folder_chosen, nullptr, g_window, start_at.c_str(), false);
    };
    r.push_back(source);

    row saves;
    saves.name = tr("Savegames and settings", "Sauvegardes et réglages", "Spielstände und Einstellungen", "Partidas y ajustes", "Salvataggi e impostazioni");
    const bool own = setup::has_own_files(g.folder);
    saves.below = g.take == setup::take::replace ? tr("Copies replace those of this folder, the old ones go to userdata/replaced", "Des copies remplacent ceux de ce dossier, les anciens vont dans userdata/replaced",
                                                      "Kopien ersetzen die dieses Ordners, die alten kommen nach userdata/replaced", "Las copias sustituyen a los de esta carpeta, los antiguos van a userdata/replaced",
                                                      "Le copie sostituiscono quelli di questa cartella, i vecchi vanno in userdata/replaced")
                  : own ? tr("Only copies what is missing here, the original keeps its own", "Copie seulement ce qui manque ici, l'original garde les siens", "Kopiert nur, was hier fehlt, das Original behält seine eigenen",
                             "Solo copia lo que falta aquí, el original conserva los suyos", "Copia solo ciò che manca qui, l'originale tiene i suoi")
                        : tr("Copied from the original and from an earlier version, both keep their own", "Copiés depuis l'original et une version précédente, qui gardent les leurs",
                             "Kopiert vom Original und einer früheren Version, beide behalten ihre eigenen", "Copiados del original y de una versión anterior, ambos conservan los suyos",
                             "Copiati dall'originale e da una versione precedente, entrambi tengono i loro");
    saves.value = g.take == setup::take::missing ? tr("Copy", "Copier", "Kopieren", "Copiar", "Copia")
                  : g.take == setup::take::replace ? tr("Replace", "Remplacer", "Ersetzen", "Sustituir", "Sostituisci")
                  : own ? tr("Leave as is", "Ne rien changer", "So lassen", "Dejar como está", "Lascia così")
                        : tr("Start fresh", "Repartir à zéro", "Neu anfangen", "Empezar de cero", "Da zero");
    const auto next = [own](int step) {
        const int count = own ? 3 : 2;
        g.take = static_cast<setup::take>((static_cast<int>(g.take) + step + count) % count);
    };
    saves.press = [next] { next(1); };
    saves.change = next;
    r.push_back(saves);

    row go;
    go.name = tr("Set up now", "Installer maintenant", "Jetzt einrichten", "Preparar ahora", "Prepara ora");
    go.enabled = g.is_checked && g.checked.good() && g.game.package && g_space;
    const auto &c = g.checked;
    go.below = !g.game.package ? tr("The folder \"engine\" of this package is missing", "Il manque le dossier « engine » de ce paquet", "Der Ordner \"engine\" dieses Pakets fehlt",
                                      "Falta la carpeta \"engine\" de este paquete", "Manca la cartella \"engine\" di questo pacchetto")
               : !g.is_checked ? tr("First choose the folder", "Choisis d'abord le dossier", "Wähle erst den Ordner", "Primero elige la carpeta", "Prima scegli la cartella")
               : c.own_folder  ? tr("That is the folder of this program", "C'est le dossier de ce programme", "Das ist der Ordner dieses Programms",
                                    "Es la carpeta de este programa", "È la cartella di questo programma")
               : c.bad_path    ? tr("The game cannot read the path of this folder. Move it, for example to C:\\Games", "Le jeu ne peut pas lire le chemin de ce dossier. Déplace-le, par exemple dans C:\\Games",
                                    "Das Spiel kann den Pfad dieses Ordners nicht lesen. Verschiebe ihn, zum Beispiel nach C:\\Spiele", "El juego no puede leer la ruta de esta carpeta. Muévela, por ejemplo a C:\\Juegos",
                                    "Il gioco non può leggere il percorso di questa cartella. Spostala, per esempio in C:\\Giochi")
               : c.missing > 0 ? std::to_string(c.missing) + tr(" files are missing, for example ", " fichiers manquent, par exemple ", " Dateien fehlen, zum Beispiel ",
                                                               " archivos faltan, por ejemplo ", " file mancano, per esempio ") + c.example
               : c.wrong_exe   ? unknown_edition()
               : c.different > 0 ? tr("All files are there, some differ from the known version", "Tout est là, certains fichiers diffèrent de la version connue",
                                      "Alles da, einige Dateien sind anders als in der bekannten Version", "Todo está, algunos archivos difieren de la versión conocida",
                                      "C'è tutto, alcuni file sono diversi dalla versione nota")
                                 : tr("All files are there", "Tous les fichiers sont là", "Alle Dateien sind da", "Están todos los archivos", "Ci sono tutti i file");
    if (g.is_checked && c.good() && g.game.package && !g_space_text.empty()) {
        go.below = (g_space ? go.below + ". " : tr("Not enough space. ", "Pas assez de place. ", "Zu wenig Platz. ", "No hay espacio suficiente. ", "Spazio insufficiente. ")) + g_space_text;
    }
    go.problem = !go.enabled && (g.is_checked || !g.game.package);
    go.press = begin_setup;
    go.color = ui::CYAN;
    go.value = go.enabled ? "OK" : "";
    r.push_back(go);
    return r;
}

string minutes_left(int seconds)
{
    if (seconds < 0) {
        return "";
    }
    if (seconds < 60) {
        return tr("less than a minute left", "moins d'une minute restante", "noch weniger als eine Minute", "queda menos de un minuto", "meno di un minuto rimanente");
    }
    const int m = (seconds + 30) / 60;
    return m <= 1 ? tr("about 1 minute left", "encore 1 minute environ", "noch etwa 1 Minute", "queda 1 minuto aprox.", "circa 1 minuto rimanente")
                  : tr("about ", "encore ", "noch etwa ", "quedan ", "circa ") + std::to_string(m) + tr(" minutes left", " minutes environ", " Minuten", " minutos aprox.", " minuti rimanenti");
}

string failure_text()
{
    using engine::problem;
    const auto &d = g.job.detail;
    switch (g.job.why) {
    case problem::cancelled:
        return tr("Cancelled. What is done already is kept, it goes on from there.", "Annulé. Ce qui est fait est gardé, la suite reprendra de là.",
                  "Abgebrochen. Was schon fertig ist, bleibt. Es geht dort weiter.", "Cancelado. Lo ya hecho se conserva y se sigue desde ahí.",
                  "Annullato. Quanto già fatto resta, si riprende da lì.");
    case problem::package:
        return tr("A part of this package is missing: ", "Il manque une partie de ce paquet : ", "Ein Teil dieses Pakets fehlt: ", "Falta una parte de este paquete: ",
                  "Manca una parte di questo pacchetto: ") + d;
    case problem::unknown_exe:
        return unknown_edition();
    case problem::no_space:
        return tr("Not enough space on this drive. Needed for the translation: ", "Pas assez de place sur ce disque. Nécessaire pour la traduction : ",
                  "Zu wenig Platz auf diesem Laufwerk. Für das Übersetzen nötig: ", "No hay espacio suficiente en esta unidad. Para la traducción hacen falta: ",
                  "Spazio insufficiente su questa unità. Per la traduzione servono: ") + d;
    case problem::translate:
        if (d.rfind("CONFLICT", 0) == 0) {
            return tr("Two mods change the same place in the game. Switch one of them off, page \"Mods\". ", "Deux mods modifient le même endroit du jeu. Désactivez-en un, page « Mods ». ",
                      "Zwei Mods ändern dieselbe Stelle im Spiel. Schalte einen davon aus, Seite „Mods“. ", "Dos mods cambian el mismo punto del juego. Desactiva uno en la página «Mods». ",
                      "Due mod cambiano lo stesso punto del gioco. Disattivane uno nella pagina «Mod». ") + d.substr(9);
        }
        return tr("Reading USM.exe failed: ", "Échec de la lecture de USM.exe : ", "Das Lesen der USM.exe ist gescheitert: ", "Ha fallado la lectura de USM.exe: ",
                  "Lettura di USM.exe non riuscita: ") + d;
    case problem::compile:
        return tr("Compiling failed: ", "Échec de la compilation : ", "Das Übersetzen ist gescheitert: ", "Ha fallado la compilación: ", "Compilazione non riuscita: ") + d;
    case problem::link:
        return tr("The finished game could not be written. Is it still running? ", "Impossible d'écrire le jeu terminé. Est-il encore ouvert ? ",
                  "Das fertige Spiel ließ sich nicht schreiben. Läuft es noch? ", "No se pudo escribir el juego terminado. ¿Sigue abierto? ",
                  "Impossibile scrivere il gioco finito. È ancora aperto? ") + d;
    default: return d;
    }
}

string taken_text()
{
    const int n = g.work.saves;
    return n < 0    ? ""
           : n == 1 ? tr("1 savegame was taken over", "1 sauvegarde a été reprise", "1 Spielstand wurde übernommen", "Se ha copiado 1 partida", "È stato copiato 1 salvataggio")
                    : std::to_string(n) + tr(" savegames were taken over", " sauvegardes ont été reprises", " Spielstände wurden übernommen", " partidas copiadas", " salvataggi copiati");
}

std::vector<row> make_rows()
{
    std::vector<row> r;
    if (is_making()) {
        r.push_back({g.job.cancel ? tr("Stopping ...", "Arrêt ...", "Wird angehalten ...", "Deteniendo ...", "Arresto ...") : tr("Cancel", "Annuler", "Abbrechen", "Cancelar", "Annulla"),
                     tr("It can go on later from here", "On pourra reprendre plus tard", "Es kann später von hier weitergehen", "Se puede seguir más tarde", "Si può riprendere più tardi"), "",
                     [] { g.job.cancel = SDL_GetTicks() - g.make_begin > 1000; }, {}, !g.job.cancel});
    } else {
        const bool again = g.job.why == engine::problem::unknown_exe;
        r.push_back({again ? tr("Set up again", "Réinstaller", "Neu einrichten", "Preparar otra vez", "Prepara di nuovo") : tr("Go on", "Continuer", "Weitermachen", "Seguir", "Riprendi"), "", "",
                     [again] {
                         if (again) {
                             open(page::setup);
                         } else {
                             begin_making(g.start_after, g.wish);
                         }
                     }, {}});
    }
    return r;
}

// The first answer is the one that runs a strange program, so the second one is chosen when the page opens
std::vector<row> ask_rows()
{
    std::vector<row> r;
    r.push_back({tr("Yes, run it", "Oui, le lancer", "Ja, starten", "Sí, ejecutarlo", "Sì, avvialo"),
                 tr("Only if you trust where the mod comes from", "Seulement si tu fais confiance à l'origine du mod", "Nur wenn du der Quelle des Mods vertraust", "Solo si confías en el origen del mod", "Solo se ti fidi della fonte della mod"), "",
                 [] { answer(mods::consent::yes); }, {}});
    r.push_back({tr("No, play without it", "Non, jouer sans", "Nein, ohne spielen", "No, jugar sin él", "No, gioca senza"),
                 tr("The mod stays on, a part of it may be missing", "Le mod reste activé, une partie peut manquer", "Der Mod bleibt an, ein Teil davon fehlt vielleicht", "El mod sigue activado, puede faltar una parte", "La mod resta attiva, può mancarne una parte"), "",
                 [] { answer(mods::consent::no); }, {}});
    return r;
}

std::vector<row> rows()
{
    switch (g.now) {
    case page::setup: return setup_rows();
    case page::load: return load_rows();
    case page::mods: return mod_rows();
    case page::options: return option_rows();
    case page::make: return make_rows();
    case page::ask: return ask_rows();
    default: return main_rows();
    }
}

// ---------------------------------------------------------------------------------------------
// Drawing

constexpr float MARGIN = 96;

void draw_side(ui::canvas &c, float edge)
{
    using namespace ui;
    constexpr float LEAN = 0.17f;
    const float foot = edge - 1080 * LEAN;
    // Shadow, night, dots, web
    c.quad({{0, 0}, {edge, 0}, {0, 1080}, {foot, 1080}}, NIGHT, NIGHT, NIGHT, NIGHT);
    c.dots(edge * 0.35f - 1080 * LEAN, 0, edge * 0.65f, 1080, LEAN, NIGHT_DOTS, 13);
    const uint32_t thread = with_alpha(0xFF6A63A0, 0.3f);
    constexpr int SPOKES = 10;
    const auto at = [](int spoke, float radius) {
        const float a = static_cast<float>(spoke) * 1.5708f / SPOKES;
        return point{std::cos(a) * radius, std::sin(a) * radius};
    };
    const auto inside = [&](point p) { return p.x < edge - p.y * LEAN - 6; };
    for (int s = 0; s <= SPOKES; ++s) {
        for (float r = 0; r < 1700; r += 40) {
            if (inside(at(s, r + 40))) {
                c.line(at(s, r), at(s, r + 40), 2, thread);
            }
        }
    }
    float radius = 70;
    for (int ring = 0; ring < 17; ++ring, radius += 62 + static_cast<float>(ring) * 5) {
        for (int s = 0; s < SPOKES; ++s) {
            const auto a = at(s, radius);
            const auto b = at(s + 1, radius);
            const point m{(a.x + b.x) * 0.5f * 0.94f, (a.y + b.y) * 0.5f * 0.94f};
            point last = a;
            for (int k = 1; k <= 6; ++k) {
                const float t = static_cast<float>(k) / 6;
                const point p{(1 - t) * (1 - t) * a.x + 2 * t * (1 - t) * m.x + t * t * b.x, (1 - t) * (1 - t) * a.y + 2 * t * (1 - t) * m.y + t * t * b.y};
                if (inside(p) && inside(last)) {
                    c.line(last, p, 2, thread);
                }
                last = p;
            }
        }
    }
    c.box(foot - 8, 0, 9, 1080, LEAN, INK);
    c.box(foot, 0, 11, 1080, LEAN, MAGENTA);
    c.box(foot + 11, 0, 11, 1080, LEAN, CYAN);
}

bool is_remastered() { return std::any_of(g.mod_list.begin(), g.mod_list.end(), [](const mods::entry &m) { return m.about.id == "remastered" && m.now == mods::state::on; }); }

void draw_name(ui::canvas &c, float left)
{
    // Our own lettering, nothing of the original is needed for it
    const float middle = left + (c.width - left) / 2;
    const float size = std::min(1.0f, (c.width - left) / 1050);
    const auto line = [&](const string &t, float y, float s, uint32_t color) {
        c.text(true, t, middle - 5, y + 5, s, ui::INK, 0.5f, ui::TILT);
        c.text(true, t, middle - 4, y, s, ui::with_alpha(ui::CYAN, 0.95f), 0.5f, ui::TILT);
        c.text(true, t, middle + 4, y + 1, s, ui::with_alpha(ui::MAGENTA, 0.95f), 0.5f, ui::TILT);
        c.text(true, t, middle, y, s, color, 0.5f, ui::TILT);
    };
    const float w = 720 * size;
    c.panel(middle - w / 2 - 30, 380, w, 285 * size, ui::TILT, ui::with_alpha(ui::INK, 0.86f));
    line("ULTIMATE", 380 + 78 * size, 70 * size, ui::PAPER);
    line("SPIDER-MAN", 380 + 190 * size, 138 * size, ui::PAPER);
    line("RECOMPILED", 380 + 258 * size, 60 * size, ui::RED);
}

void draw_arrow(ui::canvas &c, float x, float y, float side, uint32_t color)
{
    c.quad({{x - 7 * side, y - 11}, {x + 9 * side, y}, {x - 7 * side, y + 11}, {x + 9 * side, y}}, color, color, color, color);
}

void draw_button(ui::canvas &c, float &x, bool confirm, const string &text)
{
    using namespace ui;
    constexpr float Y = 1012;
    if (g.input == g.keyboard) {
        const string key = confirm ? tr("Enter", "Entrée", "Enter", "Intro", "Invio") : "Esc";
        const float w = c.text_width(false, key, 20) + 22;
        c.box(x - 2, Y - 18, w + 4, 36, 0, PAPER);
        c.box(x, Y - 16, w, 32, 0, INK);
        c.text(false, key, x + w / 2, Y + 7, 20, PAPER, 0.5f);
        x += w + 12;
    } else {
        const point m{x + 15, Y};
        if (g.input == g.playstation) {
            const uint32_t color = confirm ? 0xFF8FB4FF : 0xFFFF7A86;
            c.disc(m, 17, INK, PAPER);
            if (confirm) {
                c.line({m.x - 7, m.y - 7}, {m.x + 7, m.y + 7}, 3, color);
                c.line({m.x + 7, m.y - 7}, {m.x - 7, m.y + 7}, 3, color);
            } else {
                c.disc(m, 9, INK, color);
            }
        } else {
            const bool a = confirm != (g.input == g.nintendo);
            c.disc(m, 17, g.input == g.nintendo ? INK : a ? 0xFF3E8E41 : 0xFFB3262E, PAPER);
            c.text(false, a ? "A" : "B", m.x, m.y + 8, 22, PAPER, 0.5f);
        }
        x += 44;
    }
    x = c.text(false, text, x, Y + 8, 23, PAPER) + 44;
}

struct area {
    float x, y, w, h;
    int row;
    int side;  // -1, 0, 1 = arrows and body
};
std::vector<area> g_areas;

// The four steps with a bar over all of them
void draw_making(ui::canvas &c, double now, float width)
{
    using namespace ui;
    const auto at = g.job.now.load();
    const bool failed = at == engine::step::failed;
    static engine::step s_last = engine::step::check;  // the one it failed in
    s_last = failed ? s_last : at;
    const string files = std::to_string(g.job.files_done) + " / " + std::to_string(g.job.files);
    const std::array<std::pair<engine::step, string>, 4> steps{{
        {engine::step::check, tr("Checking USM.exe", "Vérification de USM.exe", "USM.exe wird geprüft", "Comprobando USM.exe", "Controllo di USM.exe")},
        {engine::step::translate, tr("Translating the program", "Traduction du programme", "Das Programm wird übersetzt", "Traduciendo el programa", "Traduzione del programma")},
        {engine::step::compile, tr("Building it for this PC", "Construction pour ce PC", "Bau für diesen PC", "Construyéndolo para este PC", "Creazione per questo PC")},
        {engine::step::link, tr("Putting it together", "Assemblage", "Zusammenfügen", "Uniendo las partes", "Assemblaggio")},
    }};
    // Data made from the player's own files runs beside the others
    const int data = g.job.data;
    const float pitch = data >= 0 ? 52.0f : 62.0f;
    const float top = data >= 0 ? 240.0f : 252.0f;
    if (data >= 0) {
        const float y = top + 4 * pitch;
        const bool bad = g.job.data_failed;
        const uint32_t color = bad ? YELLOW : data >= 100 ? CYAN : data > 0 ? PAPER : MUTED;
        const point m{MARGIN + 22, y - 12};
        if (data >= 100) {
            c.line({m.x - 11, m.y}, {m.x - 3, m.y + 9}, 5, CYAN);
            c.line({m.x - 3, m.y + 9}, {m.x + 13, m.y - 11}, 5, CYAN);
        } else {
            c.disc(m, 9, bad ? YELLOW : data > 0 && !failed ? RED : NIGHT_LIGHT, color);
        }
        c.text_in(true, step_text(), MARGIN + 60, y, 38, width - 260, color);
        if (data < 100 && !bad) {
            c.text_in(true, std::to_string(g.job.data_part) + " %", MARGIN + width - 10, y, 34, 190, color, 1);
        }
    }
    for (size_t i = 0; i < steps.size(); ++i) {
        const float y = top + static_cast<float>(i) * pitch;
        const bool past = steps[i].first < s_last || at == engine::step::done;
        const bool active = steps[i].first == s_last && !past;
        const uint32_t color = past ? CYAN : active ? (failed ? YELLOW : PAPER) : MUTED;
        const point m{MARGIN + 22, y - 12};
        if (past) {
            c.line({m.x - 11, m.y}, {m.x - 3, m.y + 9}, 5, CYAN);
            c.line({m.x - 3, m.y + 9}, {m.x + 13, m.y - 11}, 5, CYAN);
        } else {
            c.disc(m, active && !failed ? 10 + 3 * std::sin(static_cast<float>(now) * 4) : 9, active ? (failed ? YELLOW : RED) : NIGHT_LIGHT, color);
        }
        c.text_in(true, steps[i].second, MARGIN + 60, y, 38, width - 260, color);
        if (steps[i].first == engine::step::compile && g.job.files > 0 && (active || past)) {
            c.text_in(true, files, MARGIN + width - 10, y, 34, 190, color, 1);
        }
    }
    const float part = std::clamp(g.job.part.load(), 0.0f, 1.0f);
    constexpr float Y = 500;
    c.panel(MARGIN, Y, width, 46, 0.07f, NIGHT_LIGHT);
    if (part > 0.01f) {
        c.panel(MARGIN, Y, std::max(width * part, 20.0f), 46, 0.07f, failed ? MUTED : RED);
    }
    c.text(true, std::to_string(static_cast<int>(part * 100)) + " %", MARGIN + 6, Y + 92, 34, PAPER);
    if (!failed) {
        c.text_in(false, minutes_left(g.job.seconds_left), MARGIN + width - 10, Y + 90, 26, width - 200, MUTED, 1);
    }
}

void draw(ui::canvas &c, double now)
{
    using namespace ui;
    const auto list = rows();
    g.selected = std::clamp(g.selected, 0, std::max(static_cast<int>(list.size()) - 1, 0));
    g_areas.clear();
    city::draw(c, now);
    const bool main = g.now == page::main;
    const float edge = main ? 810 : std::min(1420.0f, c.width - 60);
    draw_side(c, edge);
    if (main) {
        draw_name(c, edge - 90);
    }
    const float in = -60 * g.slide * g.slide;

    if (main) {
        const float first = 1000 - 92 - static_cast<float>(list.size()) * 72 - (g.ready ? 0.0f : 60.0f);
        const float room = 520;
        if (!g.ready) {
            const bool broken = setup::is_broken(g.folder);
            c.paragraph(broken ? tr("The original game is no longer where it was. Show me its new folder. Your savegames are still here.",
                                    "Le jeu original n'est plus à sa place. Indique son nouveau dossier. Tes sauvegardes sont toujours là.",
                                    "Das Originalspiel ist nicht mehr an seinem Platz. Zeig mir den neuen Ordner. Deine Spielstände sind noch da.",
                                    "El juego original ya no está en su sitio. Indica su nueva carpeta. Tus partidas siguen aquí.",
                                    "Il gioco originale non è più al suo posto. Indica la nuova cartella. I tuoi salvataggi sono ancora qui.")
                               : tr("The original game is needed once. Its folder is only read, nothing in it is changed.",
                                    "Le jeu original est nécessaire une fois. Son dossier est seulement lu, rien n'y est modifié.",
                                    "Einmal wird das Originalspiel gebraucht. Sein Ordner wird nur gelesen, nichts darin wird geändert.",
                                    "Hace falta el juego original una vez. Su carpeta solo se lee, no se cambia nada.",
                                    "Serve una volta il gioco originale. La sua cartella viene solo letta, nulla viene modificato."),
                        MARGIN + 6, first - 160, 24, 480, broken ? YELLOW : MUTED);
        } else {
            float line = g.latest >= 0 ? first - 62 : first - 28;
            if (!g.game.made || (g.game.no_data && !g.data_tried)) {
                if (!g.game.made && !g_space_text.empty()) {
                    c.text(false, g_space_text, MARGIN + 6, line, 22, g_space ? MUTED : YELLOW);
                    line -= 30;
                }
                c.text(false, g.game.made ? tr("First: ", "D'abord : ", "Erst noch: ", "Primero: ", "Prima: ") + step_text()
                                          : tr("The game is adapted first, that takes a few minutes", "Le jeu sera d'abord adapté, quelques minutes", "Das Spiel wird erst angepasst, das dauert ein paar Minuten",
                                               "Primero se adapta el juego, unos minutos", "Prima il gioco viene adattato, alcuni minuti"),
                       MARGIN + 6, line, 22, YELLOW);
                line -= 34;
            }
            if (const auto old = old_graphics_text(); !old.empty() && (old != g.note || SDL_GetTicks() >= g.note_until)) {
                c.paragraph(old, MARGIN + 6, line - 84, 22, 560, YELLOW);
            }
            if (g.latest >= 0) c.text(false, tr("Slot", "Emplacement", "Platz", "Ranura", "Slot") + " " + std::to_string(g.latest + 1) + "      " + save_text(g.saves[g.latest]), MARGIN + 6, first - 28, 22, MUTED);
        }
        const float wanted = first + static_cast<float>(g.selected) * 72;
        g.marker = g.marker < 0 ? wanted : g.marker + (wanted - g.marker) * 0.35f;
        c.box(MARGIN - 16 + in, g.marker + 7, 482, 78, TILT, CYAN);
        c.panel(MARGIN + in, g.marker - 4, 476, 74, TILT, RED);
        c.dots(MARGIN + 90 + in, g.marker, 380, 66, TILT, RED_DARK, 13);
        for (size_t i = 0; i < list.size(); ++i) {
            const float y = first + static_cast<float>(i) * 72;
            const bool active = static_cast<int>(i) == g.selected;
            const string name = upper(list[i].name);
            c.text_in(true, name, MARGIN + (active ? 30.0f : 12.0f) + in, y + (active ? 52.0f : 49.0f), active ? 52.0f : 44.0f, active ? 420.0f : room, PAPER);
            g_areas.push_back({MARGIN - 10, y, 500, 70, static_cast<int>(i), 0});
        }
    } else {
        const string title = g.now == page::setup  ? tr("SET UP GAME", "INSTALLER LE JEU", "SPIEL EINRICHTEN", "PREPARAR EL JUEGO", "PREPARA IL GIOCO")
                             : g.now == page::load ? tr("LOAD", "CHARGER", "LADEN", "CARGAR", "CARICA")
                             : g.now == page::mods ? string{"MODS"}
                             : g.now == page::ask ? tr("PROGRAM OF A MOD", "PROGRAMME D'UN MOD", "PROGRAMM EINES MODS", "PROGRAMA DE UN MOD", "PROGRAMMA DI UNA MOD")
                             : g.now == page::make ? tr("MAKING THE GAME", "CRÉATION DU JEU", "SPIEL WIRD GEBAUT", "CREANDO EL JUEGO", "CREAZIONE DEL GIOCO")
                                                   : tr("OPTIONS", "OPTIONS", "OPTIONEN", "OPCIONES", "OPZIONI");
        c.title(title, MARGIN, 128, 88);
        const bool small = g.now == page::options;
        const float height = small ? 70.0f : 112.0f;
        const float pitch = height + (small ? 14.0f : 18.0f);
        const float room = edge - 170 - MARGIN - 60;
        const float TOP = g.now == page::make ? 640.0f : 190.0f;
        if (g.now == page::make) {
            draw_making(c, now, room);
        }
        const int fit = static_cast<int>((820 - TOP) / pitch);
        const int first = std::clamp(g.selected - fit + 1, 0, std::max(static_cast<int>(list.size()) - fit, 0));
        for (int i = first; i < static_cast<int>(list.size()) && i < first + fit; ++i) {
            const auto &r = list[static_cast<size_t>(i)];
            const bool active = i == g.selected;
            const float y = TOP + static_cast<float>(i - first) * pitch;
            const float x = MARGIN + in * (1 + static_cast<float>(i - first) * 0.4f);
            const float w = room;
            if (active) {
                c.box(x - 9, y + 9, w + 4, height, 0.07f, CYAN);
            }
            c.panel(x, y, w, height, 0.07f, active && r.enabled ? RED : NIGHT_LIGHT);
            const float value_room = small ? w * 0.42f : w * 0.27f;
            const float text_room = w - value_room - 100;
            const uint32_t color = r.enabled || !small ? PAPER : MUTED;
            c.text_in(true, r.name, x + 34, y + (small ? 48.0f : 52.0f), small ? 38.0f : 42.0f, text_room, r.enabled ? color : MUTED);
            if (!small) {
                c.text_in(false, r.below, x + 34, y + 89, 23, w - 90, r.problem ? 0xFFFF7A86 : active && r.enabled ? 0xFFFFDDE2 : MUTED);
            }
            const bool arrows = active && r.change != nullptr && r.enabled;
            const float right = x + w - (arrows ? 62.0f : 34.0f);
            if (!r.value.empty()) {
                c.text_in(true, r.value, right, y + (small ? 47.0f : 50.0f), 36, value_room, active && r.enabled ? PAPER : r.enabled || r.color == YELLOW ? r.color : MUTED, 1);
                if (arrows) {
                    const float vw = std::min(c.text_width(true, r.value, 36), value_room);
                    draw_arrow(c, x + w - 34, y + (small ? 34.0f : 37.0f), 1, PAPER);
                    draw_arrow(c, right - vw - 26, y + (small ? 34.0f : 37.0f), -1, PAPER);
                    g_areas.push_back({right - vw - 52, y, 50, height, i, -1});
                    g_areas.push_back({x + w - 58, y, 58, height, i, 1});
                }
            }
            g_areas.push_back({x, y, w, height, i, 0});
        }
        if (static_cast<int>(list.size()) > fit) {
            const float all = static_cast<float>(fit) * pitch - 18;
            const float part = all * static_cast<float>(fit) / static_cast<float>(list.size());
            c.box(MARGIN + room + 34, TOP, 6, all, 0, NIGHT_LIGHT);
            c.box(MARGIN + room + 34, TOP + all * static_cast<float>(first) / static_cast<float>(list.size()), 6, part, 0, CYAN);
        }

        string help;
        if (g.now == page::mods) {
            help = tr("Folder of the mods: ", "Dossier des mods : ", "Ordner der Mods: ", "Carpeta de los mods: ", "Cartella delle mod: ") + mods_folder();
            c.text_in(false, help, MARGIN + 6, 838, 24, room - 60, PAPER);
            help = (g.mod_list.empty() ? tr("There is no mod yet, the game runs without one too. A mod is a program: only take it from people you trust.", "Aucun mod pour l'instant, le jeu marche aussi sans. Un mod est un programme : ne le prends que chez des gens de confiance.", "Noch ist kein Mod da, das Spiel läuft auch ohne. Ein Mod ist ein Programm: Nimm nur welche von Leuten, denen du vertraust.", "Aún no hay ningún mod, el juego también funciona sin ellos. Un mod es un programa: usa solo los de gente de confianza.", "Non c'è ancora nessuna mod, il gioco funziona anche senza. Una mod è un programma: prendila solo da persone fidate.")
                                : tr("Counts from the next start of the game. Savegames work with and without mods.", "Valable au prochain lancement. Les sauvegardes marchent avec ou sans mods.",
                                     "Gilt ab dem nächsten Start des Spiels. Spielstände gehen mit und ohne Mods.", "Vale desde el próximo inicio. Las partidas funcionan con y sin mods.",
                                     "Vale dal prossimo avvio. I salvataggi funzionano con e senza mod."));
        } else if (g.now == page::ask) {
            if (const auto *m = mods::unasked(g.folder, g.mod_list); m != nullptr) {
                const auto file = "mods/" + files::text_of(files::path(m->folder).filename()) + "/" + (m->about.setup.program.empty() ? m->about.warm_up.program : m->about.setup.program) + (m->about.setup.program.empty() || m->about.warm_up.program.empty() ? "" : ", " + m->about.warm_up.program);
                help = tr("The mod ", "Le mod ", "Der Mod ", "El mod ", "La mod ") + "\"" + m->about.name + "\"" +
                       tr(" wants to run its own program before the game starts: ", " veut lancer son propre programme avant le jeu : ", " will vor dem Spiel ein eigenes Programm starten: ", " quiere ejecutar su propio programa antes del juego: ",
                          " vuole avviare un proprio programma prima del gioco: ") + file +
                       tr(". It is not from us and can do everything on this PC that you can.", ". Il ne vient pas de nous et peut faire sur ce PC tout ce que tu peux faire.", ". Es ist nicht von uns und darf auf diesem PC alles, was du darfst.",
                          ". No es nuestro y puede hacer en este PC todo lo que tú puedes.", ". Non è nostro e può fare su questo PC tutto ciò che puoi fare tu.");
            }
        } else if (small) {
            help = tr("All other settings are in the game.", "Tous les autres réglages sont dans le jeu.", "Alle anderen Einstellungen sind im Spiel.", "Los demás ajustes están en el juego.",
                      "Tutte le altre impostazioni sono nel gioco.");
        } else if (g.now == page::make) {
            const auto taken = taken_text();
            help = g.job.now == engine::step::failed ? failure_text()
                                                     : (g.once_more ? once_more_text(foreign_names()) + ". " : taken.empty() ? "" : taken + ". ") + tr("The game is made from your own copy, on this PC, with the mods that are switched on. That is only needed now and after changes. The PC can be used meanwhile.",
                                                          "Le jeu est créé à partir de ta copie, sur ce PC, avec les mods activés. C'est nécessaire maintenant et après un changement. Le PC reste utilisable.",
                                                          "Das Spiel entsteht aus deinem eigenen Original, auf diesem PC, mit den eingeschalteten Mods. Das ist nur jetzt und nach Änderungen nötig. Der PC bleibt benutzbar.",
                                                          "El juego se crea a partir de tu copia, en este PC, con los mods activados. Solo hace falta ahora y tras los cambios. Puedes seguir usando el PC.",
                                                          "Il gioco viene creato dalla tua copia, su questo PC, con le mod attive. Serve solo ora e dopo le modifiche. Il PC resta utilizzabile.");
        } else if (g.now == page::setup) {
            const auto s = g.work.now.load();
            if (is_working()) {
                help = s == setup::step::files  ? tr("Copying the small files ...", "Copie des petits fichiers ...", "Kleine Dateien werden kopiert ...", "Copiando los archivos pequeños ...", "Copia dei file piccoli ...")
                       : s == setup::step::link ? tr("Bringing in the data ...", "Mise en place des données ...", "Daten werden eingebunden ...", "Enlazando los datos ...", "Collegamento dei dati ...")
                       : s == setup::step::pictures ? tr("Bringing in the pictures of the mod ...", "Mise en place des images du mod ...", "Bilder des Mods werden eingebunden ...", "Enlazando las imágenes del mod ...", "Collegamento delle immagini della mod ...")
                                                : tr("Copying savegames and settings ...", "Copie des sauvegardes et réglages ...", "Spielstände und Einstellungen werden kopiert ...",
                                                     "Copiando partidas y ajustes ...", "Copia di salvataggi e impostazioni ...");
            } else if (s == setup::step::failed) {
                help = tr("It did not work: ", "Échec : ", "Hat nicht geklappt: ", "No ha funcionado: ", "Non ha funzionato: ") + g.work.error;
            } else if (g.is_checked && g.checked.good() && g.checked.way == setup::data_way::hard_links) {
                help = tr("The large data needs no extra space. Afterwards the original can be moved or deleted.",
                          "Les données ne prennent pas de place en plus. Ensuite, l'original peut être déplacé ou supprimé.",
                          "Die großen Daten brauchen keinen zusätzlichen Platz. Das Original darf danach verschoben oder gelöscht werden.",
                          "Los datos no ocupan espacio adicional. Después puedes mover o borrar el original.",
                          "I dati non occupano altro spazio. Dopo, l'originale può essere spostato o cancellato.");
            } else if (g.is_checked && g.checked.good()) {
                help = tr("The large data stays with the original and is only linked. So the original must not be moved or deleted.",
                          "Les données restent dans l'original et sont seulement liées. Il ne faut donc ni le déplacer ni le supprimer.",
                          "Die großen Daten bleiben beim Original und werden nur verknüpft. Das Original also nicht verschieben oder löschen.",
                          "Los datos se quedan en el original y solo se enlazan. No muevas ni borres el original.",
                          "I dati restano nell'originale e vengono solo collegati. Quindi non spostare né cancellare l'originale.");
            }
        }
        c.paragraph(help, MARGIN + 6, 872, 24, room - 60, (g.work.now == setup::step::failed && g.now == page::setup) || (g.job.now == engine::step::failed && g.now == page::make) ? YELLOW : MUTED);
    }

    if (SDL_GetTicks() < g.note_until) {
        const float w = std::min(c.text_width(false, g.note, 26), 1300.0f) + 60;
        c.panel(MARGIN, 40, w, 62, TILT, RED);
        c.text_in(false, g.note, MARGIN + 34, 80, 26, w - 60, PAPER);
    }
    float x = MARGIN - 2;
    draw_button(c, x, true, tr("Select", "Choisir", "Auswählen", "Elegir", "Scegli"));
    if (!main) {
        draw_button(c, x, false, tr("Back", "Retour", "Zurück", "Atrás", "Indietro"));
    }
}

// ---------------------------------------------------------------------------------------------
// Input

void move(int by)
{
    const int count = static_cast<int>(rows().size());
    if (count > 0 && !is_working()) {
        g.selected = (g.selected + by + count) % count;
    }
}

void press()
{
    const auto list = rows();
    if (!is_working() && g.selected < static_cast<int>(list.size())) {
        if (const auto r = list[static_cast<size_t>(g.selected)]; r.enabled && r.press) {
            r.press();
        }
    }
}

void change(int by)
{
    const auto list = rows();
    if (!is_working() && g.selected < static_cast<int>(list.size())) {
        if (const auto r = list[static_cast<size_t>(g.selected)]; r.enabled && r.change) {
            r.change(by);
        }
    }
}

const area *area_at(SDL_Renderer *renderer, float x, float y)
{
    int w = 0;
    int h = 0;
    int ww = 0;
    int wh = 0;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    SDL_GetWindowSize(g_window, &ww, &wh);
    const float unit = 1080.0f / static_cast<float>(std::max(wh, 1));
    x *= unit;
    y *= unit;
    const auto it = std::find_if(g_areas.begin(), g_areas.end(), [&](const area &a) { return x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h; });
    return it != g_areas.end() ? &*it : nullptr;
}

// For the log of a test
string state_text()
{
    constexpr const char *PAGES[] = {"main", "setup", "load", "mods", "options", "make", "ask"};
    const auto list = rows();
    int height = 0;
    SDL_GetWindowSize(g_window, nullptr, &height);
    const float unit = static_cast<float>(height) / 1080;
    string text = string{PAGES[static_cast<int>(g.now)]} + " row " + std::to_string(g.selected);
    if (g.selected >= 0 && g.selected < static_cast<int>(list.size())) {
        text += " \"" + list[g.selected].name + "\" = " + list[g.selected].value;
    }
    text += string{" pad "} + (g.input == g.playstation ? "ps" : g.input == g.xbox ? "xbox" : g.input == g.nintendo ? "nintendo" : "keys") + " |";
    for (const auto &a : g_areas) {
        text += " " + std::to_string(a.row) + (a.side < 0 ? "<" : a.side > 0 ? ">" : "") + ":" + std::to_string(static_cast<int>((a.x + a.w / 2) * unit)) + "," +
                std::to_string(static_cast<int>((a.y + a.h / 2) * unit));
    }
    return text;
}

one_press g_presses;

bool again(one_press::what what, bool pad, Uint64 stamp_ns = 0) { return g_presses.again(what, pad, SDL_GetTicks(), stamp_ns != 0 ? stamp_ns / 1000000 : SDL_GetTicks()); }

// Stick and held keys of the pad: once at once, then again and again
void repeat_pad()
{
    static int s_held = 0;
    static Uint64 s_next = 0;
    int now = 0;
    int count = 0;
    if (SDL_JoystickID *ids = SDL_GetGamepads(&count); ids != nullptr) {
        for (int i = 0; i < count; ++i) {
            if (auto *pad = SDL_GetGamepadFromID(ids[i]); pad != nullptr) {
                const int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
                const int y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
                const auto down = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(pad, b); };
                now = down(SDL_GAMEPAD_BUTTON_DPAD_UP) || (y < -18000 && std::abs(y) > std::abs(x))     ? 1
                      : down(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || (y > 18000 && std::abs(y) > std::abs(x))  ? 2
                      : down(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || (x < -18000 && std::abs(x) > std::abs(y)) ? 3
                      : down(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || (x > 18000 && std::abs(x) > std::abs(y)) ? 4
                                                                                                       : now;
            }
        }
        SDL_free(ids);
    }
    const auto time = SDL_GetTicks();
    if (now == 0 || (now == s_held && time < s_next)) {
        s_held = now;
        return;
    }
    s_next = time + (now == s_held ? 110 : 380);
    s_held = now;
    if (again(static_cast<one_press::what>(now - 1), true)) {
        return;
    }
    if (now <= 2) {
        move(now == 1 ? -1 : 1);
    } else {
        change(now == 3 ? -1 : 1);
    }
}

void look_at_pad(SDL_JoystickID id)
{
    switch (SDL_GetGamepadTypeForID(id)) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5: g.input = g.playstation; break;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: g.input = g.nintendo; break;
    default: g.input = g.xbox; break;
    }
}

void handle(const SDL_Event &e, SDL_Renderer *renderer)
{
    static const bool s_twice = SDL_getenv("USM_TEST_TWICE") != nullptr;  // tests: every A of the pad comes as Enter too, as in the desktop mode of the Steam Deck
    if (s_twice && e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH) {
        SDL_Event key{};
        key.type = SDL_EVENT_KEY_DOWN;
        key.key.timestamp = e.gbutton.timestamp + 5000000;
        key.key.key = SDLK_RETURN;
        SDL_PushEvent(&key);
    }
    switch (e.type) {
    case SDL_EVENT_QUIT:
        g.job.cancel = true;  // what is done is kept
        g.quit = g.quit || !is_working();
        break;
    case SDL_EVENT_KEY_DOWN:
        g.input = g.keyboard;
        switch (e.key.key) {
        case SDLK_UP: again(one_press::up, false, e.key.timestamp) ? void() : move(-1); break;
        case SDLK_DOWN: again(one_press::down, false, e.key.timestamp) ? void() : move(1); break;
        case SDLK_LEFT: again(one_press::left, false, e.key.timestamp) ? void() : change(-1); break;
        case SDLK_RIGHT: again(one_press::right, false, e.key.timestamp) ? void() : change(1); break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if ((e.key.mod & SDL_KMOD_ALT) != 0) {
                SDL_SetWindowFullscreen(g_window, (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) == 0);
            } else if (!e.key.repeat && !again(one_press::confirm, false, e.key.timestamp)) {
                press();
            }
            break;
        case SDLK_SPACE:
            if (!e.key.repeat && !again(one_press::confirm, false, e.key.timestamp)) {
                press();
            }
            break;
        case SDLK_ESCAPE:
        case SDLK_BACKSPACE: again(one_press::back, false, e.key.timestamp) ? void() : back(); break;
        case SDLK_F11: SDL_SetWindowFullscreen(g_window, (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN) == 0); break;
        default: break;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (const auto *a = area_at(renderer, e.motion.x, e.motion.y); a != nullptr && !is_working()) {
            g.selected = a->row;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        g.input = g.keyboard;
        if (e.button.button == SDL_BUTTON_RIGHT || e.button.button == SDL_BUTTON_X1) {
            back();
        } else if (e.button.button == SDL_BUTTON_LEFT) {
            if (const auto *found = area_at(renderer, e.button.x, e.button.y); found != nullptr) {
                const auto a = *found;
                g.selected = a.row;
                a.side == 0 ? press() : change(a.side);
            }
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL: move(e.wheel.y > 0 ? -1 : 1); break;
    case SDL_EVENT_GAMEPAD_ADDED: SDL_OpenGamepad(e.gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED: SDL_CloseGamepad(SDL_GetGamepadFromID(e.gdevice.which)); break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: {
        look_at_pad(e.gbutton.which);
        // By the letter on the pad: confirm is A or cross, on a Nintendo pad the right one
        const bool nintendo = g.input == g.nintendo;
        if (e.gbutton.button == (nintendo ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH) || e.gbutton.button == SDL_GAMEPAD_BUTTON_START) {
            again(one_press::confirm, true, e.gbutton.timestamp) ? void() : press();
        } else if (e.gbutton.button == (nintendo ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST)) {
            again(one_press::back, true, e.gbutton.timestamp) ? void() : back();
        }
        break;
    }
    default: break;
    }
}

void advance()
{
    {
        const std::lock_guard lock{g_chosen_lock};
        if (!g_chosen.empty()) {
            g.original = setup::find_near(std::exchange(g_chosen, {}), g.folder);
            check_original();
            g.selected = g.checked.good() ? 2 : 0;
            g.work.now = setup::step::idle;
        }
    }
    {
        string from;
        {
            const std::lock_guard lock{g_chosen_lock};
            from = std::exchange(g_chosen_mod, {});
        }
        if (!from.empty() && g.now == page::mods) {
            begin_adding(from);
        }
    }
    if (g.add.now == add_mod::step::done || g.add.now == add_mod::step::failed) {
        g.adder.join();
        const bool good = g.add.now == add_mod::step::done;
        g.add.now = add_mod::step::idle;
        look_again();
        string names;
        for (size_t i = 0; i < g.mod_list.size(); ++i) {
            auto &m = g.mod_list[i];
            if (std::find(g.add.ids.begin(), g.add.ids.end(), m.about.id) != g.add.ids.end()) {
                m.now = m.now == mods::state::off ? mods::state::on : m.now;  // who adds it wants it
                names += (names.empty() ? "" : ", ") + m.about.name;
                g.selected = static_cast<int>(i);
            }
        }
        mods::write_list(g.folder, g.mod_list);
        look_at_game();
        note(good ? tr("Added: ", "Ajouté : ", "Hinzugefügt: ", "Añadido: ", "Aggiunta: ") + names : adding_failed());
        g.note_until += good ? 0 : 12000;
    }
    g.slide = std::max(g.slide - 0.09f, 0.0f);
    if (g.now == page::setup && g.work.now == setup::step::done) {
        g.worker.join();
        look_again();
        choose_language();
        begin_making(false, "");
    }
    if (g.now == page::make && g.job.now == engine::step::done) {
        g.worker.join();
        g.job.now = engine::step::idle;
        const auto dropped = switch_off_dropped();
        look_at_game();
        auto old = g.job.data_failed ? old_graphics_text() : "";
        if (g.job.data_failed && old.empty()) {
            old = tr("This did not work: ", "Ceci n'a pas fonctionné : ", "Das hat nicht geklappt: ", "Esto no ha funcionado: ", "Questo non ha funzionato: ") + step_text();
        }
        const bool go = std::exchange(g.start_after, false) && dropped.empty() && old.empty();  // he shall read it first
        open(page::main);
        if (go && g.game.made) {
            start(g.wish);
        }
        const auto missing = picture_text();
        note(!dropped.empty() ? dropped : !old.empty() ? old : !missing.empty() ? missing : tr("Ready to play", "Prêt à jouer", "Bereit zum Spielen", "Listo para jugar", "Pronto per giocare"));
        g.note_until += dropped.empty() && old.empty() ? 0 : 30000;
    }
}

}  // namespace

// For tests also --pad-script= and --log=, see test_help.h
// For tests: --folder=DIR (instead of the own one), --page=setup|load|mods|options|ask, --shot=FILE.png, --size=WxH, --lang=de, --down=N, --original=DIR, --setup, --pad=xbox|ps
int main(int count, char **arguments)
{
    string shot;
    string first;
    string language;
    string pad_script;
    string log_file;
    string ended;
    string mod_to_add;
    int down = 0;
    int width = 1280;
    int height = 720;
    bool set_up = false;
    bool list_mods = false;
    bool only_host64 = false;
    bool make = false;
    int cancel_after = 0;
    string graphics_file;
    mod_manifest::graphics_needs graphics_needed;
    g.folder = SDL_GetBasePath() != nullptr ? SDL_GetBasePath() : "./";
    for (int i = 1; i < count; ++i) {
        const string a = arguments[i];
        const auto value = [&](const char *name, string &to) {
            const bool same = a.rfind(name, 0) == 0;
            to = same ? a.substr(std::strlen(name)) : to;
            return same;
        };
        string text;
        if (value("--size=", text)) {
            SDL_sscanf(text.c_str(), "%dx%d", &width, &height);
        } else if (value("--down=", text)) {
            down = SDL_atoi(text.c_str());
        } else if (value("--pad=", text)) {
            g.input = text == "ps" ? g.playstation : g.xbox;
        } else if (value("--jobs=", text)) {
            g.engine.processes = SDL_atoi(text.c_str());
        } else if (value("--cancel-after=", text)) {
            cancel_after = SDL_atoi(text.c_str());
        } else if (value("--needed=", text)) {
            graphics_needed.memory_mb = SDL_atof(text.c_str());
        } else if (value("--vulkan=", graphics_needed.vulkan) || value("--features=", graphics_needed.features)) {
            continue;
        } else if (a == "--dxvk") {
            graphics_needed.dxvk = true;
        } else if (value("--graphics=", text)) {
            g.test_graphics = SDL_atoi(text.c_str());
        } else if (value("--free=", text)) {
            engine::test_free_mb = SDL_atof(text.c_str());
        } else if (a == "--make") {
            make = true;
        } else if (a == "--other-drive") {
            setup::other_drive = true;
        } else if (value("--add-mod=", text)) {
            mod_to_add = text;
        } else if (a == "--list-mods") {
            list_mods = true;
        } else if (a == "--write-host64") {
            only_host64 = true;
        } else if (a == "--setup") {
            set_up = true;
        }
        value("--saves-from=", setup::saves_only_from);
        if (string how; value("--take=", how)) {
            g.take = how == "nothing" ? setup::take::nothing : how == "replace" ? setup::take::replace : setup::take::missing;
        }
        value("--check-graphics=", graphics_file);
        value("--folder=", g.folder);
        value("--pad-script=", pad_script);
        value("--log=", log_file);
        value("--ended=", ended);
        if (!pad_script.empty() || !log_file.empty()) {
            SDL_setenv_unsafe("USM_TEST_COPY", "1", 1);  // a game started by a test must not lock out the one of the player
        }
        value("--page=", first);
        value("--shot=", shot);
        value("--lang=", language);
        value("--original=", g.original);
    }
    for (auto *p : {&g.folder, &g.original}) {
        std::replace(p->begin(), p->end(), '\\', '/');
        if (!p->empty() && p->back() != '/') {
            *p += '/';
        }
    }

    if (!graphics_file.empty()) {  // started by ourselves, see ask_for_graphics
        const auto a = platform::check_graphics(graphics_needed.dxvk ? g.folder + "dxvk/d3d9.dll" : "", graphics_needed.memory_mb, graphics_needed.vulkan, graphics_needed.features);
        return files::write(graphics_file, std::to_string(static_cast<int>(a.what)) + " " + std::to_string(static_cast<int>(a.memory_mb)) + " " + a.name) ? 0 : 1;
    }

    if (set_up) {  // without a window: exit code 0 = done
        g.original = setup::find_near(g.original, g.folder);
        SDL_Log("original %s", g.original.c_str());
        const auto c = setup::check(g.original, g.folder);
        SDL_Log("way %d, missing %d, different %d, wrong exe %d, own folder %d, base %d %s", static_cast<int>(c.way), c.missing, c.different, c.wrong_exe, c.own_folder, engine::look({g.folder, {}, {}, 0}).package, c.example.c_str());
        if (!c.good()) {
            return 2;
        }
        setup::run(g.original, g.folder, g.take, g.work);
        SDL_Log("%s %s, savegames %d, other files %d, pictures %d", g.work.now == setup::step::done ? "done" : "failed", g.work.error.c_str(), g.work.saves.load(), g.work.others.load(), g.work.pictures.load());
        if (!make || g.work.now != setup::step::done) {
            return g.work.now == setup::step::done ? 0 : 1;
        }
    }
    if (only_host64) {  // tests/host64.js
        host64::write(g.folder);
        return 0;
    }
    if (!mod_to_add.empty()) {  // without a window: exit code 0 = it is there
        add_mod::run(mod_to_add, g.folder, g.add);
        SDL_Log("ADD %s, problem %d %s, %.0f MB", g.add.now == add_mod::step::done ? "done" : "failed", static_cast<int>(g.add.why), g.add.detail.c_str(), static_cast<double>(g.add.so_far.load()) / 1048576);
        return g.add.now == add_mod::step::done ? 0 : 1;
    }
    if (list_mods) {  // tests/mods.sh compares it with what the game does with the same folder
        for (const auto &m : mods::read_list(g.folder, mods::read_base(g.folder))) {
            constexpr const char *STATES[] = {"on", "off", "bad_file", "needs_newer_base", "other_exe", "same_id", "other_build", "incomplete"};
            SDL_Log("MOD %s | %s | %s | %d | %s", files::text_of(files::path(m.folder).filename()).c_str(), m.about.id.c_str(), STATES[static_cast<int>(m.now)], m.about.priority, m.detail.c_str());
        }
        return 0;
    }
    if (make) {
        look_again();
        const auto begin = SDL_GetTicks();
        setup::look_for_pictures(g.folder, g.look);
        SDL_Log("pictures: new %d, original %s %s", g.look.pictures.load(), g.look.original_gone ? "gone" : g.look.original_older ? "older" : "there", g.look.error.c_str());
        std::thread worker([] { engine::make(g.engine, g.job); });
        do {
            SDL_Delay(1000);
            const auto s = static_cast<int>((SDL_GetTicks() - begin) / 1000);
            SDL_Log("%4d s  step %d  %3d %%  left %d s  files %d/%d", s, static_cast<int>(g.job.now.load()), static_cast<int>(g.job.part * 100), g.job.seconds_left.load(), g.job.files_done.load(), g.job.files.load());
            if (g.job.data >= 0) {
                SDL_Log("        steps %d.%d %%%s", g.job.data_step.load(), g.job.data.load(), g.job.data_failed ? " failed" : "");
            }
            g.job.cancel = g.job.cancel || (cancel_after > 0 && s >= cancel_after);
        } while (g.job.now != engine::step::done && g.job.now != engine::step::failed);
        worker.join();
        SDL_Log("%s", switch_off_dropped().c_str());
        SDL_Log("%s, problem %d %s", g.job.now == engine::step::done ? "done" : "failed", static_cast<int>(g.job.why), g.job.detail.c_str());
        return g.job.now == engine::step::done ? 0 : 1;
    }

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, pad_script.empty() ? "0" : "1");
    SDL_SetAppMetadata("Ultimate Spider-Man Recompiled", "1.0", "usm.recompiled.launcher");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Launcher", SDL_GetError(), nullptr);
        return 1;
    }
    SDL_Renderer *renderer = nullptr;
    const auto flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (shot.empty() ? 0 : SDL_WINDOW_HIDDEN);
    if (!SDL_CreateWindowAndRenderer("Ultimate Spider-Man Recompiled", width, height, flags, &g_window, &renderer)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Launcher", SDL_GetError(), nullptr);
        return 1;
    }
    SDL_SetWindowMinimumSize(g_window, 960, 540);
#ifndef _WIN32
    if (auto *picture = SDL_LoadPNG((g.folder + "engine/src/icon/launcher.png").c_str()); picture != nullptr) {
        SDL_SetWindowIcon(g_window, picture);
        SDL_DestroySurface(picture);
    }
#endif
    make_starters();
    SDL_SetRenderVSync(renderer, 1);

    look_again();
    ask_for_graphics();
    choose_language();
    if (!language.empty()) {
        constexpr const char *CODES[] = {"en", "fr", "de", "es", "it"};
        const auto it = std::find(std::begin(CODES), std::end(CODES), language);
        g_language = it != std::end(CODES) ? static_cast<int>(it - std::begin(CODES)) : 0;
    }
    g.after_error = !ended.empty();
    if (!ended.empty()) {  // the game had an error and has started us
        note(tr("The game has ended because of an error", "Le jeu s'est arrêté à cause d'une erreur", "Das Spiel wurde wegen eines Fehlers beendet", "El juego ha terminado por un error",
                "Il gioco è terminato per un errore") + " (" + ended + "): userdata/run.log");
        if (const auto names = foreign_names(); g.game.once_more) {
            note(once_more_text(names));
        } else if (!names.empty()) {
            g.note += tr(". Is it a mod? ", ". Est-ce un mod ? ", ". Liegt es an einem Mod? ", ". ¿Es un mod? ", ". È una mod? ") + names;
        }
        g.note_until += 60000;
    } else if (g.ready) {
        if (const auto missing = picture_text(); !missing.empty()) {
            note(missing);
        }
    }
    if (const auto text = incomplete_text(); !text.empty() && ended.empty()) {
        note(text);
        g.note_until += 20000;
    }
    look_at_space();  // the language is known now
    city::load(is_remastered() ? g.folder + "mods" : string{});  // its pictures belong to the mod
    {
        ui::canvas canvas{renderer};
        open(first == "setup" ? page::setup : first == "load" ? page::load : first == "mods" ? page::mods : first == "options" ? page::options : first == "make" ? page::make : first == "ask" ? page::ask : page::main);
        move(down);
        int pictures = 0;
        test_help::virtual_pad test_pad;
        test_help::state_log test_log;
        test_pad.start(pad_script, g.input == g.playstation);
        test_log.open(log_file);
        while (!g.quit) {
            for (SDL_Event e; SDL_PollEvent(&e);) {
                handle(e, renderer);
                g_presses.done(SDL_GetTicks());
            }
            repeat_pad();
            g_presses.done(SDL_GetTicks());
            advance();
            const double now = static_cast<double>(SDL_GetTicks()) / 1000;
            if (!canvas.begin()) {
                SDL_Delay(50);  // minimized
                continue;
            }
            draw(canvas, now);
            canvas.end();
            if (test_log.wanted()) {
                test_log.write(state_text());
            }
            const auto task = test_pad.step();
            if (task == "quit") {
                g.quit = true;
            } else if (!task.empty()) {
                SDL_Surface *picture = SDL_RenderReadPixels(renderer, nullptr);
                SDL_SavePNG(picture, task.c_str() + 5);
                SDL_DestroySurface(picture);
            }
            if (!shot.empty() && city::is_ready() && ++pictures > 60) {
                SDL_Surface *picture = SDL_RenderReadPixels(renderer, nullptr);
                const bool ok = picture != nullptr && SDL_SavePNG(picture, shot.c_str());
                SDL_DestroySurface(picture);
                g.quit = true;
                if (!ok) {
                    SDL_Log("%s", SDL_GetError());
                }
            }
            SDL_RenderPresent(renderer);
        }
        city::unload();
    }
    if (g.graphics_worker.joinable()) {
        g.graphics_worker.join();
    }
    g.add.cancel = true;
    if (g.adder.joinable()) {
        g.adder.join();
    }
    g.job.cancel = true;  // however the window was closed, nothing goes on unseen
    if (g.worker.joinable()) {
        g.worker.join();
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(g_window);
    SDL_Quit();
    return 0;
}
