# Format of costumes and webs

For everybody who writes the files by hand or makes 3D parts. The easy way is the mod kit: launcher, "Mods", "Make your own mod". It writes
all of these files except the 3D parts.

Painting is easiest over the pictures of a costume that is already there: copy its folder and keep the layout of body.dds.

## Why an atlas
Large parts of the original figures have **no** usable UV layout: on Spider-Man all blue surfaces (3466 of 7022 triangles)
and on Venom the whole body are a single UV point; on Carnage everything lies on top of each other several times.
The mod therefore draws the player's figure with a new layout without overlaps. No mirroring: left/right and
front/back can be painted independently. **Paint against the atlas, not against the original textures.**

## Folder: mods\suits\<hero>\<id>\
The supplied costumes are in `mods\remastered\suits`, your own go into `mods\suits` beside it. `_base` stays where it is, in `mods\remastered\suits`.
With Graphics: Remastered the supplied costumes are drawn from finished figures (`mods\remastered\characters`), so a changed picture of theirs is only seen with
Graphics: Original. A costume of your own has no such figure and is drawn from the files described here, in the new city too.

hero = `spider`, `venom`, `carnage`; id = a-z, 0-9, `_`, at most 24 characters. The id is stored in the unlock progress, so do not change it later.

| File | Required | Content |
|---|---|---|
| suit.ini | yes | see below |
| body.dds | yes | whole figure in the atlas except eyes/mouth. 2048x2048 DXT1 (2.7 MB); 4096x4096 allowed (10.7 MB), loaded without its largest level when memory is short. Not needed with `Costume=` |
| eye.dds | no | eyes, **original UV**, 512x512. Spider: `useye`, opaque, DXT1. Venom: `venom_eye_01`, **alpha needed** (transparent outside), DXT5; also replaces the eye movement by a fixed picture. Carnage: `carnage_03`, DXT1. Missing: original |
| mouth.dds | no | teeth, throat, tongue inside the mouth, **original UV**, 512x512 DXT1. Venom: `venom_mouth`; Carnage: `carnage_01` (only the strip at the top left, u 0-0.09, v 0-0.24). Missing: original |
| parts.mesh | no | clothes and other geometry of its own (coat, hood, arms, spikes), see "3D parts" |
| damage\ | no | folder with own pictures for the Battle Damage, see "Battle Damage" |
| preview_face.dds | no | the part of preview.dds that changes without the mask, its place is in the header ("FACE"). Missing: the page shows the figure with mask |
| icon_face.dds | no | icon.dds without the mask, 256x256 DXT1. Missing: icon.dds. Original look: _base\icon_face_spider.dds |
| preview_noarms.dds, preview_face_noarms.dds, icon_noarms.dds, icon_face_noarms.dds | no | the same pictures without the extra arms, see "Extra arms" |
| parts.dds | no | texture of parts.mesh, 1024x1024. Missing: the parts use body.dds |
| icon.dds | no | picture in the grid, 256x256 DXT1/DXT5 |
| shape.dds | no | silhouette for the grid while the costume is hidden ("???"), 128x128 DXT5 (BC3), see "Silhouette" |
| preview.dds | no | figure in a pose of the game, cut out, 1024x1024 DXT5, for the page COSTUMES (always this picture, also for the figure being played). original: _base\preview_<figure>.dds and icon_<figure>.dds. Missing: icon.dds |
| portrait.dds | no | portrait at the health bar, 256x256 DXT5. Costumes with `Costume=` take _base\portrait_<costume>.dds instead. Missing: the drawing of the HUD |

On Spider-Man the black frame of the eyes belongs to body.dds, only the lens to eye.dds. Venom's section 15 (`venom body`)
are the claws, they lie in the atlas. All DDS: powers of two, all mips (shape.dds needs only one level).

The long tongue and the tentacles of Venom/Carnage are built by the game from tubes of their own: colour only, see `Tentacles`.

