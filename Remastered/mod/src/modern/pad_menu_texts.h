#pragma once

#include "language.h"
#include "pad_bindings.h"

// Labels for a settings page with the bindings, see controller.h.

struct gamepad_action_text {
    int action;  // pad_bindings::action_t
    language::phrase label;
    language::phrase help;
};

// In the order of the page. The remaining actions (camera locks, L3, d-pad) do nothing in the game on their own.
inline constexpr gamepad_action_text GAMEPAD_ACTION_TEXTS[]{
    {pad_bindings::ACTION_JUMP, words<"Jump", "Sauter", "Springen", "Saltar", "Salta">,
     words<"Hold for a higher jump", "Maintenir pour sauter plus haut", "Halten für einen höheren Sprung",
           "Mantén pulsado para saltar más alto", "Tieni premuto per saltare più in alto">},
    {pad_bindings::ACTION_PUNCH, words<"Punch", "Poing", "Schlag", "Puñetazo", "Pugno">,
     words<"Also speed while swinging", "Accélère aussi en se balançant", "Beim Schwingen auch Tempo",
           "También acelera al balancearte", "Accelera anche mentre oscilli">},
    {pad_bindings::ACTION_KICK, words<"Kick", "Pied", "Tritt", "Patada", "Calcio">,
     words<"Also climbs the web while swinging", "Monte aussi à la toile en se balançant",
           "Beim Schwingen auch am Netz hochklettern", "También trepa por la telaraña al balancearte",
           "Sale anche sulla ragnatela mentre oscilli">},
    {pad_bindings::ACTION_DODGE, words<"Dodge", "Esquiver", "Ausweichen", "Esquivar", "Schiva">,
     words<"Avoid blows, best at the last moment", "Éviter les coups, au dernier moment", "Schlägen ausweichen, am besten knapp",
           "Evitar golpes, mejor al último momento", "Evita i colpi, meglio all'ultimo">},
    {pad_bindings::ACTION_STICK_TO_WALLS, words<"Grab / use / walls", "Saisir / utiliser / murs", "Greifen / benutzen / Wände",
                                                "Agarrar / usar / paredes", "Afferra / usa / muri">,
     words<"Grab, throw, open doors, hold on to walls", "Saisir, lancer, ouvrir, s'accrocher aux murs",
           "Packen, werfen, Türen öffnen, an Wänden festhalten", "Agarrar, lanzar, abrir puertas, pegarte a paredes",
           "Afferra, lancia, apri porte, aggrappati ai muri">},
    {pad_bindings::ACTION_WEB_SWING, words<"Swing", "Se balancer", "Schwingen", "Balancearse", "Oscilla">,
     words<"Hold to swing", "Maintenir pour se balancer", "Halten zum Schwingen", "Mantén pulsado para balancearte",
           "Tieni premuto per oscillare">},
    {pad_bindings::ACTION_WEB_SHOOT, words<"Web shot", "Tir de toile", "Netz schießen", "Disparar red", "Spara ragnatela">,
     words<"Together with swing: web zip", "Avec le balancement : traction", "Mit Schwingen zusammen: Netzzug",
           "Junto con balancearse: tirón", "Insieme a oscilla: strattone">},
    {pad_bindings::ACTION_CAMERA_CENTER, words<"Centre camera", "Recentrer la caméra", "Kamera zentrieren", "Centrar cámara",
                                               "Centra visuale">,
     words<"Turns the view forward", "Tourne la vue vers l'avant", "Dreht den Blick nach vorn", "Gira la vista al frente",
           "Riporta la vista in avanti">},
    {pad_bindings::ACTION_BACK, words<"Map", "Carte", "Karte", "Mapa", "Mappa">,
     words<"Opens and closes the map", "Ouvre et ferme la carte", "Öffnet und schließt die Karte", "Abre y cierra el mapa",
           "Apre e chiude la mappa">},
    {pad_bindings::ACTION_PAUSE, words<"Pause", "Pause", "Pause", "Pausa", "Pausa">,
     words<"Cannot be left empty", "Ne peut pas rester vide", "Darf nicht leer bleiben", "No puede quedar vacío",
           "Non può restare vuoto">},
};

// Order of pad_bindings::layout_t
inline constexpr language::phrase GAMEPAD_LAYOUT_TEXTS[]{
    words<"Classic", "Classique", "Klassisch", "Clásico", "Classico">,
    words<"Modern", "Moderne", "Modern", "Moderno", "Moderno">,
    words<"Custom", "Personnalisé", "Eigene", "Personalizado", "Personalizzato">};
