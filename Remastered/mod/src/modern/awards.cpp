// The page works like the one of the costumes (wardrobe.cpp): it covers the picture of the paused game, and as long as
// it is open the step of the game is left out, so nothing in the menu below changes.

#include "awards.h"

#include "arena.h"
#include "award_icons.h"
#include "controller.h"
#include "controller_ini.h"
#include "pad_names.h"
#include "language.h"
#include "rich_text.h"
#include "menu_shared.h"
#include "stats.h"
#include "suits.h"
#include "ui_canvas.h"
#include "wardrobe.h"

#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

using stats::value;

constexpr const char *SECTION = "Awards";
constexpr float PI = 3.14159265f;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    using func_t = R(__cdecl *)(Args...);
    return reinterpret_cast<func_t>(address)(args...);
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

bool g_installed = false;
bool g_test_page = false;
int g_test_key = 0;
std::string g_test_award;

// ---------------------------------------------------------------------------------------------
// Awards

// Without the file of the pictures (award_icons.h)
enum group_t { STORY, CITY, CRIME, SWING, COMBAT, ARENA, STYLE };
constexpr ui::symbol_id GROUP_SYMBOLS[] = {ui::SYM_SPIDER, ui::SYM_FLAG, ui::SYM_CROSS, ui::SYM_WEB, ui::SYM_CLAW, ui::SYM_VENOM, ui::SYM_PETER};

struct award_t {
    const char *id;  // in usm_awards.ini, never change it
    group_t group;
    stats::id what;
    double goal;
    int tokens;
    bool secret;
    language::phrase name;
    language::phrase text;
};