## suit.ini (ANSI, or UTF-8 without special characters)
```ini
[Suit]
Name=Advanced Suit
Origin=Marvel's Spider-Man (2018)
Price=30          ; tokens, 0 = free from the start
Need=             ; feats besides the tokens, e.g. "events 30, collected 30"; empty = tokens are enough
Order=100         ; order in the grid
Tint=             ; brightness "r g b"; empty = original: spider 0.706, venom 0.592, carnage 0.471
Shade=            ; shading: ink, soft, mask or empty = as the original for each surface
Outline=1         ; black outline
Webs=             ; only spider: colour of the webs: white, black, red, gold, green, violet, or the id of a web of your own; empty = decided by the game
WebShape=         ; only spider: shape of the webs: original, classic, symbiote, organic, or the id of a web of your own; empty = decided by the game
Flame=            ; burning head: "core edge tip height", three colours RRGGBB and a number, 1 = 0.27 m; empty = none
FlameHead=        ; only with Flame and a head of its own in parts.mesh: 11 numbers, see "Burning head"
Tongue=           ; only venom: 0 = a closed mask, the long tongue stays hidden; empty = with tongue
Tentacles=        ; only venom/carnage: RRGGBB or "RRGGBB RRGGBB" (taken in turns by the tentacles), empty = original. Multiplied with a grey picture, so choose lighter colours; with black it is the colour of the gloss
Mask=             ; 0 = the mask cannot come off, the page says so; empty = it can
Collar=           ; RRGGBB, colour of the hem at the neck without the mask; empty = as the supplied suits, otherwise dark
Arms=             ; only spider: 1 = has extra arms that can be taken off, see "Extra arms"
Damage=           ; how it breaks in a fight: cloth, none; empty = none. See "Battle Damage"
DamageSet=        ; folder of pictures; empty = the one of the kind
DamageFace=       ; 0 = never show the face below
DamageLine=       ; RRGGBB, bright line while armour is repaired
Costume=          ; 0..5: costume of the original game with a model of its own (only spider), without body.dds then
```
The comments only explain the example. Leave them out in real files.

Colours: paint as in the original textures, with the original tint the brightness then fits (reference: Spider red 206,52,49; blue 107,97,255;
Venom violet 173,113,231; Carnage red 222,50,49). Strong sunlight is added, so hold back a little with pure white and neon colours.
**Shade** matters: `ink` puts large black comic shadows over the surface (original: Spider blue, Venom, Carnage) - fits dark
costumes. `soft` leaves the colour as it is (original: Spider red) - use it for light costumes (white, Future Foundation, Anti-Venom, grey, yellow).

**mask**: the shading is stored per pixel in the alpha of body.dds. body.dds must then be **DXT5** (2048 = 5.3 MB).
| Alpha | Effect |
|---|---|
| 0 | ink: large black comic shadows (blue, black) |
| 128 | soft: soft shading (red, web) |
| 255 | no sphere map: full colour (white, neon, emblems). Light and shadow in two steps remain |

Values in between are mixed. DXT5 stores alpha finely enough, hard edges are allowed. If the comic look is off ([Look]), soft applies everywhere; with
DXT1 soft as well (line in the log). parts.dds follows the same rule: with `mask` its alpha is read in the same way.

## Need: feats
Form: `name number`, several separated by commas. All must be reached, then the costume can be bought for its `Price`. Until then the
page COSTUMES shows it as a silhouette with "???" and the progress of every feat (`[Rewards] Hidden`: 0 never, 1 while feats are open,
2 every locked costume). `[Rewards] Feats=0` switches all feats off. Unknown names are skipped, so a typing error locks nothing.

| Name | Counts |
|---|---|
| events | city events of the savegame; side jobs and gang bosses count too |
| collected | tokens found in the city (190 exist) |
| tours | combat tours (36 exist) |
| races | races won (55 exist) |
| storm | story races against Johnny Storm (5 exist) |
| finished | 1 = story finished |
| enemies | gang members defeated |
| gangs | bosses of different gangs caught (at most 4) |
| sable | 1 = Silver Sable beaten in the arena as Venom |
| courses | different free races won against Johnny Storm (at most 4) |
| jobs | side jobs for passers-by |

