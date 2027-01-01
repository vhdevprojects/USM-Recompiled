#pragma once

#include "language.h"

// Texts of the pizza delivery (side_jobs.cpp), the offer itself is in side_jobs_texts.h.
// Order: English, French, German, Spanish, Italian.
namespace pizza_texts {

inline constexpr auto BAKER = words<"PIZZA BAKER", "PIZZAÏOLO", "PIZZABÄCKER", "PIZZERO", "PIZZAIOLO">;
inline constexpr auto ASK_TOUR =
    words<"%d pizzas, %d addresses! They are tied to your back in no time, you have enough web for that. Keep them hot and in one piece!",
          "%d pizzas, %d adresses ! Avec ta toile, elles tiennent sur ton dos. Garde-les chaudes et entières !",
          "%d Pizzen, %d Adressen! Mit deinem Netz halten die schon auf dem Rücken. Bring sie heiß und in einem Stück hin!",
          "¡%d pizzas, %d direcciones! Con tu telaraña se sujetan bien a la espalda. ¡Que lleguen calientes y enteras!",
          "%d pizze, %d indirizzi! Con la tua ragnatela stanno ferme sulla schiena. Consegnale calde e intere!">;
inline constexpr auto NEXT = words<"Looking for the next address...", "Prochaine adresse...", "Nächste Adresse wird gesucht...",
                                   "Buscando la siguiente dirección...", "Cerco il prossimo indirizzo...">;
inline constexpr auto SLOW_DOWN = words<"SLOW DOWN TO HAND IT OVER", "RALENTIS POUR LA DONNER", "LANGSAMER, DANN KANNST DU SIE ÜBERGEBEN",
                                        "FRENA PARA ENTREGARLA", "RALLENTA PER CONSEGNARLA">;

// What happened to the pizza, see pizza::trouble
inline constexpr language::phrase TROUBLES[5] = {
    words<"", "", "", "", "">,
    words<"OUCH, HARD LANDING!", "AÏE, ATTERRISSAGE BRUTAL !", "AUTSCH, HARTE LANDUNG!", "¡AY, ATERRIZAJE DURO!", "AHI, ATTERRAGGIO DURO!">,
    words<"HANDS OFF THE PIZZA!", "PAS TOUCHE À LA PIZZA !", "FINGER WEG VON DER PIZZA!", "¡MANOS FUERA DE LA PIZZA!", "GIÙ LE MANI DALLA PIZZA!">,
    words<"PIZZA SOUP...", "SOUPE DE PIZZA...", "PIZZASUPPE...", "SOPA DE PIZZA...", "ZUPPA DI PIZZA...">,
    words<"THE CHEESE IS SLIPPING!", "LE FROMAGE GLISSE !", "DER KÄSE RUTSCHT!", "¡EL QUESO RESBALA!", "IL FORMAGGIO SCIVOLA!">};

// Condition, from good to bad
inline constexpr language::phrase CONDITION[4] = {
    words<"AS NEW", "PARFAIT", "WIE NEU", "PERFECTA", "PERFETTA">, words<"SHAKEN", "SECOUÉE", "DURCHGESCHÜTTELT", "MOVIDA", "SCOSSA">,
    words<"DENTED", "CABOSSÉE", "ZERBEULT", "ABOLLADA", "AMMACCATA">, words<"MUSH", "EN BOUILLIE", "MATSCH", "PAPILLA", "POLTIGLIA">};
inline constexpr auto BOX = words<"PIZZA", "PIZZA", "PIZZA", "PIZZA", "PIZZA">;

// The customers: very happy, happy, not happy
inline constexpr language::phrase QUIPS[3][4] = {
    {words<"Still steaming! Do you do sushi too?", "Encore fumante ! Tu fais aussi les sushis ?", "Die dampft ja noch! Machst du auch Sushi?",
           "¡Aún echa humo! ¿También traes sushi?", "Fuma ancora! Fai anche il sushi?">,
     words<"Best delivery ever. And no doorbell!", "Meilleure livraison de ma vie. Et sans sonner !", "Beste Lieferung aller Zeiten. Und ganz ohne Klingeln!",
           "La mejor entrega de mi vida. ¡Y sin timbre!", "La consegna migliore di sempre. E senza citofono!">,
     words<"The web is free, right?", "La toile est offerte, hein ?", "Das Netz ist gratis, oder?", "La telaraña es gratis, ¿no?",
           "La ragnatela è gratis, vero?">,
     words<"Not one slice has moved. Respect!", "Pas une part n'a bougé. Respect !", "Kein Stück verrutscht. Respekt!",
           "Ni una porción se ha movido. ¡Respeto!", "Nemmeno una fetta fuori posto. Rispetto!">},
    {words<"Warm enough. Did you take the scenic route?", "Assez chaude. Tu as fait du tourisme ?", "Warm genug. Kleine Stadtrundfahrt gemacht?",
           "Bastante caliente. ¿Has venido de turismo?", "Abbastanza calda. Hai fatto un giro turistico?">,
     words<"Half the cheese is on the lid. My favorite half!", "La moitié du fromage est sur le couvercle. Ma préférée !",
           "Der halbe Käse klebt am Deckel. Meine Lieblingshälfte!", "Medio queso está en la tapa. ¡Mi mitad favorita!",
           "Metà formaggio è sul coperchio. La mia metà preferita!">,
     words<"Food from the sky. New York, I love you!", "Un repas tombé du ciel. New York, je t'aime !", "Essen vom Himmel. New York, ich liebe dich!",
           "Comida caída del cielo. ¡Te quiero, Nueva York!", "Cibo dal cielo. New York, ti amo!">,
     words<"Do I tip in coins or in flies?", "Le pourboire, en pièces ou en mouches ?", "Trinkgeld in Münzen oder in Fliegen?",
           "¿La propina, en monedas o en moscas?", "La mancia in monete o in mosche?">},
    {words<"I ordered a pizza, not a calzone.", "J'ai commandé une pizza, pas une calzone.", "Ich wollte eine Pizza, keine Calzone.",
           "Pedí una pizza, no una calzone.", "Ho ordinato una pizza, non un calzone.">,
     words<"Is that a footprint?", "C'est une trace de pied ?", "Ist das ein Fußabdruck?", "¿Eso es una pisada?", "È un'impronta di piede?">,
     words<"Cold and flat. Like my last date.", "Froide et plate. Comme mon dernier rencard.", "Kalt und platt. Wie mein letztes Date.",
           "Fría y plana. Como mi última cita.", "Fredda e piatta. Come il mio ultimo appuntamento.">,
     words<"The Bugle was right about you.", "Le Bugle avait raison sur toi.", "Der Bugle hatte recht mit dir.", "El Bugle tenía razón sobre ti.",
           "Il Bugle aveva ragione su di te.">}};

// Result of a tour
inline constexpr language::phrase RESULTS[3] = {
    words<"FIVE STARS!", "CINQ ÉTOILES !", "FÜNF STERNE!", "¡CINCO ESTRELLAS!", "CINQUE STELLE!">,
    words<"TIP EARNED", "POURBOIRE MÉRITÉ", "TRINKGELD VERDIENT", "PROPINA GANADA", "MANCIA MERITATA">,
    words<"WELL, IT IS FOOD", "BON, ÇA SE MANGE", "NA JA, MAN KANN ES ESSEN", "BUENO, SE PUEDE COMER", "BEH, SI MANGIA">};
inline constexpr auto RATING = words<"Rating %d%%, best so far %d%%", "Note : %d%%, record : %d%%", "Bewertung %d%%, Bestwert %d%%",
                                     "Nota: %d%%, récord: %d%%", "Voto: %d%%, record: %d%%">;
inline constexpr auto RECORD = words<"Rating %d%% - new best!", "Note : %d%% - nouveau record !", "Bewertung %d%% - neuer Bestwert!",
                                     "Nota: %d%% - ¡nuevo récord!", "Voto: %d%% - nuovo record!">;
inline constexpr auto SQUASHED = words<"That was a pizza once", "C'était une pizza, avant", "Das war mal eine Pizza", "Eso era una pizza",
                                       "Quella era una pizza">;
inline constexpr auto PARTLY = words<"%d of %d delivered", "%d sur %d livrées", "%d von %d geliefert", "%d de %d entregadas",
                                     "%d su %d consegnate">;

}  // namespace pizza_texts
