# Guide: starting the game, files, mods

Version 1.0.0 of the mod, build 241 (64 bit version, launcher and mod), as of 31 December 2026


## 1. Set up and start the game
The game comes in two parts. The **launcher** makes the 64 bit game from your own `USM.exe` and starts it. Without a mod that is the
original game with wide screen and controllers. The **mod** "Ultimate Spider-Man Remastered" lies in `mods\remastered` and brings everything else.

1. Start `usm-launcher.exe` and choose "Set up game", then "Folder of the original game". Take the folder with your `USM.exe`. It is only read.
2. Choose "Set up now". The launcher builds the game, prepares the new city from your game files and prepares the graphics for your
   graphics card. On the PC this was made on, that took about 9 minutes in all, once. You can cancel or close the window: it goes on from there the next time.
3. Choose "Continue" or "Load", or "Start game" if there is no savegame yet.

You need:
- one certain edition of the PC version. The launcher says so if your `USM.exe` is another one
- about 2 GB of free space while the game is built, besides the packages. The launcher shows the number. The mod itself has about 12 GB
- for the new graphics a graphics card with Vulkan 1.3 and at least 4 GB of memory. If that is missing, the launcher says why and the game starts with
  the original graphics

An update from an earlier version, space and other questions: `START.md`. All buttons on one page: `QUICK.md`.

## 2. Files

| File or folder | Comes from | Purpose |
|---|---|---|
| `usm-launcher.exe`, `SDL3.dll`, `usmfilm.dll`, `dxvk`, `engine`, `licences` | launcher | make and start the game |
| `modkit` | launcher | the kit for mods of your own, with four examples in `modkit\examples` |
| `Ultimate Spider-Man.exe` | made on your PC | the finished game. The launcher starts it |
| `data`, `shaders` | your original game | city, missions, characters, sound. On the same drive they are second names of the same files, so do not copy other files over them |
| `mods\remastered` | mod | everything of the Remaster |
| `mods\remastered\built` | made on your PC | the prepared city and graphics. Made again when they are missing |
| `mods\enabled.txt` | written by the launcher | which mods are off |
| `usm_modern.ini` | game | all settings |
| `userdata` | game | savegames in `userdata\Activision\Ultimate Spider-Man\Save`, the log `run.log` |
| `photos` | game | your photos |

**Backup.** Keep a copy of `userdata`, `registry.txt` (volume, keys, language of the original menus) and these files:
- `usm_modern.ini`: settings
- `usm_suits.ini`: unlocked costumes, tokens, feats, pizza deliveries, and which masks and arms are off
- `usm_webshooters.ini`: unlocked web shooters and the ones you wear
- `usm_awards.ini`: awards
- `usm_difficulty.txt`: difficulty level of each savegame
- `usm_saves.txt`: details of the savegames
- `usm_crimes.ini`, `usm_side_jobs.ini`, `usm_custom_jobs.ini`, `usm_arena.txt`, `usm_liberty.txt`: progress of crimes, side jobs, arena and the Statue of Liberty
- `usm_storm.ini`: best times and wins of the free races against Johnny Storm
- `usm_heroes.txt`: remembers that the notice about Venom was shown

Files ending in `.log` are only logs and may be deleted.

The 64 bit game has its own savegames and settings. The launcher copies those of the old game when you set it up. After that each game keeps its own.

## 3. The mod
**Without a mod:** wide screen, high frame rate, controllers, languages, repaired faults and the loader for mods.

**With the mod:** the new city and figures, graphics styles, sharper textures, better story films, new menus, arena, crimes, side jobs with pizza delivery,
gang bosses, races against Johnny Storm, time of day and weather, Statue of Liberty, photo mode, fast travel, Venom during the story, playable Carnage,
feats for costumes, mask, extra arms, web colour and web shape, web shooters, smooth movement, awards, Battle Damage, focus bar, finishing attacks, hits with weight, comic words,
sense of speed, good release, moves page.

To play without it, open the page "Mods" in the launcher and switch it off. Savegames work with and without the mod.
Launcher and mod must fit together. If they do not, the page "Mods" says so: update both.

