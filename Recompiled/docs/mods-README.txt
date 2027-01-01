MODS FOLDER
===========
Everything in here is read when the game starts. Add or remove files, then restart the game.
Without a mod you have the original game with wide screen and controllers.

remastered\          The mod "Ultimate Spider-Man Remastered". It belongs to the launcher it came with: update both together.
                     Do not change files in it, the next update replaces them.
                     The page "Mods" of the launcher says "Incomplete" when folders of it are missing. "Add a mod" there copies a mod to this place.
NAME\mod.json        Another mod, yours or of somebody else, in a folder of its own. The page "Mods" of the launcher lists it.
                     A mod is a program: only use mods from people you trust.
enabled.txt          Written by the page "Mods". A line "remastered=0" switches that mod off. Mods that are not in the list are on.

The easy way to a mod of your own: launcher, "Mods", "Make your own mod". Four finished examples are in the folder
modkit\examples beside the launcher: "Add a mod", choose one, look at its files.

Single files of your own go into these folders. Costumes, webs, jobs and menu pictures need the Remaster. Make them here if they are missing. They count more than those of any mod.
suits\<hero>\<id>\   Costumes. hero = spider, venom or carnage; id = a-z, 0-9, _ (up to 24 characters, never rename it later).
                     Required: body.dds and suit.ini. Optional: eye.dds, icon.dds, preview.dds, portrait.dds
                     Easiest start: copy the folder of a costume from remastered\suits, rename it and paint over its pictures.
textures\            Textures: <texture name>.dds or <hash>.dds. The name takes precedence over the hash.
                     Pictures of figures in the new graphics of the Remaster: page "Figures" of the mod kit.
                     To find names set DumpNames=1 under [Textures] in usm_modern.ini and look into usm_textures.log.
replace\             Any other file: the same path as in the game folder, for example replace\data\... It is read instead of the file of the
                     game, which stays untouched. Not for programs, settings and savegames. In a mod: mods\NAME\replace\...
webs\<id>\            Webs of your own: web.ini with colours, drawings optional. See remastered\docs\FORMAT.md
jobs\<id>\            Side jobs of your own: job.ini. See remastered\docs\JOBS-FORMAT.md
menu\                Pictures behind the main menu: city_day*.umc, city_evening*.umc, city_night*.umc (own format).

Do not delete remastered\suits\_base, all costumes need it. Do not rename the folders in remastered\webshooters, unlocking depends on them.

Example of suit.ini:
[Suit]
Name=My Suit
Origin=Where it comes from
Price=20
Order=2000
Outline=1

Price = tokens, 0 = free from the start. Order = place in the costume list.
Damage=cloth (optional) = the suit tears in a fight like the standard one. Without the line it stays whole.