constexpr award_t AWARDS[] = {
    // Story
    {"origin", STORY, stats::STORY, 1, 3, false,
     words<"BITTEN OFF MORE", "MORDU DE JUSTICE", "ANGEBISSEN", "PICADO POR EL BICHO", "MORSO DAL DOVERE">,
     words<"Finish the first chapter", "Termine le premier chapitre", "Beende das erste Kapitel", "Termina el primer capítulo", "Completa il primo capitolo">},
    {"story_8", STORY, stats::STORY, 8, 5, false,
     words<"READ ALL ABOUT IT!", "DEMANDEZ LE JOURNAL !", "EXTRABLATT!", "¡EXTRA, EXTRA!", "EDIZIONE STRAORDINARIA!">,
     words<"Finish a quarter of the story", "Termine un quart de l'histoire", "Beende ein Viertel der Story", "Termina un cuarto de la historia", "Completa un quarto della storia">},
    {"story_16", STORY, stats::STORY, 16, 8, false,
     words<"TO BE CONTINUED...", "À SUIVRE...", "FORTSETZUNG FOLGT...", "CONTINUARÁ...", "CONTINUA...">,
     words<"Finish half of the story", "Termine la moitié de l'histoire", "Beende die Hälfte der Story", "Termina la mitad de la historia", "Completa metà della storia">},
    {"finale", STORY, stats::FINISHED, 1, 15, false,
     words<"LAST PAGE, LAST PUNCH", "DERNIÈRE PAGE, DERNIER COUP", "LETZTE SEITE, LETZTER SCHLAG", "ÚLTIMA PÁGINA, ÚLTIMO GOLPE", "ULTIMA PAGINA, ULTIMO PUGNO">,
     words<"Finish the story", "Termine l'histoire", "Beende die Story", "Termina la historia", "Completa la storia">},
    {"villains_5", STORY, stats::STORY_BOSSES, 5, 8, false,
     words<"VILLAIN OF THE MONTH CLUB", "LE CLUB DES MÉCHANTS", "SCHURKE DES MONATS", "EL CLUB DE LOS VILLANOS", "IL CLUB DEI CATTIVI">,
     words<"Beat 5 bosses of the story", "Bats 5 boss de l'histoire", "Besiege 5 Bosse der Story", "Vence a 5 jefes de la historia", "Sconfiggi 5 boss della storia">},

    // City
    {"races_10", CITY, stats::RACES, 10, 5, false,
     words<"BEAT THE CROSSTOWN BUS", "PLUS VITE QUE LE BUS", "SCHNELLER ALS DER BUS", "MÁS RÁPIDO QUE EL BUS", "PIÙ VELOCE DELL'AUTOBUS">,
     words<"Win 10 races", "Gagne 10 courses", "Gewinne 10 Rennen", "Gana 10 carreras", "Vinci 10 gare">},
    {"races_40", CITY, stats::RACES, 40, 12, false,
     words<"NO SPEED LIMIT UP HERE", "PAS DE LIMITE LÀ-HAUT", "HIER OBEN KEIN TEMPOLIMIT", "AQUÍ ARRIBA NO HAY RADARES", "QUASSÙ NIENTE AUTOVELOX">,
     words<"Win 40 races", "Gagne 40 courses", "Gewinne 40 Rennen", "Gana 40 carreras", "Vinci 40 gare">},
    {"torch_5", CITY, stats::HUMAN_TORCH, 5, 12, false,
     words<"HOTHEAD GOES HOME", "TÊTE BRÛLÉE", "HITZKOPF ABGEKÜHLT", "CABEZA CALIENTE", "TESTA CALDA">,
     words<"Win all 5 races against Johnny Storm", "Gagne les 5 courses contre Johnny Storm", "Gewinne alle 5 Rennen gegen Johnny Storm", "Gana las 5 carreras a Johnny Storm", "Vinci tutte le 5 gare contro Johnny Storm">},
    {"tours_30", CITY, stats::TOURS, 30, 12, false,
     words<"GRAND TOUR OF BRUISES", "LE TOUR DES BLEUS", "RUNDREISE MIT BEULEN", "LA RUTA DE LOS MORATONES", "IL GIRO DEI LIVIDI">,
     words<"Win 30 combat tours", "Gagne 30 tournées de combat", "Gewinne 30 Kampftouren", "Gana 30 rondas de combate", "Vinci 30 giri di combattimento">},
    {"collected_50", CITY, stats::COLLECTED, 50, 6, false,
     words<"FINDERS KEEPERS", "QUI TROUVE GARDE", "WER'S FINDET, DEM GEHÖRT'S", "QUIEN LO ENCUENTRA SE LO QUEDA", "CHI TROVA TIENE">,
     words<"Collect 50 tokens in the city", "Ramasse 50 symboles en ville", "Sammle 50 Symbole in der Stadt", "Recoge 50 símbolos en la ciudad", "Raccogli 50 simboli in città">},
    {"collected_150", CITY, stats::COLLECTED, 150, 14, false,
     words<"NEAT FREAK OF NEW YORK", "MANIAQUE DU RANGEMENT", "NEW YORK IST BESENREIN", "MANIÁTICO DEL ORDEN", "MANIACO DELL'ORDINE">,
     words<"Collect 150 tokens in the city", "Ramasse 150 symboles en ville", "Sammle 150 Symbole in der Stadt", "Recoge 150 símbolos en la ciudad", "Raccogli 150 simboli in città">},
    {"island", CITY, stats::ISLAND, 1, 8, false,
     words<"NO FERRY TICKET NEEDED", "SANS BILLET DE FERRY", "OHNE FÄHRTICKET", "SIN BILLETE DE FERRI", "SENZA BIGLIETTO DEL TRAGHETTO">,
     words<"Visit the Statue of Liberty", "Visite la statue de la Liberté", "Besuche die Freiheitsstatue", "Visita la Estatua de la Libertad", "Visita la Statua della Libertà">},
    {"torch", CITY, stats::TORCH, 1, 10, true,
     words<"CARRY A TORCH", "TENIR LE FLAMBEAU", "FEUER UND FLAMME", "LA LLAMA VIVA", "FIAMMA ALTA">,
     words<"Find the token on the torch", "Trouve le symbole sur la torche", "Finde das Symbol auf der Fackel", "Encuentra el símbolo de la antorcha", "Trova il simbolo sulla torcia">},

    // Crimes
    {"events_25", CRIME, stats::EVENTS, 25, 8, false,
     words<"NEIGHBORHOOD WATCH", "VOISINS VIGILANTS", "NACHBARSCHAFTSWACHE", "PATRULLA VECINAL", "RONDA DI QUARTIERE">,
     words<"Stop 25 crimes and city events", "Règle 25 crimes et événements", "Erledige 25 Verbrechen und Stadtereignisse", "Resuelve 25 crímenes y sucesos", "Risolvi 25 crimini ed eventi">},
    {"events_100", CRIME, stats::EVENTS, 100, 15, false,
     words<"THE POLICE OWE YOU COFFEE", "LA POLICE TE DOIT UN CAFÉ", "DIE POLIZEI SCHULDET DIR KAFFEE", "LA POLICÍA TE DEBE UN CAFÉ", "LA POLIZIA TI DEVE UN CAFFÈ">,
     words<"Stop 100 crimes and city events", "Règle 100 crimes et événements", "Erledige 100 Verbrechen und Stadtereignisse", "Resuelve 100 crímenes y sucesos", "Risolvi 100 crimini ed eventi">},
    {"cars_10", CRIME, stats::CAR_CHASES, 10, 10, false,
     words<"LICENSE AND REGISTRATION", "PAPIERS DU VÉHICULE !", "FÜHRERSCHEIN, BITTE!", "PAPELES, POR FAVOR", "PATENTE E LIBRETTO">,
     words<"Stop 10 car chases", "Arrête 10 poursuites en voiture", "Stoppe 10 Verfolgungsjagden mit Autos", "Detén 10 persecuciones en coche", "Ferma 10 inseguimenti in auto">},
    {"foot_10", CRIME, stats::FOOT_CHASES, 10, 8, false,
     words<"RUN, CROOK, RUN", "COURS, VOYOU, COURS", "LAUF, GAUNER, LAUF", "CORRE, LADRÓN, CORRE", "CORRI, LADRO, CORRI">,
     words<"Catch 10 fleeing crooks on foot", "Attrape 10 fuyards à pied", "Fange 10 flüchtende Gauner zu Fuß", "Atrapa a 10 fugitivos a pie", "Cattura 10 ladri in fuga a piedi">},
    {"robbery_10", CRIME, stats::ROBBERIES, 10, 8, false,
     words<"NO WITHDRAWALS TODAY", "GUICHET FERMÉ", "HEUTE KEINE AUSZAHLUNG", "HOY NO HAY REINTEGROS", "OGGI NIENTE PRELIEVI">,
     words<"Stop 10 robberies", "Arrête 10 braquages", "Verhindere 10 Raubüberfälle", "Impide 10 robos", "Sventa 10 rapine">},
    {"rescue_10", CRIME, stats::RESCUES, 10, 8, false,
     words<"FRIENDLY AMBULANCE", "L'AMBULANCE SYMPA", "KRANKENWAGEN MIT HERZ", "LA AMBULANCIA AMISTOSA", "AMBULANZA AMICHEVOLE">,
     words<"Rescue people 10 times", "Sauve des gens 10 fois", "Rette 10-mal Menschen", "Rescata a gente 10 veces", "Salva qualcuno 10 volte">},
    {"villain", CRIME, stats::VILLAINS, 1, 10, true,
     words<"UNINVITED GUEST", "INVITÉ SURPRISE", "UNGEBETENER GAST", "INVITADO SORPRESA", "OSPITE INATTESO">,
     words<"Stop a crime with a super villain", "Arrête un crime avec un super-vilain", "Stoppe ein Verbrechen mit einem Superschurken", "Frustra un crimen con un supervillano", "Ferma un crimine con un supercriminale">},
    {"spree", CRIME, stats::SPREES, 1, 8, false,
     words<"THREE FOR THE PRICE OF ONE", "TROIS POUR LE PRIX D'UN", "DREI ZUM PREIS VON EINEM", "TRES POR UNO", "TRE AL PREZZO DI UNO">,
     words<"Stop a complete crime spree", "Arrête une série de crimes complète", "Stoppe eine ganze Verbrechensserie", "Detén una ola de crímenes completa", "Ferma un'intera serie di crimini">},
    {"streak_10", CRIME, stats::STREAK, 10, 12, false,
     words<"ON A ROLL", "EN VEINE", "EIN LAUF WIE IM COMIC", "EN RACHA", "IN SERIE POSITIVA">,
     words<"Stop 10 crimes in a row", "Arrête 10 crimes d'affilée", "Stoppe 10 Verbrechen in Folge", "Detén 10 crímenes seguidos", "Ferma 10 crimini di fila">},
    {"hard_10", CRIME, stats::HARD_CRIMES, 10, 12, false,
     words<"ULTIMATE BY NAME", "ULTIME DE NOM", "ULTIMATIV IM NAMEN", "DEFINITIVO DE VERDAD", "ULTIMATE DI NOME">,
     words<"Stop 10 crimes on the difficulty ULTIMATE", "Arrête 10 crimes en difficulté ULTIMATE", "Stoppe 10 Verbrechen auf dem Grad ULTIMATE", "Detén 10 crímenes en dificultad ULTIMATE", "Ferma 10 crimini a difficoltà ULTIMATE">},

    // Swinging and climbing
    {"swung_25", SWING, stats::SWUNG, 25000, 5, false,
     words<"COMMUTER IN TIGHTS", "MÉTRO, BOULOT, TOILE", "PENDLER IM STRAMPLER", "DE CASA AL TRABAJO EN MALLAS", "PENDOLARE IN CALZAMAGLIA">,
     words<"Swing 25 km", "Balance-toi sur 25 km", "Schwinge 25 km", "Balancéate 25 km", "Oscilla per 25 km">},
    {"swung_100", SWING, stats::SWUNG, 100000, 10, false,
     words<"FREQUENT FLYER", "GRAND VOYAGEUR", "VIELFLIEGER", "VIAJERO FRECUENTE", "FREQUENT FLYER">,
     words<"Swing 100 km", "Balance-toi sur 100 km", "Schwinge 100 km", "Balancéate 100 km", "Oscilla per 100 km">},
    {"swung_500", SWING, stats::SWUNG, 500000, 15, false,
     words<"SOMEWHERE OVER BOSTON", "DÉJÀ À BOSTON", "EIGENTLICH SCHON IN BOSTON", "YA CASI EN BOSTON", "ORMAI SEI A BOSTON">,
     words<"Swing 500 km", "Balance-toi sur 500 km", "Schwinge 500 km", "Balancéate 500 km", "Oscilla per 500 km">},
    {"speed_150", SWING, stats::TOP_SPEED, 150 / 3.6, 6, false,
     words<"WHOOSH!", "FIOUUU !", "WUUUSCH!", "¡FIUUU!", "SWOOSH!">,
     words<"Reach 150 km/h", "Atteins 150 km/h", "Erreiche 150 km/h", "Alcanza 150 km/h", "Raggiungi 150 km/h">},
    {"fall_100", SWING, stats::DEEPEST_FALL, 100, 6, false,
     words<"GRAVITY IS A VILLAIN", "LA GRAVITÉ EST UN VILAIN", "SCHURKE NAMENS SCHWERKRAFT", "LA GRAVEDAD ES UNA VILLANA", "LA GRAVITÀ È UNA CATTIVA">,
     words<"Fall 100 m without a web", "Tombe de 100 m sans toile", "Falle 100 m ohne Netz", "Cae 100 m sin telaraña", "Cadi per 100 m senza ragnatela">},
    {"air_60", SWING, stats::AIR_TIME, 60, 10, false,
     words<"THE FLOOR IS LAVA", "LE SOL EST EN LAVE", "DER BODEN IST LAVA", "EL SUELO ES LAVA", "IL PAVIMENTO È LAVA">,
     words<"Stay in the air for 60 seconds, no walls", "Reste en l'air 60 secondes, sans mur", "Bleib 60 Sekunden in der Luft, ohne Wände", "Aguanta 60 segundos en el aire, sin paredes", "Resta in aria 60 secondi, senza muri">},
    {"crawl_5", SWING, stats::CRAWLED, 5000, 6, false,
     words<"WINDOW CLEANERS HATE HIM", "LE CAUCHEMAR DES LAVEURS", "SCHRECK DER FENSTERPUTZER", "TERROR DE LOS LIMPIACRISTALES", "INCUBO DEI LAVAVETRI">,
     words<"Crawl 5 km on walls", "Grimpe 5 km sur les murs", "Krabble 5 km an Wänden", "Trepa 5 km por las paredes", "Striscia per 5 km sui muri">},
    {"run_20", SWING, stats::RUN, 20000, 6, true,
     words<"OUT OF WEB FLUID?", "PLUS DE FLUIDE ?", "NETZFLÜSSIGKEIT ALLE?", "¿SIN FLUIDO?", "FLUIDO FINITO?">,
     words<"Walk 20 km", "Marche 20 km", "Laufe 20 km", "Camina 20 km", "Cammina per 20 km">},

    // Combat
    {"enemies_500", COMBAT, stats::ENEMIES, 500, 10, false,
     words<"POW! BAM! x 500", "PAF ! BOUM ! x 500", "POW! BÄM! x 500", "¡PUM! ¡ZAS! x 500", "POW! BAM! x 500">,
     words<"Defeat 500 gang members", "Bats 500 membres de gangs", "Besiege 500 Bandenmitglieder", "Derrota a 500 pandilleros", "Sconfiggi 500 membri delle bande">},
    {"enemies_1500", COMBAT, stats::ENEMIES, 1500, 15, false,
     words<"GANGS? WHAT GANGS?", "DES GANGS ? QUELS GANGS ?", "BANDEN? WELCHE BANDEN?", "¿BANDAS? ¿QUÉ BANDAS?", "BANDE? QUALI BANDE?">,
     words<"Defeat 1500 gang members", "Bats 1500 membres de gangs", "Besiege 1500 Bandenmitglieder", "Derrota a 1500 pandilleros", "Sconfiggi 1500 membri delle bande">},
    {"combo_5", COMBAT, stats::COMBO, 5, 8, false,
     words<"TAKE A NUMBER", "PRENEZ UN TICKET", "BITTE NUMMER ZIEHEN", "COJAN NÚMERO", "PRENDETE IL NUMERINO">,
     words<"Defeat 5 gang members shortly after each other", "Bats 5 membres de gangs coup sur coup", "Besiege 5 Bandenmitglieder kurz nacheinander", "Derrota a 5 pandilleros casi seguidos", "Sconfiggi 5 membri delle bande in rapida serie">},
    {"cars_thrown", COMBAT, stats::THROWN_CARS, 25, 8, false,
     words<"PARKING VIOLATION", "STATIONNEMENT GÊNANT", "FALSCHPARKER", "MAL APARCADO", "DIVIETO DI SOSTA">,
     words<"Throw 25 cars", "Lance 25 voitures", "Wirf 25 Autos", "Lanza 25 coches", "Lancia 25 auto">},
    {"victims_25", COMBAT, stats::VICTIMS, 25, 8, false,
     words<"DON'T TALK WITH YOUR MOUTH FULL", "ON NE PARLE PAS LA BOUCHE PLEINE", "MIT VOLLEM MUND SPRICHT MAN NICHT", "NO SE HABLA CON LA BOCA LLENA", "NON SI PARLA A BOCCA PIENA">,
     words<"Feed 25 times as Venom or Carnage", "Nourris-toi 25 fois avec Venom ou Carnage", "Stärke dich 25-mal als Venom oder Carnage", "Aliméntate 25 veces con Veneno o Matanza", "Nutriti 25 volte con Venom o Carnage">},
    {"rampage_10", COMBAT, stats::RAMPAGES, 10, 8, true,
     words<"MAXIMUM MOOD SWING", "SAUTE D'HUMEUR MAXIMALE", "MAXIMAL SCHLECHT GELAUNT", "MAL HUMOR MÁXIMO", "MASSIMO MALUMORE">,
     words<"Go on 10 rampages as Carnage", "Déchaîne-toi 10 fois avec Carnage", "Verfalle 10-mal als Carnage in Raserei", "Entra 10 veces en frenesí con Matanza", "Scatena 10 volte la furia di Carnage">},

    // Arena
    {"arena_boss", ARENA, stats::ARENA_WINS, 1, 5, false,
     words<"REMATCH!", "LA REVANCHE !", "REVANCHE!", "¡LA REVANCHA!", "RIVINCITA!">,
     words<"Beat a boss in the arena", "Bats un boss dans l'arène", "Besiege einen Boss in der Arena", "Vence a un jefe en la arena", "Sconfiggi un boss nell'arena">},
    {"arena_all", ARENA, stats::ARENA_BOSSES, 11, 15, false,
     words<"COMPLETE ROGUES GALLERY", "GALERIE DE VILAINS COMPLÈTE", "SCHURKENALBUM VOLL", "GALERÍA DE VILLANOS COMPLETA", "GALLERIA DEI CATTIVI COMPLETA">,
     words<"Beat every boss in the arena", "Bats tous les boss dans l'arène", "Besiege jeden Boss in der Arena", "Vence a todos los jefes en la arena", "Sconfiggi tutti i boss nell'arena">},
    {"arena_rush", ARENA, stats::ARENA_RUSH, 5, 12, false,
     words<"NO BATHROOM BREAKS", "SANS PAUSE PIPI", "KEINE PINKELPAUSE", "SIN PAUSA PARA EL BAÑO", "NIENTE PAUSA BAGNO">,
     words<"Win a boss rush of at least 5 fights", "Gagne une série d'au moins 5 boss", "Gewinne eine Boss-Serie mit mindestens 5 Kämpfen", "Gana una serie de al menos 5 jefes", "Vinci una serie di almeno 5 boss">},
    {"waves_normal", ARENA, stats::WAVES_NORMAL, 5, 5, false,
     words<"WAVE HELLO", "PREMIÈRE VAGUE", "HALLO, WELLE!", "HOLA, OLEADA", "CIAO, ONDATA!">,
     words<"Arena NORMAL: survive 5 waves", "Arène NORMAL : survis à 5 vagues", "Arena NORMAL: überstehe 5 Wellen", "Arena NORMAL: resiste 5 oleadas", "Arena NORMALE: resisti a 5 ondate">},
    {"waves_hard", ARENA, stats::WAVES_HARD, 6, 8, false,
     words<"SURF'S UP", "ÇA DÉFERLE", "SURFEN, ABER HART", "MARULLO DE GOLPES", "MARE MOSSO">,
     words<"Arena HARD: survive 6 waves", "Arène DIFFICILE : survis à 6 vagues", "Arena SCHWER: überstehe 6 Wellen", "Arena DIFÍCIL: resiste 6 oleadas", "Arena DIFFICILE: resisti a 6 ondate">},
    {"waves_master", ARENA, stats::WAVES_MASTER, 8, 12, false,
     words<"HIGH TIDE, HIGH KICKS", "MARÉE DE COUPS DE PIED", "SPRINGFLUT UND SPRUNGTRITT", "MAREA DE PATADAS", "ALTA MAREA, CALCI ALTI">,
     words<"Arena MASTER: survive 8 waves", "Arène MAÎTRE : survis à 8 vagues", "Arena MEISTER: überstehe 8 Wellen", "Arena MAESTRO: resiste 8 oleadas", "Arena MAESTRO: resisti a 8 ondate">},
    {"waves_bosses", ARENA, stats::WAVES_BOSSES, 9, 15, false,
     words<"UNION MEETING ADJOURNED", "RÉUNION DE CHEFS ANNULÉE", "CHEFSITZUNG BEENDET", "JUNTA DE JEFES DISUELTA", "RIUNIONE DEI CAPI SCIOLTA">,
     words<"Arena GANG BOSSES: survive 9 waves", "Arène CHEFS DE GANG : survis à 9 vagues", "Arena BANDENBOSSE: überstehe 9 Wellen", "Arena JEFES DE BANDAS: resiste 9 oleadas", "Arena BOSS DELLE BANDE: resisti a 9 ondate">},

    // Costumes, photos, odds and ends
    {"suit_1", STYLE, stats::SUITS, 1, 3, false,
     words<"RETAIL THERAPY", "THÉRAPIE PAR LE SHOPPING", "FRUSTKAUF", "TERAPIA DE COMPRAS", "SHOPPING TERAPEUTICO">,
     words<"Unlock a costume", "Débloque un costume", "Schalte ein Kostüm frei", "Desbloquea un traje", "Sblocca un costume">},
    {"suit_10", STYLE, stats::SUITS, 10, 8, false,
     words<"AUNT MAY DOES THE LAUNDRY", "TANTE MAY FAIT LA LESSIVE", "TANTE MAY WÄSCHT SCHON WIEDER", "TÍA MAY PONE LA LAVADORA", "ZIA MAY FA IL BUCATO">,
     words<"Unlock 10 costumes", "Débloque 10 costumes", "Schalte 10 Kostüme frei", "Desbloquea 10 trajes", "Sblocca 10 costumi">},
    {"figures", STYLE, stats::FIGURES, 3, 8, false,
     words<"SYMBIOTES NEED STYLE TOO", "LES SYMBIOTES AUSSI ONT DU STYLE", "AUCH SYMBIONTEN HABEN STIL", "LOS SIMBIONTES TAMBIÉN VISTEN", "ANCHE I SIMBIONTI HANNO STILE">,
     words<"Unlock a costume for each figure", "Débloque un costume par personnage", "Schalte für jede Figur ein Kostüm frei", "Desbloquea un traje por figura", "Sblocca un costume per ogni figura">},
    {"photo_1", STYLE, stats::PHOTOS, 1, 3, false,
     words<"SAY CHEESE!", "SOURIEZ !", "BITTE LÄCHELN!", "¡PATATA!", "SORRIDI!">,
     words<"Take a photo in photo mode", "Prends une photo en mode photo", "Mach ein Foto im Fotomodus", "Haz una foto en el modo foto", "Scatta una foto in modalità foto">},
    {"photo_25", STYLE, stats::PHOTOS, 25, 8, false,
     words<"JAMESON WILL PAY FOR THESE", "JAMESON VA PAYER", "JAMESON ZAHLT DAFÜR", "JAMESON PAGARÁ POR ESTO", "JAMESON PAGHERÀ PER QUESTE">,
     words<"Take 25 photos", "Prends 25 photos", "Mach 25 Fotos", "Haz 25 fotos", "Scatta 25 foto">},
    {"night_owl", STYLE, stats::NIGHT_OWL, 1, 3, true,
     words<"HOMEWORK CAN WAIT", "LES DEVOIRS ATTENDRONT", "HAUSAUFGABEN KÖNNEN WARTEN", "LOS DEBERES PUEDEN ESPERAR", "I COMPITI POSSONO ASPETTARE">,
     words<"Play at three in the morning", "Joue à trois heures du matin", "Spiele um drei Uhr nachts", "Juega a las tres de la madrugada", "Gioca alle tre di notte">},
    {"awards_40", STYLE, stats::AWARDS, 40, 15, false,
     words<"TRUE BELIEVER", "VRAI FIDÈLE", "WAHRER GLÄUBIGER", "VERDADERO CREYENTE", "VERO CREDENTE">,
     words<"Earn 40 awards", "Obtiens 40 récompenses", "Erhalte 40 Auszeichnungen", "Consigue 40 premios", "Ottieni 40 premi">},
};
constexpr int AWARD_COUNT = static_cast<int>(std::size(AWARDS));