| Folder in `mods\remastered` | Contents |
|---|---|
| `suits` | all new costumes for Spider-Man, Venom and Carnage, pictures of the Battle Damage, portraits of the bosses |
| `webshooters` | the ten web shooters |
| `webs` | shapes of the webs |
| `textures` | almost 5000 sharper textures, also the logo and the pictures of the gallery |
| `menu` | city pictures behind the main menu, picture of the torch, pictures of the awards |
| `movies` | the seven story films in better quality |
| `characters`, `world` | figures, people and cars for the new graphics |
| `tools` | the two programs that prepare the city and the graphics on your PC |

### Useful in the game
- **Costumes** (Pause > Unlockables > Costumes): M takes the mask off or puts it on, N changes the web colour, V the web shape,
  B takes the extra arms off or puts them on (Iron Spider Armor, Iron Spider Suit, Superior Suit). On the controller: square, triangle, L2 and R2.
- **Web shooters**: the same page, tab WEB SHOOTERS (Q and E, L1 and R1 change the tab). Ten models, bought with the same tokens as the costumes.
  A few costumes have web shooters of their own or a sleeve in the way, then the page says so.
- Special costumes need a feat besides tokens. The page shows what is missing, "???" marks those that are still secret.
- **Venom** can be chosen after the mission "The Great Escape", **Carnage** after the end of the story: Pause > Change Hero.
- **Moves**: pause menu, then square (X) or F1. Shows everything the current character can do, with your own buttons. Also under Options > Controls.
- **Dodge**: X on the keyboard, R1 with the layout "Classic", circle with "Modern". Also as Venom and Carnage.
- **Focus bar** (Spider-Man and Peter): hits and dodges at the last moment fill it. One half pays for healing (d-pad down or 1) or for a
  finishing attack near an enemy (d-pad up or 2). In a fight the d-pad belongs to the bar, otherwise up still greets passers-by.
  The keys can be changed under Options > Controls, the buttons with `HealButton` and `FinishButton` under `[Focus]` in `usm_modern.ini`.
- **Rampage** (Carnage): d-pad down or R when the bar is full. Half a bar pays for a finishing attack near an enemy (d-pad up or 2).
- **Hunger** (Venom): d-pad down or R when the bar is full. Half a bar pays for a finishing attack near an enemy (d-pad up or 2).
- **Venom**: R2 on landing = next leap at once, square high in the air = slam, jump while the tentacles pull = over the edge of the roof.
- **Spider-Man**: R2 and the stick at a wall = run up it, beside a wall = run along it, then jump. In the air: d-pad = tricks, hold for a pose. Jump off a roof without the stick (12 to 50 m) = hero landing. Left stick pressed (key 3): dive in the air, sprint while running, straight at a wall he runs on up it. Punch kept held while swinging = loop, let go of the web on the way up.
- **Carnage**: R2 right on landing = faster leaps, R2 in the air = dash, R2 straight at a wall = up the wall.
- **Good release**: let go of the web while you are rising. A whoosh and a short rumble mean the timing was good.
- **Battle Damage**: see chapter 4 for your own costumes. Automatic follows your health. Cutscenes and the costume page then show the suit whole.
- **Photo mode** (F10 or L3+R3), for the costume:

| | Keyboard | Controller |
|---|---|---|
| Other costume | J / K | square + d-pad left / right |
| Mask | G | square + R1 |
| Extra arms | T | square + L1 |
| Battle Damage | V | square + cross |
| Peter's face | X | square + R3 |
| Style | Tab or right mouse button | d-pad left / right |
| Strength of the style | U / I | square + L2 / R2 |
| Keep the style in the game | O or middle mouse button | square + circle |

- **Options > Game**: switches for Good release, Smooth movement, Weight of heavy hits, Comic words, Focus bar and Battle damage. Sense of speed is under Options > Camera.
- **Smooth movement** has three lines of its own below it: Relaxed stance, From walking to running, and Drawn on twos, which is off at first.
- **Graphics**: see "Graphics settings" below.
- **Cheats** (Options > Cheats): for example all costumes at once. Switched off again, only what you really unlocked remains.

### Graphics settings
Options > Graphics. Everything is explained in the game too, and square (X) sets a line back to its standard.

