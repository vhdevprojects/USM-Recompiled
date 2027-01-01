#pragma once

#include "language.h"

// Texts of the small jobs (side_jobs.cpp). Order: English, French, German, Spanish, Italian.
namespace side_jobs_texts {

enum type_t { PARCEL, ROOF, TRICKS, PHOTO, BALLOON, RIDE, MISSING, LAP, PIZZA, TYPE_COUNT };

inline constexpr const char *KEYS[TYPE_COUNT] = {"Parcel", "Roof", "Tricks", "Photo", "Balloon", "Ride", "Missing", "Lap", "Pizza"};

struct type_text {
    language::phrase title;
    language::phrase ask[2];
    language::phrase task;    // small line while it runs
    language::phrase thanks;
    language::phrase failed;
};

inline constexpr type_text TEXTS[TYPE_COUNT] = {
    {words<"EXPRESS DELIVERY", "LIVRAISON EXPRESS", "EILZUSTELLUNG", "ENTREGA URGENTE", "CONSEGNA ESPRESSA">,
     {words<"Spider-Man! This case has to be across the neighborhood in no time, and traffic is hopeless. You are faster than any cab!",
            "Spider-Man ! Cette mallette doit traverser le quartier au plus vite et ça ne roule plus. Tu es plus rapide qu'un taxi !",
            "Spider-Man! Der Koffer muss sofort ans andere Ende des Viertels, und der Verkehr steht. Du bist schneller als jedes Taxi!",
            "¡Spider-Man! Este maletín tiene que cruzar el barrio enseguida y el tráfico está fatal. ¡Eres más rápido que un taxi!",
            "Spider-Man! Questa valigetta deve attraversare il quartiere subito e il traffico è fermo. Sei più veloce di un taxi!">,
      words<"My meeting has already started without my papers! Could you bring them over? My colleague is waiting outside.",
            "Ma réunion a commencé sans mes papiers ! Tu peux les apporter ? Mon collègue attend dehors.",
            "Mein Termin läuft schon, und die Unterlagen sind noch hier! Bringst du sie hin? Mein Kollege wartet draußen.",
            "¡La reunión ha empezado sin mis papeles! ¿Puedes llevarlos? Mi colega espera fuera.",
            "La riunione è iniziata senza i miei documenti! Puoi portarli tu? Il mio collega aspetta fuori.">},
     words<"DELIVER THE CASE", "LIVRE LA MALLETTE", "KOFFER ABLIEFERN", "ENTREGA EL MALETÍN", "CONSEGNA LA VALIGETTA">,
     words<"By web? That is what I call express!", "Par toile ? Ça, c'est de l'express !", "Per Netz? Das nenne ich Eilpost!",
           "¿Por telaraña? ¡Eso sí que es urgente!", "Via ragnatela? Questa sì che è espressa!">,
     words<"Too late for the delivery", "Trop tard pour la livraison", "Zu spät für die Lieferung", "Demasiado tarde para la entrega",
           "Troppo tardi per la consegna">},

    {words<"UP ON THE ROOF", "SUR LE TOIT", "OBEN AUF DEM DACH", "EN LA AZOTEA", "SUL TETTO">,
     {words<"I had lunch on a roof up there and left my bag. Now the door is locked! Would you get it for me?",
            "J'ai déjeuné sur un toit là-haut et oublié mon sac. Maintenant la porte est fermée ! Tu irais le chercher ?",
            "Ich habe da oben auf einem Dach Pause gemacht und meine Tasche vergessen. Jetzt ist die Tür zu! Holst du sie mir?",
            "Comí en una azotea de ahí arriba y olvidé mi bolso. ¡Y ahora la puerta está cerrada! ¿Me lo traes?",
            "Ho pranzato su un tetto lassù e ho lasciato la borsa. Adesso la porta è chiusa! Me la prendi?">,
      words<"Somebody threw my bag onto a roof. Very funny. I can not climb walls, but you can...",
            "Quelqu'un a jeté mon sac sur un toit. Très drôle. Je ne grimpe pas aux murs, mais toi...",
            "Irgendwer hat meine Tasche aufs Dach geworfen. Sehr witzig. Ich kann keine Wände hoch, aber du...",
            "Alguien ha tirado mi bolso a una azotea. Muy gracioso. Yo no trepo paredes, pero tú...",
            "Qualcuno ha lanciato la mia borsa su un tetto. Molto divertente. Io non mi arrampico, ma tu...">},
     words<"FIND THE BAG ON THE ROOF", "TROUVE LE SAC SUR LE TOIT", "TASCHE AUF DEM DACH FINDEN", "BUSCA EL BOLSO EN LA AZOTEA",
           "TROVA LA BORSA SUL TETTO">,
     words<"Everything is still there, even the sandwich. Thank you!", "Tout est là, même le sandwich. Merci !",
           "Alles noch da, sogar das Sandwich. Danke!", "Está todo, hasta el bocadillo. ¡Gracias!", "C'è tutto, anche il panino. Grazie!">,
     words<"The bag stays on the roof", "Le sac reste sur le toit", "Die Tasche bleibt oben", "El bolso se queda arriba",
           "La borsa resta sul tetto">},

    {words<"SHOW TIME", "QUE LE SPECTACLE COMMENCE", "ZEIG MAL WAS", "HORA DEL ESPECTÁCULO", "CHE LO SPETTACOLO INIZI">,
     {words<"Nobody believes I met you! Come on, show me something nobody else can do!",
            "Personne ne croira que je t'ai vu ! Montre-moi un truc que personne d'autre ne sait faire !",
            "Das glaubt mir ja keiner! Komm, zeig mir etwas, das sonst niemand kann!",
            "¡Nadie creerá que te he visto! ¡Enséñame algo que nadie más sepa hacer!",
            "Nessuno crederà che ti ho incontrato! Fammi vedere qualcosa che sai fare solo tu!">,
      words<"You are the real one? Prove it! Two tricks, right here in front of me!",
            "Tu es le vrai ? Prouve-le ! Deux figures, ici, devant moi !",
            "Du bist der Echte? Dann beweise es! Zwei Kunststücke, hier vor mir!",
            "¿Eres el auténtico? ¡Demuéstralo! ¡Dos acrobacias, aquí delante!",
            "Sei quello vero? Dimostralo! Due acrobazie, qui davanti a me!">},
     words<"DO THE TRICK", "FAIS LA FIGURE", "KUNSTSTÜCK VORFÜHREN", "HAZ LA ACROBACIA", "FAI L'ACROBAZIA">,
     words<"Unbelievable! You ARE the real one!", "Incroyable ! C'est bien toi, le vrai !", "Unglaublich! Du BIST der Echte!",
           "¡Increíble! ¡SÍ que eres el auténtico!", "Incredibile! SEI proprio quello vero!">,
     words<"The audience has seen enough", "Le public en a assez vu", "Das Publikum hat genug gesehen", "El público ha visto bastante",
           "Il pubblico ha visto abbastanza">},

    {words<"SAY CHEESE", "SOURIEZ !", "BITTE LÄCHELN", "SONRÍE", "SORRIDI">,
     {words<"I collect pictures of the city, and you get to places nobody else can. Would you take one for me?",
            "Je collectionne des photos de la ville, et tu vas là où personne ne va. Tu m'en prends une ?",
            "Ich sammle Bilder der Stadt, und du kommst überall hin. Machst du mir eins?",
            "Colecciono fotos de la ciudad y tú llegas a donde nadie llega. ¿Me haces una?",
            "Colleziono foto della città e tu arrivi dove nessuno arriva. Me ne fai una?">,
      words<"My blog needs a new picture. I bet you have a good eye for that, tiger!",
            "Mon blog a besoin d'une nouvelle photo. Je parie que tu as l'œil pour ça !",
            "Mein Blog braucht ein neues Bild. Du hast bestimmt ein gutes Auge dafür!",
            "Mi blog necesita una foto nueva. ¡Seguro que tienes buen ojo!",
            "Il mio blog ha bisogno di una foto nuova. Scommetto che hai occhio!">},
     words<"TAKE THE PICTURE", "PRENDS LA PHOTO", "FOTO MACHEN", "HAZ LA FOTO", "SCATTA LA FOTO">,
     words<"What a picture! That goes on the wall!", "Quelle photo ! Je l'accroche au mur !", "Was für ein Bild! Das kommt an die Wand!",
           "¡Menuda foto! ¡Esta va a la pared!", "Che foto! Questa va appesa al muro!">,
     words<"No picture today", "Pas de photo aujourd'hui", "Heute kein Bild", "Hoy no hay foto", "Oggi niente foto">},

    {words<"UP AND AWAY", "ENVOLÉ !", "AUF UND DAVON", "SE VA VOLANDO", "PRENDI IL VOLO">,
     {words<"My best balloon! It slipped out of my hand and somebody has already paid for it. Quick, before it is gone!",
            "Mon plus beau ballon ! Il m'a échappé et il est déjà payé. Vite, avant qu'il disparaisse !",
            "Mein schönster Ballon! Er ist mir entwischt, dabei ist er schon bezahlt. Schnell, bevor er weg ist!",
            "¡Mi mejor globo! Se me ha escapado y ya está pagado. ¡Rápido, antes de que se pierda!",
            "Il mio palloncino più bello! Mi è scappato ed è già pagato. Presto, prima che sparisca!">,
      words<"Do you see that balloon up there? It belongs to a little boy. If anybody can catch it, it is you!",
            "Tu vois ce ballon là-haut ? Il est à un petit garçon. Si quelqu'un peut l'attraper, c'est toi !",
            "Siehst du den Ballon da oben? Der gehört einem kleinen Jungen. Wenn ihn jemand fängt, dann du!",
            "¿Ves ese globo? Es de un niño pequeño. ¡Si alguien puede atraparlo, eres tú!",
            "Vedi quel palloncino lassù? È di un bambino. Se qualcuno può prenderlo, sei tu!">},
     words<"CATCH THE BALLOON", "ATTRAPE LE BALLON", "BALLON FANGEN", "ATRAPA EL GLOBO", "PRENDI IL PALLONCINO">,
     words<"Got it! Free balloons for you, for life!", "Tu l'as ! Ballons gratuits à vie pour toi !",
           "Du hast ihn! Freie Ballons für dich, ein Leben lang!", "¡Lo tienes! ¡Globos gratis para ti de por vida!",
           "L'hai preso! Palloncini gratis per te, a vita!">,
     words<"The balloon is gone", "Le ballon s'est envolé", "Der Ballon ist weg", "El globo ha volado", "Il palloncino è volato via">},

    {words<"HITCHHIKER", "PASSAGER CLANDESTIN", "BLINDER PASSAGIER", "DE POLIZÓN", "PASSEGGERO CLANDESTINO">,
     {words<"My bag! I put it on the roof of a car for one second and the car drove off! It must be just down the street!",
            "Mon sac ! Je l'ai posé une seconde sur le toit d'une voiture et elle est partie ! Elle n'est pas loin !",
            "Meine Tasche! Ich habe sie kurz auf ein Autodach gestellt, und das Auto ist losgefahren! Weit ist es noch nicht!",
            "¡Mi bolsa! La puse un segundo en el techo de un coche ¡y arrancó! ¡No puede estar lejos!",
            "La mia borsa! L'ho appoggiata un attimo sul tetto di un'auto ed è partita! Non può essere lontana!">,
      words<"All my money is in that bag, and the bag is on the roof of that car! Please stop it, or better: jump on!",
            "Tout mon argent est dans ce sac, et le sac est sur le toit de cette voiture ! Saute dessus, je t'en prie !",
            "In der Tasche ist mein ganzes Geld, und die Tasche liegt auf dem Dach von dem Auto da! Spring bitte drauf!",
            "Llevo todo mi dinero en esa bolsa ¡y la bolsa va en el techo de ese coche! ¡Salta encima, por favor!",
            "In quella borsa ci sono tutti i miei soldi, ed è sul tetto di quell'auto! Saltaci sopra, ti prego!">},
     words<"GET THE BAG OFF THE CAR", "RÉCUPÈRE LE SAC SUR LA VOITURE", "TASCHE VOM AUTO HOLEN", "COGE LA BOLSA DEL COCHE",
           "PRENDI LA BORSA DALL'AUTO">,
     words<"And nothing is missing! I will never do that again!", "Et rien ne manque ! Je ne referai jamais ça !",
           "Und nichts fehlt! Das mache ich nie wieder!", "¡Y no falta nada! ¡No lo haré nunca más!", "E non manca nulla! Non lo farò mai più!">,
     words<"The car got away with the bag", "La voiture est partie avec le sac", "Das Auto ist mit der Tasche weg",
           "El coche se fue con la bolsa", "L'auto è sparita con la borsa">},

    {words<"LOST BOY", "GARÇON PERDU", "KLEINER AUSREISSER", "NIÑO PERDIDO", "BAMBINO SMARRITO">,
     {words<"My son is gone! He was here a moment ago and he runs after everything. Please help me find him!",
            "Mon fils a disparu ! Il était là à l'instant, il court après tout. Aide-moi à le retrouver !",
            "Mein Sohn ist weg! Eben war er noch hier, er läuft doch allem hinterher. Hilf mir bitte suchen!",
            "¡Mi hijo ha desaparecido! Estaba aquí hace un momento, corre detrás de todo. ¡Ayúdame a buscarlo!",
            "Mio figlio è sparito! Era qui un attimo fa, corre dietro a tutto. Aiutami a trovarlo!">,
      words<"Have you seen a little boy? He wanted to see you swing and just ran off. He can not be far!",
            "Tu as vu un petit garçon ? Il voulait te voir voltiger et il est parti en courant. Il n'est pas loin !",
            "Hast du einen kleinen Jungen gesehen? Er wollte dich schwingen sehen und ist losgerannt. Weit kann er nicht sein!",
            "¿Has visto a un niño? Quería verte balancearte y salió corriendo. ¡No puede andar lejos!",
            "Hai visto un bambino? Voleva vederti volteggiare ed è corso via. Non può essere lontano!">},
     words<"FIND THE BOY", "TROUVE LE GARÇON", "JUNGEN FINDEN", "ENCUENTRA AL NIÑO", "TROVA IL BAMBINO">,
     words<"Wow, Spider-Man! Okay, okay, I am going back...", "Ouah, Spider-Man ! D'accord, d'accord, je rentre...",
           "Wow, Spider-Man! Schon gut, ich geh ja zurück...", "¡Hala, Spider-Man! Vale, vale, ya vuelvo...",
           "Wow, Spider-Man! Va bene, va bene, torno indietro...">,
     words<"The boy has come back on his own", "Le garçon est revenu tout seul", "Der Junge kam von selbst zurück", "El niño ha vuelto solo",
           "Il bambino è tornato da solo">},

    {words<"TEST LAP", "TOUR CHRONO", "TESTRUNDE", "VUELTA DE PRUEBA", "GIRO DI PROVA">,
     {words<"I write about speed. I have put together a little course in the air. Ready when you are!",
            "J'écris sur la vitesse. Je t'ai préparé un petit parcours dans les airs. Quand tu veux !",
            "Ich schreibe über Geschwindigkeit und habe dir eine kleine Strecke ausgedacht, in der Luft. Bereit, wenn du es bist!",
            "Escribo sobre velocidad. Te he preparado un pequeño circuito en el aire. ¡Cuando quieras!",
            "Scrivo di velocità. Ti ho preparato un piccolo percorso in aria. Quando vuoi!">,
      words<"I run here every day, but you... How fast can you really go? I will take the time!",
            "Je cours ici tous les jours, mais toi... À quelle vitesse tu vas vraiment ? Je chronomètre !",
            "Ich laufe hier jeden Tag, aber du... Wie schnell bist du wirklich? Ich stoppe die Zeit!",
            "Yo corro aquí cada día, pero tú... ¿Qué velocidad alcanzas de verdad? ¡Yo cronometro!",
            "Io corro qui ogni giorno, ma tu... Quanto vai veloce davvero? Prendo il tempo!">},
     words<"FLY THROUGH THE MARKS", "PASSE PAR LES REPÈRES", "DURCH DIE MARKEN SCHWINGEN", "PASA POR LAS MARCAS", "PASSA PER I SEGNI">,
     words<"Nobody will ever beat that time!", "Personne ne battra jamais ce temps !", "Die Zeit schlägt keiner mehr!",
           "¡Nadie superará ese tiempo!", "Nessuno batterà mai questo tempo!">,
     words<"Too slow this time", "Trop lent cette fois", "Diesmal zu langsam", "Demasiado lento esta vez", "Troppo lento stavolta">},

    {words<"PIZZA TIME!", "L'HEURE DE LA PIZZA !", "PIZZA-ZEIT!", "¡HORA DE LA PIZZA!", "ORA DELLA PIZZA!">,
     {words<"Mamma mia, my driver is stuck in traffic! Can you deliver this pizza? Keep it hot, and no somersaults, please!",
            "Mamma mia, mon livreur est coincé dans les bouchons ! Tu livres cette pizza ? Bien chaude, et sans saltos !",
            "Mamma mia, mein Fahrer steckt im Stau! Bringst du die Pizza hin? Schön heiß, und bitte keine Saltos!",
            "¡Mamma mia, mi repartidor está en un atasco! ¿Llevas esta pizza? ¡Bien caliente y sin volteretas!",
            "Mamma mia, il mio fattorino è bloccato nel traffico! Consegni tu la pizza? Ben calda e niente capriole!">,
      words<"You swing, you stick to things, you need the money. You are the perfect pizza boy! Interested?",
            "Tu te balances, tu colles partout, tu es fauché. Le livreur de pizza parfait ! Ça te dit ?",
            "Du schwingst, du klebst, du brauchst das Geld. Der perfekte Pizzabote! Interesse?",
            "Te balanceas, te pegas a todo y te falta dinero. ¡El repartidor perfecto! ¿Te interesa?",
            "Voli, ti attacchi ovunque e ti servono soldi. Il fattorino perfetto! Ti interessa?">},
     words<"DELIVER THE PIZZA", "LIVRE LA PIZZA", "PIZZA AUSLIEFERN", "ENTREGA LA PIZZA", "CONSEGNA LA PIZZA">,
     words<"The customers are full and happy", "Les clients sont repus et ravis", "Die Kunden sind satt und zufrieden",
           "Los clientes están llenos y contentos", "I clienti sono sazi e contenti">,
     words<"The pizza is stone cold", "La pizza est glacée", "Die Pizza ist eiskalt", "La pizza está helada", "La pizza è gelata">},
};

// Another client for the delivery: the hot dog stand
inline constexpr auto ASK_LUNCH =
    words<"Hot dogs, hot dogs! Say, I have an order going cold here. Could you swing it over to the customer?",
          "Hot-dogs, hot-dogs ! Dis, j'ai une commande qui refroidit. Tu peux l'apporter au client d'un coup de toile ?",
          "Hot Dogs, Hot Dogs! Sag mal, hier wird eine Bestellung kalt. Schwingst du sie eben zum Kunden rüber?",
          "¡Perritos, perritos! Oye, tengo un pedido enfriándose. ¿Se lo llevas al cliente balanceándote?",
          "Hot dog, hot dog! Senti, ho un ordine che si raffredda. Lo porti al cliente al volo?">;
inline constexpr auto TASK_LUNCH =
    words<"DELIVER THE LUNCH", "LIVRE LE DÉJEUNER", "MITTAGESSEN ABLIEFERN", "ENTREGA EL ALMUERZO", "CONSEGNA IL PRANZO">;

// Waiting
inline constexpr auto WAVING = words<"Hey, Spider-Man! Over here!", "Hé, Spider-Man ! Par ici !", "Hey, Spider-Man! Hier drüben!",
                                     "¡Eh, Spider-Man! ¡Aquí!", "Ehi, Spider-Man! Da questa parte!">;
inline constexpr auto TALK = words<"TALK", "PARLER", "ANSPRECHEN", "HABLAR", "PARLA">;
inline constexpr auto ACCEPT = words<"I'M ON IT", "J'Y VAIS", "MACH ICH", "ALLÁ VOY", "CI PENSO IO">;
inline constexpr auto WALK_AWAY = words<"or walk away", "ou éloigne-toi", "oder einfach weitergehen", "o aléjate", "o allontanati">;
inline constexpr auto CLIENT = words<"PASSER-BY", "PASSANT", "PASSANT", "PEATÓN", "PASSANTE">;
inline constexpr auto VENDOR = words<"STREET VENDOR", "VENDEUR DE RUE", "STRASSENVERKÄUFER", "VENDEDOR AMBULANTE", "VENDITORE AMBULANTE">;
inline constexpr auto BOY = words<"LITTLE BOY", "PETIT GARÇON", "KLEINER JUNGE", "NIÑO", "BAMBINO">;

// While it runs
inline constexpr auto BRING_BACK = words<"BRING IT BACK", "RAPPORTE-LE", "ZURÜCKBRINGEN", "DEVUÉLVELO", "RIPORTALO INDIETRO">;
inline constexpr auto JOB_DONE = words<"JOB DONE", "MISSION ACCOMPLIE", "AUFTRAG ERLEDIGT", "TRABAJO HECHO", "LAVORO FATTO">;
inline constexpr auto JOB_LOST = words<"NOT THIS TIME", "PAS CETTE FOIS", "DIESMAL NICHT", "ESTA VEZ NO", "NON STAVOLTA">;
inline constexpr auto JOB = words<"SIDE JOB", "PETIT BOULOT", "NEBENAUFTRAG", "ENCARGO", "LAVORETTO">;
inline constexpr auto QUICK = words<"FAST!", "RAPIDE !", "SCHNELL!", "¡RÁPIDO!", "VELOCE!">;
inline constexpr auto FELL_OFF = words<"The bag has fallen off the car", "Le sac est tombé de la voiture", "Die Tasche ist vom Auto gefallen",
                                       "La bolsa se ha caído del coche", "La borsa è caduta dall'auto">;
inline constexpr auto NO_CAR = words<"The bag fell off right away", "Le sac est tombé tout de suite", "Die Tasche ist gleich heruntergefallen",
                                     "La bolsa se cayó enseguida", "La borsa è caduta subito">;

// Lost boy: %s = direction
inline constexpr language::phrase DIRECTIONS[8] = {
    words<"NORTH", "NORD", "NORDEN", "NORTE", "NORD">,           words<"NORTHEAST", "NORD-EST", "NORDOSTEN", "NORESTE", "NORD-EST">,
    words<"EAST", "EST", "OSTEN", "ESTE", "EST">,                words<"SOUTHEAST", "SUD-EST", "SÜDOSTEN", "SURESTE", "SUD-EST">,
    words<"SOUTH", "SUD", "SÜDEN", "SUR", "SUD">,                words<"SOUTHWEST", "SUD-OUEST", "SÜDWESTEN", "SUROESTE", "SUD-OVEST">,
    words<"WEST", "OUEST", "WESTEN", "OESTE", "OVEST">,          words<"NORTHWEST", "NORD-OUEST", "NORDWESTEN", "NOROESTE", "NORD-OVEST">};
inline constexpr auto RAN = words<"LAST SEEN RUNNING %s", "VU EN TRAIN DE COURIR : %s", "LIEF ZULETZT RICHTUNG %s", "VISTO CORRIENDO HACIA EL %s",
                                  "VISTO CORRERE VERSO %s">;
inline constexpr language::phrase WARMTH[4] = {words<"COLD", "FROID", "KALT", "FRÍO", "FREDDO">, words<"WARM", "TIÈDE", "WARM", "TEMPLADO", "TIEPIDO">,
                                               words<"HOT", "CHAUD", "HEISS", "CALIENTE", "CALDO">,
                                               words<"VERY HOT", "BRÛLANT", "SEHR HEISS", "MUY CALIENTE", "CALDISSIMO">};

// Tricks: %d = metres
enum trick_t { DIVE, FLYBY, PERCH, TRICK_COUNT };
inline constexpr language::phrase TRICK_TEXTS[TRICK_COUNT] = {
    words<"DROP FROM %d m UP AND LAND NEXT TO ME", "SAUTE DE %d m DE HAUT ET ATTERRIS PRÈS DE MOI", "AUS %d m HÖHE NEBEN MIR LANDEN",
          "SALTA DESDE %d m Y CAE A MI LADO", "SALTA DA %d m E ATTERRA VICINO A ME">,
    words<"RACE PAST ME, CLOSER THAN %d m, FULL SPEED", "PASSE À MOINS DE %d m DE MOI, À FOND", "MIT VOLLEM TEMPO NÄHER ALS %d m VORBEI",
          "PASA A MENOS DE %d m DE MÍ A TODA VELOCIDAD", "SFRECCIA A MENO DI %d m DA ME">,
    words<"SIT STILL %d m ABOVE ME", "RESTE IMMOBILE %d m AU-DESSUS DE MOI", "%d m ÜBER MIR GANZ STILL SITZEN", "QUÉDATE QUIETO %d m SOBRE MÍ",
          "RESTA FERMO %d m SOPRA DI ME">};

// Photo
inline constexpr auto PHOTO_OF = words<"PICTURE OF: %s", "PHOTO : %s", "FOTO VON: %s", "FOTO DE: %s", "FOTO DI: %s">;
inline constexpr auto PHOTO_HIGH = words<"PICTURE OF THE CITY FROM %d m UP", "PHOTO DE LA VILLE, DE %d m DE HAUT", "FOTO DER STADT AUS %d m HÖHE",
                                         "FOTO DE LA CIUDAD DESDE %d m", "FOTO DELLA CITTÀ DA %d m">;
inline constexpr auto PHOTO_BOTH = words<"PICTURE WITH BOTH OF US", "PHOTO DE NOUS DEUX", "FOTO VON UNS BEIDEN", "FOTO DE LOS DOS", "FOTO DI NOI DUE">;
inline constexpr auto PHOTO_HOW = words<"Photo mode: %s", "Mode photo : %s", "Fotomodus: %s", "Modo foto: %s", "Modalità foto: %s">;
inline constexpr language::phrase PHOTO_WRONG[4] = {
    words<"That is not in the picture", "Ce n'est pas sur la photo", "Das ist nicht auf dem Bild", "Eso no sale en la foto", "Non è nella foto">,
    words<"Something is in the way", "Quelque chose cache la vue", "Da ist etwas im Weg", "Algo tapa la vista", "Qualcosa copre la vista">,
    words<"Too far away", "Trop loin", "Zu weit weg", "Demasiado lejos", "Troppo lontano">,
    words<"Not high enough", "Pas assez haut", "Nicht hoch genug", "No es suficiente altura", "Non abbastanza in alto">};

struct subject_t {
    language::phrase name;
    float at[3];
    float size;  // how far away from the point something may be hit
    float most;  // largest distance of the camera
};

inline constexpr subject_t SUBJECTS[] = {
    {words<"THE BAXTER BUILDING", "L'IMMEUBLE BAXTER", "BAXTER BUILDING", "EDIFICIO BAXTER", "BAXTER BUILDING">, {-211, 70, 10}, 60, 350},
    {words<"DAILY BUGLE", "LE DAILY BUGLE", "DAILY BUGLE", "DAILY BUGLE", "DAILY BUGLE">, {128, 95, 353}, 50, 350},
    {words<"CITY HOSPITAL", "L'HÔPITAL", "KRANKENHAUS", "HOSPITAL", "OSPEDALE">, {330, 30, 610}, 60, 250},
    {words<"QUEENSBOROUGH BRIDGE", "PONT DE QUEENSBOROUGH", "QUEENSBOROUGH-BRÜCKE", "PUENTE DE QUEENSBOROUGH", "PONTE DI QUEENSBORO">,
     {-303, 60, -182}, 80, 450},
    {words<"EMPIRE STATE UNIVERSITY", "EMPIRE STATE UNIVERSITY", "EMPIRE STATE UNIVERSITY", "UNIVERSIDAD EMPIRE STATE", "EMPIRE STATE UNIVERSITY">,
     {237, 15, -1222}, 60, 250},
    {words<"EMPIRE STATE ART MUSEUM", "EMPIRE STATE ART MUSEUM", "EMPIRE STATE ART MUSEUM", "MUSEO DE ARTE DEL EMPIRE STATE", "EMPIRE STATE ART MUSEUM">,
     {20, 18, -390}, 60, 250},
    {words<"MIDTOWN HIGH SCHOOL", "LYCÉE DE MIDTOWN", "MIDTOWN HIGH SCHOOL", "INSTITUTO DEL CENTRO", "MIDTOWN HIGH SCHOOL">, {-1003, 25, -838}, 60, 250},
};

}  // namespace side_jobs_texts
