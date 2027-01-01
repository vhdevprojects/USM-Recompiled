# What is new since build 159

Version 1.0.0 of the mod, build 241, as of 1 January 2027.

*[not proven yet]* marks what was built, but not or hardly tried in the running game.

## New in 1.0.0
- **Mod kit:** launcher, "Mods", "Make your own mod". It belongs to the launcher (folder `modkit`), so mods with code can be made without the Remaster too. Costumes, webs, textures and side jobs without programming, templates for code, a check, a ZIP, and a guide that also tells how the Remaster was made. English and German.
- **Side jobs of your own:** text files in `mods\jobs` or in a mod, see `JOBS-FORMAT.md`. Two examples are in `modkit\examples` beside the launcher. The first time pays everything, every repeat a third.
- **Webs of your own:** folder `webs` in a mod, in shape and colour.
- **Mods can change every figure:** page "Figures" of the mod kit, with everybody in the game and every costume in 3D. Click a place, paint, change the colours, or put in your own picture. By hand: `FORMAT.md`, "Pictures of figures".
- **Mods can replace nearly every file:** folder `replace` in a mod, with the same path as in the game folder. Files of the original game, of the Remaster and of other mods; never programs, settings and savegames. See `FORMAT.md`, "Replace anything".
- **Other shapes for figures and passers-by:** save as a 3D file in the mod kit, change it in Blender, load it back. The new page "Passers-by" also has their pictures and the colours of clothes, skin and hair.
- **The new city reads pictures of other mods too,** by name or number. Before, only those of the Remaster and single files counted.
- **Quick guide:** `QUICK.md`, all buttons and new moves on one page.
- **Fixed:** V was both the second key for swinging and the key for dive and sprint. Dive and sprint are on 3 now. The controller stays as it was.
- **Fixed: sprint at a wall.** He takes the wall every time now: also when he stands close to it already, comes at an angle, or tries again right after the first time. The button also counts when it is pressed together with the stick.
- **Fixed: crimes and chases that end by themselves.** The game takes a crime away when you touch the marker of a mission or race, or open the unlocked extras. That no longer costs your streak, and the message says what happened.
- **Kick out of the swing, made anew:** he swings down to the enemy in an arc instead of falling on him from above, arrives upright with both feet first at chest height and swings on without turning over. The enemy always goes down. A low camera beside him shows it (`SwingKickCamera` in [SpiderMoves], 0 = the camera of the game).

## New in 0.9.2
- **Spider-Man runs on walls:** hold the swing button and steer at a wall and he runs up it for about four seconds, over the edge onto the roof. Fly past a wall and steer towards it and he runs along it, first a little up, then slowly down. Jump throws him off, and you swing on. He is slower there than on the web, so it is no short cut in a race.
- **Hero landing:** after a fall of about 12 to 50 metres without the stick he lands wide and low, one leg stretched out and the fingertips on the ground, and stays there for a moment, with a dull thud (`LandingSound`). A normal jump ends as before, and from more than 50 metres he still falls flat on the ground. It also stays in the photo mode.
- **Tricks in the air:** d-pad up, down, left, right (G, K, J, H): a double somersault, a stretched one backwards, a screw to either side. Hold the button to keep a pose. Only drawn: speed and height stay the same.
- **Landing in a group:** enemies within about 4 metres of a hero landing fall over, those up to 7 metres away shrink back. It does no damage, but gives you two or three seconds.
- **Dive:** press the left stick (key 3) in the air and he turns head first towards the street, faster than he would fall. After about a second of it the next swing gets some of the speed, up to 9 m/s; the longer the dive the more. A camera close above him shows it (`DiveCamera`).
- **Sprint:** press the left stick (key 3) while he runs: half as fast again, with longer strides, until he stops. Straight at a wall he runs on up it without another button. `DiveSprintButton`, `DiveSprintKey` in [SpiderMoves].
- **Loop on the web:** keep punch held for half a second while you swing and he goes all the way round, faster with every turn; let go of the web on the way up to use the speed. It needs room between the houses, and has a calm camera of its own (`WebLoopCamera`), which only comes when he really goes round. A short press stays the boost.
- **Race times fitted to the new moves:** the medal times of the 55 trick races are up to 15 % shorter, 4 % on average. The way between the gates of every race was calculated with speeds measured in the game, with the old moves and with the new ones. Ultimate, gold and silver take all of it, bronze half, so a race can still be won without them. Johnny is 4 % faster in the free races. The races of the story and those of Venom stay as they were. `RaceTimes=0` brings the old times back. *[calculated from measured flights, not driven by hand]*
- **Kick out of the swing:** press punch or kick while you swing at an enemy: he hits with both feet, stays on the web and swings on. In a jump, web button and punch or kick together do it at once, also in the middle of a fight. The faster, the harder; at high speed the enemy flies a few metres. Bosses only take the damage.
- **Flowing attacks:** punches and kicks on the ground leap to the enemy you point at with the stick, up to 11 metres away. Friends and passers-by are never chosen. Options > Game > "Flowing attacks". *[leaps up to 8 metres seen in the game]*
- **Spider-Man in the mirror:** he can be seen in windows, glass fronts and wet streets when he is near them. Cars, people and walls in between hide him. Quality High and Ultra.
- **Fixed:** single grey or dark pictures without the display when pictures were taken in some places on roofs.
- **More variety on the web:** another somersault each time he lets go, and other postures of the legs while he swings.
  All of this is new, not for Venom and Carnage. Options > Game > "Spider-Man: new moves", single switches in [SpiderMoves] of usm_modern.ini.