// All costumes together cost 1530
constexpr int all_tokens()
{
    int sum = 0;
    for (const auto &a : AWARDS) {
        sum += a.tokens;
    }
    return sum;
}
static_assert(all_tokens() <= 1530 / 3);
static_assert(AWARD_COUNT >= 40 && AWARD_COUNT <= 52);

bool is_reached(const award_t &a)
{
    return stats::record().awards.count(a.id) != 0;
}

int reached_count()
{
    return static_cast<int>(std::count_if(std::begin(AWARDS), std::end(AWARDS), is_reached));
}

void grant(const award_t &a)
{
    auto &r = stats::record();
    r.awards[a.id] = stats::UNTOLD;
    r.owed += a.tokens;
    r.values[stats::AWARDS] = reached_count();
    stats::log_line("reached: %s (%s), %d tokens", a.id, a.name.in_english(), a.tokens);
}

void pay()
{
    auto &r = stats::record();
    if (r.owed > 0 && suits::award_won(r.owed, "awards")) {
        r.owed = 0;
    }
}

// ---------------------------------------------------------------------------------------------
// Notice

struct {
    std::string title;
    std::string text;
    int tokens = 0;
    ui::symbol_id symbol = ui::SYM_FLAG;
    const char *picture = nullptr;  // award_icons.h
    float left = 0;  // seconds
    float age = 0;
} g_notice;

