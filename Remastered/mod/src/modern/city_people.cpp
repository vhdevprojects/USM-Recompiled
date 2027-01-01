#include "city_people.h"

#include "key_names.h"

#include "arena.h"
#include "carnage.h"
#include "city_gestures.h"
#include "city_phone.h"
#include "city_voices.h"
#include "controller.h"
#include "controller_ini.h"
#include "focus.h"
#include "menu_shared.h"
#include "pad_names.h"
#include "people_walk.h"
#include "settings_reload.h"
#include "language.h"
#include "look_temporal.h"
#include "photo.h"
#include "rich_text.h"
#include "side_jobs.h"
#include "test_copy.h"
#include "travel.h"
#include "ui_canvas.h"

#include "utility.h"
#include "variable.h"

#include <d3d9.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

// How the game does it: "points of interest" (crimes, fights, Venom) stand in a list. The pedestrian node of the AI picks
// one of them, the state graph ped_react_real then runs, points, cheers or looks. Here every person can get a point of its
// own, but only while the list has none for it, so everything the game wants comes first. The gestures the game has no
// animation for are put on top of the finished pose, see city_pose.h.
//
// Why people ran from Spider-Man in the original: his own script (ultimate_spiderman, im_dangerous) hangs a point of the
// kind "run away", 15 m, on himself with every signal ATTACK, also for a punch into the air. It stays for 6 seconds and one
// or two more for each further blow, without a limit, and goes wherever he goes. On top of that a point whose figure is gone
// is never removed (0x006C47E0 asks twice for the same): Venom leaves a circle of 35 m where he appeared. See advance_points.
namespace {

using city_pose::gesture_id;
using city_pose::vec;

constexpr const char *SECTION = "People";

struct config_t {
    bool log = false;
    float frequency = 1;
    int most = 7;
    bool pictures = true;
    bool panic = true;
    bool organic = true;     // Spider-Man is no reason to run
    bool panic_log = false;
    int test_walk = 0;
    bool interact = true;
    bool bubbles = true;
    float bubble_gap = 5;
    bool smooth = true;     // movement of the passers-by, see people_walk.h
    int keys[3]{};
    std::string pads[3];
    int test_key = 0;
    bool test_tour = false;
    bool test_props = false;
    int test_view = 0;
} g_cfg;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [People] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double precise(float value) { return static_cast<double>(value); }

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename Result, typename... Args>
Result tcall(uint32_t address, uint32_t self, Args... args)
{
    return reinterpret_cast<Result(__fastcall *)(uint32_t, uint32_t, Args...)>(address)(self, 0, args...);
}

template <typename Result, typename... Args>
Result ccall(uint32_t address, Args... args)
{
    return reinterpret_cast<Result(__cdecl *)(Args...)>(address)(args...);
}

uint32_t g_seed = 1;

float random01()
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return static_cast<float>(g_seed >> 8) / 16777216.0f;
}

float random_in(float low, float high) { return low + (high - low) * random01(); }

// ---------------------------------------------------------------------------------------------
// Access to the game

uint32_t world() { return mem<uint32_t>(0x0095C770); }
uint32_t hero() { return world() != 0 ? mem<uint32_t>(world() + 0x230) : 0; }
uint32_t controller() { return hero() != 0 ? mem<uint32_t>(hero() + 0x8C) : 0; }

enum hero_type { SPIDER = 1, VENOM = 2, PARKER = 3 };                                         // controller +0x420
enum loco_mode { RUNNING = 1, CRAWLING = 2, SWINGING = 3, FALLING = 5, JUMPING = 6, ZIP = 9 };  // controller +0x0C

struct place {
    city_pose::rotation axes;
    vec at;
};

bool place_of(uint32_t entity, place &out)
{
    if (entity == 0) {
        return false;
    }
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    const auto *m = mem<const float *>(entity + 0x14);
    if (m == nullptr) {
        return false;
    }
    out.axes = {{{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}}};
    out.at = {m[12], m[13], m[14]};
    return true;
}

vec to_world(const place &p, vec v) { return v * p.axes + p.at; }
vec to_local(const place &p, vec v) { return (v - p.at) * city_pose::inverse(p.axes); }

// Turns the figure to a direction and moves it a little, both at most by the given amounts
void nudge(uint32_t entity, float yaw_to, float most_yaw, vec step)
{
    place p;
    if (!place_of(entity, p) || std::abs(p.axes.r[1].y) < 0.9f) {
        return;
    }
    const vec f = p.axes.r[2];
    float turn = std::remainder(yaw_to - std::atan2(f.x, f.z), 2 * city_pose::PI);
    turn = std::clamp(turn, -most_yaw, most_yaw);
    const auto r = p.axes * city_pose::about({0, 1, 0}, turn);
    const vec at = p.at + step;
    const auto *old = mem<const float *>(entity + 0x14);
    alignas(16) float m[16];
    std::copy_n(old, 16, m);
    for (int i = 0; i < 3; ++i) {
        m[i * 4] = r.r[i].x, m[i * 4 + 1] = r.r[i].y, m[i * 4 + 2] = r.r[i].z;
    }
    m[12] = at.x, m[13] = at.y, m[14] = at.z;
    tcall<void>(0x0048C5C0, entity, static_cast<const float *>(m));
}

float yaw_of(vec direction) { return std::atan2(direction.x, direction.z); }

bool mission_active()
{
    const auto manager = mem<uint32_t>(0x00968518);
    if (manager == 0) {
        return false;
    }
    if (const auto script = mem<uint32_t>(manager + 0x40); script != 0) {
        const auto *name = mem<const char *>(script + 8);
        return name == nullptr || !city_voices::is_street_scene(name);
    }
    return mem<uint32_t>(manager + 0x3C) != 0;
}

bool in_play()
{
    const auto game = mem<uint32_t>(0x009682E0);
    if (game == 0 || !mem<bool>(game + 0x168) || controller() == 0) {
        return false;
    }
    for (const uint32_t flag : {0x16Cu, 0x16Du, 0x172u, 0x161u, 0x162u, 0x164u, 0x165u, 0x166u, 0x167u}) {
        if (mem<bool>(game + flag)) {
            return false;
        }
    }
    const auto last = mem<uint32_t>(game + 0x74);
    return last != 0 && last != mem<uint32_t>(game + 0x70) && !photo_is_active() && !travel_covered() && !arena::is_session();
}

bool hit_between(vec from, vec to, vec &point)
{
    const auto a = mem<uint32_t>(0x00960070), b = mem<uint32_t>(0x00960064);
    if (a == 0 || b == 0) {
        return false;
    }
    vec normal;
    uint32_t region = 0, entity = 0, box = 0;
    return ccall<bool>(0x005C4DD0, &from, &to, a, b, &point, &normal, &region, &entity, &box, false);
}

bool wall_between(vec from, vec to)
{
    vec point;
    return hit_between(from, to, point);
}

// ---------------------------------------------------------------------------------------------
// Persons

struct point_of_interest {  // as in the list at 0x0096CA1C
    float position[3];
    int type;
    float weight;
    int slot;
    float radius;
    uint32_t entity;
};
static_assert(sizeof(point_of_interest) == 0x20);

// Answers of the state select_poi_reaction (0x006ED5A0)
enum message { MSG_WAIT = 0x3B, MSG_POINT = 0x3C, MSG_SPOT = 0x3D, MSG_CHEER = 0x40, MSG_NONE = 0x4B };

enum class phase { calm, delayed, turning, acting, taken, fleeing };

struct person_t {
    uint32_t spawner = 0;
    uint32_t actor = 0;
    uint32_t id = 0;
    point_of_interest point{};
    phase now = phase::calm;
    bool wanted = false;    // gets the point above
    bool answered = false;  // the state graph has taken it up
    int restart = 0;        // steps without a point, so that another reaction can begin
    bool woman = false;
    bool foreign = false;   // the game has something for this person
    bool fear = false;      // ... to run from
    float health = -1;      // of the game
    bool hurt = false;      // has just lost some
    bool dodged = false;    // jumps out of the way
    float dodge_from = -100;  // when it was decided whether the person jumps out of the way of a fast Spider-Man
    bool dodge_wanted = false;
    bool back = false;      // may step back, nothing is behind
    bool rolled = false;    // had its chance during this visit of the hero
    bool more = false;      // a second gesture follows
    float time = 0;         // in this phase
    float delay = 0;
    float rest = 0;         // seconds until the next reaction
    int base = MSG_WAIT;
    float seconds = 0;      // for the animations of the game
    vec at;
    vec forward{0, 0, 1};
    float speed = 0;
    vec head;
    float head_time = -10;

    bool look_away = false;
    vec look;

    gesture_id gesture = city_pose::NO_GESTURE;
    city_pose::gesture_input input;
    bool stop = false;      // breaks off
    int flashes = 0;
    int last = -1;

    std::string words;
    float words_time = 0;
    float words_length = 0;
    bool hidden = false;    // behind a wall
};

constexpr int LIMIT = 96;
person_t g_people[LIMIT];
int g_used = 0;
uint32_t g_next_id = 1;

struct phone_t {
    vec middle, up, right, out;
    float size = 1;
    int look = 0;
    uint32_t who = 0;
    float time = -10;
};

struct flash_t {
    vec at;
    float time = -10;
};

struct state_t {
    bool playing = false;
    float now = 0;  // own clock, stands still with the world
    float world_time = 0;
    vec hero_at, hero_speed, hero_step;
    float hero_yaw = 0;
    bool hero_known = false;
    int mode = 0;
    float air = 0;        // seconds without ground
    float still = 0;      // seconds standing
    bool mission = false;
    float crime_over = -100;
    float next_bubble = 0;
    int active = 0;
    phone_t phones[16];
    flash_t flashes[8];
    int next_flash = 0;
    vec hero_head;
    bool hero_fits = false;
    bool blocked = false;  // by another module

    float fall = 0;           // highest speed downwards since the last ground
    float next_small = 0;     // the next one who may notice the hero
    float next_startle = 0;
    float next_applause = 0;
    bool danger = false;      // something to run from is close to the hero
    float fight = 0;          // seconds of a fight near him
    float fight_seen = -100;
} g;

person_t *find_spawner(uint32_t spawner)
{
    for (int i = 0; i < g_used; ++i) {
        if (g_people[i].spawner == spawner) {
            return &g_people[i];
        }
    }
    return nullptr;
}

person_t *find_id(uint32_t id)
{
    for (int i = 0; id != 0 && i < g_used; ++i) {
        if (g_people[i].id == id && g_people[i].spawner != 0) {
            return &g_people[i];
        }
    }
    return nullptr;
}

bool is_own(uint32_t point)
{
    const auto first = reinterpret_cast<uint32_t>(g_people);
    return point >= first && point < first + sizeof(g_people);
}

void calm_down(person_t &p, float rest)
{
    p.now = phase::calm;
    p.wanted = p.answered = p.more = p.look_away = p.back = false;
    p.restart = 0;
    p.point.type = 4;
    p.stop = p.gesture != city_pose::NO_GESTURE;
    p.rest = std::max(p.rest, rest);
}

// Stands and waits until further notice
void hold_person(person_t &p)
{
    if (!(p.wanted && p.answered && p.base == MSG_WAIT)) {
        p.restart = p.wanted && (p.answered || p.now == phase::fleeing) ? 4 : 0;
        p.answered = false;
    }
    p.now = phase::taken;
    p.point.type = 4;
    p.time = 0;
    p.base = MSG_WAIT;
    p.wanted = true;
    p.more = false;
}

// The phone exists only as long as the hand that holds it: with every other pose it would hang in the air
void forget_phone(uint32_t who)
{
    for (auto &phone : g.phones) {
        if (phone.who == who) {
            phone.time = -10;
        }
    }
}

void start_gesture(person_t &p, gesture_id id, float length)
{
    forget_phone(p.id);
    p.gesture = id;
    p.input = {};
    p.input.woman = p.woman;
    p.input.variant = random01();
    p.input.length = city_pose::good_length(id, p.woman, length);
    p.stop = false;
    p.flashes = 0;
}

// ---------------------------------------------------------------------------------------------
// Words. Everything short: it has to be read while swinging past.

using language::phrase;

constexpr phrase SEEN[] = {
    words<"Look! Spider-Man!", "Regardez ! Spider-Man !", "Schaut mal! Spider-Man!", "¡Mira! ¡Spider-Man!", "Guarda! Spider-Man!">,
    words<"Go, Spidey, go!", "Vas-y, Spidey !", "Los, Spidey, los!", "¡Vamos, Spidey!", "Vai, Spidey!">,
    words<"It's really him!", "C'est vraiment lui !", "Er ist es wirklich!", "¡Es él de verdad!", "È proprio lui!">,
    words<"Hey, web-head!", "Hé, tête de toile !", "Hey, Netzkopf!", "¡Eh, cabeza de red!", "Ehi, testa di ragnatela!">,
    words<"My kid will freak out!", "Mon fils va adorer !", "Mein Kind flippt aus!", "¡Mi hijo va a alucinar!", "Mio figlio impazzirà!">,
    words<"Best city in the world!", "La meilleure ville du monde !", "Beste Stadt der Welt!", "¡La mejor ciudad del mundo!", "La città più bella del mondo!">,
    words<"How does he do that?", "Comment il fait ça ?", "Wie macht er das bloß?", "¿Cómo hace eso?", "Ma come fa?">,
    words<"Cab's faster, pal!", "Le taxi va plus vite !", "Taxi ist schneller!", "¡En taxi se llega antes!", "In taxi si fa prima!">,
    words<"Queens loves you!", "Le Queens t'adore !", "Queens liebt dich!", "¡Queens te quiere!", "Il Queens ti ama!">,
    words<"Nice suit!", "Joli costume !", "Schicker Anzug!", "¡Bonito traje!", "Bel costume!">,
};
constexpr phrase PHOTO[] = {
    words<"Hold still!", "Ne bouge plus !", "Halt mal still!", "¡No te muevas!", "Fermo così!">,
    words<"Got it!", "Je l'ai !", "Hab ihn!", "¡Lo tengo!", "Preso!">,
    words<"Nobody will believe this!", "Personne ne va me croire !", "Das glaubt mir keiner!", "¡No me lo va a creer nadie!", "Non ci crederà nessuno!">,
    words<"Smile, Spidey!", "Souris, Spidey !", "Lächeln, Spidey!", "¡Sonríe, Spidey!", "Sorridi, Spidey!">,
};
constexpr phrase GRATEFUL[] = {
    words<"Thank you, Spider-Man!", "Merci, Spider-Man !", "Danke, Spider-Man!", "¡Gracias, Spider-Man!", "Grazie, Spider-Man!">,
    words<"You saved us!", "Tu nous as sauvés !", "Du hast uns gerettet!", "¡Nos has salvado!", "Ci hai salvati!">,
    words<"That'll teach them!", "Bien fait pour eux !", "Das wird ihnen eine Lehre sein!", "¡Así aprenderán!", "Così imparano!">,
    words<"The Bugle is wrong about you!", "Le Bugle se trompe !", "Der Bugle liegt falsch!", "¡El Bugle se equivoca contigo!", "Il Bugle si sbaglia su di te!">,
};
constexpr phrase GREETING[] = {
    words<"Hi, Spidey!", "Salut, Spidey !", "Hi, Spidey!", "¡Hola, Spidey!", "Ciao, Spidey!">,
    words<"He waved at me!", "Il m'a salué !", "Er hat mir gewunken!", "¡Me ha saludado!", "Mi ha salutato!">,
    words<"Keep it up!", "Continue comme ça !", "Mach weiter so!", "¡Sigue así!", "Continua così!">,
};
constexpr phrase FIVE[] = {
    words<"Yes! High five!", "Ouais ! Tope là !", "Ja! Schlag ein!", "¡Sí! ¡Choca esos cinco!", "Sì! Batti il cinque!">,
    words<"I'm never washing this hand!", "Je ne me laverai plus la main !", "Die Hand wasche ich nie wieder!", "¡No me lavo más esta mano!", "Non mi lavo più la mano!">,
    words<"Awesome!", "Trop fort !", "Der Hammer!", "¡Genial!", "Fantastico!">,
};
constexpr phrase SELFIES[] = {
    words<"Say cheese!", "Dis cheese !", "Bitte lächeln!", "¡Di patata!", "Di' cheese!">,
    words<"New profile picture!", "Nouvelle photo de profil !", "Neues Profilbild!", "¡Nueva foto de perfil!", "Nuova foto del profilo!">,
    words<"Best day ever!", "Le plus beau jour de ma vie !", "Bester Tag aller Zeiten!", "¡El mejor día de mi vida!", "Il giorno più bello!">,
};
constexpr phrase TERROR[] = {
    words<"RUN!", "FUYEZ !", "LAUFT!", "¡CORRED!", "SCAPPATE!">,
    words<"MONSTER!", "UN MONSTRE !", "EIN MONSTER!", "¡UN MONSTRUO!", "UN MOSTRO!">,
    words<"It's gonna eat us!", "Il va nous manger !", "Es frisst uns!", "¡Nos va a comer!", "Ci mangerà!">,
    words<"HELP!", "AU SECOURS !", "HILFE!", "¡SOCORRO!", "AIUTO!">,
    words<"Where is Spider-Man?!", "Où est Spider-Man ?!", "Wo ist Spider-Man?!", "¿¡Dónde está Spider-Man!?", "Dov'è Spider-Man?!">,
    words<"Oh no, not again!", "Oh non, encore !", "Nicht schon wieder!", "¡Otra vez no!", "Oh no, di nuovo!">,
};