- **Fixed: mouse and camera keys turned the view the wrong way round.** The original moved the camera instead of the view, on both axes. Mouse right now looks right, mouse up looks up, like the stick. Slow movements of the mouse count now, too: they were lost in the dead zone meant for a stick. The two rows for an inverted mouse under Options > Camera really invert now; whoever had them on gets them switched off once.
- **Interiors:** all rooms of the game are drawn by the new renderer now, with its light, shadows and ink lines: the bar, the laboratories, the museum, the school, the laundry, the garage and the others. `[Remastered] Interiors=0` in usm_modern.ini shows the old ones. *[every room seen in the game, but from a few places only; doors, lifts and breaking furniture not tried yet]*
- **Carnage moves in his own way:** he gathers himself for his leaps, runs on all fours in the open and stands up beside walls, dives at an enemy with his blades (square in the air after a leap), catches a wall with his tentacles, and climbs with his claws. Every part has a switch in [Carnage] of usm_modern.ini. *[seen in the game by test runs, not played with a controller yet]*
- **Fixed: music and voices no longer repeat themselves.** The 64 bit version read parts of the streamed sound twice, so music, background sound and longer dialogue started again after a few seconds, on top of what was playing.
- **Standing at rest is livelier:** he breathes visibly, shifts his weight from one leg to the other, his arms and shoulders follow, and he looks around more. The pose now also stays when the photo mode is opened.
- **Options > Game > Battle damage:** new choice "Automatic, sooner": the costume tears below 90, 75 and 50 % health instead of 75, 50 and 25 %.
- **Fixed:** pink and blue colours over the whole picture with the style Sixties when the camera was pressed against a wall: the style was laid over the picture twice. *[the moment could not be made again in our tests]*
- **Fixed:** Options > Controls > "Keys for keyboard and mouse" opens the table of keys again and not the first page of the old options.
- **Fixed:** lamps that hung in the air above glass roofs at night, 333 places. The light there comes from below.
- **Fixed:** Carnage no longer lets go of the wall when he climbs round the corner of a house or over an edge. Venom had the same fault, only more rarely.
- **Launcher:** when you choose a folder above the game, or its folder `data`, it finds the right one by itself. Windows and Linux.
- **Launcher and mod are two packages:** the launcher is called "Ultimate Spider-Man Recompiled" and makes the game, nothing else. The Remaster is a mod. The page "Mods" shows the folder of the mods, "Add a mod" copies one from anywhere on the PC, and a mod whose files are not all there is shown as "Incomplete" and not as on.
- **Icons:** the game and the launcher have their own icons. On Linux two starters with the icons are made in the folder and in the menu of the desktop, because a program file cannot carry one there.
- **Steam Deck:** one press of the pad counts once in the launcher (in desktop mode Steam sends each press twice): it moves one line, and "Go on" no longer cancels itself. The file `Ultimate Spider-Man` can be started directly, without the launcher.
- **Fixed: dark crossed stripes on house walls,** mostly on the Steam Deck, for example in Queens by day. The old shadows of the original game were still laid over the picture there. They rest now while the new city is drawn; it makes all shadows itself.
- **Quality "Steam Deck":** a preset of its own, and Auto takes it on the Deck: Medium with a little more traffic and people instead of more, and simpler shadows. The frame rate limit goes from 120 to 60 there once; change it in Options > Screen. *[the values come from measuring on a PC, not on a Deck]*
- **Outlines of the figures** no longer get thicker with the distance. Near the camera they stay as they were, further away they become finer.

