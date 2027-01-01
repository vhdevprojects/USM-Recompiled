# Passers-by: format for the loader

All files are in `work\ultra\people`. All little endian, metres, x right, y up, z forward (the person looks along +z).
Names: `<person>` is one of the 17 lines of `walk\figures.txt`; the line number is the figure number in the headers.

## 1. Mesh: `data\<person>_a_{near,mid,far}.ufig`

Header, 32 bytes: `'UFIG'`, u32 version 1, u32 corners, u32 indices, u32 bones (21), u32 offset of the corners (32), u32 corner size (76).
Then the corners, then the indices (u32, triangle list).

| offset | type | content |
|---|---|---|
| 0 | f32 x3 | place in the T pose |
| 12 | f32 x3 | normal |
| 24 | f32 x2 | uv in the picture of the person |
| 32 | f32 x2 | second uv, always -1 (not used) |
| 40 | u8 x4 | bone numbers |
| 44 | f32 x4 | weights, sum 1 |
| 60 | f32 x3 | soft normal, for shade that ignores folds |
| 72 | f32 | height mark, 9 = none (not used) |

`.mat` next to it, one line per draw: `draw first count kind shade base cut picture area web`.
Only two things matter here: `kind 2` = eye (uses the eye picture, never tinted), everything else = body (tinted).
The picture path in the file is absolute and for the tools; take the pictures of section 3 instead.

## 2. Bones

The 21 bones of the game's own street people (`PED_MALE` / `PED_FEM`), same order, same rest pose, origin at the pelvis, sole at y = -1.08.
0 pelvis, 1-2 spine, 3 neck, 4 head, 5-8 arm with x < 0 (collar, upper, fore, hand), 9-12 other arm, 13-16 leg with x < 0, 17-20 other leg.
The game's poses fit without changes: skin matrix = inverse rest matrix x pose matrix, as for the old mesh. Bag and strap hang on normal bones.
The hand is one bone; the bend of the fingers is built in.

## 3. Pictures and colour mixing

`.raw` = u32 width, u32 height, RGBA8. Compress when packing:

| file | size | as | content |
|---|---|---|---|
| `<person>_n.raw` | 2048 | BC1 | neutral picture: shade relative to the colour of its place, divided by 1.6 |
| `<person>_i.raw` | 1024 | BC4 | place 0..7, stored x 36. Pack as place / 7 with block ends 0 and 1: exact, no loss |
| `<person>_p.raw` | 1024 | BC5 | two shirt patterns (men pin, check; women dots, stripes). Only man_a, slim_m, cap_m, woman_a, elder_w |
| `<person>_fn.raw`, `_fi.raw` | 256 | BC1, BC4 | the same two for the far mesh |
| eye | 256 | BC1 | three per person (dark, hazel, light), made by `eyeOf` in `tools\paint.js` |

Places: 0 fixed, 1 skin, 2 hair with brows and beard, 3 top, 4 second (shirt below, tie, trim), 5 trousers, 6 shoes and belt, 7 extra (bag, hat).
Rules:
- Never filter `_i`. Read the four neighbours and mix their colours: `walk\people_tint.hlsli`, function `PeopleColour`.
- Mips of `_i`: the most frequent value of each 2x2, not the mean. Mips of `_n` and `_p`: normal.
- Mid mesh: the same pictures from mip 1 on; mips 0 need not be loaded.
- Values are as painted (sRGB numbers, mixed without conversion). Convert to linear after the mixing.

## 4. Who gets which colours: `walk\people_colours.h`

```
code who = people_colours::choose(woman, id, x, z, neighbours, count);   // once, when the passer-by appears
int figure = people_colours::open(who).figure;                           // which mesh
int eye = people_colours::eyes(who);                                     // which eye picture
float h = people_colours::height(who);                                   // 0.93 .. 1.06, drawing only
tint t = people_colours::mix(who);                                       // constants for the shader
```

Man or woman comes from the game and must stay. `id` = any fixed number of the passer-by. Keep the 32-bit code with him: everything
follows from it, so nothing changes with distance or when he is out of sight. Neighbours: all others within 60 m, with their codes; figures made from the same body (`body`) count as alike.
About one in five wears a strong colour, one in six a pattern. Palettes: `walk\palettes.js` writes `walk\people_palettes.inc`. `walk\people_pick.h` is the older version with fixed looks; not needed any more.

### Height

- Scale the whole drawn person by `h` around the soles: `scale_around_soles(world, h)`. Mesh, bones and pictures stay as they are.
- Play the walk and run at `walk_rate(who, rate)`: a tall person makes longer, slower steps, so the feet stay on the ground at the speed of the game.
- Position, speed, collision and everything the game calculates stay at size 1. Nothing goes back into the game.
- Use `h = 1` for a person who touches somebody or something placed by the game: missions, selfies for two, sitting, being carried.
- Things in the hand (phone, cup) are drawn with the same scaled matrix.

### People placed by a mission

Found in the files (all 621 packs), not tried in the game:
- Mission V01 "Feeding Time" (pack `PK_V01_FEEDING_TIME`) places ten men, `ped_food1` to `ped_food10`, as entity `characters\ped_male\ped_scripted`
  (`PED_SCRIPTED`, 0xce4aa6f6; mesh of ped_male, variant `ped_male005`). They are not part of the street traffic.
- The replacement must catch `PED_SCRIPTED` as well as `PED_MALE` and `PED_FEM`. Best: go by the mesh, not by the name of the entity.
- Give them `choose(false, number 1..10, x, z, ...)` once and keep the code. Draw them with `h = 1`: they are grabbed.
- To test: the grab and feeding movements on the new mesh (same bones, so the poses should fit), and the change of distance version while held.
- `PED_FEM` is never placed by name. All other places are the tables in `CITY_ARENA` (ped_male000-011, ped_fem000-013).

## 5. Distances

| | triangles | use |
|---|---|---|
| near | 12,500 - 19,100 | up to about 12 m |
| mid | 3,100 - 4,800 | 12 to 40 m |
| far | 1,050 - 2,700 | beyond |

The distances are a proposal, not tried in the game. Near and mid have the same outline and picture, so the change is small; far has its own mesh.

## 6. Movement

`walk\people_walk.h` works on the pose of the game before the skin matrices are made. It does not depend on the mesh.