constexpr phrase CASUAL[] = {
    words<"Morning, Spidey.", "Bonjour, Spidey.", "Morgen, Spidey.", "Buenas, Spidey.", "Buongiorno, Spidey.">,
    words<"Huh. Spider-Man.", "Tiens. Spider-Man.", "Ach. Spider-Man.", "Vaya. Spider-Man.", "Toh. Spider-Man.">,
    words<"Out of webs?", "Plus de toile ?", "Netze alle?", "¿Sin redes?", "Finite le ragnatele?">,
    words<"He's shorter than I thought.", "Je le croyais plus grand.", "Den hab ich mir größer vorgestellt.", "Lo imaginaba más alto.", "Lo credevo più alto.">,
    words<"Only in New York.", "Y a qu'à New York.", "Nur in New York.", "Solo en Nueva York.", "Solo a New York.">,
    words<"Hey, Spidey!", "Hé, Spidey !", "Hey, Spidey!", "¡Eh, Spidey!", "Ehi, Spidey!">,
};
constexpr phrase STARTLED[] = {
    words<"Whoa!", "Ouah !", "Huch!", "¡Uy!", "Ehi!">,
    words<"You scared me!", "Tu m'as fait peur !", "Hast du mich erschreckt!", "¡Qué susto!", "Che spavento!">,
    words<"Hey, watch it!", "Hé, attention !", "Hey, pass doch auf!", "¡Eh, cuidado!", "Ehi, attento!">,
    words<"Give a guy some warning!", "Préviens, la prochaine fois !", "Sag doch vorher was!", "¡Avisa la próxima vez!", "Avvisa, la prossima volta!">,
};

template <size_t N>
const char *any_of(const phrase (&list)[N])
{
    static size_t s_last = N;
    size_t i = static_cast<size_t>(random01() * static_cast<float>(N));
    i = std::min(i, N - 1);
    if (i == s_last) {
        i = (i + 1) % N;
    }
    s_last = i;
    return list[i].get();
}

void speak(person_t &p, const char *text, float seconds)
{
    p.words = text;
    p.words_time = 0;
    p.words_length = seconds;
    g.next_bubble = g.now + g_cfg.bubble_gap * random_in(0.7f, 1.5f);
    p.hidden = wall_between(g.hero_at + vec{0, 0.6f, 0}, p.at + vec{0, 0.6f, 0});
}

void maybe_speak(person_t &p, const char *(*choose)(), float chance)
{
    if (g_cfg.bubbles && g.now >= g.next_bubble && random01() < chance && length(p.at - g.hero_at) < 24) {
        speak(p, choose(), 2.4f + random01());
    }
}

// ---------------------------------------------------------------------------------------------
// Reactions

struct reaction_t {
    const char *name;
    gesture_id gesture;  // NO_GESTURE: animation of the game
    int base;
    float seconds;
};

enum reaction_id { R_WAVE, R_BIG, R_SMALL, R_FIST, R_THANKS, R_PICTURE, R_CHEER, R_POINT, R_SPOT, R_CALM, R_FRIGHT, R_HEAD, R_WATCH, R_STARTLE, R_COUNT };

constexpr reaction_t REACTIONS[R_COUNT] = {
    {"wave", city_pose::WAVE, MSG_WAIT, 2.6f},         {"big wave", city_pose::BIG_WAVE, MSG_WAIT, 3.0f},
    {"small wave", city_pose::SMALL_WAVE, MSG_WAIT, 2.4f}, {"fist", city_pose::FIST, MSG_WAIT, 2.0f},
    {"thanks", city_pose::THANKS, MSG_WAIT, 1.8f},     {"picture", city_pose::PICTURE, MSG_WAIT, 4.2f},
    {"cheer", city_pose::NO_GESTURE, MSG_CHEER, 3.4f}, {"point", city_pose::NO_GESTURE, MSG_POINT, 3.6f},
    {"spot", city_pose::NO_GESTURE, MSG_SPOT, 3.0f},   {"calm", city_pose::CALM, MSG_WAIT, 4.0f},
    {"fright", city_pose::FRIGHT, MSG_WAIT, 5.8f},     {"hands on head", city_pose::HEAD, MSG_WAIT, 4.3f},
    {"stop and look", city_pose::LOOK, MSG_WAIT, 4.0f}, {"startled", city_pose::CALM, MSG_WAIT, 1.7f},
};

const char *say_seen() { return any_of(SEEN); }
const char *say_photo() { return any_of(PHOTO); }
const char *say_grateful() { return any_of(GRATEFUL); }
const char *say_terror() { return any_of(TERROR); }
const char *say_casual() { return any_of(CASUAL); }
const char *say_startled() { return any_of(STARTLED); }

// ---------------------------------------------------------------------------------------------
// Who runs, and from what. Counted per minute, for [People] PanicLog.

enum reason_id { BY_HERO, BY_ATTACK, BY_ENEMY, BY_PLACE, BY_LEFTOVER, BY_WITNESS, BY_DODGE, REASON_COUNT };
constexpr const char *REASONS[REASON_COUNT] = {"hero himself", "attack of Spider-Man", "enemy or effect", "place set by a script",
                                               "leftover of a gone figure", "somebody was hurt", "jumped aside"};
constexpr const char *HERO_NAMES[] = {"Spider-Man", "Venom", "Carnage", "Peter Parker"};
constexpr int HEROES = static_cast<int>(std::size(HERO_NAMES));

struct tally_t {
    int panic[HEROES][REASON_COUNT]{};
    float seconds[HEROES]{};
    int reactions[R_COUNT]{};
    int looks = 0, ignored = 0, words = 0;
    int calm_attacks = 0;  // signals ATTACK of Spider-Man that frightened nobody
};
tally_t g_minute, g_total;
float g_minute_time = 0;

int hero_index()
{
    return controller() == 0 ? 0 : carnage::is_active() ? 2 : mem<int>(controller() + 0x420) == VENOM ? 1 : mem<int>(controller() + 0x420) == PARKER ? 3 : 0;
}

void note_panic(const person_t &p, reason_id why, const char *detail)
{
    const int who = hero_index();
    ++g_minute.panic[who][why];
    ++g_total.panic[who][why];
    if (g_cfg.panic_log) {
        log_line("panic: person %u, %s%s%s, hero %s, %.0f m away, hero %.1f m/s", p.id, REASONS[why], detail[0] != 0 ? ": " : "", detail, HERO_NAMES[who],
                 precise(length(p.at - g.hero_at)), precise(length(g.hero_speed)));
    }
}

void write_tally(const tally_t &t, const char *name)
{
    for (int h = 0; h < HEROES; ++h) {
        if (t.seconds[h] < 1) {
            continue;
        }
        const auto &n = t.panic[h];
        const int ran = n[BY_HERO] + n[BY_ATTACK] + n[BY_ENEMY] + n[BY_PLACE] + n[BY_LEFTOVER] + n[BY_WITNESS];
        log_line("%s, %s %.0f s: %d ran (hero %d, attack %d, enemy %d, place %d, leftover %d, hurt %d), %d jumped aside, people around %d", name, HERO_NAMES[h],
                 precise(t.seconds[h]), ran, n[BY_HERO], n[BY_ATTACK], n[BY_ENEMY], n[BY_PLACE], n[BY_LEFTOVER], n[BY_WITNESS], n[BY_DODGE], g_used);
    }
    const auto &r = t.reactions;
    log_line("%s: went on %d, turned the head %d, spoke %d, stopped to look %d, waved %d, cheered or pointed %d, pictures %d, startled %d, attacks that frightened nobody %d",
             name, t.ignored, t.looks, t.words, r[R_WATCH], r[R_WAVE] + r[R_BIG] + r[R_SMALL],
             r[R_FIST] + r[R_CHEER] + r[R_POINT] + r[R_SPOT] + r[R_THANKS], r[R_PICTURE], r[R_STARTLE], t.calm_attacks);
}

void advance_tally(float dt)
{
    const int who = hero_index();
    g_minute.seconds[who] += dt;
    g_total.seconds[who] += dt;
    if ((g_minute_time += dt) >= 60) {
        if (g_cfg.panic_log) {
            write_tally(g_minute, "last minute");
        }
        g_minute = {};
        g_minute_time = 0;
    }
}

void react(person_t &p, int reaction, float delay)
{
    const auto &r = REACTIONS[reaction];
    p.now = phase::delayed;
    p.time = 0;
    p.delay = delay;
    p.base = r.base;
    p.seconds = r.seconds * random_in(0.9f, 1.25f);
    p.last = reaction;
    p.answered = false;
    p.point.type = 4;
    ++g_minute.reactions[reaction];
    ++g_total.reactions[reaction];
    p.more = r.gesture != city_pose::NO_GESTURE && random01() < 0.35f;
    if (g_cfg.log) {
        log_line("person %u: %s in %.1f s, %.0f m away", p.id, r.name, precise(delay), precise(length(p.at - g.hero_at)));
    }
}

int choose_reaction(const person_t &p, bool grateful)
{
    const bool high = g.hero_at.y - p.at.y > 5;
    //                        wave big small fist thanks picture cheer point spot
    static constexpr float LOW[] = {25, 11, 12, 8, 0, 22, 14, 2, 6};
    static constexpr float HIGH[] = {13, 15, 2, 9, 0, 22, 15, 18, 6};
    static constexpr float GLAD[] = {16, 16, 3, 14, 22, 8, 21, 0, 0};
    const float *weights = grateful ? GLAD : high ? HIGH : LOW;
    float value[9];
    float sum = 0;
    for (int i = 0; i < 9; ++i) {
        value[i] = weights[i];
        if (i == p.last || (i == R_PICTURE && !g_cfg.pictures)) {
            value[i] = 0;
        }
        for (int k = 0; k < g_used; ++k) {  // not everybody around the same
            if (g_people[k].now != phase::calm && g_people[k].last == i && &g_people[k] != &p) {
                value[i] *= 0.4f;
            }
        }
        sum += value[i];
    }
    float left = random01() * sum;
    for (int i = 0; i < 9; ++i) {
        left -= value[i];
        if (left <= 0 && value[i] > 0) {
            return i;
        }
    }
    return R_WAVE;
}

bool can_react(const person_t &p)
{
    return p.actor != 0 && p.now == phase::calm && p.gesture == city_pose::NO_GESTURE && !p.foreign && p.rest <= 0;
}

void crowd_reacts(float radius, float chance, bool grateful)
{
    for (int i = 0; i < g_used && g.active < g_cfg.most; ++i) {
        auto &p = g_people[i];
        const float distance = length(p.at - g.hero_at);
        if (can_react(p) && distance < radius && random01() < chance * g_cfg.frequency) {
            react(p, choose_reaction(p, grateful), 0.15f + distance * 0.03f + random01() * 1.1f);
            ++g.active;
        }
    }
}

// The hero has no controller for a moment while his figure changes (costume page, Peter Parker)
int hero_kind()
{
    const auto keys = controller();
    return keys != 0 ? mem<int>(keys + 0x420) : 0;
}

bool villain() { return hero_kind() == VENOM || carnage::is_active(); }
bool spider() { return !villain() && hero_kind() == SPIDER; }

// Runs from a place for a while: the own point becomes one of the kind "run away"
void start_fleeing(person_t &p, vec from, float seconds, const char *detail)
{
    p.restart = p.wanted ? 4 : 0;
    p.now = phase::fleeing;
    p.time = 0;
    p.seconds = seconds;
    p.base = MSG_NONE;
    p.point.type = 1;
    p.wanted = true;
    p.answered = p.more = p.back = false;
    p.look_away = true;
    p.look = from;
    p.stop = p.gesture != city_pose::NO_GESTURE;
    note_panic(p, BY_WITNESS, detail);
}

// One step back with raised hands, at once, then calm again
// Test walk in a test copy: pictures of this person during its reaction
struct {
    uint32_t id = 0;
    const char *what = "";
    float time = 0;
    int shots = 0, count = 0;
} g_closeup;

void show_closeup(const person_t &p, const char *what)
{
    auto &c = g_closeup;
    if (g_cfg.test_walk > 0 && test_copy_active() && c.id == 0 && c.count < 12 && length(p.at - g.hero_at) < 9) {
        c.id = p.id;
        c.what = what;
        c.time = 0;
        c.shots = 0;
        ++c.count;
    }
}

void startle(person_t &p)
{
    show_closeup(p, "startle");
    react(p, R_STARTLE, 0);
    p.now = phase::turning;
    p.wanted = true;
    p.more = random01() < 0.5f;
    vec away = p.at - g.hero_at;
    away.y = 0;
    p.back = !wall_between(p.at + vec{0, -0.4f, 0}, p.at + vec{0, -0.4f, 0} + unit(away, p.forward) * 1.1f);
    start_gesture(p, REACTIONS[R_STARTLE].gesture, p.seconds);
    p.seconds = p.input.length;
    maybe_speak(p, say_startled, 0.5f);
    g.next_startle = g.now + random_in(1.5f, 4);
}

vec look_goal(const person_t &p) { return p.look_away ? p.look : g.hero_at; }

bool faces(const person_t &p, vec goal, float cosine)
{
    vec d = goal - p.at;
    d.y = 0;
    vec f = p.forward;
    f.y = 0;
    return dot(unit(d), unit(f)) > cosine;
}

void advance_person(person_t &p, float dt)
{
    p.rest -= dt;
    p.time += dt;
    if (!p.words.empty() && (p.words_time += dt) > p.words_length) {
        p.words.clear();
    }

    if (p.gesture != city_pose::NO_GESTURE) {
        p.input.time += dt;
        p.input.fade = std::clamp(p.input.fade + (p.stop ? -dt * 5 : dt * 5), 0.0f, 1.0f);
        if (p.input.time >= p.input.length || (p.stop && p.input.fade <= 0)) {
            p.gesture = city_pose::NO_GESTURE;
        }
    }

    const vec goal = look_goal(p);
    p.point.position[0] = goal.x;
    p.point.position[1] = goal.y;
    p.point.position[2] = goal.z;

    if (p.back && p.gesture == city_pose::CALM && p.input.time < 0.45f) {
        vec away = p.at - g.hero_at;
        away.y = 0;
        if (length(away) < 6) {
            nudge(p.actor, yaw_of(away * -1), 7 * dt, unit(away, p.forward) * (1.4f * dt));
        }
    }

    if (p.foreign && p.now != phase::calm) {
        calm_down(p, 8);
        return;
    }

    switch (p.now) {
    case phase::delayed:
        if (p.time >= p.delay) {
            p.now = phase::turning;
            p.time = 0;
            p.wanted = true;
        }
        break;

    case phase::turning:
        if (p.answered && (faces(p, goal, 0.8f) || p.time > 1.2f)) {
            p.now = phase::acting;
            p.time = 0;
            const auto &r = REACTIONS[p.last];
            if (p.last == R_STARTLE) {  // began at once
                p.time = p.input.time;
                break;
            }
            if (r.gesture != city_pose::NO_GESTURE) {
                start_gesture(p, r.gesture, p.seconds);
                p.seconds = p.input.length;
            }
            if (spider() && city_voices::sees_hero(p.actor, p.woman, length(p.at - g.hero_at))) {
                break;  // not also a bubble, they never say the same
            }
            maybe_speak(p, p.last == R_PICTURE ? say_photo : g.now - g.crime_over < 12 ? say_grateful : say_seen, 0.55f);
        } else if (p.time > 3) {
            calm_down(p, 6);  // stands in the way of a car, plays another animation ...
        }
        break;

    case phase::acting:
        if (p.time >= p.seconds) {
            if (p.more && length(p.at - g.hero_at) < 30) {
                p.more = false;
                const int old = p.last;
                int next = choose_reaction(p, false);
                if (REACTIONS[next].gesture == city_pose::NO_GESTURE) {
                    next = old == R_WAVE ? R_SMALL : R_WAVE;
                }
                p.last = next;
                p.seconds = REACTIONS[next].seconds;
                p.time = 0;
                start_gesture(p, REACTIONS[next].gesture, p.seconds);
                p.seconds = p.input.length;
            } else {
                calm_down(p, random_in(22, 55));
            }
        }
        break;

    case phase::fleeing:
        if (p.time >= p.seconds) {
            calm_down(p, random_in(15, 30));
        }
        break;

    default:
        break;
    }
}

