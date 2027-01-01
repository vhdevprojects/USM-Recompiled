// Feats for special costumes, rewards of the new encounters and what they mean for the city goals.

#include "rewards.h"

#include "arena.h"
#include "daytime.h"
#include "controller_ini.h"
#include "language.h"
#include "settings_reload.h"
#include "pizza.h"
#include "storm_race.h"
#include "stats.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iterator>

namespace {

using suits::suit_t;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

constexpr const char *SECTION = "Rewards";

struct {
    bool feats = true;
    bool goals = true;
    int hidden = 1;  // 0 = never, 1 = costumes with open feats, 2 = every locked one
    int boss = 8;
    int storm = 3;
} g_cfg;

// Saved variables of the scripts, numbers as floats
float *script_values(uint32_t offset)
{
    const auto holder = mem<uint32_t>(0x00965EEC);
    const auto block = holder != 0 ? mem<uint32_t>(holder + 4) : 0;
    return block != 0 ? reinterpret_cast<float *>(block + offset) : nullptr;
}

double script_sum(uint32_t offset, int count = 1)
{
    const auto *values = script_values(offset);
    double sum = 0;
    for (int i = 0; values != nullptr && i < count; ++i) {
        sum += values[i] > 0 && values[i] < 1000000 ? static_cast<double>(values[i]) : 0.0;
    }
    return sum;
}

int bits(const char *key)
{
    return __builtin_popcount(static_cast<unsigned>(suits::feat(key)));
}

double from_stats(stats::id what, double factor = 1)
{
    return stats::value(what) * factor;
}

// A feat of something that is switched off is left out, otherwise its costume would be locked for good.
struct {
    bool arena = true;
    bool crimes = true;
    bool gangs = true;
    bool pizza = true;
} g_on;

// Bosses of the arena by their place in FIGHTS of arena.cpp, which stats.cpp stores as bits
enum boss_t { BOSS_RHINO = 3, BOSS_ELECTRO = 4, BOSS_BEETLE = 5, BOSS_SABLE = 8, BOSS_CARNAGE = 9, BOSS_FINALE = 10 };

template <boss_t BOSS>
double beaten()
{
    return (stats::record().bosses >> BOSS & 1u) != 0 ? 1.0 : 0.0;
}

bool with_arena() { return g_on.arena; }
bool with_crimes() { return g_on.crimes; }

// What can stand in Need= of a suit.ini. The first group reads the savegame and works for everything done before.
struct feat_t {
    const char *key;
    double (*now)();
    bool statistics;  // needs [Awards] Enabled=1
    language::phrase text;
    bool (*possible)() = nullptr;  // false = switched off, the feat is left out
};

constexpr feat_t FEATS[] = {
    {"events", [] { return script_sum(0x7B8); }, false,
     words<"City events", "Événements en ville", "Stadtereignisse", "Sucesos en la ciudad", "Eventi in città">},
    {"collected", [] { return script_sum(0x1068, 4); }, false,
     words<"Tokens found in the city", "Symboles trouvés en ville", "Symbole in der Stadt gefunden", "Símbolos hallados en la ciudad", "Simboli trovati in città">},
    {"tours", [] { return script_sum(0x156C); }, false,
     words<"Combat tours", "Tournées de combat", "Kampftouren", "Rondas de combate", "Giri di combattimento">},
    {"races", [] { return script_sum(0x770, 4); }, false,
     words<"Races won", "Courses gagnées", "Rennen gewonnen", "Carreras ganadas", "Gare vinte">},
    {"storm", [] { return std::max(script_sum(0x1050), script_sum(0x1054, 5)); }, false,
     words<"Races against Johnny Storm", "Courses contre Johnny Storm", "Rennen gegen Johnny Storm", "Carreras contra Johnny Storm", "Gare contro Johnny Storm">},
    {"finished", [] { return script_sum(0x3C) > 0.5 ? 1.0 : 0.0; }, false,
     words<"Finish the story", "Termine l'histoire", "Beende die Story", "Termina la historia", "Completa la storia">},
    {"enemies", [] { return script_sum(0x79C, 4); }, false,
     words<"Gang members defeated", "Membres de gangs battus", "Bandenmitglieder besiegt", "Pandilleros derrotados", "Membri delle bande sconfitti">},

    {"gangs", [] { return static_cast<double>(bits("gangs")); }, false,
     words<"Gang bosses of different gangs caught", "Chefs de gangs différents capturés", "Bosse verschiedener Banden gefangen", "Jefes de bandas distintas atrapados", "Boss di bande diverse catturati">, [] { return g_on.gangs; }},
    {"sable", [] { return suits::feat("sable") > 0 ? 1.0 : 0.0; }, false,
     words<"Arena: beat Silver Sable as Venom", "Arène : bats Silver Sable avec Venom", "Arena: besiege Silver Sable als Venom", "Arena: vence a Silver Sable con Veneno", "Arena: batti Silver Sable con Venom">, with_arena},
    {"courses", [] { return static_cast<double>(bits("courses")); }, false,
     words<"Different free races against Johnny Storm", "Courses libres contre Johnny Storm", "Verschiedene freie Rennen gegen Johnny Storm", "Carreras libres contra Johnny Storm", "Gare libere contro Johnny Storm">, [] { return storm_race::is_available(); }},
    {"jobs", [] { return static_cast<double>(suits::feat("jobs")); }, false,
     words<"Side jobs for passers-by", "Services rendus aux passants", "Nebenaufträge für Passanten", "Encargos de peatones", "Incarichi dei passanti">},

    {"pizzas", [] { return static_cast<double>(pizza::delivered()); }, false,
     words<"Pizzas delivered", "Pizzas livrées", "Pizzen ausgeliefert", "Pizzas entregadas", "Pizze consegnate">, [] { return g_on.pizza; }},
    {"perfect_pizzas", [] { return static_cast<double>(pizza::perfect()); }, false,
     words<"Pizzas delivered hot and as new", "Pizzas livrées chaudes et intactes", "Pizzen heiß und unbeschädigt ausgeliefert",
           "Pizzas entregadas calientes e intactas", "Pizze consegnate calde e intatte">, [] { return g_on.pizza; }},

    {"swung", [] { return from_stats(stats::SWUNG, 0.001); }, true,
     words<"Kilometres swung", "Kilomètres en toile", "Kilometer geschwungen", "Kilómetros balanceados", "Chilometri oscillati">},
    {"speed", [] { return from_stats(stats::TOP_SPEED, 3.6); }, true,
     words<"Top speed in km/h", "Vitesse maximale en km/h", "Höchste Geschwindigkeit in km/h", "Velocidad máxima en km/h", "Velocità massima in km/h">},
    {"streak", [] { return from_stats(stats::STREAK); }, true,
     words<"Crimes stopped in a row", "Crimes arrêtés d'affilée", "Verbrechen in Folge gestoppt", "Crímenes seguidos detenidos", "Crimini fermati di fila">, with_crimes},
    {"hard", [] { return from_stats(stats::HARD_CRIMES); }, true,
     words<"Crimes on the difficulty ULTIMATE", "Crimes en difficulté ULTIMATE", "Verbrechen auf dem Grad ULTIMATE", "Crímenes en dificultad ULTIMATE", "Crimini a difficoltà ULTIMATE">, with_crimes},
    {"chases", [] { return from_stats(stats::CAR_CHASES); }, true,
     words<"Car chases stopped", "Poursuites en voiture arrêtées", "Verfolgungsjagden gestoppt", "Persecuciones en coche detenidas", "Inseguimenti in auto fermati">, with_crimes},
    {"villains", [] { return from_stats(stats::VILLAINS); }, true,
     words<"Crimes with a super villain", "Crimes avec un super-vilain", "Verbrechen mit einem Superschurken", "Crímenes con un supervillano", "Crimini con un supercriminale">, with_crimes},
    {"rampages", [] { return from_stats(stats::RAMPAGES); }, true,
     words<"Rampages as Carnage", "Déchaînements avec Carnage", "Raserei als Carnage", "Frenesís con Matanza", "Furie con Carnage">},
    {"victims", [] { return from_stats(stats::VICTIMS); }, true,
     words<"Victims as Venom or Carnage", "Victimes avec Venom ou Carnage", "Opfer als Venom oder Carnage", "Víctimas con Veneno o Matanza", "Vittime con Venom o Carnage">},
    {"bosses", [] { return from_stats(stats::ARENA_BOSSES); }, true,
     words<"Different bosses beaten in the arena", "Boss différents battus dans l'arène", "Verschiedene Bosse in der Arena besiegt", "Jefes distintos vencidos en la arena", "Boss diversi battuti nell'arena">, with_arena},
    {"rush", [] { return from_stats(stats::ARENA_RUSH); }, true,
     words<"Arena: bosses in one series", "Arène : boss en une série", "Arena: Bosse in einer Serie", "Arena: jefes en una serie", "Arena: boss in una serie">, with_arena},
    {"photos", [] { return from_stats(stats::PHOTOS); }, true,
     words<"Photos taken", "Photos prises", "Fotos gemacht", "Fotos hechas", "Foto scattate">},
    {"awards", [] { return from_stats(stats::AWARDS); }, true,
     words<"Awards earned", "Récompenses obtenues", "Auszeichnungen erhalten", "Premios conseguidos", "Premi ottenuti">},
    // Numbers of our own, kept in usm_suits.ini and by the modules
    {"storm_wins", [] { return static_cast<double>(storm_race::wins()); }, false,
     words<"Free races won against Johnny Storm", "Courses libres gagnées contre Johnny Storm", "Freie Rennen gegen Johnny Storm gewonnen", "Carreras libres ganadas a Johnny Storm", "Gare libere vinte contro Johnny Storm">,
     [] { return storm_race::is_available(); }},
    {"boss_wins", [] { return static_cast<double>(suits::feat("boss_wins")); }, false,
     words<"Gang bosses caught", "Chefs de gangs capturés", "Bandenbosse gefangen", "Jefes de bandas atrapados", "Boss di bande catturati">,
     [] { return g_on.gangs; }},
    {"night", [] { return static_cast<double>(suits::feat("night")); }, false,
     words<"Crimes stopped at night", "Crimes arrêtés la nuit", "Verbrechen bei Nacht gestoppt", "Crímenes detenidos de noche", "Crimini fermati di notte">,
     with_crimes},

    // Statistics
    {"fights", [] { return from_stats(stats::FIGHTS); }, true,
     words<"Street fights and gang wars stopped", "Bagarres et guerres de gangs arrêtées", "Schlägereien und Bandenkriege gestoppt", "Peleas y guerras de bandas detenidas", "Risse e guerre tra bande fermate">,
     with_crimes},
    {"foot", [] { return from_stats(stats::FOOT_CHASES); }, true,
     words<"Fleeing crooks caught on foot", "Fuyards rattrapés à pied", "Flüchtende zu Fuß gestellt", "Fugitivos atrapados a pie", "Fuggitivi presi a piedi">,
     with_crimes},
    {"rescues", [] { return from_stats(stats::RESCUES); }, true,
     words<"People rescued", "Personnes sauvées", "Menschen gerettet", "Personas rescatadas", "Persone salvate">,
     with_crimes},
    {"air", [] { return from_stats(stats::AIR_TIME); }, true,
     words<"Seconds in the air without a wall", "Secondes en l'air sans mur", "Sekunden in der Luft ohne Wand", "Segundos en el aire sin paredes", "Secondi in aria senza muri">},
    {"waves_hard", [] { return from_stats(stats::WAVES_HARD); }, true,
     words<"Arena HARD: waves survived", "Arène DIFFICILE : vagues survécues", "Arena SCHWER: Wellen überstanden", "Arena DIFÍCIL: oleadas superadas", "Arena DIFFICILE: ondate superate">,
     with_arena},
    {"waves_bosses", [] { return from_stats(stats::WAVES_BOSSES); }, true,
     words<"Arena GANG BOSSES: waves survived", "Arène CHEFS DE GANG : vagues survécues", "Arena BANDENBOSSE: Wellen überstanden", "Arena JEFES DE BANDAS: oleadas superadas", "Arena BOSS DELLE BANDE: ondate superate">,
     with_arena},

    // Single bosses of the arena
    {"rhino", beaten<BOSS_RHINO>, true,
     words<"Arena: beat Rhino", "Arène : bats Rhino", "Arena: besiege Rhino", "Arena: vence a Rhino", "Arena: batti Rhino">, with_arena},
    {"electro", beaten<BOSS_ELECTRO>, true,
     words<"Arena: beat Electro", "Arène : bats Electro", "Arena: besiege Electro", "Arena: vence a Electro", "Arena: batti Electro">, with_arena},
    {"beetle", beaten<BOSS_BEETLE>, true,
     words<"Arena: beat Beetle as Spider-Man", "Arène : bats le Scarabée avec Spider-Man", "Arena: besiege Beetle als Spider-Man", "Arena: vence al Escarabajo con Spider-Man", "Arena: batti Beetle con Spider-Man">, with_arena},
    {"sable_spider", beaten<BOSS_SABLE>, true,
     words<"Arena: beat Silver Sable as Peter", "Arène : bats Silver Sable avec Peter", "Arena: besiege Silver Sable als Peter", "Arena: vence a Silver Sable con Peter", "Arena: batti Silver Sable con Peter">, with_arena},
    {"carnage_boss", beaten<BOSS_CARNAGE>, true,
     words<"Arena: beat Carnage", "Arène : bats Carnage", "Arena: besiege Carnage", "Arena: vence a Matanza", "Arena: batti Carnage">, with_arena},
    {"finale", beaten<BOSS_FINALE>, true,
     words<"Arena: beat Venom in the finale", "Arène : bats Venom dans le final", "Arena: besiege Venom im Finale", "Arena: vence a Veneno en el final", "Arena: batti Venom nel finale">, with_arena},
};

const feat_t *find_feat(const std::string &key)
{
    const auto it = std::find_if(std::begin(FEATS), std::end(FEATS), [&](const feat_t &f) { return key == f.key; });
    return it != std::end(FEATS) ? &*it : nullptr;
}

bool has_statistics()
{
    static const bool s_on = modern_ini::get_int("Awards", "Enabled", 1) != 0;
    return s_on;
}

// "events 30, collected 30". What is not known or cannot be counted is left out, so nothing is ever locked for good.
template <typename F>
void each_need(const suit_t &suit, F &&use)
{
    const auto &text = suit.need;
    for (size_t at = 0; g_cfg.feats && at < text.size();) {
        auto end = text.find(',', at);
        end = end == std::string::npos ? text.size() : end;
        auto part = text.substr(at, end - at);
        at = end + 1;
        part.erase(0, part.find_first_not_of(' '));
        const auto space = part.find(' ');
        if (space == std::string::npos) {
            continue;
        }
        const auto *feat = find_feat(part.substr(0, space));
        const int goal = std::atoi(part.c_str() + space + 1);
        if (feat != nullptr && goal > 0 && (!feat->statistics || has_statistics()) && (feat->possible == nullptr || feat->possible())) {
            use(*feat, goal);
        }
    }
}

// The four kinds of goals between the missions, as the function handle_objective_list of the scripts checks them after
// each event. Only what is complete is marked; the marker of the next mission reads gv_master_prog all the time.
void check_city_goals()
{
    constexpr int STEPS = 13;
    const auto *needed = script_values(0x1788);  // gv_obj_list_needed
    const auto *wanted = script_values(0x164C);  // gv_shen_req
    const auto *tours = script_values(0x1680);
    const auto *races = script_values(0x16B4);
    const auto *tokens = script_values(0x16E8);
    auto *events = script_values(0x171C);
    auto *all = script_values(0x1750);           // gv_master_prog
    if (needed == nullptr) {
        return;
    }
    const auto done = script_sum(0x7B8);
    for (int i = 0; i < STEPS; ++i) {
        if (wanted[i] >= 0 && done >= static_cast<double>(wanted[i]) && !(events[i] > 0.5f)) {
            events[i] = 1;
        }
    }
    for (int i = 0; i < STEPS && tours[i] > 0.5f && races[i] > 0.5f && tokens[i] > 0.5f && events[i] > 0.5f; ++i) {
        if (all[i] > 0.5f) {
            continue;
        }
        all[i] = 1;
        *script_values(0x7B0) = 1;  // gv_shen_speed_normal
        if (i > 0 && i == static_cast<int>(std::lround(*needed))) {
            suits::tell(tr<"ALL CITY GOALS COMPLETE", "OBJECTIFS EN VILLE TERMINÉS", "ALLE STADTZIELE ERREICHT", "OBJETIVOS DE LA CIUDAD LISTOS", "OBIETTIVI IN CITTÀ COMPLETATI">(),
                        tr<"A new story mission is available", "Une nouvelle mission est disponible", "Eine neue Mission der Story ist da", "Hay una nueva misión de la historia", "È disponibile una nuova missione">());
        }
    }

    // The page "City goals" shows these two. The script function set_game_info_num(str,num) reads its values below the
    // top of the stack, the pointer to the top stands at +0x184.
    if (mem<uint8_t>(0x00663B90) == 0x83 && mem<uint32_t>(0x009682E0) != 0) {
        for (const char *name : {"CITY_EVENTS_COMPLETED_TOT_COUNT", "CITY_EVENTS_COMPLETED_COUNT"}) {
            struct {
                const char *text;
                float number;
            } values{name, static_cast<float>(done)};
            alignas(8) uint8_t stack[0x190]{};
            *reinterpret_cast<uint32_t *>(stack + 0x184) = reinterpret_cast<uint32_t>(&values + 1);
            using set_t = bool(__fastcall *)(uint32_t, uint32_t, void *, int);
            reinterpret_cast<set_t>(0x00663B90)(0, 0, stack, 0);
        }
    }
}

void count_city_event()
{
    auto *events = script_values(0x7B8);
    if (!g_cfg.goals || events == nullptr || !(*events >= 0 && *events < 100000)) {
        return;
    }
    *events += 1;
    suits::skip_payment("events", *events);  // it has its own reward
    check_city_goals();
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace rewards {

int gang_boss_caught(int gang)
{
    if (arena::is_session() || gang < 0 || gang >= GANGS) {
        return 0;
    }
    suits::set_feat("gangs", suits::feat("gangs") | 1 << gang);
    suits::set_feat("boss_wins", suits::feat("boss_wins") + 1);
    count_city_event();
    return suits::job_done(g_cfg.boss);
}

int sable_beaten()
{
    suits::set_feat("sable", suits::feat("sable") + 1);
    return 0;
}

int storm_race_won(int course, bool record)
{
    if (arena::is_session() || course < 0 || course >= STORM_COURSES) {
        return 0;
    }
    suits::set_feat("courses", suits::feat("courses") | 1 << course);
    return suits::job_done(g_cfg.storm + (record ? 2 : 0));
}

bool gang_boss_was_caught(int gang)
{
    return (suits::feat("gangs") >> gang & 1) != 0;
}

bool storm_course_was_won(int course)
{
    return (suits::feat("courses") >> course & 1) != 0;
}

void side_job_done()
{
    if (!arena::is_session()) {
        suits::set_feat("jobs", suits::feat("jobs") + 1);
        count_city_event();
    }
}

void crime_stopped()
{
    if (!arena::is_session() && daytime::now().night > 0.5f) {
        suits::set_feat("night", suits::feat("night") + 1);
    }
}

bool feats_done(const suit_t &suit)
{
    if (suits::is_spider_symbol(&suit)) {
        return suits::is_unlocked(suit);  // by the story alone
    }
    bool done = true;
    each_need(suit, [&](const feat_t &feat, int goal) { done = done && feat.now() + 0.001 >= goal; });
    return done;
}

bool is_hidden(const suit_t &suit)
{
    if (g_cfg.hidden == 0 || suits::is_unlocked(suit)) {
        return false;
    }
    return g_cfg.hidden == 2 || !feats_done(suit);
}

std::vector<need_state> needs(const suit_t &suit)
{
    std::vector<need_state> list;
    if (suits::is_spider_symbol(&suit)) {
        list.push_back({find_feat("finished")->text.get(), suits::is_unlocked(suit) ? 1 : 0, 1});
    }
    each_need(suit, [&](const feat_t &feat, int goal) {
        list.push_back({feat.text.get(), std::min(static_cast<int>(feat.now() + 0.001), goal), goal});
    });
    return list;
}

void check()
{
    if (!g_cfg.feats) {
        return;
    }
    const int known = suits::feat("known");
    const bool first = known < 5;  // everything done before stays quiet, the statistics come a little later
    std::string names;
    int count = 0;
    for (const auto &suit : suits::all()) {
        if (suit.need.empty()) {
            continue;
        }
        const auto key = "seen." + suit.key();
        if (suits::feat(key.c_str()) != 0 || !feats_done(suit)) {
            continue;
        }
        suits::set_feat(key.c_str(), 1);
        if (!first && !suits::is_unlocked(suit)) {
            names = suit.name;
            ++count;
        }
    }
    if (first) {
        suits::set_feat("known", known + 1);
    }
    if (count > 0) {
        suits::tell(tr<"SPECIAL COSTUME REVEALED", "COSTUME SPÉCIAL DÉVOILÉ", "BESONDERES KOSTÜM ENTHÜLLT", "TRAJE ESPECIAL REVELADO", "COSTUME SPECIALE SVELATO">(),
                    count == 1 ? names : names + " +" + std::to_string(count - 1));
    }
}

static void read_values()
{
    using namespace modern_ini;
    g_cfg.feats = get_int(SECTION, "Feats", 1) != 0;
    g_cfg.goals = get_int(SECTION, "CityGoals", 1) != 0;
    g_cfg.hidden = std::clamp(get_int(SECTION, "Hidden", 1), 0, 2);
    g_cfg.boss = std::clamp(get_int(SECTION, "GangBoss", 10), 0, 100);
    g_cfg.storm = std::clamp(get_int(SECTION, "StormRace", 5), 0, 100);
    g_on.arena = get_int("Arena", "Enabled", 1) != 0;
    g_on.crimes = get_int("Crimes", "Enabled", 1) != 0;
    g_on.gangs = get_int("GangBoss", "Enabled", 1) != 0;
    g_on.pizza = get_int("SideJobs", "Enabled", 1) != 0 && get_int("SideJobs", "Pizza", 100) > 0;
}

}  // namespace rewards

void rewards_patch()
{
    rewards::read_values();
}

void reload::rewards()
{
    ::rewards::read_values();
}