From the statistics, skipped with `[Awards] Enabled=0`:

| Name | Counts |
|---|---|
| swung | kilometres swung |
| speed | top speed in km/h |
| streak | crimes stopped in a row |
| hard | crimes on the difficulty ULTIMATE |
| chases | car chases stopped |
| villains | crimes with a super villain |
| rampages | rampages as Carnage |
| victims | victims as Venom or Carnage |
| bosses | different bosses beaten in the arena (at most 11) |
| rush | bosses in one arena series |
| photos | photos taken |
| awards | awards earned |

Choose goals that can be reached after the story too, and that a 100 % savegame has not reached already.

## Webs: colour of the webs
`white`, `black`, `red`, `gold`, `green` (neon green), `violet`. Used while the player's setting is AUTOMATIC (`[Webs] Style=auto` in usm_modern.ini);
any other choice there wins. A new black costume needs `Webs=black`. Without the line, costumes with the shape symbiote have nearly black webs with a violet light, all others
white ones. Only Spider-Man: as Venom or Carnage the webs stay as they are. The game recolours its own pictures, there is no file to paint.

## WebShape: shape of the webs
`original` (the pictures of the game), `classic` (drawn threads), `symbiote` (thick, wet and branching), `organic` (loose silk). Used while the player's
setting is AUTOMATIC (`[Webs] Shape=auto`). Without the line `usm_blacksuit`, `classic_black`, `webbed_black`, `symbiote`, `black_suit`, `spectacular_black`,
`anti_venom` and `miles_king_in_black` have the shape symbiote, all others classic.

