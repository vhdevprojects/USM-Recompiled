# Figures in the game: FIG 1 (28 December; reader: city renderer)

One file per mesh, pictures beside it. For characters, costumes and passers-by of the new renderer.
Written by `characters\tools\fig.js`; it reads UFIG 1 (`figures\FORMAT.md`), so every figure that exists as UFIG can be converted.
Little endian, metres, rest pose. The axes are the game's own (left-handed, y up, face to +z), nothing is mirrored.
Front side of a triangle a, b, c: (b - a) x (c - a) points outwards. (UFIG has the other order; the converter turns it.)
Limits: 256 bones per mesh; 65,535 corners in a step when an index has 2 bytes. All offsets count from the start of the file and are multiples of 16.

## Files

`figs\<name>.fig` mesh. `looks\<name>.look` materials and picture names (text, below). `pictures\*.dds` shared pictures.
Mesh and look are separate because many costumes share one mesh.

## Mesh: header, 128 bytes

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

**Bones:** 48 bytes each, inverse rest matrix, 3 rows of 4 floats. Skin matrix = pose of the game x this, numbered like the bones of that model's own mesh in the game. In the running game the list of the drawing call (nglMeshParams +8) has the same numbers, it may only be longer (ULTIMATE_SPIDEY_V08: skeleton 59, mesh 58). Only the raw movement files of some figures have another order. Safe test: the inverse rest matrices of the game's mesh (nglMesh +0x14) must equal the ones here.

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

## Look: text, one line per entry