// Persons that run from Venom or Carnage: the game lets them run, some hold their hands over the head or stand rooted
void advance_panic(person_t &p, float dt)
{
    if (!g_cfg.panic || !p.fear || p.gesture != city_pose::NO_GESTURE || p.rest > 0 || length(p.at - g.hero_at) > 32) {
        return;
    }
    p.rest = random_in(2.5f, 6);
    const float dice = random01();
    if (p.speed > 1.5f) {
        if (dice < 0.4f) {
            start_gesture(p, city_pose::HEAD, random_in(2.5f, 4.5f));
        }
    } else if (dice < 0.75f) {
        start_gesture(p, dice < 0.3f ? city_pose::HEAD : dice < 0.6f ? city_pose::FRIGHT : city_pose::CALM, random_in(3, 5));
    }
    maybe_speak(p, say_terror, 0.4f);
    (void)dt;
}

// ---------------------------------------------------------------------------------------------
// Hero and person together

enum duo_kind { GREET, HIGH_FIVE, SELFIE, DUO_COUNT };

struct duo_t {
    bool active = false;
    duo_kind kind = GREET;
    uint32_t who = 0;
    bool running = false;  // gestures have begun
    bool spoke = false;
    float time = 0;
    float length = 0;
    float wait = 0;
    vec person_to, hero_to;
    float person_yaw = 0, hero_yaw = 0;
    vec meet;

    gesture_id hero_gesture = city_pose::NO_GESTURE;
    city_pose::gesture_input hero_input;
    bool hero_stop = false;
} g_duo;

uint32_t g_candidate = 0;
float g_hint = 0;  // visibility

bool window_is_active()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

void end_duo(bool broken)
{
    if (!g_duo.active) {
        return;
    }
    if (auto *p = find_id(g_duo.who)) {
        calm_down(*p, broken ? 5 : 40);
        p->stop = broken && p->gesture != city_pose::NO_GESTURE;
    }
    g_duo.active = false;
    g_duo.hero_stop = broken;
    if (g_cfg.log) {
        log_line("together: %s after %.1f s", broken ? "broken off" : "finished", precise(g_duo.time));
    }
}

vec right_of(vec f) { return {f.z, 0, -f.x}; }

bool begin_duo(person_t &p, duo_kind kind)
{
    vec d = g.hero_at - p.at;
    d.y = 0;
    const float distance = length(d);
    if (distance < 0.2f || distance > 3.2f || std::abs(g.hero_at.y - p.at.y) > 0.9f) {
        return false;
    }
    d = d * (1 / distance);
    g_duo = {};
    g_duo.active = true;
    g_duo.kind = kind;
    g_duo.who = p.id;

    float apart = distance;
    if (kind == HIGH_FIVE) {
        // The right shoulders stand opposite each other
        constexpr float AHEAD = 1.0f, ASIDE = 0.34f;
        apart = std::sqrt(AHEAD * AHEAD + ASIDE * ASIDE);
        const vec f = d * (AHEAD / apart) - right_of(d) * (ASIDE / apart);
        g_duo.person_yaw = yaw_of(f);
        g_duo.hero_yaw = yaw_of(f * -1);
    } else if (kind == SELFIE) {
        apart = 0.64f;
        const vec f = right_of(d);  // the hero stands to the left of the person
        g_duo.person_yaw = g_duo.hero_yaw = yaw_of(f);
    } else {
        g_duo.person_yaw = yaw_of(d);
        g_duo.hero_yaw = yaw_of(d * -1);
        apart = std::max(distance, 1.1f);
    }
    const float move = distance - apart;
    g_duo.person_to = p.at + d * (move * 0.5f);
    g_duo.hero_to = g.hero_at - d * (move * 0.5f);
    g_duo.hero_to.y = g.hero_at.y;

    hold_person(p);
    p.stop = p.gesture != city_pose::NO_GESTURE;
    p.look_away = true;
    p.look = g_duo.person_to + vec{std::sin(g_duo.person_yaw), 0, std::cos(g_duo.person_yaw)} * 10;
    if (g_cfg.log) {
        log_line("together: %s with person %u, %.1f m", kind == GREET ? "greet" : kind == SELFIE ? "selfie" : "high five", p.id, precise(distance));
    }
    return true;
}

void run_duo_gestures(person_t &p)
{
    constexpr float LENGTHS[] = {2.6f, 1.75f, 3.6f};
    g_duo.running = true;
    g_duo.time = 0;
    g_duo.hero_input = {};
    g_duo.hero_stop = false;
    switch (g_duo.kind) {
    case HIGH_FIVE:
        g_duo.hero_gesture = city_pose::HERO_FIVE;
        start_gesture(p, city_pose::HIGH_FIVE, LENGTHS[HIGH_FIVE]);
        break;
    case SELFIE:
        g_duo.hero_gesture = city_pose::HERO_SELFIE;
        start_gesture(p, city_pose::SELFIE, LENGTHS[SELFIE]);
        p.input.variant = random01() < 0.5f ? 1.0f : 0.0f;
        g_duo.hero_input.left_handed = true;
        break;
    default:
        g_duo.hero_gesture = city_pose::HERO_WAVE;
        start_gesture(p, random01() < 0.6f ? city_pose::WAVE : random01() < 0.5f ? city_pose::BIG_WAVE : city_pose::SMALL_WAVE, LENGTHS[GREET]);
        break;
    }
    g_duo.length = g_duo.hero_input.length = p.input.length;
    p.input.fade = 1;

    const vec f{std::sin(g_duo.person_yaw), 0, std::cos(g_duo.person_yaw)};
    if (g_duo.kind == HIGH_FIVE) {
        g_duo.meet = (p.at + g.hero_at) * 0.5f;
        g_duo.meet.y = p.at.y + 0.66f;
    } else {
        g_duo.meet = p.at + right_of(f) * 0.34f + f * 0.55f + vec{0, 0.7f, 0};
    }
}

void advance_duo(float dt)
{
    if (g_duo.hero_gesture != city_pose::NO_GESTURE) {
        auto &in = g_duo.hero_input;
        in.time += dt;
        in.fade = std::clamp(in.fade + (g_duo.hero_stop ? -dt * 5 : dt * 5), 0.0f, 1.0f);
        if (in.time >= in.length || (g_duo.hero_stop && in.fade <= 0)) {
            g_duo.hero_gesture = city_pose::NO_GESTURE;
        }
    }
    if (!g_duo.active) {
        return;
    }

    auto *p = find_id(g_duo.who);
    bool pressed = false;
    for (const char *name : {"Jump", "Punch", "Kick", "StickToWalls", "WebShoot", "WebSwing", "Dodge"}) {
        pressed = pressed || gamepad_action_down(name);
    }
    if (window_is_active()) {
        for (const int key : {0x57, 0x41, 0x53, 0x44, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_LBUTTON, VK_RBUTTON, VK_SPACE}) {
            pressed = pressed || (GetAsyncKeyState(key) & 0x8000) != 0;
        }
    }
    // The hero moves although this module does not move him: the player goes on, or somebody hits him
    const bool leaves = length(vec{g.hero_speed.x, 0, g.hero_speed.z}) > 1.5f || g.mode != RUNNING;
    if (p == nullptr || p->foreign || p->now != phase::taken || pressed || leaves || !spider() || g.mission) {
        end_duo(true);
        return;
    }

    g_duo.time += dt;
    if (!g_duo.running) {
        // Both go to their places
        const float rate = 1.6f * dt, turn = 6.0f * dt;
        const auto step_to = [rate](vec from, vec to) {
            vec way = to - from;
            way.y = 0;
            const float l = length(way);
            return l > rate ? way * (rate / l) : way;
        };
        const vec person_step = step_to(p->at, g_duo.person_to);
        const vec hero_step = step_to(g.hero_at, g_duo.hero_to);
        nudge(p->actor, g_duo.person_yaw, turn, person_step);
        nudge(hero(), g_duo.hero_yaw, turn, hero_step);
        g.hero_step = hero_step;
        const vec wanted{std::sin(g_duo.person_yaw), 0, std::cos(g_duo.person_yaw)};
        const bool there = length(person_step) + length(hero_step) < 0.02f && dot(unit(p->forward), wanted) > 0.98f &&
                           std::abs(std::remainder(g.hero_yaw - g_duo.hero_yaw, 2 * city_pose::PI)) < 0.12f;
        if (p->answered && (there || g_duo.time > 1.3f) && p->gesture == city_pose::NO_GESTURE) {
            run_duo_gestures(*p);
        } else if (g_duo.time > 4) {
            end_duo(true);
        }
        return;
    }

    nudge(p->actor, g_duo.person_yaw, 3 * dt, {});
    if (!g_duo.spoke && g_duo.time > (g_duo.kind == HIGH_FIVE ? 0.85f : 0.5f)) {
        g_duo.spoke = true;
        if (g_cfg.bubbles) {
            speak(*p, g_duo.kind == HIGH_FIVE ? any_of(FIVE) : g_duo.kind == SELFIE ? any_of(SELFIES) : any_of(GREETING), 2.4f);
        }
    }
    if (g_duo.time >= g_duo.length) {
        end_duo(false);
    }
}

// ---------------------------------------------------------------------------------------------
// Buttons

struct button_t {
    bool down = false;
    bool update(bool now)
    {
        const bool pressed = now && !down;
        down = now;
        return pressed;
    }
};

bool pad_in_use()
{
    static float s_key_time = -1;
    gamepad_usage usage;
    if (g.now < s_key_time) {
        s_key_time = -1;
    }
    for (const int key : {0x57, 0x41, 0x53, 0x44, VK_LBUTTON, VK_SPACE}) {  // WASD
        if ((GetAsyncKeyState(key) & 0x8000) != 0) {
            s_key_time = g.now;
        }
    }
    return gamepad_last_used(usage) && (s_key_time < 0 || usage.idle_seconds < static_cast<double>(g.now - s_key_time));
}

person_t *find_candidate()
{
    if (!g_cfg.interact || g.blocked || g_duo.active || g_duo.hero_gesture != city_pose::NO_GESTURE || !spider() || g.mission || g.still < 0.25f ||
        !g.hero_fits) {
        return nullptr;
    }
    const vec f{std::sin(g.hero_yaw), 0, std::cos(g.hero_yaw)};
    person_t *best = nullptr;
    float least = 2.4f;
    for (int i = 0; i < g_used; ++i) {
        auto &p = g_people[i];
        vec d = p.at - g.hero_at;
        if (p.actor == 0 || p.foreign || p.now == phase::taken || std::abs(d.y) > 0.8f) {
            continue;
        }
        d.y = 0;
        const float l = length(d);
        const float score = l - 0.5f * dot(unit(d), f) - (p.id == g_candidate ? 0.4f : 0);
        if (l < 2.6f && l > 0.35f && dot(unit(d), f) > -0.35f && score < least) {
            least = score;
            best = &p;
        }
    }
    return best;
}

// While the hint is there these buttons do not reach the game
void hold_buttons(bool on)
{
    static bool s_on = false;
    if (on != s_on) {
        s_on = on;
        gamepad_hold_back(on ? std::vector<std::string>{g_cfg.pads[0], g_cfg.pads[1], g_cfg.pads[2]} : std::vector<std::string>{});
    }
}

