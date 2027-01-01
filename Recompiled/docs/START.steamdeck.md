# Ultimate Spider-Man Recompiled on the Steam Deck, with the mod Remastered 1.0.0

Free fan project, not for sale and not connected with the makers of the game. You need your own copy of the original game. The mod contains parts made from the original game.
It runs on a real Steam Deck (first try 30 December 2026). Not judged there yet: speed over a longer time, sleep and wake.

## English
You need three folders, and about 20 GB free on the Deck:
- `USM-Recompiled`: the launcher (0.4 GB). It makes the game from your own copy, and that game runs without any mod: the original with wide screen and controllers
- `Mod`: in it the folder `remastered`, the mod "Ultimate Spider-Man Remastered" with everything new (about 11 GB)
- the folder of your own Ultimate Spider-Man (the one with `USM.exe` and `data`). No file of it is in the other two

1. **Desktop mode:** hold the power button, "Switch to Desktop".
2. Copy `USM-Recompiled`, `Mod` and your game folder to the Deck, for example to `Home/Games`, all three beside each other.
   Bringing them on a USB stick or over the network is fine. But the folders must end up on the internal drive or on a card formatted by the Deck, not on a Windows drive (NTFS, exFAT).
3. Put your game folder **beside** the folder `USM-Recompiled`, not into it, and leave it there afterwards.
4. Make the launcher a program, copying from Windows often loses that: open `USM-Recompiled`, right click on `usm-launcher`, "Properties", "Permissions", tick "Is executable" (or "Allow executing as program"), OK.
   Only this one file, the launcher does the rest itself. Then double click it. If the Deck asks, choose "Execute".
   Still nothing? Right click on an empty place in the folder, open a terminal there and type `chmod +x usm-launcher; ./usm-launcher`. It then says what is wrong.
5. **Add the mod:** "Mods", "Add a mod", choose the folder `Mod`. When it says "On", it is active, and there you can switch it off and on.
   Without this step you get the game without the Remaster. You can add it later too, or put the folder `remastered` into `USM-Recompiled/mods` by hand.
   Then back, "Set up game", "Folder of the original game", take your folder (one or two levels too high is fine), "Set up now". This happens once and takes some minutes.
   Keep the Deck plugged in. Your own game folder is only read.
6. Choose "Start game" (with a savegame: "Continue"). Does the game appear? Close it again.
7. Right click on `usm-launcher`, "Add to Steam". Then "Return to Gaming Mode". The game is under Library, "Non-Steam".

The game starts with the quality "Steam Deck" at 1280 x 800, made for 60 pictures a second. More under Options, Graphics, Quality.
**Deck OLED:** set the frame rate limit of Steam (button with the three dots, battery symbol) to 60 as well, then the screen runs at 60 too and the picture is steadier.
After some minutes of swinging, `userdata/run.log` has lines with "SPEED" and `usm_modern.log` one with "measured": they show how fast it really runs.