| Line | Values | What it does | In `usm_modern.ini` |
|---|---|---|---|
| Graphics | Remastered, Original | Remastered is the new city with new figures and light, Original the look of 2005 | `Graphics` under `[Look]` |
| Quality | Auto, Low, Medium, High, Ultra, on the Steam Deck also Steam Deck | all the lines below together, and light and traffic. Auto fits your PC | `Preset` under `[Quality]` |
| View distance | Original, Medium, Far, Very far | how far houses, details and figures are drawn | `DrawDistanceScale` and others under `[Render]` |
| Traffic and pedestrians | Original, A little more, More, Many | how busy the streets are. Needs a restart | `[Crowd]` |
| Style | Modern, Spider-Verse, Noir, Sixties | clear light and colours, ink in bright colours, grey washes (films too), or an old printed comic. F8 changes it at any time | `Style` under `[Look]` |
| Strength | 0 to 100 % | how much of the comic style is laid over the picture | `Strength` under `[Look]` |
| Printing dots, Shifted colours, Ink lines | 0 to 100 % | parts of the comic styles: dots for Spider-Verse and Sixties, shifted colours for Spider-Verse, ink for all three. Less is calmer for the eyes | `Dots`, `Offset`, `Ink` under `[Look]` |

With Original the lines below "Style" are grey. A line that the chosen style does not have is grey too.

**Details of Remastered.** They change at once. In the file they are under `[Remastered]`, and `auto` means: by Quality.

| Line | Values | What it does | Key | Low | Medium | High | Ultra |
|---|---|---|---|---|---|---|---|
| People in the scenery | None, Few, Normal, Many | people on squares and behind windows | `People` | Few | Normal | Many | Many |
| Cars in the scenery | None, Few, Normal, Many | cars that are parked or far away | `Cars` | Few | Normal | Many | Many |
| Reflections | Simple, Full | Simple shows only the surroundings, without people and cars | `Reflections` | Simple | Simple | Full | Full |
| Shadows | Low, Medium, High | how fine the shadows are | `Shadows` | Low | Medium | Medium | High |
| Detail in the distance | Near, Medium, Far | how early small and far things are left out | `Distance` | Near | Medium | Far | Far |
| Smooth edges | Off, Standard, Very fine | thin lines stop flickering. Very fine needs a fast graphics card | `Smoothing` | Standard | Standard | Standard | Very fine |
| Rooms behind windows | On, Off | furnished rooms or plain glass | `Rooms` | On | On | On | On |
| Rain | Light, Full | Light: few drops, no rings in the puddles | `Rain` | Full | Full | Full | Full |

- Auto chooses High for the new city only with a graphics card of 6 GB or more. It takes Ultra only up to 1920x1080, otherwise you choose Ultra yourself.
- If the game was started with Original, Remastered comes after a restart. The game tells you.
- HDR: Options > Screen. It needs HDR in Windows, the borderless window and a restart; the line is grey where it cannot run. Real full screen is locked in this version: the game runs in a borderless window that fills the screen, and "Window mode: Fullscreen" has no effect, even if the menu shows it as chosen.
- If the new city does not come up or the PC is too slow for it, take Quality: Low, or Graphics: Original.

**Story films:** `Improved=0` under `[Movies]` in `usm_modern.ini` shows the seven ready-made films as they were in 2005, `1` in better quality. If a film is
missing in `mods\remastered\movies`, the original one is shown.

## 4. Make your own mods
**The easy way:** launcher, "Mods", "Make your own mod". The mod kit opens in your browser (Chrome or Edge is best), in English or German.
It belongs to the launcher (folder `modkit`). Costumes, webs and side jobs need the Remaster, mods with code do not. With it you
- paint costumes on the figure and see them from all sides
- draw webs and choose their colours
- replace pictures of the game
- put side jobs together: a person, places, enemies, a goal, a reward
- take templates for code mods, and build them with the compiler of the launcher
- check the mod and pack it as a ZIP

Its guide (top right) begins with your first mod in ten minutes and tells how the Remaster itself was made. The kit writes only into the folder of your mod.
It does not make 3D parts, animations or changes to the city.

**By hand** there are two ways:
- **A mod with a `mod.json`:** put its folder into `mods`. The launcher lists it on the page "Mods" and switches it on and off. If it changes the program,
  the game is built again at the next start. More about mods of others: `START.md`.
- **Single files of your own:** make the folders `mods\suits`, `mods\textures`, `mods\webs`, `mods\jobs` or `mods\menu` beside `remastered`, put the files in and restart the
  game. They count more than those of any mod. Do not change the files inside `mods\remastered`: the next update replaces them.