## New in 0.9.1
- **HDR** works with the new city in the 64 bit version. *[how it looks on a real display was not judged yet]*
  It is **off at the first start after this update, once**, even if it was on before: the old setting came from the 32 bit version. Switch it on in Options > Screen, or in the launcher, then it stays as you set it. It needs HDR in Windows, the borderless window and a restart.
- **Options > Screen** shows HDR as on only where it can run. Otherwise the line is grey and says why.
- **Two new styles:** Noir, grey washes in which a little red of the costume stays, and Sixties, an old printed comic. With Noir the films are grey too. Spider-Verse has stronger ink. F8 goes through all four.
- **Photo mode** chooses the style and its strength: d-pad left / right, Tab or the right mouse button; square + L2 / R2 or U / I. The photo has the style, and its blur now reaches the new city too. When you leave, the style of the game comes back, unless you keep the new one: square + circle, O or the middle mouse button.
- **New stars** in the night sky, in three sizes, the big ones drawn as sparkles. *[seen in our viewer, not in the game yet]*
- **Fixed:** the picture has the size of your screen. Version 0.9.0 drew at 1920x1080 on every screen and stretched it, unless you had chosen a size yourself. The automatic quality judged your PC at that size too, and may now choose another preset. *[not tried with two screens connected]*
- **Sense of speed** is quieter: a softer edge and a few faint lines only when you are really fast, none in Noir. Options > Camera, "Strong" for more.
- **Launcher:** your copy of `USM.exe` now lies as `userdata\original.bin`. It cannot run in this folder, and clicking it only gave an error. Start the game with the launcher.
- **Fixed:** holes in the clouds, the windows of the Parkers' house, the glass of the Baxter Building, and dark areas on car windows. *[seen in our viewer, not in the game yet]*
- **Fixed:** a possible crash while a mission was loading. It was seen in the tests of the Linux version.
- **Fixed:** a rare crash on the way from the city to the main menu.
- **Linux and Steam Deck:** there is a package of its own with this version, quality Low, without HDR. *[tried in a Linux container, not on a real Steam Deck yet]*
- **Real full screen** stays locked until it has been judged on a real display.

- **Fixed:** **Quit** ends the game without an error message, from the main menu, the pause menu, with the window's cross and with Alt+F4.
- **Fixed:** the tunnel under the sea no longer shows through the water, and four houses (Baxter Building, Trask tower, a dock house and one with steps) have the walls that were missing. *[seen in our viewer, not in the game yet]*
- **Fixed:** cars far away appear softly, no longer all at once.
- **Fixed:** white webs are white, by day, in the evening and at night, no longer purple. *[lines and webs around enemies seen in the game, the splat on walls not yet]*
- **Carnage:** jump and triangle hits every enemy his four tentacles reach, before only the one below him. His leaps are flatter and about twice as long (50 m, Venom 39 to 44 m). *[measured in the arena, not all of his moves yet]*

## New since build 217
**The game**
- **64 bit version with a launcher:** it makes the game from your own copy and starts it. The Remaster is a mod now, the page "Mods" switches it off and on. How to begin: `START.md`.