void advance_buttons(float dt)
{
    auto *p = focus::in_fight() ? nullptr : find_candidate();
    g_candidate = p != nullptr ? p->id : 0;
    g_hint = std::clamp(g_hint + (p != nullptr ? dt * 6 : -dt * 6), 0.0f, 1.0f);
    hold_buttons(p != nullptr || g_duo.active);

    static button_t s_buttons[DUO_COUNT];
    const bool front = window_is_active();
    for (int i = 0; i < DUO_COUNT; ++i) {
        const bool down = (front && g_cfg.keys[i] != 0 && (GetAsyncKeyState(g_cfg.keys[i]) & 0x8000) != 0) ||
                          (!g_cfg.pads[i].empty() && gamepad_button_down(g_cfg.pads[i].c_str()));
        if (s_buttons[i].update(down) && p != nullptr && !g_duo.active) {
            begin_duo(*p, static_cast<duo_kind>(i));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Every step of the game

void sync_people()
{
    static bool s_seen[LIMIT];
    std::fill(std::begin(s_seen), std::end(s_seen), false);
    const auto begin = mem<const uint32_t *>(0x0096D274);
    const auto end = mem<const uint32_t *>(0x0096D278);
    for (const auto *at = begin; begin != nullptr && at != end; ++at) {
        const uint32_t spawner = *at;
        if (spawner == 0 || mem<bool>(spawner + 5)) {
            continue;
        }
        const auto actor = tcall<uint32_t>(mem<uint32_t>(mem<uint32_t>(spawner) + 0xC), spawner);
        if (actor == 0) {
            continue;
        }
        person_t *p = find_spawner(spawner);
        if (p != nullptr && p->actor != actor) {
            p->spawner = 0;  // somebody else now
            p = nullptr;
        }
        if (p == nullptr) {
            int i = 0;
            while (i < LIMIT && g_people[i].spawner != 0) {
                ++i;
            }
            if (i == LIMIT) {
                continue;
            }
            p = &g_people[i];
            *p = {};
            p->spawner = spawner;
            p->actor = actor;
            p->id = g_next_id++;
            p->woman = mem<int>(spawner + 0x44) == 2;
            p->rest = random_in(0, 3);
            p->point.type = 4;
            p->point.weight = 1;
            p->point.slot = -1;
            p->point.radius = 1000;
            g_used = std::max(g_used, i + 1);
        }
        s_seen[p - g_people] = true;
    }
    for (int i = 0; i < g_used; ++i) {
        if (!s_seen[i]) {
            g_people[i].spawner = 0;
            g_people[i].actor = 0;
            g_people[i].now = phase::calm;
            g_people[i].wanted = false;
            g_people[i].gesture = city_pose::NO_GESTURE;
            g_people[i].words.clear();
        }
    }
    while (g_used > 0 && g_people[g_used - 1].spawner == 0) {
        --g_used;
    }
}

void forget_all()
{
    end_duo(true);
    g_duo.hero_gesture = city_pose::NO_GESTURE;
    g_candidate = 0;
    g_hint = 0;
    for (int i = 0; i < g_used; ++i) {
        auto &p = g_people[i];
        calm_down(p, 3);
        p.gesture = city_pose::NO_GESTURE;
        p.words.clear();
    }
}

// ---------------------------------------------------------------------------------------------
// The list of the game: what frightens people

constexpr int POINTS = 75;
constexpr float ATTACK_RADIUS = 15, ATTACK_WEIGHT = 0.5f;  // of the script
constexpr float DANGER_NEAR = 18;                          // an enemy this close to Spider-Man: it is a real fight
constexpr float FIGHT_RADIUS = 12;

bool g_can_remove = true;  // the function of the game is the known one

uint32_t figure_of(uint32_t handle)
{
    // The function of the game: districts.cpp may have enlarged the table and with it the limits in the code
    return handle != 0 && mem<uint32_t>(0x0095A0D0) != 0 ? tcall<uint32_t>(0x006016C0, reinterpret_cast<uint32_t>(&handle)) : 0;
}

uint32_t hero_handle() { return hero() != 0 ? mem<uint32_t>(hero() + 0x1C) : 0; }

bool is_calm_hero() { return g_cfg.organic && controller() != 0 && !villain(); }

// An enemy that lies on the ground beaten
bool is_beaten(uint32_t figure)
{
    const auto call = [figure](uint32_t offset) { return tcall<uint32_t>(mem<uint32_t>(mem<uint32_t>(figure) + offset), figure); };
    if ((call(0x64) & 0xFF) == 0 || (call(0x114) & 0xFF) == 0) {
        return false;
    }
    const auto damage = call(0x118);  // health at +0x1FC, lowest, highest
    return damage != 0 && mem<float>(damage + 0x204) > 0 && mem<float>(damage + 0x1FC) <= mem<float>(damage + 0x200) + 0.01f;
}

struct muted_t {
    const point_of_interest *point = nullptr;
    float beaten = 0;  // seconds
    float weight = 0, radius = 0;
    bool muted = false;
};

void advance_points(float dt)
{
    struct gone_t {
        const point_of_interest *point = nullptr;
        float time = 0, weight = 0, radius = 0;
    };
    static gone_t s_gone[POINTS];
    static muted_t s_muted[POINTS];
    const auto list = mem<uint32_t>(0x0096CA1C);
    if (list == 0) {
        g.danger = false;
        return;
    }
    const uint32_t own = hero_handle();
    point_of_interest *attack = nullptr;
    bool near_by = false, far_away = false;
    for (int i = 0; i < POINTS; ++i) {
        auto *point = mem<point_of_interest *>(list + static_cast<uint32_t>(i) * 4);
        auto &gone = s_gone[i];
        if (point == nullptr || gone.point != point) {
            gone = {};
            gone.point = point;
        }
        if (point == nullptr) {
            continue;
        }
        const uint32_t figure = point->entity == own ? hero() : figure_of(point->entity);
        if (point->entity != 0 && figure == 0) {
            // During a change of hero the figure of the new one is missing for a moment, its points must survive that
            if (is_calm_hero()) {
                if (gone.time <= 0) {
                    gone.weight = point->weight;
                    gone.radius = point->radius;
                    if (g_cfg.panic_log) {
                        log_line("point %d, kind %d, %.0f m: its figure is gone", i, point->type, precise(point->radius));
                    }
                }
                point->weight = point->radius = 0;
                // Its script may still want to remove it by the number
                if ((gone.time += dt) > 3 && g_can_remove) {
                    ccall<int>(0x006BD150, i);
                    gone = {};
                    if (g_cfg.panic_log) {
                        log_line("point %d: removed", i);
                    }
                }
            } else if (gone.time > 0) {
                point->weight = gone.weight;
                point->radius = gone.radius;
                gone.time = 0;
            }
            continue;
        }
        if (gone.time > 0) {
            point->weight = gone.weight;
            point->radius = gone.radius;
            gone.time = 0;
            if (g_cfg.panic_log) {
                log_line("point %d, kind %d, %.0f m: its figure is back", i, point->type, precise(point->radius));
            }
        }
        if (point->type != 1) {
            continue;
        }
        if (own != 0 && point->entity == own) {
            attack = point;
            continue;
        }
        // A beaten enemy is nothing to run from any more
        auto &quiet = s_muted[i];
        if (quiet.point != point) {
            quiet = {};
            quiet.point = point;
        }
        quiet.beaten = figure != 0 && is_calm_hero() && is_beaten(figure) ? quiet.beaten + dt : 0;
        if (quiet.beaten > 4 && !quiet.muted) {
            quiet.muted = true;
            quiet.weight = point->weight;
            quiet.radius = point->radius;
        } else if (quiet.beaten <= 0 && quiet.muted) {
            quiet.muted = false;
            point->weight = quiet.weight;
            point->radius = quiet.radius;
        }
        if (quiet.muted) {
            point->weight = point->radius = 0;
        }
        place at;
        at.at = {point->position[0], point->position[1], point->position[2]};
        if (figure != 0 && !place_of(figure, at)) {
            continue;
        }
        const float distance = length(at.at - g.hero_at);
        if (point->weight > 0 && point->radius > 0) {
            near_by = near_by || distance < DANGER_NEAR;
            far_away = far_away || distance < 60;
        }
    }
    g.danger = near_by;
    if (attack != nullptr && controller() != 0 && !villain()) {
        if (g_cfg.organic) {
            attack->weight = near_by ? ATTACK_WEIGHT : 0;
            attack->radius = near_by ? FIGHT_RADIUS : 0;
        } else if (attack->weight <= 0) {
            attack->weight = ATTACK_WEIGHT;
            attack->radius = ATTACK_RADIUS;
        }
    }
    if (near_by && attack != nullptr && is_calm_hero()) {
        g.fight += dt;
        g.fight_seen = g.now;
    } else if (g.fight > 0 && g.now - g.fight_seen > 1.5f) {
        if (g.fight > 3 && !far_away && !g.mission) {
            g.crime_over = g.now;  // he has won
        }
        g.fight = 0;
    }
}

// The script calls it for a figure. Between this and the next step nobody may run from Spider-Man either.
using add_point_t = int(__cdecl *)(float, float, float, int, float, float, uint32_t);
constexpr uint32_t ADD_POINT = 0x006CBE40, ADD_POINT_CALL = 0x0068118B;

int __cdecl add_figure_point(float x, float y, float z, int type, float radius, float weight, uint32_t entity)
{
    if (type == 1 && entity != 0 && entity == hero_handle() && is_calm_hero() && !g.danger) {
        ++g_minute.calm_attacks;
        ++g_total.calm_attacks;
        radius = weight = 0;
    }
    return reinterpret_cast<add_point_t>(ADD_POINT)(x, y, z, type, radius, weight, entity);
}

// What the person runs from
void note_point(const person_t &p, const point_of_interest &point)
{
    const uint32_t figure = point.entity == hero_handle() ? hero() : figure_of(point.entity);
    char detail[80] = "";
    reason_id why = BY_ENEMY;
    if (point.entity == 0) {
        why = BY_PLACE;
        std::snprintf(detail, sizeof(detail), "%.0f %.0f %.0f, radius %.0f", precise(point.position[0]), precise(point.position[1]), precise(point.position[2]),
                      precise(point.radius));
    } else if (figure == 0) {
        why = BY_LEFTOVER;
        std::snprintf(detail, sizeof(detail), "radius %.0f", precise(point.radius));
    } else if (point.entity == hero_handle()) {
        why = villain() ? BY_HERO : BY_ATTACK;
    } else {
        std::snprintf(detail, sizeof(detail), "name hash %08X, radius %.0f", static_cast<unsigned>(mem<uint32_t>(figure + 0x10)), precise(point.radius));
    }
    note_panic(p, why, detail);
}

// Somebody was hurt: a few around run for some seconds, the others stay
void advance_witnesses()
{
    for (int i = 0; i < g_used; ++i) {
        auto &victim = g_people[i];
        if (!victim.hurt) {
            continue;
        }
        victim.hurt = false;
        if (!is_calm_hero() || g.mission || victim.actor == 0) {
            continue;
        }
        const bool by_hero = length(victim.at - g.hero_at) < 5;
        int left = 5;
        for (int k = 0; k < g_used && left > 0; ++k) {
            auto &p = g_people[k];
            const float distance = length(p.at - victim.at);
            if (p.actor == 0 || p.foreign || p.now == phase::taken || p.now == phase::fleeing || distance > 10 || (k != i && random01() < distance * 0.06f)) {
                continue;
            }
            start_fleeing(p, by_hero ? g.hero_at : victim.at, random_in(3.5f, 6.5f), by_hero ? "by the hero" : "not by the hero");
            --left;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Spider-Man among people. Most go on, some look, few do more, and they notice him one after the other.

void turn_head(person_t &p, float seconds)
{
    start_gesture(p, city_pose::LOOK, seconds);
    show_closeup(p, "head");
    p.rest = random_in(9, 20);
    ++g_minute.looks;
    ++g_total.looks;
    if (g_cfg.log) {
        log_line("person %u: turns the head, %.0f m away", p.id, precise(length(p.at - g.hero_at)));
    }
}

void notice_hero(person_t &p, float distance, bool passes)
{
    // Whoever does not see him notices him only close by
    if (g.now < g.next_small || (!passes && distance > 3 && !faces(p, g.hero_at, 0.1f))) {
        return;
    }
    p.rolled = true;
    const bool free = g.active < g_cfg.most;
    const float dice = g_cfg.frequency > 0 ? random01() / g_cfg.frequency : 1000;
    const bool ahead = faces(p, g.hero_at, -0.1f);
    if (dice < 0.27f && ahead) {
        turn_head(p, random_in(1.6f, 3.6f));
    } else if (dice < 0.35f && ahead) {
        turn_head(p, random_in(2, 3.2f));
        const bool voice = !passes && random01() < 0.4f && city_voices::sees_hero(p.actor, p.woman, distance);
        if (!voice) {
            maybe_speak(p, passes ? say_seen : say_casual, 1);
        }
        ++g_minute.words;
        ++g_total.words;
    } else if (dice < 0.43f && free) {
        react(p, R_WATCH, random_in(0.1f, 0.8f));
        ++g.active;
    } else if (dice < (passes ? 0.62f : 0.6f) && free) {
        react(p, choose_reaction(p, false), random_in(0.1f, passes ? 0.6f : 1.4f));
        ++g.active;
    } else {
        p.rest = std::max(p.rest, 6.0f);
        ++g_minute.ignored;
        ++g_total.ignored;
    }
    g.next_small = g.now + (passes ? random_in(0.1f, 0.45f) : random_in(0.3f, 1.1f));
}

void land_among_people(bool hard)
{
    int left = hard ? 2 : 1;
    const float radius = hard ? 4.5f : 2.2f;
    for (int i = 0; i < g_used && left > 0; ++i) {
        auto &p = g_people[i];
        if (g.now >= g.next_startle && can_react(p) && length(p.at - g.hero_at) < radius) {
            const float next = g.next_startle;
            startle(p);
            ++g.active;
            if (--left > 0) {
                g.next_startle = next;
            }
        }
    }
    crowd_reacts(15, 0.22f, false);
}

// Somebody who stands far enough away cheers for him
void advance_applause()
{
    if (g.fight < 2 || g.now < g.next_applause || g.active >= g_cfg.most || g_used == 0) {
        return;
    }
    g.next_applause = g.now + random_in(1.5f, 4.5f);
    const int first = static_cast<int>(random01() * static_cast<float>(g_used));
    for (int k = 0; k < g_used; ++k) {
        auto &p = g_people[(first + k) % g_used];
        const float distance = length(p.at - g.hero_at);
        if (can_react(p) && distance > 17 && distance < 36) {
            static constexpr int KINDS[] = {R_CHEER, R_FIST, R_BIG, R_WATCH, R_POINT, R_PICTURE};
            const int kind = KINDS[std::min(static_cast<int>(random01() * 6), 5)];
            react(p, kind == R_PICTURE && !g_cfg.pictures ? R_CHEER : kind, random_in(0, 0.8f));
            ++g.active;
            break;
        }
    }
}

void advance_test(float dt);
void advance_walk(float dt);
void stop_walk(const char *why);
void advance_props(float dt);
void place_props_camera();
void release_props_camera();
void place_closeup();

void advance(float dt)
{
    place h;
    if (!place_of(hero(), h)) {
        return;
    }
    const vec moved = h.at - g.hero_at - g.hero_step;
    g.hero_speed = g.hero_known && length(moved) < 20 ? moved * (1 / dt) : vec{};
    g.hero_at = h.at;
    g.hero_step = {};
    g.hero_yaw = yaw_of(h.axes.r[2]);
    g.hero_known = true;

    const int old_mode = g.mode;
    g.mode = mem<int>(controller() + 0x0C);
    const bool flying = g.mode == SWINGING || g.mode == FALLING || g.mode == JUMPING || g.mode == ZIP;
    const bool landed = g.mode == RUNNING && old_mode != RUNNING && g.air > 0.7f;
    const bool hard = landed && g.fall > 9;
    g.air = flying ? g.air + dt : 0;
    g.fall = flying ? std::max(g.fall, -g.hero_speed.y) : 0;
    const float speed = length(g.hero_speed);
    g.still = g.mode == RUNNING && speed < 1.2f ? g.still + dt : 0;

    const bool mission = mission_active();
    if (g.mission && !mission) {
        g.crime_over = g.now;
    }
    g.mission = mission;

    sync_people();
    advance_points(dt);
    advance_tally(dt);
    g.active = 0;
    for (int i = 0; i < g_used; ++i) {
        auto &p = g_people[i];
        place at;
        if (p.spawner == 0 || !place_of(p.actor, at)) {
            continue;
        }
        const vec way = at.at - p.at;
        p.speed += ((length(way) < 3 ? length(way) / dt : 0) - p.speed) * std::min(dt * 6, 1.0f);
        p.at = at.at;
        p.forward = at.axes.r[2];
        advance_person(p, dt);
        g.active += p.now == phase::calm ? 0 : 1;
    }
    advance_witnesses();

    advance_duo(dt);
    advance_buttons(dt);
    city_voices::step({hero(), {g.hero_at.x, g.hero_at.y, g.hero_at.z}, spider(), g.still > 0.5f, g.mission}, dt);
    if (g.mission) {
        for (int i = 0; i < g_used; ++i) {
            if (g_people[i].now != phase::calm && g_people[i].now != phase::taken) {
                calm_down(g_people[i], 4);
            }
        }
    } else if (spider()) {
        if (g.now - g.crime_over < 1.5f && g.now - g.crime_over > 1.5f - dt) {
            crowd_reacts(30, 0.8f, true);
        }
        if (landed && g_cfg.organic) {
            land_among_people(hard);
        } else if (landed) {
            crowd_reacts(17, 0.6f, false);
        }
        if (g_cfg.organic) {
            advance_applause();
        }
        // Passing by: everybody has one chance until the hero has been away
        static int s_turn = 0;
        for (int k = 0; k < 6 && g_used > 0; ++k) {
            auto &p = g_people[++s_turn % g_used];
            const float distance = length(p.at - g.hero_at);
            if (distance > 45) {
                p.rolled = false;
            }
            const bool passes = flying && speed > 6 && distance < 27;
            const bool near_by = !flying && distance < (g_cfg.organic ? 10.0f : 7.0f);
            if (p.actor != 0 && p.now == phase::calm && !p.foreign && p.speed > 0.4f && distance < 9) {
                city_voices::chats(p.actor, p.woman, distance);
            }
            if (p.rolled || !(passes || near_by) || !can_react(p) || (!g_cfg.organic && g.active >= g_cfg.most)) {
                continue;
            }
            if (g_cfg.organic) {
                if (g.fight <= 0) {
                    notice_hero(p, distance, passes);
                }
                continue;
            }
            p.rolled = true;
            if (random01() < (passes ? 0.38f : 0.45f) * g_cfg.frequency) {
                react(p, choose_reaction(p, false), random_in(0.05f, passes ? 0.5f : 1.8f));
                ++g.active;
            } else {
                p.rest = std::max(p.rest, 6.0f);
            }
        }
    } else if (villain()) {
        for (int i = 0; i < g_used; ++i) {
            if (g_people[i].actor != 0) {
                advance_panic(g_people[i], dt);
            }
        }
    }
    advance_test(dt);
    if (g_cfg.test_walk > 0) {
        advance_walk(dt);
    }
    if (g_cfg.test_props) {
        advance_props(dt);
    }
}

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    release_props_camera();
    reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
    if (!in_play()) {
        if (g.playing && (world() == 0 || hero() == 0 || travel_covered() || arena::is_session())) {
            forget_all();
        }
        g.playing = false;
        hold_buttons(false);
        stop_walk("not in play");
        return;
    }
    const float time = mem<float>(world() + 0x160);
    const float passed = time - g.world_time;
    g.world_time = time;
    if (!g.playing) {  // the first step after a menu
        g.playing = true;
        g.hero_known = false;
        return;
    }
    if (passed > 0.0001f && passed < 0.5f) {
        const float limited = std::min(passed, 0.1f);
        g.now += limited;
        advance(limited);
    }
    if (g_cfg.test_props) {
        place_props_camera();
    } else if (g_cfg.test_walk > 0 && test_copy_active()) {
        place_closeup();
    }
}

// ---------------------------------------------------------------------------------------------
// The AI of the persons

constexpr uint32_t NODE_ACTOR = 0x0C;
constexpr uint32_t NODE_FLAGS = 0x1C;
constexpr uint32_t NODE_SPAWNER = 0x24;
constexpr uint32_t NODE_POINT = 0xAC;
constexpr uint32_t NODE_HEALTH = 0xB4;
constexpr uint32_t FLAG_REACTED = 0x1000;
constexpr uint32_t FLAG_DODGES = 0x200;

// Instead of 0x006A2EB0, which chooses a point of the list. Without one the person may get its own. The change to another
// point starts the reaction, no point ends it.
void __fastcall choose_point(uint32_t node)
{
    const uint32_t old = mem<uint32_t>(node + NODE_POINT);
    const bool had_own = is_own(old);
    const uint32_t flags = mem<uint32_t>(node + NODE_FLAGS);
    if (had_own) {
        mem<uint32_t>(node + NODE_POINT) = 0;
    }
    tcall<void>(0x006A2EB0, node);

    auto *p = find_spawner(mem<uint32_t>(node + NODE_SPAWNER));
    const uint32_t now = mem<uint32_t>(node + NODE_POINT);
    if (p == nullptr || p->actor != mem<uint32_t>(node + NODE_ACTOR)) {
        return;
    }
    const float health = mem<float>(node + NODE_HEALTH);
    p->hurt = p->hurt || (p->health > 0 && health < p->health - 0.01f);
    p->health = health;
    // Set during the last step
    const bool dodged = (flags & FLAG_DODGES) != 0;
    if (dodged && !p->dodged && p->now != phase::taken) {
        note_panic(*p, BY_DODGE, "");
        if (is_calm_hero() && spider() && length(p->at - g.hero_at) < 5 && length(g.hero_speed) > 5) {
            maybe_speak(*p, say_startled, 0.4f);
        }
    }
    p->dodged = dodged;
    const bool fear = now != 0 && mem<int>(now + 0x0C) == 1;
    if (fear && !p->fear) {
        note_point(*p, mem<point_of_interest>(now));
    }
    p->foreign = now != 0;
    p->fear = fear;
    if (now != 0 || !p->wanted) {
        return;
    }
    if (p->restart > 0) {
        --p->restart;
        return;
    }
    const auto own = reinterpret_cast<uint32_t>(&p->point);
    mem<uint32_t>(node + NODE_POINT) = own;
    if (old == own) {
        mem<uint32_t>(node + NODE_FLAGS) = (mem<uint32_t>(node + NODE_FLAGS) & ~FLAG_REACTED) | (flags & FLAG_REACTED);
    } else {
        mem<uint32_t>(node + NODE_FLAGS) &= ~FLAG_REACTED;
    }
}

// The game lets everybody jump aside whose way a figure crosses, from 5 m on, as often as it happens, also from somebody
// who strolls. From a calm Spider-Man only when he is fast, not everybody and not again and again.
using dodge_t = void(__fastcall *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
constexpr uint32_t DODGE = 0x006A0F20, DODGE_CALL = 0x006A320A;

void __fastcall dodge_figure(uint32_t node, uint32_t edx, uint32_t figure, uint32_t way, uint32_t distance, uint32_t speed)
{
    if (figure != 0 && figure == hero() && is_calm_hero()) {
        auto *p = find_spawner(mem<uint32_t>(node + NODE_SPAWNER));
        if (p != nullptr && p->actor == mem<uint32_t>(node + NODE_ACTOR)) {
            if (length(g.hero_speed) < 5) {
                return;
            }
            if (g.now - p->dodge_from > 10) {
                p->dodge_from = g.now;
                p->dodge_wanted = std::rand() % 100 < 45;
            }
            if (!p->dodge_wanted || g.now - p->dodge_from > 1) {
                return;
            }
        }
    }
    reinterpret_cast<dodge_t>(DODGE)(node, edx, figure, way, distance, speed);
}

person_t *owner_of_state(uint32_t state)
{
    const auto machine = mem<uint32_t>(state + 0x0C);
    const auto core = machine != 0 ? mem<uint32_t>(machine + 4) : 0;
    const auto node = core != 0 ? tcall<uint32_t>(0x006A3390, core, mem<uint32_t>(0x0096C16C), 1) : 0;
    const auto point = node != 0 ? mem<uint32_t>(node + NODE_POINT) : 0;
    if (!is_own(point)) {
        return nullptr;
    }
    auto *p = find_spawner(mem<uint32_t>(node + NODE_SPAWNER));
    return p != nullptr && reinterpret_cast<uint32_t>(&p->point) == point ? p : nullptr;
}

using state_step_t = int(__fastcall *)(uint32_t, uint32_t, float);
constexpr uint32_t SELECT_SLOT = 0x00875BE8, SELECT = 0x006ED5A0;
constexpr uint32_t IDLE_SLOT = 0x00875C28, IDLE = 0x006EDA20;

int __fastcall select_reaction(uint32_t state, uint32_t, float dt)
{
    int answer = reinterpret_cast<state_step_t>(SELECT)(state, 0, dt);
    // Type 4 always leads to cheering
    if (answer == MSG_CHEER) {
        if (auto *p = owner_of_state(state)) {
            p->answered = true;
            answer = p->base;
        }
    }
    return answer;
}

// Waiting, looking and cheering. The time it ends stands at +0x34, -1 = none.
int __fastcall idle_reaction(uint32_t state, uint32_t, float dt)
{
    if (auto *p = owner_of_state(state); p != nullptr && p->base == MSG_WAIT) {
        mem<float>(state + 0x34) = -1;
    }
    return reinterpret_cast<state_step_t>(IDLE)(state, 0, dt);
}

// ---------------------------------------------------------------------------------------------
// Poses. Called for every figure as soon as its bone matrices are calculated.

bool fits(const city_pose::skeleton &s, const city_pose::matrix *m)
{
    const auto between = [m](int a, int b) { return length(city_pose::position(m[a]) - city_pose::position(m[b])); };
    for (const auto &arm : s.arm) {
        const float upper = between(arm.upper, arm.fore), fore = between(arm.fore, arm.hand);
        if (!(upper > 0.2f && upper < 0.34f && fore > 0.18f && fore < 0.34f)) {
            return false;
        }
    }
    for (const auto &leg : s.leg) {
        const float upper = between(leg.thigh, leg.calf), lower = between(leg.calf, leg.foot);
        if (!(upper > 0.36f && upper < 0.62f && lower > 0.36f && lower < 0.65f)) {
            return false;
        }
    }
    return true;
}

city_pose::matrix *bones_of(uint32_t actor, int least)
{
    return mem<uint16_t>(actor + 0xE4) >= least ? mem<city_pose::matrix *>(actor + 0xE0) : nullptr;
}

void pose_hero(uint32_t actor)
{
    auto *m = bones_of(actor, city_pose::SPIDER_MAN.bones);
    const auto &s = city_pose::is_peter(m, mem<uint16_t>(actor + 0xE4)) ? city_pose::PETER : city_pose::SPIDER_MAN;
    g.hero_fits = m != nullptr && fits(s, m);
    place at;
    if (!g.hero_fits || !place_of(actor, at)) {
        return;
    }
    if (g_duo.hero_gesture != city_pose::NO_GESTURE) {
        auto in = g_duo.hero_input;
        if (const auto *p = find_id(g_duo.who)) {
            in.target = to_local(at, p->head);
        }
        in.meet = to_local(at, g_duo.meet);
        city_pose::apply(s, m, city_pose::make_goal(g_duo.hero_gesture, in, s, m));
    }
    g.hero_head = to_world(at, city_pose::position(m[s.head]) + vec{0, 0.08f, 0});
}

void take_picture(person_t &p, vec lens)
{
    g.flashes[g.next_flash++ % 8] = {lens, g.now};
    ++p.flashes;
}

void pose_person(person_t &p, uint32_t actor)
{
    const auto &s = p.woman ? city_pose::PEDESTRIAN_WOMAN : city_pose::PEDESTRIAN;
    auto *m = bones_of(actor, s.bones);
    place at;
    forget_phone(p.id);
    if (m == nullptr || !fits(s, m) || !place_of(actor, at)) {
        return;
    }
    if (p.gesture != city_pose::NO_GESTURE) {
        // Not while the person cowers or was knocked down
        const float hips = city_pose::position(m[0]).y - std::min(city_pose::position(m[s.leg[0].foot]).y, city_pose::position(m[s.leg[1].foot]).y);
        if (hips < 0.72f || m[2][13] < m[0][13]) {
            p.stop = true;
        } else {
            auto in = p.input;
            const bool to_hero = g.hero_fits && length(g.hero_head - g.hero_at) < 1.5f;
            in.target = to_local(at, to_hero ? g.hero_head : g.hero_at + vec{0, 0.5f, 0});
            in.meet = to_local(at, g_duo.meet);
            city_pose::apply(s, m, city_pose::make_goal(p.gesture, in, s, m));

            const auto phone = city_pose::phone_of(p.gesture, in, s, m);
            if (phone.visible) {
                // Everybody keeps the own place, two people with phones may stand close together
                phone_t *slot = std::find_if(std::begin(g.phones), std::end(g.phones), [&p](const phone_t &a) { return a.who == p.id; });
                if (slot == std::end(g.phones)) {
                    slot = std::min_element(std::begin(g.phones), std::end(g.phones), [](const phone_t &a, const phone_t &b) { return a.time < b.time; });
                }
                *slot = {to_world(at, phone.middle), phone.up * at.axes, phone.right * at.axes, phone.out * at.axes, phone.size, static_cast<int>(p.id), p.id, g.now};
                const bool selfie = p.gesture == city_pose::SELFIE;
                const float first = selfie ? 2.3f : 1.1f + 0.6f * in.variant;
                const vec at_phone = selfie ? city_phone::FRONT_LENS : city_phone::LENS;
                const vec lens = slot->middle + slot->right * at_phone.x + slot->up * at_phone.y + slot->out * at_phone.z;
                if ((p.flashes == 0 && in.time > first) || (p.flashes == 1 && in.variant > 0.5f && p.gesture == city_pose::PICTURE && in.time > first + 1.1f)) {
                    take_picture(p, lens);
                }
            }
        }
    }
    p.head = to_world(at, city_pose::position(m[s.head]) + vec{0, 0.2f, 0});
    p.head_time = g.now;
}

// ---------------------------------------------------------------------------------------------
// Movement of the passers-by, on top of the animation of the game and below the gestures. Changes the picture of a person
// only: place, direction and speed stay with the game.

struct mover_t {
    uint32_t id = 0;
    float time = 0;
    people_walk::walker walk;
    people_walk::person own;
};
mover_t g_movers[LIMIT];
FILE *g_people_record = nullptr;  // test copies: USM_PEOPLE="Smooth=0;Record=C:/file.bin"

struct mover_cost_t {
    long long ticks = 0, most = 0, picture = 0;
    int poses = 0, pictures = 0;
    float since = 0, now = -1;
} g_mover_cost;

// Somebody curious looks up at Spider-Man while walking on
people_walk::wish curious(const person_t &p, const mover_t &w, const place &at, const city_pose::matrix *m, const city_pose::skeleton &s)
{
    people_walk::wish want;
    if (p.now != phase::calm || p.foreign || g.mission || g_cfg.frequency <= 0 || !spider() || w.own.nosy < 1.05f) {
        return want;
    }
    const vec to = to_local(at, g.hero_at + vec{0, 0.5f, 0}) - city_pose::position(m[s.head]);
    const float away = length(to);
    if (away > 1 && away < 16 && std::abs(std::atan2(to.x, to.z)) < 1.2f) {
        want.look = 0.9f;
        want.look_at = to;
    }
    return want;
}

void move_person(person_t &p, uint32_t actor)
{
    const auto &s = p.woman ? city_pose::PEDESTRIAN_WOMAN : city_pose::PEDESTRIAN;
    auto &w = g_movers[&p - g_people];
    if (w.id != p.id) {
        w = {};
        w.id = p.id;
        w.time = g.now;
        w.own = people_walk::make_person(p.id);
    }
    auto *m = bones_of(actor, s.bones);
    place at;
    if (m == nullptr || !fits(s, m) || !place_of(actor, at) || at.axes.r[1].y < 0.95f) {
        w.walk.known = false;
        return;
    }
    float raw[21 * 12];
    const auto note = [&](float *to) {
        for (int i = 0; i < 21; ++i) {
            for (int k = 0; k < 4; ++k) {
                std::copy_n(m[i] + k * 4, 3, to + i * 12 + k * 3);
            }
        }
    };
    if (g_people_record != nullptr) {
        note(raw);
    }
    const float dt = g.now - w.time;
    w.time = g.now;
    const float yaw = yaw_of(at.axes.r[2]);
    if (g_cfg.smooth) {
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a);
        // Whoever cowers, lies or is carried keeps the pose of the game, only softer
        const float hips = city_pose::position(m[0]).y - std::min(city_pose::position(m[s.leg[0].foot]).y, city_pose::position(m[s.leg[1].foot]).y);
        const bool upright = hips > 0.72f && m[2][13] > m[0][13];
        const bool close = length(at.at - g.hero_at) < 40;
        people_walk::step(w.walk, w.own, s, m, at.at, yaw, dt, curious(p, w, at, m, s), upright && close);
        QueryPerformanceCounter(&b);
        auto &cost = g_mover_cost;
        if (std::abs(cost.now - g.now) > 0) {  // the next picture
            cost.now = g.now;
            cost.picture = 0;
            ++cost.pictures;
        }
        cost.ticks += b.QuadPart - a.QuadPart;
        cost.picture += b.QuadPart - a.QuadPart;
        cost.most = std::max(cost.most, cost.picture);
        ++cost.poses;
        if (g_cfg.log && g.now - cost.since > 10) {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            const double ms = 1e3 / static_cast<double>(f.QuadPart);
            log_line("smooth movement: %d poses in %d pictures, %.4f ms a picture, most %.4f", cost.poses, cost.pictures,
                     static_cast<double>(cost.ticks) * ms / cost.pictures, static_cast<double>(cost.most) * ms);
            cost = {};
            cost.since = cost.now = g.now;
        }
    } else {
        w.walk.known = false;
    }
    if (g_people_record != nullptr && length(at.at - g.hero_at) < 15) {
        float drawn[21 * 12];
        note(drawn);
        const float head[8] = {static_cast<float>(p.id), g.now, p.woman ? 1.0f : 0.0f, static_cast<float>(p.now), at.at.x, at.at.y, at.at.z, yaw};
        std::fwrite(head, sizeof head, 1, g_people_record);
        std::fwrite(raw, sizeof raw, 1, g_people_record);
        std::fwrite(drawn, sizeof drawn, 1, g_people_record);
    }
}

void __fastcall pose_ready(uint32_t actor)
{
    if (g.playing) {
        if (actor == hero()) {
            pose_hero(actor);
        } else {
            for (int i = 0; i < g_used; ++i) {
                auto &p = g_people[i];
                if (p.actor == actor) {
                    if (g_cfg.smooth || g_people_record != nullptr) {
                        move_person(p, actor);  // first, the gestures lie on top
                    }
                    if (p.gesture != city_pose::NO_GESTURE || !p.words.empty() || p.id == g_candidate || p.now == phase::taken) {
                        pose_person(p, actor);
                    }
                    break;
                }
            }
        }
    }
    tcall<void>(0x004D0E00, actor);
}

// ---------------------------------------------------------------------------------------------
// Phones and flashes, drawn at the end of the world so that everything in front hides them

struct camera_t {
    float m[4][4]{};
    vec eye;
    D3DVIEWPORT9 view{};
    bool known = false;

    // Everything relative to the camera: with the large numbers of the world the depth would be wrong by centimetres, and a
    // phone would sink into the hand
    bool project(vec p, float (&out)[4]) const
    {
        p = p - eye;
        for (int c = 0; c < 4; ++c) {
            out[c] = m[c][0] * p.x + m[c][1] * p.y + m[c][2] * p.z + m[c][3];
        }
        if (!known || out[3] < 0.3f) {
            return false;
        }
        out[0] = static_cast<float>(view.X) + (out[0] / out[3] * 0.5f + 0.5f) * static_cast<float>(view.Width);
        out[1] = static_cast<float>(view.Y) + (0.5f - out[1] / out[3] * 0.5f) * static_cast<float>(view.Height);
        out[2] = view.MinZ + out[2] / out[3] * (view.MaxZ - view.MinZ);
        return true;
    }
} g_camera;

void read_camera()
{
    const auto scene = mem<uint32_t>(0x00971F00);
    auto *dev = ui::device();
    g_camera.known = false;
    if (scene == 0 || dev == nullptr || IDirect3DDevice9_GetViewport(dev, &g_camera.view) != D3D_OK) {
        return;
    }
    // World -> clip space, moved so that the camera is the origin: exact far away from the middle of the city
    const auto *clip = &mem<float>(scene + 0x18C);
    const auto *eye = &mem<float>(scene + 0x28C);

    for (int column = 0; column < 4; ++column) {
        double origin = static_cast<double>(clip[12 + column]);
        for (int row = 0; row < 3; ++row) {
            g_camera.m[column][row] = clip[row * 4 + column];
            origin += static_cast<double>(clip[row * 4 + column]) * static_cast<double>(eye[row]);
        }
        g_camera.m[column][3] = static_cast<float>(origin);
    }
    g_camera.eye = {eye[0], eye[1], eye[2]};
    g_camera.known = true;
}

struct vertex {
    float x, y, z, w;
    D3DCOLOR color;
};
std::vector<vertex> g_vertices;

void add_phone(const phone_t &p)
{
    float q[4];
    if (!g_camera.project(p.middle, q)) {
        return;
    }
    // Further away a little larger and with a thicker line, or nobody would recognize it
    const float size = p.size * (1 + std::clamp((q[3] - 7) * 0.025f, 0.0f, 0.4f));
    const float pixel = 2 * q[3] / std::max(std::abs(g_camera.m[1][0]) + std::abs(g_camera.m[1][1]) + std::abs(g_camera.m[1][2]), 0.1f) /
                        static_cast<float>(std::max<DWORD>(g_camera.view.Height, 1));
    const float line = std::clamp(pixel * 1.4f, 0.005f, 0.02f) / std::max(size, 0.2f);

    const vec to_eye = g_camera.eye - p.middle;
    const vec eye = vec{dot(to_eye, p.right), dot(to_eye, p.up), dot(to_eye, p.out)} * (1 / std::max(size, 0.05f));
    city_phone::build(p.look, line, eye, [&](vec a, vec b, vec c, D3DCOLOR color) {
        vertex v[3];
        const vec corners[] = {a, b, c};
        for (int i = 0; i < 3; ++i) {
            const vec at = p.middle + (p.right * corners[i].x + p.up * corners[i].y + p.out * corners[i].z) * size;
            if (!g_camera.project(at, q)) {
                return;
            }
            v[i] = {q[0], q[1], q[2], 1 / q[3], color};
        }
        g_vertices.insert(g_vertices.end(), {v[0], v[1], v[2]});
    });
}

void add_flash(const flash_t &f)
{
    constexpr float LENGTH = 0.22f;
    const float t = (g.now - f.time) / LENGTH;
    float q[4];
    if (t < 0 || t >= 1 || !g_camera.project(f.at, q)) {
        return;
    }
    // Star with four points, as printed
    const float size = static_cast<float>(g_camera.view.Height) * std::clamp(0.62f / q[3], 0.012f, 0.13f) * (1 - t * 0.6f);
    const float near_z = std::max(q[2] - 0.0004f, 0.0f);
    const auto star = [&](float s, float waist, D3DCOLOR color) {
        const vertex middle{q[0], q[1], near_z, 1 / q[3], color};
        for (int i = 0; i < 8; ++i) {
            vertex corner[2];
            for (int k = 0; k < 2; ++k) {
                const int n = i + k;
                const float r = n % 2 == 0 ? s * (n % 4 == 0 ? 1.0f : 0.72f) : s * waist;
                const float a = static_cast<float>(n) * city_pose::PI / 4;
                corner[k] = {q[0] + std::sin(a) * r, q[1] - std::cos(a) * r, near_z, 1 / q[3], color};
            }
            g_vertices.insert(g_vertices.end(), {middle, corner[0], corner[1]});
        }
    };
    const auto alpha = static_cast<D3DCOLOR>((1 - t * t) * 255) << 24;
    star(size, 0.24f, alpha | 0xBFEFFF);
    star(size * 0.62f, 0.3f, alpha | 0xFFFFFF);
}

void draw_vertices(IDirect3DDevice9 *dev)
{
    // The look follows the shaders by their calls; what a state block gives back it does not see
    IDirect3DStateBlock9 *saved = nullptr;
    if (g_vertices.empty() || IDirect3DDevice9_CreateStateBlock(dev, D3DSBT_ALL, &saved) != D3D_OK || saved == nullptr) {
        return;
    }
    IDirect3DVertexShader9 *vertex_shader = nullptr;
    IDirect3DPixelShader9 *pixel_shader = nullptr;
    IDirect3DDevice9_GetVertexShader(dev, &vertex_shader);
    IDirect3DDevice9_GetPixelShader(dev, &pixel_shader);
    constexpr std::pair<D3DRENDERSTATETYPE, DWORD> STATES[] = {
        {D3DRS_CLIPPING, TRUE}, {D3DRS_ZENABLE, D3DZB_TRUE}, {D3DRS_ZWRITEENABLE, TRUE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL},
        {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
        {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE},
        {D3DRS_STENCILENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0},
        {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD}, {D3DRS_SPECULARENABLE, FALSE},
        {D3DRS_LIGHTING, FALSE}, {D3DRS_WRAP0, 0}, {D3DRS_COLORWRITEENABLE, 7}};
    for (const auto &[state, value] : STATES) {
        IDirect3DDevice9_SetRenderState(dev, state, value);
    }
    constexpr std::pair<D3DTEXTURESTAGESTATETYPE, DWORD> STAGES[] = {
        {D3DTSS_COLOROP, D3DTOP_SELECTARG1}, {D3DTSS_COLORARG1, D3DTA_DIFFUSE}, {D3DTSS_ALPHAOP, D3DTOP_SELECTARG1},
        {D3DTSS_ALPHAARG1, D3DTA_DIFFUSE}, {D3DTSS_RESULTARG, D3DTA_CURRENT}};
    for (const auto &[state, value] : STAGES) {
        IDirect3DDevice9_SetTextureStageState(dev, 0, state, value);
    }
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTexture(dev, 0, nullptr);
    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, 1);
    IDirect3DDevice9_SetVertexShader(dev, nullptr);
    IDirect3DDevice9_SetPixelShader(dev, nullptr);
    IDirect3DDevice9_SetFVF(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, static_cast<UINT>(g_vertices.size() / 3), g_vertices.data(), sizeof(vertex));
    IDirect3DDevice9_SetVertexShader(dev, vertex_shader);
    IDirect3DDevice9_SetPixelShader(dev, pixel_shader);
    IDirect3DStateBlock9_Apply(saved);
    IDirect3DStateBlock9_Release(saved);
    if (vertex_shader != nullptr) {
        IDirect3DVertexShader9_Release(vertex_shader);
    }
    if (pixel_shader != nullptr) {
        IDirect3DPixelShader9_Release(pixel_shader);
    }
}

// The scene has one place for something drawn at its end, and the rain (daytime.cpp) wants it as well
void(__cdecl *g_other_objects)(void *) = nullptr;
void *g_other_data = nullptr;

void __cdecl draw_objects(void *)
{
    if (g_other_objects != nullptr) {
        g_other_objects(g_other_data);
    }
    read_camera();
    // With smooth edges the world is drawn moved by a part of a pixel, and the depth of the hands with it
    const camera_t still = g_camera;
    if (const auto *offset = look_temporal::offset(); offset != nullptr) {
        for (int i = 0; i < 4; ++i) {
            g_camera.m[0][i] += offset[0] * g_camera.m[3][i];
            g_camera.m[1][i] += offset[1] * g_camera.m[3][i];
        }
    }
    g_vertices.clear();
    for (const auto &phone : g.phones) {
        if (g.now - phone.time >= 0.15f) {  // the longest step is 0.1
            continue;
        }
        const auto *owner = find_id(phone.who);
        if (owner != nullptr && owner->gesture != city_pose::NO_GESTURE) {
            add_phone(phone);
        }
    }
    for (const auto &flash : g.flashes) {
        add_flash(flash);
    }
    g_camera = still;
    if (auto *dev = ui::device(); dev != nullptr) {
        draw_vertices(dev);
    }
}

uint32_t g_original_world_end = 0;

void __cdecl world_end()
{
    const auto scene = mem<uint32_t>(0x00971F00);
    reinterpret_cast<void(__cdecl *)()>(g_original_world_end)();  // only closes the list, it is drawn later
    if (scene == 0 || world() == 0 || hero() == 0) {
        return;
    }
    bool needed = g_hint > 0;
    for (int i = 0; i < g_used; ++i) {
        needed = needed || !g_people[i].words.empty() || g_people[i].gesture == city_pose::PICTURE || g_people[i].gesture == city_pose::SELFIE;
    }
    if (needed) {
        g_other_objects = mem<void(__cdecl *)(void *)>(scene + 0x32C);
        g_other_data = mem<void *>(scene + 0x330);
        mem<void(__cdecl *)(void *)>(scene + 0x32C) = &draw_objects;
        mem<void *>(scene + 0x330) = nullptr;
    } else {
        g_camera.known = false;
    }
}

// ---------------------------------------------------------------------------------------------
// Speech bubbles and the hint, over the finished picture

float pop(float t)  // grows a little too large first
{
    t = std::clamp(t, 0.0f, 1.0f) - 1;
    return 1 + t * t * (2.7f * t + 1.7f);
}

void draw_bubble(ui::canvas &c, const person_t &p)
{
    float q[4];
    if (p.hidden || g.now - p.head_time > 0.3f || !g_camera.project(p.head + vec{0, 0.12f, 0}, q) || q[3] > 26) {
        return;
    }
    const float u = c.u;
    const float grown = pop(p.words_time / 0.18f);
    const float leaving = std::clamp((p.words_length - p.words_time) / 0.15f, 0.0f, 1.0f);
    const float distance = std::clamp(1.25f - q[3] * 0.025f, 0.72f, 1.12f);
    const float scale = distance * std::max(grown, 0.05f);
    const float size = 26 * u * scale;

    rich_text::paragraph pieces;
    for (size_t at = 0; at < p.words.size();) {
        const size_t end = std::min(p.words.find(' ', at), p.words.size());
        rich_text::piece piece;
        piece.space = !pieces.empty();
        piece.text = p.words.substr(at, end - at);
        pieces.push_back(piece);
        at = end + 1;
    }
    const auto text = rich_text::arrange(c, {pieces}, size, 250 * u * scale);
    const float w = text.width + 36 * u * scale;
    const float h = text.height + 20 * u * scale;
    const float tail = 24 * u * scale;
    const float margin = ui::standard_margin(c.width, c.height) * 0.4f;
    if (q[0] < -w || q[0] > c.width + w || q[1] < 0 || q[1] > c.height) {
        return;
    }
    const float x = std::clamp(q[0] - w * 0.38f, margin, std::max(margin, c.width - margin - w));
    const float y = std::max(q[1] - tail - h, margin);
    c.alpha = leaving;
    const float tip = std::clamp(q[0], x + 30 * u * scale, x + w - 30 * u * scale);
    c.symbol(ui::SYM_TRIANGLE, {tip, y + h + tail * 0.25f}, tail * 0.95f, ui::INK, city_pose::PI);
    c.panel(x, y, w, h, ui::TILT_LONG, ui::PAPER, false);
    c.symbol(ui::SYM_TRIANGLE, {tip, y + h - tail * 0.1f}, tail * 0.68f, ui::PAPER, city_pose::PI);
    rich_text::draw(c, text, x + 18 * u * scale, y + 9 * u * scale, ui::INK);
    c.alpha = 1;
}

std::string key_name(int key)
{
    const auto name = key_name_1252(MapVirtualKeyA(static_cast<UINT>(key), MAPVK_VK_TO_VSC));
    return !name.empty() ? name : "?";
}

const char *pad_name(const std::string &button)
{
    return pad_button_name(button.c_str(), menu_shared::current_style(true));
}

void draw_hint(ui::canvas &c)
{
    static vec s_head;
    if (const auto *p = find_id(g_candidate); p != nullptr && g.now - p->head_time < 0.3f) {
        s_head = p->head;
    }
    float q[4];
    if (g_hint <= 0 || !g_camera.project(s_head + vec{0, 0.1f, 0}, q)) {
        return;
    }
    static constexpr phrase NAMES[DUO_COUNT] = {words<"GREET", "SALUER", "GRÜSSEN", "SALUDAR", "SALUTA">,
                                                words<"HIGH FIVE", "TOPE LÀ", "ABKLATSCHEN", "CHOCAR", "BATTI CINQUE">,
                                                same_words<"SELFIE">};
    const float u = c.u;
    const float size = 22 * u;
    const bool pad = pad_in_use();
    std::string keys[DUO_COUNT];
    float width = 0;
    for (int i = 0; i < DUO_COUNT; ++i) {
        const bool there = pad ? !g_cfg.pads[i].empty() : g_cfg.keys[i] != 0;
        if (there) {
            keys[i] = pad ? pad_name(g_cfg.pads[i]) : key_name(g_cfg.keys[i]).c_str();
            width += rich_text::key_width(c, keys[i], size) + 8 * u + c.text_width(ui::FONT_TEXT, NAMES[i].get(), size) + 22 * u;
        }
    }
    if (width <= 0) {
        return;
    }
    const float w = width + 10 * u, h = 44 * u;
    const float margin = ui::standard_margin(c.width, c.height);
    const float x = std::clamp(q[0] - w * 0.5f, margin, std::max(margin, c.width - margin - w));
    const float y = std::clamp(q[1] - h - 10 * u - (1 - g_hint) * 10 * u, margin, c.height - margin - h);
    c.alpha = g_hint;
    c.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.86f));
    float at = x + 18 * u;
    for (int i = 0; i < DUO_COUNT; ++i) {
        if (keys[i].empty()) {
            continue;
        }
        rich_text::draw_key(c, keys[i], at, y + 30 * u, size);
        at += rich_text::key_width(c, keys[i], size) + 8 * u;
        const char *name = NAMES[i].get();
        c.text(ui::FONT_TEXT, name, at, y + 30 * u, size, ui::PAPER, 0, {0, ui::INK, ui::TILT, 0});
        at += c.text_width(ui::FONT_TEXT, name, size) + 22 * u;
    }
    c.alpha = 1;
}

template <typename T>
void drop(T *object)
{
    if (object != nullptr) {
        reinterpret_cast<IUnknown *>(object)->lpVtbl->Release(reinterpret_cast<IUnknown *>(object));
    }
}

uint32_t g_original_picture = 0;

void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_original_picture)();
    bool needed = g_hint > 0;
    for (int i = 0; i < g_used; ++i) {
        needed = needed || !g_people[i].words.empty();
    }
    auto *dev = ui::device();
    IDirect3DSurface9 *back = nullptr;
    if (!needed || !g.playing || !g_camera.known || dev == nullptr || !in_play() || !ui::ready(dev) ||
        FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }
    static ui::canvas canvas;
    canvas.begin();
    // The world may have been drawn at another size
    auto world_camera = g_camera;
    const float sx = canvas.width / static_cast<float>(std::max<DWORD>(g_camera.view.Width, 1));
    const float sy = canvas.height / static_cast<float>(std::max<DWORD>(g_camera.view.Height, 1));
    if (std::abs(sx - 1) > 0.01f && std::abs(sx - sy) < 0.05f) {
        g_camera.view = {0, 0, static_cast<DWORD>(canvas.width), static_cast<DWORD>(canvas.height), 0, 1};
    }
    for (int i = 0; i < g_used; ++i) {
        if (!g_people[i].words.empty()) {
            draw_bubble(canvas, g_people[i]);
        }
    }
    draw_hint(canvas);
    g_camera = world_camera;

    IDirect3DSurface9 *old_target = nullptr;
    IDirect3DSurface9 *old_depth = nullptr;
    D3DVIEWPORT9 view{};
    IDirect3DDevice9_GetRenderTarget(dev, 0, &old_target);
    IDirect3DDevice9_GetDepthStencilSurface(dev, &old_depth);
    IDirect3DDevice9_GetViewport(dev, &view);
    IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
    IDirect3DDevice9_SetRenderTarget(dev, 0, back);
    canvas.render(dev);
    IDirect3DDevice9_SetRenderTarget(dev, 0, old_target);
    IDirect3DDevice9_SetDepthStencilSurface(dev, old_depth);
    IDirect3DDevice9_SetViewport(dev, &view);
    drop(old_target);
    drop(old_depth);
    drop(back);
}

// ---------------------------------------------------------------------------------------------
// Test: every reaction in turn with the nearest person

void advance_test(float dt)
{
    static button_t s_button;
    static int s_next = 0;
    static float s_wait = 6;
    bool go = false;
    if (g_cfg.test_key != 0) {
        go = s_button.update(window_is_active() && (GetAsyncKeyState(g_cfg.test_key) & 0x8000) != 0);
    }
    constexpr int COUNT = R_COUNT + DUO_COUNT;
    if (g_cfg.test_tour && s_next < COUNT) {
        s_wait -= dt;
        go = go || s_wait <= 0;
    }
    if (!go || g.mission) {
        return;
    }

    person_t *best = nullptr;
    float least = s_next % COUNT < R_COUNT ? 40.0f : 12.0f;
    for (int i = 0; i < g_used; ++i) {
        auto &p = g_people[i];
        const float distance = length(p.at - g.hero_at);
        if (p.actor != 0 && !p.foreign && p.now == phase::calm && p.gesture == city_pose::NO_GESTURE && distance < least) {
            least = distance;
            best = &p;
        }
    }
    s_wait = 1;
    if (best == nullptr) {
        return;
    }
    const int what = s_next % COUNT;
    if (what == R_STARTLE) {
        startle(*best);
    } else if (what < R_COUNT) {
        react(*best, what, 0);
    } else {
        if (!spider() || g.mode != RUNNING) {
            log_line("test: no Spider-Man on the ground");
            return;
        }
        if (least > 2.5f) {  // to the person
            const vec to = best->at + unit(best->forward) * 1.6f + vec{0, 0.1f, 0};
            nudge(hero(), 0, 0, to - g.hero_at);
            g.hero_known = false;
            s_wait = 0.4f;
            return;
        }
        if (!begin_duo(*best, static_cast<duo_kind>(what - R_COUNT))) {
            return;
        }
    }
    log_line("test %d of %d: %s", what + 1, COUNT, what < R_COUNT ? REACTIONS[what].name : what == R_COUNT ? "greet" : what == R_COUNT + 1 ? "high five" : "selfie");
    ++s_next;
    s_wait = 7;
}

// ---------------------------------------------------------------------------------------------
// Test: somebody with a phone and somebody with a pizza box in front of the hero, seen from several sides

constexpr const char *PROP_VIEWS[] = {"both from the front", "phone from the front", "phone from behind, screen", "pizza box from the front",
                                      "pizza box from the side"};
constexpr int PROP_VIEW_COUNT = static_cast<int>(std::size(PROP_VIEWS));
constexpr float PROP_VIEW_SECONDS = 4;

struct {
    float wait = 4;        // seconds in play before it begins
    bool placed = false;
    vec forward;           // from the hero to the two
    vec phone_ground, pizza_ground;
    uint32_t who = 0;      // person with the phone
    float height = 1;      // of its origin above the ground
    float taken = 0;       // seconds
    uint32_t pizza_man = 0;
    float missing = 0;
    int view = -1;
    float hold = 0;        // seconds with the same grip
    float view_time = 0;
    bool moved = false;    // the camera stands at our place
    uint32_t camera = 0;
    alignas(16) float old[16]{};
} g_props;

bool ground_below(vec from, float depth, vec &point) { return hit_between(from, from - vec{0, depth, 0}, point); }

// Level ground with a free view in any direction, at best where the hero looks
bool find_props_place()
{
    constexpr float AWAY = 3.6f, ASIDE = 0.8f;
    vec feet;
    if (!ground_below(g.hero_at + vec{0, 0.3f, 0}, 4, feet)) {
        return false;
    }
    for (int i = 0; i < 16; ++i) {
        const float yaw = g.hero_yaw + static_cast<float>((i + 1) / 2) * (i % 2 == 0 ? 1.0f : -1.0f) * city_pose::PI / 8;
        const vec f{std::sin(yaw), 0, std::cos(yaw)};
        const vec r = right_of(f);
        const vec middle = feet + f * AWAY;
        vec found[2];
        bool good = true;
        for (int k = 0; k < 2 && good; ++k) {
            const vec at = middle + r * (k == 0 ? -ASIDE : ASIDE);
            good = ground_below(at + vec{0, 1.2f, 0}, 2.4f, found[k]) && std::abs(found[k].y - feet.y) < 0.8f &&
                   !wall_between(feet + vec{0, 1.4f, 0}, at + f * 1.2f + vec{0, 1.4f, 0});
        }
        if (good && std::abs(found[0].y - found[1].y) < 0.25f) {
            g_props.forward = f;
            g_props.phone_ground = found[0];
            g_props.pizza_ground = found[1];
            return true;
        }
    }
    return false;
}

person_t *choose_props_person()
{
    person_t *best = nullptr;
    float least = 150;
    for (int i = 0; i < g_used; ++i) {
        auto &p = g_people[i];
        const float distance = length(p.at - g.hero_at);
        vec ground;
        if (p.actor != 0 && !p.foreign && p.now == phase::calm && p.gesture == city_pose::NO_GESTURE && distance < least &&
            ground_below(p.at + vec{0, 0.3f, 0}, 2.5f, ground)) {
            least = distance;
            best = &p;
            g_props.height = std::clamp(p.at.y - ground.y, 0.7f, 1.4f);
        }
    }
    return best;
}

void advance_props(float dt)
{
    auto &t = g_props;
    if ((t.wait -= dt) > 0) {
        return;
    }
    const float nowhere[3]{};
    // Somewhere else now: the player went away, or another game was loaded
    if (g.mission || !spider() || (t.placed && length(t.phone_ground - g.hero_at) > 12)) {
        side_jobs_show_pizza(false, nowhere, 0);
        if (auto *p = find_id(t.who)) {
            calm_down(*p, 5);
        }
        t.placed = false;
        t.who = 0;
        t.view = -1;
        t.wait = 2;
        return;
    }
    if (!t.placed) {
        if (g.mode != RUNNING || !find_props_place()) {
            log_line("test: no level ground in front of the hero, next try in 2 s");
            t.wait = 2;
            return;
        }
        t.placed = true;
        t.missing = 0;
        log_line("test: place found, %.1f %.1f %.1f", precise(t.phone_ground.x), precise(t.phone_ground.y), precise(t.phone_ground.z));
    }

    const float yaw = yaw_of(t.forward * -1);
    const float ground[3]{t.pizza_ground.x, t.pizza_ground.y, t.pizza_ground.z};
    const auto man = side_jobs_show_pizza(true, ground, yaw);
    if (man != 0 && t.pizza_man == 0) {
        log_line("test: man with the pizza box is there");
    }
    t.pizza_man = man;

    auto *p = find_id(t.who);
    if (p != nullptr && (p->now != phase::taken || p->foreign)) {
        p = nullptr;
    }
    if (p == nullptr) {
        p = choose_props_person();
        t.who = p != nullptr ? p->id : 0;
        t.taken = 0;
        if (p != nullptr) {
            hold_person(*p);
            p->look_away = false;
            log_line("test: person %u gets the phone (%s)", p->id, p->woman ? "woman" : "man");
        }
    }
    if (p != nullptr) {
        t.taken += dt;
        nudge(p->actor, yaw, t.taken < 0.5f ? 4.0f : 4 * dt, t.phone_ground + vec{0, t.height, 0} - p->at);
        t.hold += dt;
        const bool other_grip = t.hold > PROP_VIEW_SECONDS * static_cast<float>(PROP_VIEW_COUNT) - 0.1f && t.view >= 0 && t.view_time < 2 * dt;
        if ((p->gesture == city_pose::NO_GESTURE || other_grip) && ((p->answered && t.taken > 0.5f) || t.taken > 3)) {
            static bool s_both = true;
            s_both = !s_both;
            start_gesture(*p, city_pose::PICTURE, 100000);
            t.hold = 0;
            p->input.variant = s_both ? 0.9f : 0.2f;
            log_line("test: phone in %s", s_both ? "both hands" : "one hand");
        }
    }

    const bool phone = p != nullptr && p->gesture == city_pose::PICTURE && p->input.time > 0.6f;
    t.missing = phone && man != 0 ? 0 : t.missing + dt;
    if (t.view < 0) {
        // Both if possible, after a while whoever is there
        if (!(phone && man != 0) && !(t.missing > 20 && (phone || man != 0))) {
            if (t.missing > 25) {
                t.missing = 0;
                log_line("test: still nobody there (people around: %d)", g_used);
            }
            return;
        }
        if (t.missing > 0) {
            log_line("test: %s is missing, see [SideJobs] in the log", phone ? "the man with the pizza box" : "a person with a phone");
        }
        t.view_time = PROP_VIEW_SECONDS;
    }
    t.view_time += dt;
    if (t.view_time >= PROP_VIEW_SECONDS) {
        t.view_time = 0;
        const int old = t.view;
        t.view = g_cfg.test_view > 0 ? g_cfg.test_view - 1 : (t.view + 1) % PROP_VIEW_COUNT;
        if (t.view != old) {
            log_line("test: view %d, %s", t.view + 1, PROP_VIEWS[t.view]);
        }
    }
}

uint32_t chase_camera() { return mem<uint32_t>(0x00959A70); }

float *camera_matrix(uint32_t camera)
{
    if ((mem<uint32_t>(camera + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, camera, 1);
    }
    return mem<float *>(camera + 0x14);
}

// ---------------------------------------------------------------------------------------------
// Test: Spider-Man goes through the crowd by himself with the sticks of a virtual pad and counts who does what

constexpr const char *WALKS[] = {"walks", "runs", "runs and jumps", "walks and punches the air"};
constexpr int WALK_COUNT = static_cast<int>(std::size(WALKS));

struct {
    bool on = false;
    bool done = false;
    float wait = 5;
    int kind = 0;
    float time = 0;
    uint32_t to = 0;      // person
    float to_time = 0;
    float stuck = 0;
    float aside = 0;      // seconds of going round something
    float side = 1;
    uint32_t seen[12]{};  // the last ones he went to
    int next_seen = 0;
    float alone = 100;    // seconds without anybody close by: to the next pavement
    float report = 0;
    float least = 1000;   // nearest person since the last report
    int hero = 0;
    tally_t before;
} g_walk;

void stop_walk(const char *why)
{
    if (g_walk.on) {
        if (why != nullptr) {
            log_line("walk test: interrupted, %s", why);
        }
        g_walk.on = false;
        gamepad_test_input(false);
    }
}

tally_t difference(const tally_t &a, const tally_t &b)
{
    tally_t d = a;
    for (int h = 0; h < HEROES; ++h) {
        d.seconds[h] -= b.seconds[h];
        for (int r = 0; r < REASON_COUNT; ++r) {
            d.panic[h][r] -= b.panic[h][r];
        }
    }
    for (int r = 0; r < R_COUNT; ++r) {
        d.reactions[r] -= b.reactions[r];
    }
    d.looks -= b.looks, d.ignored -= b.ignored, d.words -= b.words, d.calm_attacks -= b.calm_attacks;
    return d;
}

void advance_walk(float dt)
{
    auto &w = g_walk;
    if (w.hero != hero_index()) {  // another hero: all parts again
        stop_walk("another hero");
        w.hero = hero_index();
        const auto list = mem<uint32_t>(0x0096CA1C);
        for (uint32_t i = 0; list != 0 && i < POINTS; ++i) {
            if (const auto *point = mem<point_of_interest *>(list + i * 4)) {
                log_line("walk test: hero %s, point %u, kind %d, %.0f m, weight %.1f, of %s", HERO_NAMES[w.hero], i, point->type, precise(point->radius),
                         precise(point->weight), point->entity == 0 ? "a place" : point->entity == hero_handle() ? "the hero" : figure_of(point->entity) != 0 ? "a figure" : "nobody");
            }
        }
        w.kind = 0;
        w.done = false;
        w.wait = 2;
    }
    if (w.done || (w.wait -= dt) > 0) {
        return;
    }
    const auto camera = chase_camera();
    const auto *m = camera != 0 ? camera_matrix(camera) : nullptr;
    if (m == nullptr || g.mission) {
        stop_walk(g.mission ? "a mission or crime runs" : "no camera");
        w.wait = 1;
        return;
    }
    if (!w.on) {
        w.alone = 100;
        w.on = true;
        w.before = g_total;
        w.time = 0;
        log_line("walk test: %s %s, %d s", HERO_NAMES[hero_index()], WALKS[w.kind], g_cfg.test_walk);
    }
    w.time += dt;
    if (w.time > static_cast<float>(g_cfg.test_walk)) {
        write_tally(difference(g_total, w.before), WALKS[w.kind]);
        stop_walk(nullptr);
        w.wait = 3;
        if (++w.kind == WALK_COUNT) {
            w.done = true;
            log_line("walk test: finished");
        }
        return;
    }

    float nearest = 1000;
    for (int i = 0; i < g_used; ++i) {
        if (g_people[i].actor != 0) {
            nearest = std::min(nearest, length(g_people[i].at - g.hero_at));
        }
    }
    w.least = std::min(w.least, nearest);
    w.alone = nearest < 9 ? 0 : w.alone + dt;
    if ((w.report -= dt) <= 0) {
        w.report = 2;
        log_line("walk test: at %.0f %.0f %.0f, mode %d, %.1f m/s, nearest person %.1f m (least %.1f), going to %u", precise(g.hero_at.x), precise(g.hero_at.y),
                 precise(g.hero_at.z), g.mode, precise(length(g.hero_speed)), precise(nearest), precise(w.least), w.to);
        w.least = 1000;
    }
    if (w.alone > 6) {
        // Behind somebody who walks on a pavement
        for (int i = 0; i < g_used; ++i) {
            const auto &other = g_people[(i + w.next_seen) % g_used];
            const vec back = other.at - unit(vec{other.forward.x, 0, other.forward.z}) * 6;
            vec ground;
            if (other.actor == 0 || other.speed < 0.4f || std::abs(other.forward.y) > 0.3f || wall_between(other.at, back) ||
                !hit_between(back + vec{0, 0.5f, 0}, back - vec{0, 2.5f, 0}, ground)) {
                continue;
            }
            log_line("walk test: to person %u, %.0f m away", other.id, precise(length(other.at - g.hero_at)));
            vec to{back.x, other.at.y + 0.3f, back.z};
            reinterpret_cast<void(__cdecl *)(vec *, int)>(0x0064D280)(&to, 1);  // the script function malor, only for this test
            g.hero_known = false;
            w.alone = 0;
            w.to = other.id;
            w.to_time = 0;
            return;
        }
        w.alone = 5;
    }

    auto *p = find_id(w.to);
    w.to_time += dt;
    if (p == nullptr || w.to_time > 14 || length(vec{p->at.x - g.hero_at.x, 0, p->at.z - g.hero_at.z}) < 1.6f) {
        p = nullptr;
        float least = 70;
        for (int i = 0; i < g_used; ++i) {
            auto &other = g_people[i];
            const float distance = length(other.at - g.hero_at);
            const bool again = std::find(std::begin(w.seen), std::end(w.seen), other.id) != std::end(w.seen);
            if (other.actor != 0 && !again && std::abs(other.at.y - g.hero_at.y) < 2.5f && distance < least) {
                least = distance;
                p = &other;
            }
        }
        w.to = p != nullptr ? p->id : 0;
        w.to_time = 0;
        if (p != nullptr) {
            w.seen[w.next_seen++ % std::size(w.seen)] = p->id;
        } else {
            w.seen[w.next_seen++ % std::size(w.seen)] = 0;
        }
    }
    vec way = p != nullptr ? p->at - g.hero_at : vec{std::sin(g.hero_yaw), 0, std::cos(g.hero_yaw)};
    way.y = 0;
    way = unit(way, {0, 0, 1});
    w.stuck = length(g.hero_speed) < 0.5f ? w.stuck + dt : 0;
    if (w.stuck > 1.2f) {
        w.stuck = 0;
        w.aside = 1.3f;
        w.side = -w.side;
    }
    if (w.aside > 0) {
        w.aside -= dt;
        way = unit(right_of(way) * w.side + way * 0.2f);
    }
    vec ahead{m[8], 0, m[10]};
    ahead = unit(ahead, {0, 0, 1});
    const float strength = w.kind == 0 || w.kind == 3 ? 0.5f : 1.0f;
    const float beat = std::fmod(w.time, w.kind == 2 ? 3.5f : 2.0f);
    const char *button = beat > 0.15f ? nullptr : w.kind == 2 ? "cross" : w.kind == 3 ? "square" : nullptr;
    gamepad_test_input(true, dot(way, right_of(ahead)) * strength, dot(way, ahead) * strength, button);
}

// The camera of the game goes on from its own place, not from ours
void release_props_camera()
{
    auto &t = g_props;
    if (!t.moved) {
        return;
    }
    t.moved = false;
    if (chase_camera() == t.camera && world() != 0 && hero() != 0) {
        if (auto *m = camera_matrix(t.camera)) {
            std::copy_n(t.old, 16, m);
        }
    }
}

void aim_camera(uint32_t camera, float *m, vec eye, vec target);

// Obliquely in front of the person, so that both the head and the direction of the body can be seen
// With USM_PEOPLE=Record: from the side, somebody who walks, four pictures within one step and a half
void place_walkshot()
{
    static struct {
        uint32_t id = 0;
        float begin = 0, next = 0, side = 1;
        int shots = 0, count = 0;
    } w;
    const auto camera = chase_camera();
    auto *m = camera != 0 ? camera_matrix(camera) : nullptr;
    if (m == nullptr) {
        return;
    }
    const vec up{0, 1, 0};
    const auto eye_of = [&](const person_t &p, float side) {
        const vec f = unit(vec{p.forward.x, 0, p.forward.z}, {0, 0, 1});
        return p.at + right_of(f) * (2.9f * side) + f * 0.5f + up * 0.15f;
    };
    if (w.id == 0) {
        float least = 25;
        for (int i = 0; g.now >= w.next && w.count < 12 && i < g_used; ++i) {
            const auto &p = g_people[i];
            const float distance = length(p.at - g.hero_at);
            if (p.actor == 0 || p.now != phase::calm || p.foreign || p.gesture != city_pose::NO_GESTURE || p.speed < 0.8f || p.speed > 2.4f || distance > least) {
                continue;
            }
            for (const float side : {1.0f, -1.0f}) {
                if (!wall_between(p.at + up * 0.3f, eye_of(p, side))) {
                    least = distance;
                    w.id = p.id;
                    w.side = side;
                    break;
                }
            }
        }
        if (w.id == 0) {
            return;
        }
        w.begin = g.now;
        w.shots = 0;
        ++w.count;
    }
    const auto *p = find_id(w.id);
    const float time = g.now - w.begin;
    if (p == nullptr || p->actor == 0 || time > 1.8f) {
        w.id = 0;
        w.next = g.now + 3;
        return;
    }
    aim_camera(camera, m, eye_of(*p, w.side), p->at - up * 0.1f);
    if (time > 0.4f + 0.3f * static_cast<float>(w.shots) && w.shots < 4) {
        char name[32];
        std::snprintf(name, sizeof(name), "walk%02d-%d", w.count, w.shots++);
        test_copy_shot(name);
    }
}

void place_closeup()
{
    if (g_people_record != nullptr) {
        place_walkshot();
        return;
    }
    auto &c = g_closeup;
    if (c.id == 0) {
        return;
    }
    const auto *p = find_id(c.id);
    const auto camera = chase_camera();
    auto *m = camera != 0 ? camera_matrix(camera) : nullptr;
    c.time += 1 / 60.0f;
    if (p == nullptr || m == nullptr || c.time > 1.7f) {
        c.id = 0;
        return;
    }
    const vec up{0, 1, 0}, f = unit(vec{p->forward.x, 0, p->forward.z});
    aim_camera(camera, m, p->at + f * 2.6f + right_of(f) * 1.3f + up * 0.7f, p->at + up * 0.25f);
    if (c.time > 0.35f + 0.45f * static_cast<float>(c.shots) && c.shots < 3) {
        ++c.shots;
        char name[48];
        std::snprintf(name, sizeof(name), "%s%d-%d", c.what, c.count, c.shots);
        test_copy_shot(name);
    }
}

// After the step, so nothing moves it again before the picture is drawn (as in city_shots.cpp)
void place_props_camera()
{
    auto &t = g_props;
    const auto camera = chase_camera();
    if (!t.placed || t.view < 0 || camera == 0 || tcall<uint32_t>(0x00514A50, mem<uint32_t>(0x009682E0), 0) != camera) {
        return;
    }
    auto *m = camera_matrix(camera);
    if (m == nullptr) {
        return;
    }
    const vec f = t.forward, r = right_of(f), up{0, 1, 0};
    const vec phone_man = t.phone_ground + up * 1.05f, pizza_man = t.pizza_ground + up * 1.05f;
    vec phone = phone_man - f * 0.45f + up * 0.45f;
    for (const auto &slot : g.phones) {
        if (slot.who == t.who && g.now - slot.time < 0.3f) {
            phone = slot.middle;
        }
    }
    const vec box = pizza_man - f * 0.38f + up * 0.15f;
    vec eye, target;
    switch (t.view) {
    case 0:
        target = (phone_man + pizza_man) * 0.5f + up * 0.2f;
        eye = target - f * 2.5f + up * 0.25f;
        break;
    case 1:
        target = phone;
        eye = phone - f * 0.95f + r * 0.3f + up * 0.1f;
        break;
    case 2:  // over the right shoulder, which is on the left seen from the hero
        target = phone;
        eye = phone + f * 0.85f - r * 0.6f + up * 0.3f;
        break;
    case 3:
        target = box;
        eye = box - f * 1.2f - r * 0.35f + up * 0.45f;
        break;
    default:
        target = box;
        eye = box - f * 0.25f + r * 1.3f + up * 0.4f;
        break;
    }
    aim_camera(camera, m, eye, target);
}

void aim_camera(uint32_t camera, float *m, vec eye, vec target)
{
    auto &t = g_props;
    const vec z = unit(target - eye);
    const vec x = unit(right_of(z));
    const float level = std::sqrt(std::max(1 - z.y * z.y, 0.0001f));
    const vec top{-z.x / level * z.y, level, -z.z / level * z.y};
    std::copy_n(m, 16, t.old);
    t.camera = camera;
    t.moved = true;
    const vec rows[] = {x, top, z, eye};
    for (int i = 0; i < 4; ++i) {
        m[i * 4] = rows[i].x, m[i * 4 + 1] = rows[i].y, m[i * 4 + 2] = rows[i].z;
    }
    using adjust_t = void(__fastcall *)(uint32_t, uint32_t, bool);
    reinterpret_cast<adjust_t>(mem<uint32_t>(mem<uint32_t>(camera) + 0x298))(camera, 0, false);
}

// ---------------------------------------------------------------------------------------------
// Installation

uint32_t call_target(uint32_t address)
{
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + mem<uint32_t>(address + 1) : 0;
}

bool is_code(uint32_t address, std::initializer_list<uint8_t> bytes, const char *what)
{
    if (std::memcmp(reinterpret_cast<const void *>(address), bytes.begin(), bytes.size()) == 0) {
        return true;
    }
    log_line("%s: unexpected code at 0x%08X, nothing changed", what, static_cast<unsigned>(address));
    return false;
}

bool is_value(uint32_t value, uint32_t expected, const char *what)
{
    if (value == expected) {
        return true;
    }
    log_line("%s: unexpected address 0x%08X, nothing changed", what, static_cast<unsigned>(value));
    return false;
}

template <typename Func>
bool hook_table(uint32_t slot, Func func)
{
    DWORD old = 0;
    if (!VirtualProtect(&mem<uint32_t>(slot), 4, PAGE_EXECUTE_READWRITE, &old)) {
        return false;
    }
    set_vfunc(slot, func);
    VirtualProtect(&mem<uint32_t>(slot), 4, old, &old);
    return true;
}

int parse_key(const char *name, const char *missing)
{
    const auto text = modern_ini::get_string(SECTION, name, missing);
    if (text.size() >= 2 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    if (text.size() == 1 && std::isalnum(static_cast<unsigned char>(text[0])) != 0 && text[0] != '0') {
        return std::toupper(static_cast<unsigned char>(text[0]));
    }
    return 0;
}

std::string parse_pad(const char *name, const char *missing)
{
    auto text = modern_ini::get_string(SECTION, name, missing);
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text == "none" || text == "0" ? std::string{} : text;
}

}  // namespace

bool g_people_installed = false;

static void read_values()
{
    using modern_ini::get_float;
    using modern_ini::get_int;
    g_cfg.frequency = std::clamp(get_float(SECTION, "Frequency", 1), 0.0f, 2.5f);
    g_cfg.most = std::clamp(get_int(SECTION, "MaxPeople", 7), 0, 30);
    g_cfg.pictures = get_int(SECTION, "Phones", 1) != 0;
    g_cfg.panic = get_int(SECTION, "Panic", 1) != 0;
    g_cfg.organic = get_int(SECTION, "CalmAroundSpiderMan", 1) != 0;
    g_cfg.interact = get_int(SECTION, "Interact", 1) != 0;
    g_cfg.bubbles = get_int(SECTION, "SpeechBubbles", 1) != 0;
    g_cfg.smooth = get_int(SECTION, "SmoothMovement", 1) != 0;
    g_cfg.bubble_gap = std::clamp(get_float(SECTION, "SpeechBubblePause", 5), 0.5f, 120.0f);
}

void reload::people()
{
    if (g_people_installed) {
        read_values();
    }
}

void city_people_patch()
{
    using modern_ini::get_float;
    using modern_ini::get_int;
    if (get_int(SECTION, "Enabled", 1) == 0 || !motion_data::load("gestures", city_pose::PARTS)) {
        return;
    }
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    read_values();
    g_cfg.keys[GREET] = parse_key("GreetKey", "G");
    g_cfg.keys[HIGH_FIVE] = parse_key("HighFiveKey", "H");
    g_cfg.keys[SELFIE] = parse_key("SelfieKey", "J");
    g_cfg.pads[GREET] = parse_pad("GreetButton", "dpad_up");
    g_cfg.pads[HIGH_FIVE] = parse_pad("HighFiveButton", "dpad_right");
    g_cfg.pads[SELFIE] = parse_pad("SelfieButton", "dpad_left");
    g_cfg.test_key = parse_key("TestKey", "");
    g_cfg.test_tour = get_int(SECTION, "TestTour", 0) != 0;
    g_cfg.test_props = get_int(SECTION, "TestProps", 0) != 0;
    g_cfg.panic_log = get_int(SECTION, "PanicLog", 0) != 0;
    g_cfg.test_walk = std::clamp(get_int(SECTION, "TestWalk", 0), 0, 600);
    g_cfg.panic_log = g_cfg.panic_log || g_cfg.test_walk > 0;
    g_cfg.test_view = std::clamp(get_int(SECTION, "TestPropsView", 0), 0, PROP_VIEW_COUNT);
    g_seed = GetTickCount() | 1;
    if (char text[512]{}; test_copy_active() && GetEnvironmentVariableA("USM_PEOPLE", text, sizeof(text)) > 0) {
        for (const char *part = std::strtok(text, ";"); part != nullptr; part = std::strtok(nullptr, ";")) {
            if (std::strncmp(part, "Smooth=", 7) == 0) {
                g_cfg.smooth = part[7] != '0';
            } else if (std::strncmp(part, "Record=", 7) == 0) {
                g_people_record = std::fopen(part + 7, "wb");
                if (g_people_record != nullptr) {
                    std::setvbuf(g_people_record, nullptr, _IOFBF, 1 << 20);
                }
            }
        }
        log_line("test: smooth movement %s", g_cfg.smooth ? "on" : "off");
    }

    // All or nothing: without one of these the persons would get stuck
    if (!is_value(call_target(0x006B5989), 0x006A2EB0, "point of interest") || !is_value(mem<uint32_t>(SELECT_SLOT), SELECT, "reaction") ||
        !is_value(mem<uint32_t>(IDLE_SLOT), IDLE, "waiting") || !is_value(call_target(0x004A8A8D), 0x004D0E00, "pose") ||
        !is_code(0x006A2EB0, {0x6A, 0xFF, 0x68, 0x64, 0xED, 0x83, 0x00}, "point of interest") ||
        !is_code(SELECT, {0x8B, 0x44, 0x24, 0x04, 0x83, 0xEC, 0x40}, "reaction") || !is_code(IDLE, {0x8B, 0x44, 0x24, 0x04, 0x83, 0xEC, 0x28}, "waiting") ||
        !is_code(0x005D70B1, {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8}, "step") ||
        !is_code(0x0076E99E, {0xA1, 0x94, 0x1F, 0x97, 0x00}, "picture")) {
        return;
    }
    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    g_original_world_end = call_target(0x0054E56D);
    if (g_original_step == 0 || g_original_picture == 0 || g_original_world_end == 0) {
        log_line("unexpected calls, nothing changed");
        return;
    }
    if (!hook_table(SELECT_SLOT, select_reaction) || !hook_table(IDLE_SLOT, idle_reaction)) {
        log_line("tables are not writable");
        return;
    }
    ui::prepare();
    REDIRECT(0x006B5989, choose_point);
    if (g_cfg.organic) {
        if (call_target(DODGE_CALL) == DODGE) {
            REDIRECT(DODGE_CALL, dodge_figure);
        } else {
            log_line("unexpected code at 0x%08X, people jump aside as in the original", DODGE_CALL);
        }
    }
    REDIRECT(0x004A8A8D, pose_ready);
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    REDIRECT(0x0054E56D, world_end);
    // Own switch: without it the points are corrected in the next step of the game
    if (is_value(call_target(ADD_POINT_CALL), ADD_POINT, "new point") && is_code(ADD_POINT, {0x53, 0x56, 0x57, 0xE8}, "new point")) {
        REDIRECT(ADD_POINT_CALL, add_figure_point);
    }
    if (!is_code(0x006BD150, {0x56, 0x8B, 0x74, 0x24, 0x08, 0x85, 0xF6}, "old points")) {
        g_can_remove = false;
    }
    city_voices::settings voices;
    voices.vendors = std::clamp(get_float(SECTION, "Vendors", 0.4f), 0.0f, 1.0f);
    voices.voices = get_int(SECTION, "Voices", 1) != 0;
    voices.pause = std::clamp(get_float(SECTION, "VoicePause", 15), 3.0f, 300.0f);
    voices.landmarks = get_int(SECTION, "LandmarkThoughts", 1) != 0;
    voices.log = g_cfg.log;
    city_voices::install(voices);
    g_people_installed = true;
    log_line("ready");
}

// ---------------------------------------------------------------------------------------------

namespace city_people {

bool enabled() { return g_people_installed; }

bool hero_greets() { return g_people_installed && g_duo.active && g_duo.running; }

person_id nearest(const float (&from)[3], float radius)
{
    const vec at{from[0], from[1], from[2]};
    const person_t *best = nullptr;
    for (int i = 0; g.playing && !g.mission && i < g_used; ++i) {
        const auto &p = g_people[i];
        const float distance = length(p.at - at);
        if (p.actor != 0 && !p.foreign && p.now == phase::calm && p.gesture == city_pose::NO_GESTURE && distance < radius) {
            radius = distance;
            best = &p;
        }
    }
    return best != nullptr ? best->id : 0;
}

bool is_there(person_id who)
{
    const auto *p = find_id(who);
    return p != nullptr && !p->foreign;
}

bool is_taken(person_id who)
{
    const auto *p = find_id(who);
    return p != nullptr && p->now == phase::taken;
}

void block_hints(bool on) { g.blocked = on; }

bool get_info(person_id who, person_info &out)
{
    const auto *p = find_id(who);
    if (p == nullptr) {
        return false;
    }
    const vec head = g.now - p->head_time < 0.3f ? p->head : p->at + vec{0, 0.95f, 0};
    out = {{p->at.x, p->at.y, p->at.z}, {head.x, head.y, head.z}, p->woman, p->foreign || p->now != phase::calm};
    return true;
}

bool take(person_id who)
{
    auto *p = find_id(who);
    if (p == nullptr || p->foreign || p->now == phase::taken) {
        return false;
    }
    hold_person(*p);
    p->look_away = false;
    return true;
}

void release(person_id who)
{
    if (auto *p = find_id(who); p != nullptr && p->now == phase::taken && !(g_duo.active && g_duo.who == who)) {
        calm_down(*p, 20);
    }
}

void look_at(person_id who, const float (&point)[3])
{
    if (auto *p = find_id(who); p != nullptr && p->now == phase::taken) {
        p->look_away = true;
        p->look = {point[0], point[1], point[2]};
    }
}

void look_at_hero(person_id who)
{
    if (auto *p = find_id(who); p != nullptr && p->now == phase::taken) {
        p->look_away = false;
    }
}

void show(person_id who, gesture what, float seconds)
{
    static constexpr gesture_id GESTURES[] = {city_pose::NO_GESTURE, city_pose::WAVE,   city_pose::BIG_WAVE, city_pose::SMALL_WAVE, city_pose::FIST,
                                              city_pose::THANKS,     city_pose::FRIGHT, city_pose::HEAD,     city_pose::PICTURE};
    auto *p = find_id(who);
    if (p == nullptr || p->now != phase::taken || static_cast<size_t>(what) >= std::size(GESTURES)) {
        return;
    }
    if (what == STAND) {
        p->stop = p->gesture != city_pose::NO_GESTURE;
    } else {
        start_gesture(*p, GESTURES[what], std::max(seconds, 1.0f));
    }
}

void say(person_id who, const char *text, float seconds)
{
    if (auto *p = find_id(who); p != nullptr && p->now == phase::taken && text != nullptr) {
        speak(*p, text, seconds);
        p->hidden = false;
    }
}

}  // namespace city_people