**With the new graphics:** the new city and the new figures bring their own pictures and shapes.
- A new costume of yours is seen in the new city and with Graphics: Original. It has the shape of the standard figure.
- Figures and costumes that are already there have pictures of their own in the new graphics. Change them on the page "Figures" of the mod kit, or by hand: see "Figures" below.
- A texture of the city is seen with both.

### Costume
New folder: `mods\suits\<hero>\<id>\`
- `<hero>` is `spider`, `venom` or `carnage`.
- `<id>` uses lower case letters, digits and `_`, 24 characters at most. It must not exist in `mods\remastered\suits` yet.
  Never rename it later, unlocking depends on it.

Two files are required:
- `body.dds`: the picture for the whole body
- `suit.ini`: the description

```ini
[Suit]
Name=My Suit
Origin=Where it comes from
Price=20
Order=2000
Outline=1
```
`Price` is the price in tokens, 0 means free from the start. `Order` is the place in the costume list.
Optional lines: `Need=` (feats, for example `events 30`), `Webs=` (web colour) and `WebShape=` (web shape). The last two are only for Spider-Man.
Optional lines for Battle Damage: `Damage=cloth` lets the suit tear like the standard one, no picture is needed. Without the line it stays whole.
`DamageSet=` and `DamageLine=` are for special suits. All values: `FORMAT.md`, "Battle Damage".
Optional: `eye.dds` (eyes), `icon.dds` (small picture), `preview.dds` (large picture), `portrait.dds` (portrait at the health bar).

Easiest way: copy the folder of a costume from `mods\remastered\suits`, rename it and paint over its pictures. The body picture has its own
layout, so pictures from other games or mods do not fit directly. All details: `FORMAT.md`.

**Do not delete** `mods\remastered\suits\_base`. All costumes need this folder.

### Texture
Put the file into `mods\textures`. File name = name of the texture in the game, for example `useye.dds`.
- To find a name, set `DumpNames=1` under `[Textures]` in `usm_modern.ini`, play, then look into `usm_textures.log`. Set it back to 0 afterwards.
- The supplied files are named by a number, for example `00000061.dds`. A file with the real name takes precedence.
- Format: DDS, width and height each 64, 128, 256, 512, 1024, 2048 or 4096. If a file does not fit, the old texture is shown.

### Figures
`mods\<your mod>\characters\pictures\<name>.dds` replaces a picture of a figure in the new graphics. The name is that of the file in `mods\remastered\characters\pictures`.
The page "Figures" of the mod kit does this by clicking. Details: `FORMAT.md`, "Pictures of figures". This works in a mod with a `mod.json`, not with single files.

### Shape of a figure, passers-by, any other file
`mods\<your mod>\replace\<path as seen from the game folder>` is read instead of the file at that path. This goes for the original game and for the Remaster, not for programs, settings and savegames.
The pages "Figures" and "Passers-by" of the mod kit make such files: save as a 3D file, change it in Blender, load it back. Details: `FORMAT.md`, "Replace anything", "Shapes of figures", "Passers-by".

### Web
`mods\webs\<id>\web.ini` with `Name=`, `Like=` (classic, organic or symbiote), and the colours `Body=`, `Light=`, `Ink=` (RRGGBB). Drawings are optional.
Use it with `Webs=<id>` and `WebShape=<id>` in a suit.ini, or choose it on the page Costumes with N and V. The mod kit writes these files.

### Side job
`mods\jobs\<id>\job.ini`, a text file. Every line is explained in `JOBS-FORMAT.md`. With `Edit=1` under `[CustomJobs]` in `usm_modern.ini` the key F9 notes the
place you stand at, and changed jobs are read again while the game runs.

### Menu picture
`mods\menu\city_day*.umc`, `city_evening*.umc`, `city_night*.umc`. With several pictures for one time of day, one is chosen at random.
`.umc` is our own format, a normal photo does not work here.

### Remove a mod
Take the folder or file out of `mods` and restart. The sharper textures can also be switched off with `Enabled=0` under `[Textures]`.

## 5. If something goes wrong
- **The game does not start or stops with an error:** the launcher shows a message. Details are in `userdata\run.log`, those of the building in `build\log`.
- **"Make your own mod" is missing in the launcher:** the folder `modkit` is not beside it. Copy it from the package of the launcher.
- **It stops because of a mod:** the launcher offers "Play without" this mod.
- **The city looks old:** see "Graphics settings" above. The launcher says why if the new graphics cannot run on this PC.
- **The original game was moved:** the launcher asks for its new folder. Your savegames stay.