**Graphics**
- **New city:** drawn by our own renderer, by day, at night and in rain. New light, shadows, reflections, rooms behind windows, and houses down to the horizon.
- **New figures** in this city for heroes, bosses, gangs and people, also for the original Venom and Carnage. *[not every one seen in the game yet]*
- **Story films in better quality:** the seven ready-made films are three times as fine (1920x1440 instead of 640x480), with clean lines and calm areas. Sound, length and content are those of the original. `[Movies] Improved=0` in usm_modern.ini shows the old ones. *[tried by programs, the sound not yet]*
- **Main menu:** its nine city pictures, by day, in the evening and at night, show the new city.
- **Gallery:** the 16 landmarks and their small pictures show the new city too.
- **Options > Graphics** begins with Graphics: Remastered or Original. Style began with Modern and Spider-Verse; since 0.9.1 there are four, F8 goes through them. Modern is the standard for new settings, a style you chose before stays.
- **Spider-Verse:** strength, printing dots, shifted colours and ink lines can be set one by one.
- **Details of Remastered:** people and cars in the scenery, reflections, shadows, detail in the distance, smooth edges, rooms behind windows, rain. Quality sets them together, Auto fits them to your PC.
- **Fixed:** the many-cornered blue patch in the sky could come back when the time of day was fixed.
- **Fixed:** streets stayed wet in dry weather when it had rained before the city was loaded.
- **Fixed:** the clothes of all figures in the new city have their right colours.
- **Fixed:** short hitches while swinging through the city. Among other things, cars now load in the background.

**Costumes and webs**
- **All costumes** are painted anew in high resolution, with new pictures and poses on the costume page.
- **New:** Doomsday Suit. The Alex Ross suit is a costume of its own beside it.
- **Venom:** Agent Venom and Space Knight have closed masks without the long tongue.
- **Origins** of eight costumes corrected.
- **Peter's clothes** have their right colours in the city and on the pictures of the costume page. They were nearly black.
- **Fixed:** a crash when Peter Parker was chosen on the costume page.
- **Fixed:** the signs on the costume page no longer cover the figure on wide screens.
- **Web shooters:** ten models as a choice of their own, bought with tokens. Costume page, tab WEB SHOOTERS.
- **Web shape:** original, classic, symbiote or organic, key V or L2 on the costume page.
- **Web colour:** automatic is now nearly black with a violet light for symbiote webs. Before: violet.
- **Spirit Spider:** a skull with a moving blue flame. `[Suits] Flames=0` shows the stiff flame instead.

**Movement**
- **Smooth movement of the hero:** softer changes between moves, feet and hands that stay in place, a relaxed stance and first steps before he runs. The control stays the same. Options > Game > Smooth movement.
- **Drawn on twos:** the hero holds each pose for a moment, as in an animated comic film. Off at first. Options > Game.
- **Loose cloth:** the coat of Noir and the cape of Arachknight swing.
- **Passers-by** walk and stand more naturally. `[People] SmoothMovement` in usm_modern.ini.

## Speed
- **Displays with variable refresh rate (G-SYNC, FreeSync, HDMI VRR):** new setting `[Render] VRR` in usm_modern.ini: auto, on, off. It keeps the frame rate a little below the rate of the display. Auto does this only when the NVIDIA driver says that VRR is enabled. VRR itself is switched on in the driver and the display. Not tested yet on a display with VRR enabled.
- **Fixed:** an open question in the menu, such as "Quit game?", no longer keeps the PC busy without a limit when VSync is off.
- **Faster in the city:** distant cars and people hidden behind houses are no longer drawn. On the starting roof about 124 instead of 70 frames per second without a limit; high above the city, looking down, it helps less. Can be turned off in usm_modern.ini: [Crowd] HideBehindHouses=0.

## Fights
- **Focus bar** for Spider-Man and Peter: hits and dodges at the last moment fill it. Half a bar heals you (d-pad down, key 1) or starts a finishing attack near an enemy (d-pad up, key 2). Options > Game > Focus bar.
- **Finishing attacks for Spider-Man:** four, chosen at random and by the room there is, with their own choreography. Near a free wall he hangs the enemy up by his feet. A short one for tight places and one for strong enemies.
- **Finishing attacks for Peter:** two of his own, and the short one for tight places.
- Bosses built in their own way, such as Rhino, cannot be finished: no hint at the bar, and nothing is used up.
- **Finishing attacks for Venom:** six of his own, d-pad up or key 2 near an enemy. They cost half of his hunger bar.
- **Finishing attacks for Carnage:** four, and a fifth for strong enemies. They cost half of his rampage bar.
- **Hits with weight:** strong hits stop for a moment, with ink strokes and vibration. Options > Game > Weight of heavy hits.
- **Carnage's sounds:** his attacks and finishing attacks use his own sounds from the game instead of Venom's.
- **Comic words:** rarely a word such as WHAM! at a highlight. Options > Game > Comic words.
- **Dodge on R1** with the layout "Classic". Circle with "Modern" and X on the keyboard as before.
- **Venom and Carnage can dodge.**
- **Carnage's rampage** is on d-pad down with "Classic" too. Before: L1 and R1 together. Key R as before.
- Venom and Carnage move and fight in their own way. Options > Game > Venom and Carnage: new moves.

