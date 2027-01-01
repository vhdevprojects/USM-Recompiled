# Ultimate Spider-Man Recompiled, 64 bit: start here

Free fan project, not for sale and not connected with the makers of the game. You need your own copy of the original game. The mod contains parts made from the original game.

There are two packages. The **launcher** (`USM-Recompiled`) makes the game from your own `USM.exe` and starts it; without a mod that is the original game, with wide
screen and controllers. Everything of the Remaster is the **mod** (`Mod\remastered`). Without it nothing of it is there. Added on the page "Mods" it is
active; switched off there, you have the original game again.

Close the old game first.

1. **Start `usm-launcher.exe`.** For the Remaster choose "Mods", "Add a mod" and take the folder `Mod`. (By hand: put the folder `remastered` into `mods`.)
   The page says "On" when the mod is active, and "Incomplete" when files of it are missing: it is not used then.
   Then choose "Set up game", then "Folder of the original game", and take the folder
   with your `USM.exe`. (The copy in the new folder is called `userdata\original.bin`: it cannot run there by itself.)
2. **Choose "Set up now".** The launcher builds the game from your own copy. That takes about ten minutes, once. You can use the PC
   meanwhile, cancel, or close the window: it goes on from there the next time.
3. **Choose "Continue"** (or "Load"). That is all.

## Update from an earlier 64 bit package
1. Close the game and the launcher.
2. **The small update** (its `mods\remastered` has no folder `suits`): do **not** delete anything. Copy everything in it into your finished game folder,
   answer "Replace the files in the destination", and go on with step 3.
   **The full package:** if your folder has `mods\remastered` already, delete that folder first (move pictures of your own out of it before). Its old pictures can be second
   names of the files of your original game, and copying over them could change both.
   Then copy everything in this package into your finished game folder and answer "Replace the files in the destination".
3. Start `usm-launcher.exe` there and choose "Continue". It builds the new version once (some minutes), then the game starts.

Savegames, progress, settings, photos and your own mods stay. "Set up game" is not needed again.

## Please know before
- What nobody has tried by hand yet is listed at the end of `mods\remastered\docs\FEATURES.md`.
- The launcher and the game are not signed. Windows or your virus scanner may warn about them. Whether you start them is your decision alone.
- HDR works in the 64 bit version. It is off at the first start; switch it on in Options > Screen. Real full screen is locked in this version until it has been judged on a real display. The game runs in a borderless window
  that fills the screen.
- PlayStation and Switch controllers: their extras work in tests with virtual controllers; not tested with real ones yet.
- All buttons and new moves on one page: `mods\remastered\docs\QUICK.md`.

## Your own mods
"Mods", "Make your own mod" opens the mod kit in your browser (Chrome or Edge is best). It is in the folder `modkit` beside the launcher. Its "Guide" at the top right
leads through the first mod in ten minutes. Costumes, webs and side jobs need the Remaster, mods with code do not.

## Mods of others
- "Mods", "Add a mod" copies the folder of a mod to the right place, or put it into its own folder in `mods` yourself. If it has a program part (a DLL), the launcher translates it once on your PC, that takes a while.
- Some mods need a second round: "The game has to be prepared once more for this mod". Choose "Continue", it goes on by itself.
- If a mod wants to run a program of its own before the game, the launcher asks you first. Without a yes it is not run.
- Two mods with the same file: the one with the larger "priority" in its mod.json wins, the Remaster has 50, a mod without this line 100.
- A mod with pictures of the city is seen with both graphics. Pictures for figures and costumes that are already there are only seen with "Graphics: Original".
- If a mod cannot be translated or a file of it is damaged, the launcher names it, switches it off and makes the game without it. If the game stops with an error,
  the launcher offers "Play without" this mod.
- Only small test mods of our own have run so far. Mods of others can still show gaps. Protected or packed DLLs are refused.
- A mod is a program: only use mods from people you trust.

## Your old folder
- It is only read. Savegames, progress and settings are copied, both games then have their own.
- The big files in `data` are not copied. On the same drive they are second names of
  the same files, so they need no extra space. The new game never writes into them: if it ever had to, it makes its own copy first.
- So **do not copy other files over the ones in `data`** of either folder: that would change both games. Delete the old file first, then put the new one there.
- You can delete either folder, the other one stays complete. If the old folder is on another drive, it has to stay.

## Good to know
- Space needed on the same drive: about 2 GB while the game is built, less afterwards. The launcher shows the number before you start.
- The mod makes its new city on your PC from your own game files (`mods\remastered\built\city.bin`, about 140 MB, half a minute). It is made
  again by itself if your game files change. If you delete it, the next start makes it again.
- After that the mod prepares its graphics for your graphics card (`mods\remastered\built\cache`, less than a minute). This is done
  again after a new driver, another card or an update of the mod. If it does not work, the game does it itself at its first start.
- The new graphics need a graphics card and driver with Vulkan 1.3. If this PC cannot show them, the launcher says why and the game starts with
  the original graphics. Your setting stays as it is.
- The mod is in `mods\remastered`. The page "Mods" switches it off and on. A new mod goes into its own folder in `mods`.
- If something goes wrong: `userdata\run.log` (the game), `build\log` (the build).