bool g_first_contact = false;

void show(const award_t &a)
{
    g_notice = {a.name.get(), a.text.get(), suits::award_tokens(a.tokens), GROUP_SYMBOLS[a.group], a.id, 5.5f, 0};
}

void show_summary(int count, int tokens, bool first)
{
    char title[96];
    std::snprintf(title, sizeof(title), tr<"%d AWARDS EARNED", "%d RÉCOMPENSES OBTENUES", "%d AUSZEICHNUNGEN ERHALTEN", "%d PREMIOS CONSEGUIDOS", "%d PREMI OTTENUTI">(), count);
    g_notice = {title,
                first ? tr<"For your progress so far: pause menu, CITY GOALS", "Pour ta progression : menu pause, OBJECTIFS", "Für deinen bisherigen Fortschritt: Pausenmenü, STADTZIELE", "Por tu progreso: menú de pausa, OBJETIVOS", "Per i tuoi progressi: menu di pausa, OBIETTIVI">()
                      : tr<"See them in the pause menu, CITY GOALS", "À voir dans le menu pause, OBJECTIFS", "Zu sehen im Pausenmenü, STADTZIELE", "Míralos en el menú de pausa, OBJETIVOS", "Guardali nel menu di pausa, OBIETTIVI">(),
                suits::award_tokens(tokens), ui::SYM_FLAG, award_icons::TROPHY, 7, 0};
}

bool notice_possible()
{
    return !var<bool>(0x0095C879) && wardrobe_in_normal_play() && !arena::is_session();
}

void advance_notice(float dt)
{
    if (!notice_possible()) {
        return;  // waits until the HUD is there
    }
    g_notice.age += dt;
    g_notice.left -= dt;
    if (g_notice.left > -0.4f) {
        return;
    }

    std::vector<const award_t *> list;
    int tokens = 0;
    auto &told = stats::record().awards;
    for (const auto &a : AWARDS) {
        if (const auto it = told.find(a.id); it != told.end() && it->second == stats::UNTOLD) {
            list.push_back(&a);
            tokens += a.tokens;
        }
    }
    if (list.empty()) {
        g_first_contact = false;
        return;
    }
    if (list.size() > 3 || (g_first_contact && list.size() > 1)) {
        show_summary(static_cast<int>(list.size()), tokens, g_first_contact);
        for (const auto *a : list) {
            told[a->id] = stats::TOLD;
        }
        g_first_contact = false;
    } else {
        show(*list.front());
        told[list.front()->id] = stats::TOLD;
    }
    stats::save();
}

float text_fit(const ui::canvas &c, const char *text, float size, float room, ui::font font = ui::FONT_TEXT)
{
    const float width = c.text_width(font, text, size);
    return width > room ? size * room / width : size;
}

// Below the notice about tokens (wardrobe.cpp)
void draw_notice(ui::canvas &c)
{
    const float u = c.u;
    const auto &n = g_notice;
    const char *head = tr<"AWARD", "RÉCOMPENSE", "AUSZEICHNUNG", "PREMIO", "PREMIO">();
    char gain[24];
    std::snprintf(gain, sizeof(gain), "+%d", n.tokens);
    const float in = std::clamp(n.age * 5, 0.0f, 1.0f);
    const float gain_width = n.tokens > 0 ? c.text_width(ui::FONT_TEXT, gain, 34 * u) + 50 * u : 0;
    const float room = std::min(c.width * 0.45f, 760 * u);
    const float content = std::min(std::max(c.text_width(ui::FONT_TEXT, n.title.c_str(), 36 * u) + gain_width, c.text_width(ui::FONT_TEXT, n.text.c_str(), 24 * u)), room);
    const float w = content + 170 * u;
    const float h = 118 * u;
    const float x = c.width - ui::standard_margin(c.width, c.height) - w + (1 - in) * (1 - in) * 90 * u;
    const float y = c.height * 0.36f + 104 * u;
    c.alpha = std::min(in, std::clamp(n.left * 3, 0.0f, 1.0f));
    c.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.88f));
    c.keyline(x, y, w, h, ui::TILT);
    if (award_icons::draw_on_notice(c, n.picture, x, y, h)) {
        const float edge = x + award_icons::notice_width(h);
        const float k = h * 0.5f * ui::TILT;
        c.line({edge + k, y}, {edge - k, y + h}, 5 * u, ui::INK);
    } else {
        c.symbol(n.symbol, {x + 64 * u, y + h * 0.5f}, 30 * u, ui::YELLOW);
    }
    const float left = x + 136 * u;
    c.text(ui::FONT_NARROW, head, left, y + 28 * u, 22 * u, ui::CYAN);
    c.text(ui::FONT_TEXT, n.title.c_str(), left, y + 66 * u, text_fit(c, n.title.c_str(), 36 * u, content - gain_width), ui::PAPER);
    c.text(ui::FONT_TEXT, n.text.c_str(), left, y + 98 * u, text_fit(c, n.text.c_str(), 24 * u, content), ui::MUTED);
    if (n.tokens > 0) {
        c.text(ui::FONT_TEXT, gain, x + w - 24 * u, y + 66 * u, 34 * u, ui::YELLOW, 1);
        c.symbol(ui::SYM_GEM, {x + w - 24 * u - c.text_width(ui::FONT_TEXT, gain, 34 * u) - 18 * u, y + 54 * u}, 12 * u);
    }
    c.alpha = 1;
}

// ---------------------------------------------------------------------------------------------
// Input, as in wardrobe.cpp

enum key_id { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_BACK, KEY_CLICK, KEY_TAB_LEFT, KEY_TAB_RIGHT, KEY_FILTER, KEY_COUNT };

struct input_t {
    bool down[KEY_COUNT]{};
    bool pressed[KEY_COUNT]{};
    int rows = 0;  // wheel
};

struct {
    float x = -1;  // 0..1
    float y = -1;
    float idle = 100;  // seconds without movement
} g_pointer;
bool g_down[KEY_COUNT]{};
double g_repeat = 0;

input_t read_input(float dt)
{
    input_t in;
    const auto window = var<HWND>(0x00971F98);
    const bool front = window != nullptr && GetForegroundWindow() == window;
    const auto key = [front](int code) { return front && (GetAsyncKeyState(code) & 0x8000) != 0; };
    const auto pad = [](const char *name) { return gamepad_button_down(name); };
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    gamepad_axes(sticks, l2, r2);

    in.down[KEY_UP] = key(VK_UP) || key('W') || pad("dpad_up") || sticks[1] > 0.6f;
    in.down[KEY_DOWN] = key(VK_DOWN) || key('S') || pad("dpad_down") || sticks[1] < -0.6f;
    in.down[KEY_LEFT] = key(VK_LEFT) || key('A') || pad("dpad_left") || sticks[0] < -0.6f;
    in.down[KEY_RIGHT] = key(VK_RIGHT) || key('D') || pad("dpad_right") || sticks[0] > 0.6f;
    in.down[KEY_BACK] = key(VK_ESCAPE) || key(VK_BACK) || pad("circle");
    in.down[KEY_CLICK] = key(VK_LBUTTON);
    in.down[KEY_TAB_LEFT] = key('Q') || pad("l1");
    in.down[KEY_TAB_RIGHT] = key('E') || pad("r1");
    in.down[KEY_FILTER] = key('F') || key(VK_RETURN) || pad("square") || pad("cross");

    bool repeats = false;
    if (in.down[KEY_UP] || in.down[KEY_DOWN] || in.down[KEY_LEFT] || in.down[KEY_RIGHT]) {
        g_repeat += static_cast<double>(dt);
        if (g_repeat > 0.45) {
            g_repeat -= 0.09;
            repeats = true;
        }
    } else {
        g_repeat = 0;
    }
    for (int i = 0; i < KEY_COUNT; ++i) {
        in.pressed[i] = in.down[i] && (!g_down[i] || (repeats && i <= KEY_RIGHT));
        g_down[i] = in.down[i];
    }

    g_pointer.idle += dt;
    if (const auto device = var<uint32_t>(0x00987948); front && device != 0) {
        const auto wheel = mem<LONG>(device + 0x4CC);  // as in photo.cpp
        in.rows = wheel > 0 ? -1 : wheel < 0 ? 1 : 0;
    }
    POINT point{};
    RECT client{};
    if (front && GetCursorPos(&point) != 0 && ScreenToClient(window, &point) != 0 && GetClientRect(window, &client) != 0 &&
        client.right > 0 && client.bottom > 0) {
        const float x = static_cast<float>(point.x) / static_cast<float>(client.right);
        const float y = static_cast<float>(point.y) / static_cast<float>(client.bottom);
        if (std::abs(x - g_pointer.x) + std::abs(y - g_pointer.y) > 0.0005f) {
            g_pointer = {x, y, g_pointer.x < 0 ? 100.0f : 0.0f};
        }
    }
    return in;
}