## Costumes
- **Battle Damage:** the costume tears as your health goes down and closes when you heal. For the original Spider-Man costume and 45 cloth suits. Options > Game > Battle damage: Automatic, Off, Always light, Always medium, Always heavy. Photo mode: key V, or hold square and press cross.
- Battle Damage for the seven black suits and Anti-Venom.
- Battle Damage for Venom.
- Battle Damage for Carnage.
- Battle Damage for 9 armour suits.
- Battle Damage for 35 suits of cloth and hard parts.
- **Extra arms** of the Iron Spider Armor, the Iron Spider Suit and the Superior Suit can be taken off: key B or R2 on the costume page, key T or square + L1 in photo mode.
- **Peter's face** without the mask shows feelings, scratches and a bruise.

## Swinging
- **Good release:** let go of the web while you are rising. A whoosh and a short rumble mean the timing was good. Options > Game > Good release.
- **Sense of speed:** comic lines, wind and a wider view when you are fast. Options > Camera > Sense of speed.

## Menus and arena
- A direction held in a question of the menu repeats, as in the other menus.
- **Moves page:** everything the current character can do. Pause menu, then square (X) or F1. Also under Options > Controls.
- **Main menu** from the pause menu without a restart of the game.
- Portraits of the bosses at the health bar.
- Rhino in the arena has his health bar from the first part of the fight, and a line tells how to stop him: when he throws the gas tank after about 15 seconds, the fight is lost, as in the original.
- **Fixed:** a win against Wolverine or Beetle in the arena counts as a win.
- Carnage in the arena: a line tells how to open the doors, press web and swing by turns and keep the arrow in the green.
- Shocker in the arena is beaten when his health is gone. The fight against muggers that follows in the story is left out.
- Boss rush: the films between two fights are left out.
- **Fixed:** after a win against some bosses, such as Venom, Green Goblin or the finale, the screen stayed black instead of showing the result.
- Silver Sable in the arena: rainy evening, own music, and leaving the fight no longer counts as a win. She is beaten when her health is gone, the rescue from the cars is left out.
- The torch has a real picture in the gallery.
- **Awards:** each of the 51 awards has a picture of its own.
- **Loading screens:** the old red sign is gone. New pictures in the look of the menu, the comic covers stay. The symbol shows the hero you play.
- **Fixed:** a rare crash while the game was starting or loading.
- **Fixed:** a rare crash in the city, for example while a side job is loading. A figure looked for a movement in a package that was not there yet.
- **Fixed:** going to the main menu at the end of a mission could leave the screen black, although the menu was running.
- **Fixed:** a possible rare crash at the start of a film. The fault was already in the original game.
- **Fixed:** films play too when the path of the game folder has an umlaut or another special letter.
- **Fixed:** the pause menu of the arena shows again how to end a fight. The score bar of the arena is no longer on photos and no longer covers the health bars on 4:3 screens. Switch Hero is not offered during a fight.
- The disc with the cross that falls down at every wave and in street crimes is no longer 3 m tall. `[HealthDisc] Size` in usm_modern.ini.
- **Fixed:** the white flash of the lightning (first fight with Venom, Electro) fills wide screens too.
- **Fixed:** a story scene that needs the whole screen ends a running finishing attack.
- **Fixed:** a crash when Windows takes the graphics device away several times in a row, for example when the screen goes off and on.
- English menus show English key names, also with a German Windows.
- The comic style and the shadows stay after the lock screen or a lost graphics device.
- A costume with a model of its own stays on when you come back from Venom.

## Base and mod
- The game has two parts: the base (the original game on a modern PC) and the mod "Remastered" in `mods\remastered`. The page "Mods" of the launcher switches the mod off and on.