## Webs of your own
Folder `mods\webs\<id>\` or `mods\<mod>\webs\<id>\`, id = a-z, 0-9, `_`, at most 24 characters.
```ini
[Web]
Name=STORM
Like=classic
Body=2f8fe0
Light=c8f4ff
Ink=0a1c4a
```
Name = in the menu. Like = classic, organic or symbiote: drawings that are missing come from there. Body, Light, Ink = colours RRGGBB of the thread, its light and its lines.
Drawings (optional, made by the mod kit): `spideywebstring.web` (the line), `fx_web_shot.web` (splat of a shot), `fx_websplatb.web` (splat on walls), `fx_webtile.web`
(around enemies), and less important `fx_websack.web` (around the Rhino), `spideywebstringb.web`, `spideywebstringc.web` (thick lines). With colours only it is a colour, with
a line drawing also a shape. Use it with `Webs=<id>` and `WebShape=<id>`, or on the page Costumes with N and V. At most 40 webs.

## Burning head
`Flame=F4FDFF 2A8CFF 5C3AEE 1.0`: colour of the core, of the edge near the head, of the tips, then the height. Numbers may be left out from the end,
`Flame=1` is the blue one. `FlameHead=` describes a head of its own (a skull) in the standing figure: middle y z, half sizes x y z, left eye x y z, lower
back corner of the jaw x y z. All 11 numbers or none. In parts.mesh bit 19 (0x80000) in "levels" of a piece = such a head: it stays while the head burns,
the other stiff pieces on the head are left out. `[Suits] Flames=0` shows the stiff pieces instead. Example: spirit_spider.

## Silhouette: shape.dds
Only the **alpha** counts: opaque = figure, transparent = background. The game fills it with its own colour. 128x128, DXT5/BC3, one level is
enough (16512 bytes). The easiest way is to scale down preview.dds. Without
the file a hidden costume has no silhouette in the grid.

## 3D parts: parts.mesh and parts.dds
Every piece is one more section of the figure with bones and weights of the same skeleton, so ink, light and shadow treat it
like the body. "Covers" are shorter index lists for sections of the body: skin under a coat is not drawn and cannot pierce it.
`[Suits] Parts=0` shows all costumes without parts.

Layout, little-endian, u32 unless noted:

| Block | Content |
|---|---|
| Header, 16 bytes | "USP1", number of pieces (at most 8), number of covers, size of the file |
| Piece | levels (bit 0 = nearest), bones (1-20), vertices (at most 65535), indices (at most 300000, multiple of 3); bones as u16, filled up to a multiple of 4 bytes; vertices of 64 bytes; indices as u16, filled up as well |
| Cover | level + section * 65536, vertices of this section in the atlas, indices, 0; indices as u16, filled up |

Vertex, 16 floats: position 3, normal 3, texture coordinates 2, four bone numbers (places in the list of the piece), four weights with the
sum 1. If a number does not fit, the whole file is refused and the costume is shown without parts (line in the log with `[Suits] Log=1`).

parts.dds has a UV layout of its own, stored in parts.mesh. 1024x1024 DXT5 with `Shade=mask`, otherwise DXT1 is enough.

Also possible: parts.mesh together with `Costume=` (backpack).

**Parts and the mask:** a connected part goes with the mask as a whole as soon as one of its corners has the weight 1 on the head bone (5).
So with goggles, hats and hoods fix at least the top to the head alone, and with collars, fur and scarves never give a corner the weight 1 on the head.

## Extra arms
For costumes with arms on the back (iron_spider, iron_spider_mcu, superior). Only Spider-Man, only with a parts.mesh.
- suit.ini: `Arms=1`. Then they can be taken off on the page COSTUMES (B, R2) and in photo mode (T, square + L1). Without the line there is no key for it.
- parts.mesh: bit 18 (0x40000) in "levels" of a piece = extra arm, left out while the arms are off.
  Paint the body complete below such a piece. Covers count in both cases.
- Pictures without the arms, same size and format as the ones they belong to: `preview_noarms.dds`, `preview_face_noarms.dds` ("FACE" in the
  header, the same place), `icon_noarms.dds`, `icon_face_noarms.dds`. Missing: the picture with arms is shown.

The game stores the choice in usm_suits.ini: `Armless=spider/<id>` per savegame slot, like `Unmasked`. `[Suits] Arms=0` in usm_modern.ini = always with arms.

## Battle Damage
The costume tears below 75, 50 and 25 percent of health (level 1, 2, 3) and closes when the player heals. Setting of the player: `[BattleDamage] Level`.
Below every Spider-Man costume is Peter, whoever wears it in the comics.

**The easy way:** write `Damage=cloth` into suit.ini. The suit then tears like the standard one, in its own colours. No picture is needed.

| Line in suit.ini | Values |
|---|---|
| Damage | `none` or missing = stays whole, `cloth` = tears, `symbiote` = living mass, `armor` = dents, cracks, open plates and sparks, `mixed` = cloth tears, hard parts break |
| DamageSet | name of the folder `_base\damage_<name>` with the shared pictures. Missing = the name of the kind, for cloth `damage_cloth`. symbiote: missing = `venom`, `carnage` or `symbiote_black`, by the figure. mixed: `plates` = with broken plates, `wires` = with loose wires |
| DamageFace | `0` = the head stops before the face shows. Only for masks no head fits below, for example bag_man |
| DamageLine | RRGGBB, colour of the bright line while armour is repaired. Missing = eef2ff |

**Own pictures:** put them into `mods\suits\<hero>\<id>\damage\`. Every file is looked for there first, then in the set (armor and mixed: then in damage_cloth).
Bring only the files that differ. All pictures use the atlas like body.dds.

| File | Use |
|---|---|
| hole1.dds to hole3.dds, grow.dds, skin.dds, top2.dds, top3.dds, points.bin | other openings than the standard ones |
| face.mesh, face.dds | the head below a mask of another shape |
| parts_hole1.dds to parts_hole3.dds, parts_grow.dds, parts_skin.dds, parts_top2.dds, parts_top3.dds | lets clothes of parts.mesh tear, in the layout of parts.dds. Missing: the clothes stay whole |
| body.atlas | only with `Costume=`: second layout for a figure with a model of its own. Without it the costume stays whole |
| damage.ini | times and colours |
| area.dds, armor_*.dds | hard surfaces |

Formats, channels and all keys of damage.ini: the files in `mods\remastered\suits\_base\damage_cloth` are the example. Examples: esu (own openings), last_stand (torn jacket), arachno_man (own model).
To test: `[BattleDamage] Level=1`, `2` or `3`, or photo mode (V, square + cross). It needs Graphics: Remastered.
Log=1 in the same section writes what is missing into usm_modern.log.

## Venom after the story
The game then uses `venom_spider` with another mesh. `_base\venom_spider.atlas` puts the same costume textures on it, nothing
has to be painted again. Bit 0x100 in the field lod: mouth/eye, UV stored as (uv+1)/3.

## Pictures of figures
The new graphics draw every figure and costume from `mods\remastered\characters`. A mod can bring other pictures and materials. Another shape: see "Shapes of figures".

| File in the mod | Use |
|---|---|
| characters/pictures/NAME.dds | instead of the picture with the same name. DDS with all smaller sizes: BC7, BC1, BC3 or 32 bit with DX10 header, or plain DXT1, DXT5, 32 bit. Width and height: 64 to 4096, powers of two |
| characters/looks/NAME.look | instead of the material text with the same name. `NAME_close.look` is the one for the near figure: bring both |

- The names of the pictures of a figure are in its `.look`: `section NUMBER SHADE BASE SHEEN PICTURE ...`.
- `line=` and `sign=` are the fine web lines and the emblem. They are drawn over the picture. Without these words they are gone.
- Alpha is not transparency, except in sections with `cut=1`. It says how the surface takes light. Leave it as it is if you are not sure.
- Several mods: the higher `priority` wins, for each file by itself. A file that cannot be read is named in the log, and the standard picture stays.
- With Graphics: Original the game uses `textures/<name of the texture>.dds`, see GUIDE.md.

## Replace anything
`mods\<your mod>\replace\<path as seen from the game folder>` is read instead of the file at that path. Example: `mods\my_mod\replace\mods\remastered\characters\figs\mj.fig`.

- Everything below `data`, `mods` and `shaders`: files of the original game, of the Remaster and of other mods. Never replaced: programs (.exe, .dll, .so), settings, savegames.
- The higher `priority` in mod.json wins, then the name. Loose files in `mods\replace` win over every mod. A mod that is switched off does not count.
- Only reading is redirected. Nothing is ever written into your file or into the replaced one.
- `userdata\run.log` has lines `[replace] PATH <- FILE`, and `CITY: N files of mods` for the new graphics.
- Mods with code reach the same through `usm_replace.h` in the SDK: `usm_replace(path)` answers with the path of the file that counts.
- The city of the new graphics is `mods\remastered\built\city.bin`, made from the levels when the game is set up. A replaced level in `data` does not change it by itself.
- Files of the original game (.PCPACK, .PAK, .dat) are in its own formats. There is no editor for them here.

## Shapes of figures
`mods\remastered\characters\figs`: `NAME.fig`, and for figures seen from near `NAME_close.fig`. Bring both when both exist. The easy way is the page "Figures" of the mod kit: "Save as 3D file", change it in Blender, "Use my own shape".
The same without the page, with Node:

```
node modkit/shape.js fig2glb OLD.fig OUT.glb
node modkit/shape.js glb2fig NEW.glb OLD.fig OUT.fig
```

- Bones, weights and names of the materials must stay. Sections, kinds, building blocks and the expressions of the face are taken from the old file.
- Triangles: about 60,000 near, 20,000 and 6,000 further away; `_close` up to 160,000. The kit makes the steps itself.
- `characters\cloth\NAME.cloth` (Noir, Arachknight) belongs to the corners of the old shape. With a new .fig the cloth stands still, unless you bring a .cloth too.

### NAME.fig, the mesh
Little endian, metres, rest pose. The axes of the game: left-handed, y up, face to +z. Front side of a triangle a, b, c: (b - a) x (c - a) points outwards.
At most 256 bones and 4 steps; 65,535 corners in a step when an index has 2 bytes. All offsets count from the start of the file and are multiples of 16.

Header, 128 bytes:

| byte | type | content |
|---|---|---|
| 0 | char x4 | `FIG1` |
| 4 | u32 | version 1 |
| 8 | u32 | bones |
| 12 | u32 | sections |
| 16 | u32 | steps (1 to 4), nearest first |
| 20 | u32 | face shapes, 0 = none |
| 24 | u32 | flags: 1 = second texture place used |
| 28 | f32 | radius around bone 0 (pelvis) that holds the figure in every usual pose: 1.2 x the farthest corner at rest |
| 32 | f32 x3 | lower corner of the box of all steps |
| 44 | f32 x3 | size of the box |
| 56 | f32 | largest move of a face shape, metres |
| 60 | u32 | offset of the bones |
| 64 | u32 | offset of the sections |
| 68 | u32 | offset of the steps |
| 72 | char x40 | name of the model in the game, ends with 0, e.g. `GANG_FTB_BASE` |
| 112 | 16 bytes | 0 |

**Bones:** 48 bytes each, inverse rest matrix, 3 rows of 4 floats. Number and order must stay as in the file of the Remaster: the game moves them by number.

**Sections:** 40 bytes each: u16 block, u16 kind, char x36 name (ends with 0). The look finds its material by the number of the section.
`block` = building block of the game's model. Gang members and some civilians consist of alternative blocks; the game says which are shown. Draw a section only if its block is on. Models of one piece have block 0 everywhere.
`kind`: 0 plain, 1 body, 2 eye, 3 mouth, 4 loose part, 5 face below the mask.

**Steps:** 64 bytes each:
u32 corners, u32 indices, u32 bytes per index (2 or 4), u32 offset of the corners, u32 offset of the indices, u32 offset of the draws, u32 draws, u32 offset of the shape table (0 = this step has none), f32 greatest distance between this surface and the nearest step in metres, 28 bytes 0.
Draw = 12 bytes: u32 section, u32 first index, u32 count.

**Corner, 36 bytes**

| byte | type | content |
|---|---|---|
| 0 | unorm16 x3 | place in the box |
| 6 | unorm16 | distance to the open edge of cloth x 100 m, 65535 = far |
| 8 | snorm16 x2 | normal, octahedral |
| 12 | snorm16 x2 | second, soft normal (light steps, drawn black, outline), octahedral |
| 16 | f32 x2 | texture place, may lie outside 0..1 (repeat) |
| 24 | unorm16 x2 | second texture place (damage, web), 65535 65535 = none |
| 28 | u8 x4 | bones |
| 32 | unorm8 x4 | weights, sum exactly 255 |

**Face shapes:** the table has one entry per shape: u32 offset, u32 count. An offset leads to `count` moves of 16 bytes, only for corners that really move:
u32 corner, snorm16 x3 move x "largest move", snorm8 x3 change of the normal / 2, snorm8 x3 change of the soft normal / 2.
Corner = rest + sum of weight x move, then skinning. Numbers of the shapes = numbers in the game (0 = rest, never stored). Shapes exist in the first two steps.

## Passers-by
Two files in `mods\remastered\world`: `people.bin` (17 bodies with their pictures) and `people_colours.txt`. Page "Passers-by" of the mod kit, or by hand:

```
node modkit/shape.js people2glb people.bin FOLDER
node modkit/shape.js glb2people people.bin NAME NEW.glb OUT.bin
```

- `people_colours.txt` is plain text: skin, hair and outfits, red green blue from 0 to 255. Lines you leave out keep their colour. Every passer-by gets one line of each kind by chance.
- Pictures: `light` = light and lines, `place` = which of the 8 colours lies where, `pattern` = patterns of the cloth, three eyes. The colours come from the text file.
- Further away than about 40 metres they keep the old simple shape.
- people.bin is always replaced as a whole. Of two mods with one, only the stronger counts.