bool uses_pad()
{
    gamepad_usage usage{};
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    return gamepad_axes(sticks, l2, r2) && gamepad_last_used(usage) && g_pointer.idle > 1;
}

// ---------------------------------------------------------------------------------------------
// Page

enum class phase { off, open, letting_go };
enum tab_t { TAB_AWARDS, TAB_STATS, TAB_CLASSIC, TAB_COUNT };
enum filter_t { FILTER_ALL, FILTER_OPEN, FILTER_REACHED, FILTER_COUNT };
enum { AREA_TAB = 1000, AREA_FILTER = 2000 };

struct {
    phase now = phase::off;
    float waiting = 0;
    float time = 0;
    int tab = TAB_AWARDS;
    int filter = FILTER_ALL;
    std::vector<int> list;  // of AWARDS
    int selected = 0;
    int first_row = 0;
    int columns = 2;  // of the last picture
    int entries = 0;
} g;

struct area_t {
    float x0, y0, x1, y1;
    int id;
};
std::vector<area_t> g_areas;

void fill_list()
{
    g.list.clear();
    for (int i = 0; i < AWARD_COUNT; ++i) {
        if (g.filter == FILTER_ALL || is_reached(AWARDS[i]) == (g.filter == FILTER_REACHED)) {
            g.list.push_back(i);
        }
    }
    g.entries = g.tab == TAB_AWARDS ? static_cast<int>(g.list.size()) : g.tab == TAB_CLASSIC ? stats::CLASSICS : 0;
    g.selected = 0;
    g.first_row = 0;
}

void open_page()
{
    g.tab = TAB_AWARDS;
    g.filter = FILTER_ALL;
    g.time = 0;
    fill_list();
    std::fill(std::begin(g_down), std::end(g_down), true);  // keys that are held already do not count
    g_areas.clear();
    g.now = phase::open;
}

void close_page()
{
    g.waiting = 1.5f;
    g.now = phase::letting_go;
}

int area_under_pointer()
{
    for (auto a = g_areas.rbegin(); g_pointer.idle < 4 && a != g_areas.rend(); ++a) {
        if (g_pointer.x >= a->x0 && g_pointer.x < a->x1 && g_pointer.y >= a->y0 && g_pointer.y < a->y1) {
            return a->id;
        }
    }
    return -1;
}

void show_tab(int tab)
{
    g.tab = (tab + TAB_COUNT) % TAB_COUNT;
    fill_list();
}

void show_filter(int filter)
{
    g.filter = filter % FILTER_COUNT;
    fill_list();
}

void advance(const input_t &in)
{
    if (in.pressed[KEY_BACK]) {
        close_page();
        return;
    }
    if (in.pressed[KEY_TAB_LEFT] || in.pressed[KEY_TAB_RIGHT]) {
        show_tab(g.tab + (in.pressed[KEY_TAB_RIGHT] ? 1 : -1));
        return;
    }
    if (in.pressed[KEY_FILTER] && g.tab == TAB_AWARDS) {
        show_filter(g.filter + 1);
        return;
    }
    const int below = area_under_pointer();
    if (in.pressed[KEY_CLICK] && below >= AREA_FILTER) {
        show_filter(below - AREA_FILTER);
        return;
    }
    if (in.pressed[KEY_CLICK] && below >= AREA_TAB) {
        show_tab(below - AREA_TAB);
        return;
    }
    if (g_pointer.idle < 0.05f && below >= 0 && below < g.entries) {
        g.selected = below;
    }
    if (g.entries == 0) {
        return;
    }
    const int last = g.entries - 1;
    const auto step = [&](int by) { g.selected = std::clamp(g.selected + by, 0, last); };
    if (in.rows != 0) {
        step(in.rows * g.columns);
    }
    if (in.pressed[KEY_LEFT]) {
        step(-1);
    }
    if (in.pressed[KEY_RIGHT]) {
        step(1);
    }
    if (in.pressed[KEY_UP] && g.selected >= g.columns) {
        step(-g.columns);
    }
    if (in.pressed[KEY_DOWN] && g.selected / g.columns < last / g.columns) {
        step(g.columns);
    }
}

void add_area(const ui::canvas &c, float x, float y, float w, float h, int id)
{
    g_areas.push_back({x / c.width, y / c.height, (x + w) / c.width, (y + h) / c.height, id});
}

// "12.5", with the comma of the language
std::string decimal(double number, int digits)
{
    char text[40];
    std::snprintf(text, sizeof(text), "%.*f", digits, number);
    if (language::current() != language::english) {
        std::replace(text, text + std::strlen(text), '.', ',');
    }
    return text;
}

enum unit_t { UNIT_COUNT, UNIT_KM, UNIT_M, UNIT_SPEED, UNIT_SECONDS, UNIT_TIME, UNIT_LITRES, UNIT_PERCENT };

constexpr unit_t unit_of(stats::id what)
{
    switch (what) {
    case stats::SWUNG: case stats::RUN: case stats::CRAWLED: case stats::ZIPPED: case stats::LEAPT: return UNIT_KM;
    case stats::DEEPEST_FALL: return UNIT_M;
    case stats::TOP_SPEED: return UNIT_SPEED;
    case stats::AIR_TIME: return UNIT_SECONDS;
    case stats::FLUID: return UNIT_LITRES;
    case stats::STORY_PERCENT: return UNIT_PERCENT;
    case stats::TIME_SPIDER: case stats::TIME_VENOM: case stats::TIME_CARNAGE: case stats::TIME_ARENA: return UNIT_TIME;
    default: return UNIT_COUNT;
    }
}

std::string number_of(stats::id what, double number, bool with_unit)
{
    // Never shown as reached before it is
    const auto down = [](double v, double steps) { return std::floor(v * steps + 0.0001) / steps; };
    std::string text;
    const char *unit = "";
    switch (unit_of(what)) {
    case UNIT_KM: text = decimal(down(number / 1000, 10), 1); unit = " km"; break;
    case UNIT_M: text = decimal(down(number, 1), 0); unit = " m"; break;
    case UNIT_SPEED: text = decimal(down(number * 3.6, 1), 0); unit = " km/h"; break;
    case UNIT_SECONDS: text = decimal(down(number, 1), 0); unit = " s"; break;
    case UNIT_LITRES: text = decimal(down(number, 1), 0); unit = " l"; break;
    case UNIT_PERCENT: text = decimal(down(number, 1), 0); unit = " %"; break;
    case UNIT_TIME: {
        const auto minutes = static_cast<long>(number / 60);
        return std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min";
    }
    case UNIT_COUNT: text = decimal(down(number, 1), 0); break;
    }
    return with_unit ? text + unit : text;
}

void draw_check(ui::canvas &c, float x, float y, float size)
{
    c.disc({x, y}, size, ui::INK);
    c.disc({x, y}, size * 0.86f, ui::CYAN);
    const float t = size * 0.24f;
    // A tick of two slanted boxes
    c.box(x - size * 0.52f, y - size * 0.02f, t, size * 0.42f, -0.9f, ui::INK);
    c.box(x + size * 0.40f, y - size * 0.45f, t, size * 0.85f, 0.75f, ui::INK);
}

struct card_t {
    ui::symbol_id symbol = ui::SYM_FLAG;
    const char *picture = nullptr;  // award_icons.h
    std::string name;
    std::string text;
    std::string progress;  // "41 / 60"
    float share = -1;      // of the bar, below 0 = none
    int tokens = 0;
    bool reached = false;
    bool secret = false;
};