**New in 1.0.0:** make mods of your own: "Mods", "Make your own mod". Do that in Desktop mode with Chrome or Chromium; Firefox gives you a ZIP to unpack. "Guide" at the top right shows the first mod in ten minutes. **Before:** a new kick out of the swing, all interiors have the new graphics, and Carnage moves in his own way.
**Since 0.9.1:** four styles: Modern, Spider-Verse, Noir and Sixties. Choose under Options, Graphics, Style, or with key F8 (no keyboard: put F8 on a back button in Steam's controller settings).
**No HDR on Linux**, also not on the Deck OLED: the picture is the normal one. All other news: `mods/remastered/docs/CHANGES.md`. What is said there about Windows and `usm-launcher.exe` does not count here.

**Please check:** picture (city, figures, no holes) - speed (Steam overlay) - sound and films - buttons and sticks - fills the screen -
the four styles - sleep and wake with the power button - save, quit, load again.
**If something fails:** please keep `userdata/run.log`, `usm_modern.log` and the folder `build/log`. Options, Graphics "Original" shows whether the new graphics are the reason.

**A newer build of the same version:** close game and launcher, copy the new `USM-Recompiled` over your old folder (merge, replace files), do step 4 again, and add the new `Mod` as in step 5: only what is new is copied. Savegames and settings stay.

**Icons:** after the first start of the launcher two starters with icons lie in `USM-Recompiled` and in the menu of the desktop: `Ultimate Spider-Man` (the game, directly) and `Ultimate Spider-Man Launcher`. You can add these to Steam too.

## Deutsch
Du brauchst drei Ordner und etwa 20 GB frei auf dem Deck:
- `USM-Recompiled`: der Launcher (0,4 GB). Er baut das Spiel aus deinem eigenen Original, und dieses Spiel läuft ganz ohne Mod: das Original mit Breitbild und Controllern
- `Mod`: darin der Ordner `remastered`, die Mod "Ultimate Spider-Man Remastered" mit allem Neuen (etwa 11 GB)
- der Ordner deines eigenen Ultimate Spider-Man (der mit `USM.exe` und `data`). Keine Datei daraus steckt in den anderen beiden

1. **Desktop-Modus:** Einschalttaste gedrückt halten, "Zum Desktop wechseln".
2. `USM-Recompiled`, `Mod` und deinen Spielordner auf das Deck kopieren, zum Beispiel nach `Home/Games`, alle drei nebeneinander.
   Zum Hinbringen geht ein USB-Stick oder das Netzwerk. Am Ende müssen die Ordner aber auf dem internen Laufwerk oder einer vom Deck formatierten Karte liegen, nicht auf einem Windows-Laufwerk (NTFS, exFAT).
3. Lege deinen Spielordner **neben** den Ordner `USM-Recompiled`, nicht hinein, und lass ihn danach dort.
4. Den Launcher ausführbar machen, beim Kopieren von Windows geht das oft verloren: `USM-Recompiled` öffnen, Rechtsklick auf `usm-launcher`, "Eigenschaften", "Berechtigungen", "Ausführbar" (oder "Als Programm ausführbar") ankreuzen, OK.
   Nur diese eine Datei, den Rest macht der Launcher selbst. Dann doppelt anklicken. Falls das Deck fragt: "Ausführen".
   Immer noch nichts? Rechtsklick auf eine freie Stelle im Ordner, dort ein Terminal öffnen und `chmod +x usm-launcher; ./usm-launcher` eingeben. Dann steht da, was fehlt.
5. **Mod hinzufügen:** "Mods", "Mod hinzufügen", den Ordner `Mod` auswählen. Steht dort "An", ist sie aktiv. Dort schaltest du sie auch aus und wieder an.
   Ohne diesen Schritt bekommst du das Spiel ohne Remaster. Das geht auch später noch, oder du legst den Ordner `remastered` selbst nach `USM-Recompiled/mods`.
   Dann zurück, "Spiel einrichten", "Ordner des Originalspiels", deinen Ordner nehmen (ein oder zwei Ebenen zu hoch macht nichts), "Jetzt einrichten". Das passiert einmal und dauert
   einige Minuten. Lass das Deck am Netzteil. Dein Spielordner wird nur gelesen.
6. "Spiel starten" wählen (mit Spielstand: "Fortsetzen"). Erscheint das Spiel? Dann wieder schließen.
7. Rechtsklick auf `usm-launcher`, "Zu Steam hinzufügen". Danach "Zurück zum Gaming-Modus". Das Spiel steht in der Bibliothek unter "Nicht-Steam".

Das Spiel startet mit der Qualität „Steam Deck“ bei 1280 x 800, ausgelegt auf 60 Bilder pro Sekunde. Mehr unter Optionen, Grafik, Qualität.
**Deck OLED:** Stell das Bildlimit von Steam (Taste mit den drei Punkten, Batteriesymbol) auch auf 60. Dann läuft der Bildschirm ebenfalls mit 60 und das Bild ist ruhiger.
Nach einigen Minuten Schwingen stehen in `userdata/run.log` Zeilen mit "SPEED" und in `usm_modern.log` eine mit "measured": Sie zeigen, wie schnell es wirklich läuft.

**Neu in 1.0.0:** Eigene Mods machen: „Mods“, „Eigenen Mod machen“. Am besten im Desktop-Modus mit Chrome oder Chromium, Firefox gibt dir ein ZIP zum Entpacken. „Anleitung“ oben rechts zeigt die erste Mod in zehn Minuten. **Vorher:** Der Tritt aus dem Schwung ist überarbeitet, alle Innenräume haben die neue Grafik, und Carnage bewegt sich auf seine eigene Art.
**Seit 0.9.1:** vier Stile: Modern, Spider-Verse, Noir und Sechziger. Wählen unter Optionen, Grafik, Stil oder mit der Taste F8 (ohne Tastatur: F8 in den Controller-Einstellungen von Steam auf eine Rücktaste legen).
**Kein HDR unter Linux**, auch nicht auf dem Deck OLED: Das Bild ist das normale. Alles andere Neue steht (auf Englisch) in `mods/remastered/docs/CHANGES.md`. Was dort über Windows und `usm-launcher.exe` steht, gilt hier nicht.

**Bitte prüfen:** Bild (Stadt, Figuren, keine Löcher) - Tempo (Steam-Overlay) - Ton und Filme - Tasten und Sticks - füllt den Bildschirm -
die vier Stile - Standby und Aufwachen mit der Einschalttaste - speichern, beenden, wieder laden.
**Wenn etwas nicht geht:** bitte `userdata/run.log`, `usm_modern.log` und den Ordner `build/log` aufheben. Unter Optionen, Grafik zeigt "Original", ob es an der neuen Grafik liegt.

**Ein neuerer Stand derselben Version:** Spiel und Launcher schließen, das neue `USM-Recompiled` über deinen alten Ordner kopieren (zusammenführen, Dateien ersetzen), Schritt 4 wiederholen und die neue `Mod` wie in Schritt 5 hinzufügen: Nur Neues wird kopiert. Spielstände und Einstellungen bleiben.

**Icons:** Nach dem ersten Start des Launchers liegen zwei Starter mit Icon in `USM-Recompiled` und im Startmenü: `Ultimate Spider-Man` (das Spiel, direkt) und `Ultimate Spider-Man Launcher`. Auch diese kannst du zu Steam hinzufügen.