```
LOOK1
mesh <name>
section <number> <shade> <base> <sheen> <picture> [line=<picture>] [sign=<picture>] [lens=<picture>] [area=<picture>] [ink=<picture>] [light=<number>] [at=damage|own] [arms=1] [cut=1]
option <key> <values>
```
`shade` 0 soft, 1 drawn black, 2 from alpha. `base` 0 cloth, 1 metal, 2 living suit, 3 leather, 4 skin, 6 ruddy skin, 7 skin without cast shadow, 8 skin with full drawn black, 9 metal with drawn black, 10 cloth without the bright edge line (Boomerang's visor; its two normals are equal on purpose), 11 like 9, and red places shine by themselves (machine eye of the mercenary lieutenant). How they are drawn: `characters\tools\figshot.hlsl`.
`option web|lens|sheen|head|living` as the lines of the same name in `figures\FORMAT.md`.
`area=`: `at=damage` reads it at the second texture place, `at=own` at the first (the alpha value that said this is gone).
`arms=1`: back arms, which the game treats separately (0x40000 in parts.mesh).
The head below a torn mask is no option of the look: the damage text names it (`face` line, see below). It is a .fig of its own with one step and its own look, so suits with the same body keep sharing one mesh.
Unknown keys and unknown lines are skipped.
Pictures are names without folder and ending, never paths. Damage is not in the look: see `game\damage\suits.txt` below.

## Pictures

DDS, always with the DX10 header, all smaller sizes down to 1x1, sides a multiple of 4. Formats are named `*_UNORM`; the renderer turns the colours into linear light itself.
Colour: BC7 for named characters, costumes and faces (Peter's face: mean error 0.61 of 255, BC1 2.71), BC1 for groups and passers-by. Colour with alpha: BC3. Web, symbol and lens are distances and have forms of their own, below. Area masks: BC5, R = metal, G = cloth or smooth.

## Web, symbol, lens

What a suit does not have is left out. Together about 15 MB a suit instead of 45 (RGBA8).

- `line`: R8_UNORM, one byte per texel: bit 0 = side of the line, bit 1 = knot (side not sure), bits 2 to 7 = distance: `lo + (byte >> 2) / 63 * (hi - lo)` metres, `option line <lo> <hi>`, below 0 = inside. Largest size: read the four texels with Load and join them as `webD()` in figshot.hlsl does. Smaller sizes (more than 1.8 texels a pixel): plain filtering is enough, the two bits do not matter there. Mean error against web.raw 0.016 mm, p99 0.037 mm.
- `sign`: BC4, distance to the symbol, metres = (value - .5) * .012. Mean error 0.106 mm, at most 0.38 mm. Without it: far from any symbol.
- `lens`: BC5, edge of the lens and outer edge of the rim, metres = (value - .5) * .036. Mean error 0.002 / 0.010 mm; on the eye piece at half the side 0.008 / 0.022 mm. Without it: far.
Written by `tools\webpack.js`.

## Battle damage of the costumes

Written by `tools\damage.js` for 121 costumes (386 pictures, 831 MB on disk). The search order of the mod (own folder, set, cloth; first hit for each single file) is resolved there, so the reader never searches. Exception, as in the mod: suits of the kind `armor` take no cloth picture, only `mixed` falls back to cloth.

`game\damage\suits.txt`: first line `DAMAGESUITS1`, then `suit <id> <damage text> [line=<RRGGBB>] [face=0] [mass=<RRGGBB>] [gloss=<number>]`. `line` = DamageLine= of the suit, `face=0` = no face appears below the mask, `mass` and `gloss` = colour and shine of the living mass of this suit. Costumes of Spider-Man have a plain id (`doomsday`), others `venom/<id>`. A costume that is not in the list, or has `none`, has no damage.
`game\damage\<name>.damage`: many costumes share one.

```
DAMAGE1
kind cloth|mixed|armor|symbiote
picture <slot> <picture>
value <key> <value>
face <figure>            (the head below the mask: `game\figs\<figure>.fig`; Venom has none here, his face is section kind 5 in his own mesh)
file points|strands <file in game\damage>
```
- Pictures lie in `game\pictures` as `dmg_<slot>_<number>`, the number comes from the content. Equal content = one file, so load by name and share.
- All of them are read at the **second** texture place of the corner, also the slot `area` (`at=damage`).
- Slots: hole1-3, grow, skin, top1-3, armor_a, armor_b, armor_when, area; for loose pieces parts_hole1-3, parts_grow, parts_skin, parts_top1-3, armor_a_parts, armor_b_parts, armor_when_parts. A slot that is missing does not exist for this suit: treat it as "nothing there".
- Forms: hole, skin BC4; top, armor BC3; grow and armor_when B8G8R8A8 with one size only, all four channels are separate numbers (never filter armor_when, never compress either). area mostly BC3. The blocks are those of the mod's pictures, bit by bit: expanding or packing them again would only lose.
- `value` = lines of damage.ini, unchanged: Open, OpenHead, Close, FaceFrom, HeadFrom, HeadSide, Lip, Swing, Scraps, Sparks, Flicker, Helmet, Strands, Mass, MassHead, Gloss, ... Missing = built-in value of the mod (battle_damage.h). The tool has already merged them as the mod does: values of the set first, those of the suit on top.
- `points` and `strands` are copied unchanged. points.bin was made for the old mesh; nobody has checked it on the new one.
- What each number means and how it is drawn: `openusm-main\src\modern\battle_damage.cpp` and `look_shader.h`.
- Memory measured on the graphics card, one worn suit: plain cloth 30.7 MB, living suits 15.3, doomsday 21.3, noir 38.4, miles_2099 47.6, civil_war, fluro and noir_comic 54.3. Suits above 50 MB have their loose pieces at half size (already contained in these numbers). Only worn suits are loaded; after a change the old pictures are given back.
- `spirit_spider` and the plain Peters have no damage on purpose.
- Reader: `reader\hand\damage` (patch for the city renderer). Still missing there: failing lamps (Flicker), expressions of the head below the mask. Drawn since 28 December: scraps, sparks, splinters, free strands of the living suits.

## Steps

About 60,000 / 20,000 / 6,000 triangles. The player and close cutscenes may use a first step of up to 160,000 (separate file `<name>_close.fig`).
Proposal, not tried in the game: first step up to 6 m, second to 20 m, third beyond. Groups of more than three enemies start at the second step.
All steps use the same corners' places in the pictures, so pictures are shared.

## Memory (measured from the files, 57 figures; full table: `game\memory.txt`)

One figure: mesh 1.3 to 7.8 MB, usually 2 to 4; pictures 1.5 to 28 MB, `v08` 43 MB (28 MB of it colour, 4096 wide). Everything together 177 MB meshes + 472 MB pictures, without the `_close` files.
Ten enemies of one gang plus Spider-Man: about 8 MB meshes + 46 to 50 MB pictures, at most 41 KB of bones per frame. Without Spider-Man the gang needs about 5 to 9 MB pictures.
Four gangs mixed (ten men) plus Spider-Man: 24 MB meshes + 68 MB pictures (48 MB with the enemies at half picture size).
Triangles of the ten: all near 270,000 to 370,000; two near and eight middle 210,000 to 235,000; all far 60,000. Shadows and reflections draw them again and use the second or third step.
The cutscene skinhead (`skin_igc`) has two steps only, a third one tore him apart.

## Small files for the moving parts (made in `hero`, read by fx.cpp and cloth.cpp of the city renderer)
- `game\flames.txt`, `game\pictures\flame.dds`: burning skulls (`fxdata.js flame`).
- `game\damage\scraps.bin`: SCR1, then for each suit its name (36 bytes), number, and places of 40 bytes where scraps, splinters and sparks start (`fxdata.js scraps`).
- `game\figs\strands_*.fig`: free strands of the living suits (`fxdata.js strands`).
- `game\carnage_bones.txt`: bones of Carnage on those of Venom (`carnagebones.js`).
- `game\pictures\shade_*.dds` (RGBA8, 64 x 64): the sphere maps of the game, one for each kind of garment; alpha = how much light the drawing leaves. Named as `ink=` in the looks (`spheres.js`; only for shade 1). Without it the map of Spider-Man is used, which is black over everything that faces the viewer. `light=`: brighter by this factor, as seen, where the material colour of the game (.47) counts only in places without lights. Run spheres.js again after figures or looks were made anew.
- `game\cloth\<model>.cloth`: which corners of the old loose piece carry each refined corner (`cloth.js`). Make it anew when the .fig of noir or arachknight changes. After the steps (arachknight only) comes a list of what lies under the cape: u32 count, then each u32 old corner, u32 number, that many u32 corners of the outer side of the cape around it; such a corner is held 12 mm below the cape when it would stand out through it.
- `game\pictures\face_marks.dds`: grime, scratches and bruise on the bare face (`facemarks.js`), 3 x 2 cells for the steps 1 to 6, each the unrolled face: across atan2(x, z - .03) * .095 from -.1 to .1, up y from .53 to .73 at rest. Colour times cover, cover in alpha. Named as `lens=` of the first section in `looks\face_peter.look`; head.js writes that look anew, run facemarks.js after it.
- Venom and Carnage without a costume: `venom-standard` (mesh VENOM), `venom-spider` (mesh VENOM_SPIDER), `carnage-standard` (mesh CARNAGE), lines `venom/standard`, `venom/spider`, `carnage/standard` in `damage\suits.txt`. Made by `hero\originals.js`, then `tools\fig.js suit`, then `hero\spheres.js write`.

Venom without a costume (venom-standard, venom-spider, each with _close) has a light map of his own, shade_venom, and light=0.75 on the body. fig.js suit writes the look anew without them: run hero/venomshade.js afterwards.