std::string to_1252(const std::wstring &text)
{
    std::string result(text.size() * 2, '\0');
    const int size = text.empty() ? 0 : WideCharToMultiByte(1252, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
    result.resize(static_cast<size_t>(std::max(size, 0)));
    return result;
}

card_t card_of(int index)
{
    card_t card;
    if (g.tab == TAB_CLASSIC) {
        // Texts of the original page (0x0060EB90)
        card.reached = (stats::record().classics >> index & 1) != 0;
        card.picture = award_icons::of_classic(index);
        card.name = to_1252(menu_shared::game_text(154 + index));
        card.text = to_1252(menu_shared::game_text(171 + index));
        if (index == stats::CLASSIC_TAXI) {
            card.text = tr<"Rescue people 25 times (no taxi missions in the game)", "Sauve des gens 25 fois (sans missions de taxi)", "Rette 25-mal Menschen (Taxi-Missionen gibt es nicht)", "Rescata a gente 25 veces (no hay misiones de taxi)", "Salva qualcuno 25 volte (niente missioni taxi)">();
        }
        return card;
    }
    const auto &a = AWARDS[g.list[static_cast<size_t>(index)]];
    card.reached = is_reached(a);
    card.secret = a.secret && !card.reached;
    card.symbol = card.secret ? ui::SYM_DOT : GROUP_SYMBOLS[a.group];
    card.picture = card.secret ? award_icons::MYSTERY : a.id;
    card.tokens = suits::award_tokens(a.tokens);
    if (card.secret) {
        card.name = "? ? ?";
        card.text = tr<"Secret award", "Récompense secrète", "Geheime Auszeichnung", "Premio secreto", "Premio segreto">();
        return card;
    }
    card.name = a.name.get();
    card.text = a.text.get();
    if (!card.reached && a.goal > 1.5) {
        const double now = std::min(value(a.what), a.goal);
        card.share = static_cast<float>(now / a.goal);
        card.progress = number_of(a.what, now, false) + " / " + number_of(a.what, a.goal, true);
    }
    return card;
}

void draw_card(ui::canvas &c, int index, float x, float y, float w, float h)
{
    const float u = c.u;
    const auto card = card_of(index);
    const bool selected = index == g.selected;
    add_area(c, x, y, w, h, index);
    if (selected) {
        c.misprint(x, y, w, h, 0, 8 * u);
    }
    c.panel(x, y, w, h, 0, selected ? ui::RED_DARK : card.reached ? ui::NIGHT_LIGHT : ui::NIGHT);
    float side = h;
    if (award_icons::draw_on_card(c, card.picture, x, y, h, !card.reached && !card.secret)) {
        side = award_icons::card_width(h);
        c.line({x + side, y}, {x + side - h * ui::TILT, y + h}, 5 * u, ui::INK);
    } else {
        c.dots(x, y, side, h, 0, card.reached ? ui::RED : ui::NIGHT_LIGHT, card.reached ? ui::RED_DARK : ui::NIGHT_DOTS, 12 * u, false);
        c.symbol(card.symbol, {x + side * 0.5f, y + h * 0.5f}, h * 0.28f, card.reached ? ui::PAPER : ui::MUTED);
    }

    const float left = x + side + 18 * u;
    float right = x + w - 18 * u;
    if (card.reached) {
        draw_check(c, right - 15 * u, y + 28 * u, 15 * u);
        right -= 44 * u;
    }
    if (card.tokens > 0) {
        const auto text = std::to_string(card.tokens);
        const float width = c.text_width(ui::FONT_TEXT, text.c_str(), 28 * u);
        c.text(ui::FONT_TEXT, text.c_str(), right, y + 38 * u, 28 * u, card.reached ? ui::MUTED : ui::YELLOW, 1);
        c.symbol(ui::SYM_GEM, {right - width - 16 * u, y + 28 * u}, 11 * u);
        right -= width + 40 * u;
    }
    c.text(ui::FONT_TEXT, card.name.c_str(), left, y + 40 * u, text_fit(c, card.name.c_str(), 31 * u, right - left), card.secret ? ui::MUTED : ui::PAPER);
    const float full = x + w - 18 * u;
    c.text(ui::FONT_TEXT, card.text.c_str(), left, y + 70 * u, text_fit(c, card.text.c_str(), 23 * u, full - left), selected ? ui::PAPER : ui::MUTED);
    if (card.share >= 0) {
        const float number = c.text_width(ui::FONT_NARROW, card.progress.c_str(), 24 * u);
        const float bar = full - number - 20 * u - left;
        c.box(left, y + 84 * u, bar, 13 * u, ui::TILT, ui::INK);
        c.bar(left, y + 84 * u, bar, 13 * u, ui::TILT, card.share, ui::YELLOW);
        c.text(ui::FONT_NARROW, card.progress.c_str(), full, y + 99 * u, 24 * u, ui::YELLOW, 1);
    }
}

void draw_cards(ui::canvas &c, float left, float top, float width, float bottom)
{
    const float u = c.u;
    const float gap = 18 * u;
    const float h = 112 * u;
    g.columns = std::clamp(static_cast<int>((width + gap) / (600 * u)), 1, 6);
    const float w = (width - gap * static_cast<float>(g.columns - 1)) / static_cast<float>(g.columns);
    const int rows = std::max(static_cast<int>((bottom - top + gap) / (h + gap)), 1);
    const int all_rows = (g.entries + g.columns - 1) / g.columns;
    const int row = g.selected / g.columns;
    g.first_row = std::clamp(g.first_row, std::max(row - rows + 1, 0), row);
    for (const bool front : {false, true}) {  // the selected card lies above its neighbours
        for (int i = g.first_row * g.columns; i < std::min((g.first_row + rows) * g.columns, g.entries); ++i) {
            if ((i == g.selected) == front) {
                draw_card(c, i, left + static_cast<float>(i % g.columns) * (w + gap), top + static_cast<float>(i / g.columns - g.first_row) * (h + gap), w, h);
            }
        }
    }
    if (g.entries == 0) {
        c.text(ui::FONT_TEXT, tr<"Nothing here yet", "Rien ici pour l'instant", "Hier ist noch nichts", "Aún no hay nada aquí", "Ancora niente qui">(), left, top + 50 * u, 36 * u, ui::MUTED);
    }
    if (g.first_row > 0) {
        c.symbol(ui::SYM_TRIANGLE, {left + width * 0.5f, top - 13 * u}, 9 * u, ui::YELLOW);
    }
    if (g.first_row + rows < all_rows) {
        c.symbol(ui::SYM_TRIANGLE, {left + width * 0.5f, top + static_cast<float>(rows) * (h + gap) - gap + 15 * u}, 9 * u, ui::YELLOW, PI);
    }
}

struct row_t {
    stats::id what;
    language::phrase label;
};

struct section_t {
    ui::symbol_id symbol;
    language::phrase title;
    std::initializer_list<row_t> rows;
};

const section_t SECTIONS[] = {
    {ui::SYM_WEB, words<"MOVEMENT", "DÉPLACEMENTS", "BEWEGUNG", "MOVIMIENTO", "MOVIMENTO">,
     {{stats::SWUNG, words<"Swung on webs", "Balancé en toile", "Am Netz geschwungen", "Balanceo con telaraña", "Oscillato con la tela">},
      {stats::ZIPPED, words<"Pulled by web zip", "Parcouru en web zip", "Per Netzleinen-Zug", "Con tirón de telaraña", "Con il traino di tela">},
      {stats::RUN, words<"On foot", "À pied", "Zu Fuß", "A pie", "A piedi">},
      {stats::CRAWLED, words<"Crawled on walls", "Grimpé aux murs", "An Wänden gekrabbelt", "Trepado por paredes", "Strisciato sui muri">},
      {stats::LEAPT, words<"Leaps as Venom", "Bonds de Venom", "Vorwärtssprünge als Venom", "Saltos con Veneno", "Balzi di Venom">},
      {stats::SWINGS, words<"Swings", "Balancements", "Schwünge", "Balanceos", "Oscillazioni">},
      {stats::ZIPS, words<"Web zips", "Web zips", "Netzleinen-Züge", "Tirones de telaraña", "Traini di tela">},
      {stats::TOP_SPEED, words<"Top speed", "Vitesse maximale", "Höchste Geschwindigkeit", "Velocidad máxima", "Velocità massima">},
      {stats::DEEPEST_FALL, words<"Deepest fall", "Plus grande chute", "Tiefster Fall", "Mayor caída", "Caduta più alta">},
      {stats::AIR_TIME, words<"Longest time in the air", "Plus long temps en l'air", "Längste Zeit in der Luft", "Más tiempo en el aire", "Tempo massimo in aria">},
      {stats::FLUID, words<"Web fluid used", "Fluide utilisé", "Netzflüssigkeit verbraucht", "Fluido gastado", "Fluido consumato">}}},
    {ui::SYM_CLAW, words<"STORY AND COMBAT", "HISTOIRE ET COMBAT", "STORY UND KAMPF", "HISTORIA Y COMBATE", "STORIA E COMBATTIMENTO">,
     {{stats::STORY_PERCENT, words<"Story finished", "Histoire terminée", "Story beendet", "Historia completada", "Storia completata">},
      {stats::FAILED, words<"Missions failed", "Missions échouées", "Missionen gescheitert", "Misiones fallidas", "Missioni fallite">},
      {stats::ENEMIES, words<"Gang members defeated", "Membres de gangs battus", "Bandenmitglieder besiegt", "Pandilleros derrotados", "Membri di bande sconfitti">},
      {stats::COMBO, words<"Most defeated in a row", "Plus longue série", "Längste Serie", "Racha más larga", "Serie più lunga">},
      {stats::STORY_BOSSES, words<"Bosses of the story", "Boss de l'histoire", "Bosse der Story", "Jefes de la historia", "Boss della storia">},
      {stats::THROWN_CARS, words<"Cars thrown", "Voitures lancées", "Autos geworfen", "Coches lanzados", "Auto lanciate">},
      {stats::VICTIMS, words<"Victims of Venom and Carnage", "Victimes de Venom et Carnage", "Opfer von Venom und Carnage", "Víctimas de Veneno y Matanza", "Vittime di Venom e Carnage">},
      {stats::RAMPAGES, words<"Rampages of Carnage", "Furies de Carnage", "Carnages Raserei", "Frenesís de Matanza", "Furie di Carnage">}}},
    {ui::SYM_CROSS, words<"CRIMES", "CRIMES", "VERBRECHEN", "CRÍMENES", "CRIMINI">,
     {{stats::EVENTS, words<"Crimes and city events", "Crimes et événements", "Verbrechen und Ereignisse", "Crímenes y sucesos", "Crimini ed eventi">},
      {stats::FIGHTS, words<"Street fights stopped", "Bagarres arrêtées", "Straßenkämpfe beendet", "Peleas detenidas", "Risse fermate">},
      {stats::ROBBERIES, words<"Robberies stopped", "Braquages arrêtés", "Raubüberfälle verhindert", "Robos impedidos", "Rapine sventate">},
      {stats::CAR_CHASES, words<"Car chases", "Poursuites en voiture", "Verfolgungsjagden mit Autos", "Persecuciones en coche", "Inseguimenti in auto">},
      {stats::FOOT_CHASES, words<"Chases on foot", "Poursuites à pied", "Verfolgungen zu Fuß", "Persecuciones a pie", "Inseguimenti a piedi">},
      {stats::RESCUES, words<"Rescues", "Sauvetages", "Rettungen", "Rescates", "Salvataggi">},
      {stats::SPREES, words<"Crime sprees stopped", "Séries arrêtées", "Serien gestoppt", "Olas detenidas", "Serie fermate">},
      {stats::STREAK, words<"Best streak", "Meilleure série", "Beste Serie", "Mejor racha", "Serie migliore">}}},
    {ui::SYM_FLAG, words<"CITY", "VILLE", "STADT", "CIUDAD", "CITTÀ">,
     {{stats::RACES, words<"Races won", "Courses gagnées", "Rennen gewonnen", "Carreras ganadas", "Gare vinte">},
      {stats::HUMAN_TORCH, words<"Races against Johnny Storm", "Courses contre Johnny Storm", "Rennen gegen Johnny Storm", "Carreras con Johnny Storm", "Gare con Johnny Storm">},
      {stats::TOURS, words<"Combat tours won", "Tournées gagnées", "Kampftouren gewonnen", "Rondas ganadas", "Giri vinti">},
      {stats::COLLECTED, words<"Tokens collected", "Symboles ramassés", "Symbole gesammelt", "Símbolos recogidos", "Simboli raccolti">},
      {stats::SUITS, words<"Costumes unlocked", "Costumes débloqués", "Kostüme freigeschaltet", "Trajes desbloqueados", "Costumi sbloccati">},
      {stats::PHOTOS, words<"Photos taken", "Photos prises", "Fotos gemacht", "Fotos hechas", "Foto scattate">}}},
    {ui::SYM_VENOM, words<"ARENA", "ARÈNE", "ARENA", "ARENA", "ARENA">,
     {{stats::ARENA_WINS, words<"Boss fights won", "Boss vaincus", "Bosskämpfe gewonnen", "Jefes vencidos", "Boss sconfitti">},
      {stats::ARENA_RUSH, words<"Longest boss rush", "Plus longue série de boss", "Längste Boss-Serie", "Serie de jefes más larga", "Serie di boss più lunga">},
      {stats::ARENA_ENEMIES, words<"Enemies defeated", "Ennemis battus", "Gegner besiegt", "Enemigos derrotados", "Nemici sconfitti">},
      {stats::ARENA_COMBO, words<"Longest combo", "Plus long combo", "Längste Kombo", "Combo más largo", "Combo più lunga">},
      {stats::WAVES_NORMAL, words<"Waves, normal", "Vagues, normal", "Wellen, normal", "Oleadas, normal", "Ondate, normale">},
      {stats::WAVES_HARD, words<"Waves, hard", "Vagues, difficile", "Wellen, schwer", "Oleadas, difícil", "Ondate, difficile">},
      {stats::WAVES_MASTER, words<"Waves, master", "Vagues, maître", "Wellen, Meister", "Oleadas, maestro", "Ondate, maestro">},
      {stats::WAVES_BOSSES, words<"Waves, gang bosses", "Vagues, chefs de gang", "Wellen, Bandenbosse", "Oleadas, jefes de bandas", "Ondate, boss delle bande">}}},
    {ui::SYM_CLOCK, words<"TIME PLAYED", "TEMPS DE JEU", "SPIELZEIT", "TIEMPO DE JUEGO", "TEMPO DI GIOCO">,
     {{stats::TIME_SPIDER, words<"As Spider-Man", "En Spider-Man", "Als Spider-Man", "Como Spider-Man", "Come Spider-Man">},
      {stats::TIME_VENOM, words<"As Venom", "En Venom", "Als Venom", "Como Veneno", "Come Venom">},
      {stats::TIME_CARNAGE, words<"As Carnage", "En Carnage", "Als Carnage", "Como Matanza", "Come Carnage">},
      {stats::TIME_ARENA, words<"In the arena", "Dans l'arène", "In der Arena", "En la arena", "Nell'arena">}}},
};

void draw_stats(ui::canvas &c, float left, float top, float width, float bottom)
{
    const float u = c.u;
    const float gap = 20 * u;
    const int columns = std::clamp(static_cast<int>((width + gap) / (500 * u)), 2, 6);
    const float w = (width - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);

    // Every section goes to the column that is the shortest so far; all lines become lower if it does not fit
    std::vector<float> lines(static_cast<size_t>(columns), 0.0f);
    std::vector<std::pair<size_t, float>> places;
    for (const auto &s : SECTIONS) {
        const auto shortest = std::min_element(lines.begin(), lines.end());
        places.emplace_back(static_cast<size_t>(shortest - lines.begin()), *shortest);
        *shortest += static_cast<float>(s.rows.size()) + 2.5f;
    }
    const float line = std::min((bottom - top + 20 * u) / *std::max_element(lines.begin(), lines.end()), 40 * u);
    for (size_t i = 0; i < std::size(SECTIONS); ++i) {
        const auto &s = SECTIONS[i];
        const float x = left + static_cast<float>(places[i].first) * (w + gap);
        const float y = top + places[i].second * line;
        const float h = (static_cast<float>(s.rows.size()) + 1.8f) * line;
        c.panel(x, y, w, h, 0, ui::NIGHT);
        c.box(x, y, w, line * 1.35f, 0, ui::RED);
        c.symbol(s.symbol, {x + line * 0.8f, y + line * 0.67f}, line * 0.42f, ui::PAPER);
        c.text(ui::FONT_TEXT, s.title.get(), x + line * 1.6f, y + line * 0.98f, line * 0.82f, ui::PAPER);
        float base = y + line * 2.15f;
        for (const auto &row : s.rows) {
            const auto number = number_of(row.what, value(row.what), true);
            const float number_width = c.text_width(ui::FONT_TEXT, number.c_str(), line * 0.68f);
            c.text(ui::FONT_TEXT, number.c_str(), x + w - 16 * u, base, line * 0.68f, ui::YELLOW, 1);
            const char *label = row.label.get();
            c.text(ui::FONT_TEXT, label, x + 16 * u, base, text_fit(c, label, line * 0.66f, w - number_width - 52 * u), ui::PAPER);
            base += line;
        }
    }
}

void draw_page(ui::canvas &c)
{
    const float u = c.u;
    const float left = ui::standard_margin(c.width, c.height);
    const float width = c.width - 2 * left;
    const float right = left + width;
    g_areas.clear();
    c.box(0, 0, c.width, c.height, 0, ui::with_alpha(ui::INK, 0.62f));
    c.dots(0, 0, c.width, c.height, 0, ui::with_alpha(ui::NIGHT, 0.90f), ui::with_alpha(ui::NIGHT_DOTS, 0.90f), 22 * u, true);
    c.title(awards::title(), left, 104 * u, text_fit(c, awards::title(), 80 * u, width * 0.6f), 5 * u);

    // Share of all awards
    const int reached = reached_count();
    char text[48];
    std::snprintf(text, sizeof(text), "%d / %d", reached, AWARD_COUNT);
    c.text(ui::FONT_TEXT, text, right, 84 * u, 54 * u, ui::YELLOW, 1);
    const float bar = 330 * u;
    c.box(right - bar, 102 * u, bar, 16 * u, ui::TILT, ui::INK);
    c.bar(right - bar, 102 * u, bar, 16 * u, ui::TILT, static_cast<float>(reached) / static_cast<float>(AWARD_COUNT), ui::YELLOW);

    const char *const tabs[TAB_COUNT] = {tr<"AWARDS", "RÉCOMPENSES", "AUSZEICHNUNGEN", "PREMIOS", "PREMI">(),
                                         tr<"STATISTICS", "STATISTIQUES", "STATISTIK", "ESTADÍSTICAS", "STATISTICHE">(),
                                         tr<"CLASSIC", "CLASSIQUES", "KLASSISCH", "CLÁSICOS", "CLASSICI">()};
    const float tab_width = std::min(width * 0.18f, 300 * u);
    float x = left + 6 * u;
    for (int i = 0; i < TAB_COUNT; ++i) {
        const bool active = i == g.tab;
        c.panel(x, 140 * u, tab_width, 52 * u, ui::TILT, active ? ui::RED : ui::NIGHT_LIGHT, false);
        c.text(ui::FONT_TEXT, tabs[i], x + tab_width * 0.5f, 177 * u, text_fit(c, tabs[i], 30 * u, tab_width - 40 * u), active ? ui::PAPER : ui::MUTED, 0.5f);
        add_area(c, x, 140 * u, tab_width, 52 * u, AREA_TAB + i);
        x += tab_width + 20 * u;
    }
    if (g.tab == TAB_AWARDS) {
        const char *const filters[FILTER_COUNT] = {tr<"ALL", "TOUTES", "ALLE", "TODOS", "TUTTI">(), tr<"OPEN", "À FAIRE", "OFFEN", "PENDIENTES", "DA FARE">(),
                                                   tr<"EARNED", "OBTENUES", "ERREICHT", "CONSEGUIDOS", "OTTENUTI">()};
        const float w = std::min((right - x) / FILTER_COUNT - 14 * u, 190 * u);
        for (int i = FILTER_COUNT; i-- > 0;) {
            const float fx = right - static_cast<float>(FILTER_COUNT - i) * (w + 14 * u) + 14 * u;
            const bool active = i == g.filter;
            c.panel(fx, 146 * u, w, 42 * u, ui::TILT, active ? ui::CYAN : ui::NIGHT, false);
            c.text(ui::FONT_NARROW, filters[i], fx + w * 0.5f, 176 * u, text_fit(c, filters[i], 26 * u, w - 26 * u, ui::FONT_NARROW), active ? ui::INK : ui::MUTED, 0.5f);
            add_area(c, fx, 146 * u, w, 42 * u, AREA_FILTER + i);
        }
    }

    const float top = 224 * u;
    const float bottom = c.height - 84 * u;
    if (g.tab == TAB_STATS) {
        draw_stats(c, left, top, width, bottom);
    } else {
        draw_cards(c, left, top, width, bottom);
    }

    const bool filters = g.tab == TAB_AWARDS;
    const char *hint = nullptr;
    if (uses_pad()) {
        hint = filters ? tr<"Circle / B: back     L1 / R1: page     Square / X: filter", "Rond / B : retour     L1 / R1 : page     Carré / X : filtre", "Kreis / B: zurück     L1 / R1: Seite     Quadrat / X: Filter", "Círculo / B: atrás     L1 / R1: página     Cuadrado / X: filtro", "Cerchio / B: indietro     L1 / R1: pagina     Quadrato / X: filtro">()
                       : tr<"Circle / B: back     L1 / R1: page", "Rond / B : retour     L1 / R1 : page", "Kreis / B: zurück     L1 / R1: Seite", "Círculo / B: atrás     L1 / R1: página", "Cerchio / B: indietro     L1 / R1: pagina">();
    } else {
        hint = filters ? tr<"Esc: back     Q / E: page     F: filter", "Échap : retour     Q / E : page     F : filtre", "Esc: zurück     Q / E: Seite     F: Filter", "Esc: atrás     Q / E: página     F: filtro", "Esc: indietro     Q / E: pagina     F: filtro">()
                       : tr<"Esc: back     Q / E: page", "Échap : retour     Q / E : page", "Esc: zurück     Q / E: Seite", "Esc: atrás     Q / E: página", "Esc: indietro     Q / E: pagina">();
    }
    rich_text::draw_hint(c, hint, left, c.height - 34 * u, 28 * u, width, ui::MUTED);
    if (g_pointer.idle < 4) {
        c.symbol(ui::SYM_POINTER, {g_pointer.x * c.width, g_pointer.y * c.height}, 16 * u, ui::YELLOW, -0.6f);
    }
}

// ---------------------------------------------------------------------------------------------
// Hooks

constexpr int STATUS_PAGE = 3;  // awards, status and city goals of the original

int open_menu()
{
    const auto system = var<uint32_t>(0x00937B1C);
    return system != 0 && mem<uint32_t>(system + 4) != 0 ? mem<int>(system + 0x0C) : -1;
}

void test_helpers(bool playing, float dt)
{
    static float s_playing = 0;
    s_playing = playing ? s_playing + dt : 0;

    static bool s_down = false;
    const bool down = g_test_key != 0 && (GetAsyncKeyState(g_test_key) & 0x8000) != 0;
    if (down && !s_down && playing) {
        static int s_next = 0;
        if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) {
            show_summary(AWARD_COUNT, all_tokens(), true);
        } else {
            show(AWARDS[s_next]);
            stats::log_line("test key: %s", AWARDS[s_next].id);
            s_next = (s_next + 1) % AWARD_COUNT;
        }
    }
    s_down = down;

    static bool s_granted = false;
    if (!s_granted && !g_test_award.empty() && s_playing > 10 && stats::record().known) {
        s_granted = true;
        const auto *a = std::find_if(std::begin(AWARDS), std::end(AWARDS), [](const award_t &x) { return g_test_award == x.id; });
        if (a == std::end(AWARDS)) {
            stats::log_line("TestAward: %s is not there", g_test_award.c_str());
        } else if (!is_reached(*a)) {
            grant(*a);
            pay();
            stats::save();
        }
    }

    static bool s_opened = false;
    if (g_test_page && !s_opened && s_playing > 12 && ui::ready(ui::device())) {
        s_opened = true;
        open_page();
    }
}

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0;
uint32_t g_original_picture = 0;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    const float passed = std::clamp(dt, 0.0f, 0.1f);
    if (g.now == phase::off) {
        reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
        const bool playing = wardrobe_in_normal_play();
        bool first = false;
        if (stats::advance(dt, playing, first)) {
            awards::check(first);
        }
        advance_notice(passed);
        test_helpers(playing, passed);
        return;
    }

    const auto in = read_input(std::max(passed, 0.001f));
    g.time += passed;
    if (g.now == phase::open) {
        const auto world = var<uint32_t>(0x0095C770);
        if (world == 0 || mem<int>(world + 0x238) <= 0 || (open_menu() >= 0 ? open_menu() != STATUS_PAGE : !wardrobe_in_normal_play())) {
            g.now = phase::off;
            reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
            return;
        }
        advance(in);
    } else {
        // The menu below must not see the keys that closed the page
        g.waiting -= passed;
        if (g.waiting <= 0 || !std::any_of(std::begin(in.down), std::end(in.down), [](bool b) { return b; })) {
            g.now = phase::off;
        }
    }
    ccall<void>(0x00551C20, dt);  // the sounds fade out and in
}

// Called between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    ccall<void>(g_original_picture);
    auto *dev = ui::device();
    const bool page = g.now == phase::open;
    const bool notice = g.now == phase::off && g_notice.left > 0 && !wardrobe_is_open() && notice_possible();
    if ((!page && !notice) || dev == nullptr || !ui::ready(dev)) {
        award_icons::rest();
        return;
    }
    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    award_icons::load();
    if (page) {
        draw_page(canvas);
    } else {
        draw_notice(canvas);
    }

    IDirect3DSurface9 *old_target = nullptr;
    IDirect3DSurface9 *old_depth = nullptr;
    IDirect3DDevice9_GetRenderTarget(dev, 0, &old_target);
    IDirect3DDevice9_GetDepthStencilSurface(dev, &old_depth);
    D3DVIEWPORT9 view{};
    IDirect3DDevice9_GetViewport(dev, &view);
    IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
    IDirect3DDevice9_SetRenderTarget(dev, 0, back);
    canvas.render(dev);
    IDirect3DDevice9_SetRenderTarget(dev, 0, old_target);
    IDirect3DDevice9_SetDepthStencilSurface(dev, old_depth);
    IDirect3DDevice9_SetViewport(dev, &view);
    release(old_target);
    release(old_depth);
    release(back);
}

// "Select" on the status page, there it only does something while its bar "back" is selected (+0x12C)
constexpr uint32_t CROSS_SLOT = 0x008940EC;
constexpr uint32_t CROSS = 0x00610360;
using button_t = void(__fastcall *)(uint32_t, uint32_t, int);
button_t g_cross = nullptr;

void __fastcall select_status(uint32_t page, uint32_t, int device)
{
    if (!mem<bool>(page + 0x12C) && open_menu() == STATUS_PAGE && awards::is_available() && g.now == phase::off &&
        !wardrobe_is_open() && ui::ready(ui::device())) {
        open_page();
    } else {
        g_cross(page, 0, device);
    }
}

uint32_t call_target(uint32_t address)
{
    return address + 5 + mem<uint32_t>(address + 1);
}

int function_key(const std::string &text)
{
    if (text.size() >= 2 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 12 ? VK_F1 + number - 1 : 0;
    }
    return 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace awards {

void check(bool first)
{
    bool changed = false;
    // Twice: the last award counts the others
    for (int i = 0; i < 2; ++i) {
        for (const auto &a : AWARDS) {
            if (!is_reached(a) && value(a.what) >= a.goal - 0.0001) {
                grant(a);
                changed = true;
            }
        }
    }
    g_first_contact |= first;
    pay();
    if (changed || first) {
        stats::save();
    }
}

bool is_open()
{
    return g.now != phase::off;
}

bool is_available()
{
    return g_installed && !arena::is_session();
}

const char *title()
{
    return tr<"AWARDS & STATS", "RÉCOMPENSES ET STATS", "ERFOLGE & STATISTIK", "PREMIOS Y ESTADÍSTICAS", "PREMI E STATISTICHE">();
}

}  // namespace awards

void awards_patch()
{
    using namespace modern_ini;
    if (get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    g_test_page = get_int(SECTION, "TestPage", 0) != 0;
    g_test_key = function_key(get_string(SECTION, "TestKey", ""));
    g_test_award = get_string(SECTION, "TestAward", "");

    // The same calls as in wardrobe.cpp, whose functions stay in the chain
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    if (!bytes_match(0x005D70B1, STEP, sizeof(STEP)) || mem<uint8_t>(0x0076E999) != 0xE8 || !bytes_match(0x0076E99E, PICTURE, sizeof(PICTURE)) ||
        !stats::patch()) {
        return;
    }
    ui::prepare();
    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    if (mem<uint32_t>(CROSS_SLOT) == CROSS) {
        g_cross = reinterpret_cast<button_t>(CROSS);
        set_vfunc(CROSS_SLOT, reinterpret_cast<uint32_t>(&select_status));
        g_installed = true;
    }
    stats::log_line("installed: %d awards, %d tokens", AWARD_COUNT, all_tokens());
}
