# Refined figures: exchange format (UFIG 1)

Made by `node tools\export.js <figure>[/<costume>][:<damage set>]`, output in `data\`: `<name>_old` (mesh of the game), `_l1` (x4), `_l2` (x16).

`.ufig`, little-endian: "UFIG", u32 version 1, u32 vertices, u32 indices, u32 bones, u32 offset of the vertices (32), u32 vertex size (76), u32 0;
then the vertices, then the indices (u32, triangle list).

| Vertex, byte | Content |
|---|---|
| 0 | position, 3 floats, rest pose, y up, face to +z |
| 12 | normal, 3 floats |
| 24 | texture place, 2 floats, v downwards |
| 32 | place in the costume atlas (Battle Damage), 2 floats, -1 = none |
| 40 | 4 bone numbers, u8, numbers of the whole skeleton |
| 44 | 4 weights, floats, sum 1 |
| 60 | mean normal for the outline and the light tones, 3 floats |
| 72 | distance to the nearest open edge (hem of coats), metres, 9 = far |

`.mat`, text, one line per material: `draw <first index> <count> <kind> <shade> <base> <alpha cut> <texture.raw> <area.raw or -> <web.raw or ->`.

Optional lines before them:
`web <height m> <gloss> <r> <g> <b> <share of the colour> <satin> <half width of the line m> <symbol raised 0..1>`; half width 0 = web.raw is a height picture traced from the costume picture.
`lens <rim height m> <depth m> <curve> <kind 0 flat 1 curved 2 mesh 3 mirror 4 glass 5 glow> <glow> <shutter 0..1> <on> 0`.
`damage <path prefix>`.

`<area.raw>`: old kind (alpha 255) is read at the damage place of the vertex, R above .5 = metal plate. `body_hard.raw` (alpha 100) is read at the normal texture place of the body, R = metal plate. `parts_hard.raw` for coats, hats and arms, at their own texture place: R = metal, G = smooth (no weave).

`web.raw`, `eyeweb.raw` (RGBA, same texture place as the costume picture) hold distances, below 0 = inside: R edge of the web line, G edge of the spider symbol, metres = (value/255 - .5) * .012; B edge of the lens, A outer edge of the rim, metres = (value/255 - .5) * .036.

The lowest bit of R tells the side of the web line (1 = one side, 0 = the other), the lowest bit of G marks places beside a knot, where the side is not sure. A renderer reads the four neighbouring texels, gives R the sign of its bit and interpolates through the middle of the line; beside a knot, or when the picture is shown much smaller, it uses the plain distance. Without this thin lines break into dots. Never average or compress these two channels.
The shutter is one number per frame: moving lenses need no new picture.
Light step on the glass (figshot.hlsl, section "eyes", variables `mg`, `ng`, `fg`): the hard light/shade step of kinds 0, 1, 2 and 5 uses its own normal `mg`. It reads the relief `eyeH` over at least 1.4 mm (`kw`) instead of one texel, and its edge is at least .03 wide (`fg`). The stored distance has only 255 steps; with the normal `m` of the rim the edge of the step frays. Rim, glints, mirror and glass keep `m`.
Bone weights of the Spider-Man figures: tools\spine.js changes weights only: the bend between chest and belly (y .05 to .41), and the knee, where thigh (bones 58, 62) hands over to shin (59, 63) evenly over 16 cm around y -.50. Places at rest stay the same. The new meshes need the same weights.

kind 0 plain, 1 body, 2 eye, 3 mouth, 4 part, 5 face below the mask. shade 0 soft, 1 ink, 2 from alpha. base 0 cloth, 1 metal, 2 symbiote, 3 leather, 4 skin.
`.raw`: u32 width, u32 height, RGBA8. `.skin`: u32 bones, u32 frames, 8 bytes empty, then per frame and bone 3 rows of 4 floats (rest pose -> pose).

## Rim light on coats and capes

Loose cloth parts (figshot.hlsl: `sc.x==4`) get only 15 % of the blue rim light. On large flat cloth the full rim light turned a whole panel light blue (noir's coat). Suits, armor and symbiotes are unchanged.

## Pointed frame (`lens.tip`)

`tip:[x,y]` adds one sharp point to the outer top of the lens frame. The point is joined to the round frame by two lines that touch it, so everything but the tip stays. Keep x at .114 or less.

`tip:[x,y,k]` with a third value k (0..1) draws frame and point as one single outline: the curve leaves the point and joins the old upper edge smoothly after the share k of the way to the nose (classic, fresh_start: .45). Keep frameTop small (about .005), or the brow gets heavy.

## Edge light in folds

Normals that point away from the viewer lie in folds and hollows (Carnage's neck). They count as "seen from the side" in `graz` and got the full blue edge light. It fades there now (figshot.hlsl, `graz`).

## Battle Damage in the preview

`node tools/damage.js <id | venom/id | carnage/id>` makes `out/damage_<id>_sheet.png` (level 0 to 3, front and back) and `out/damage_<id>_3.png` (close). Which picture is taken follows battle_damage.cpp: own damage folder, then the set, then damage_cloth for Damage=mixed only; what is still missing stays neutral. armor_a/b appear by armor_when, on the body and on the extra parts (armor_*_parts). Clothes of parts.mesh that tear (parts_hole*) are not drawn in the preview.

Exception from the softer belly and knee weights: rigid back arms (parts with the arms bit 0x40000) keep the weights of parts.mesh. The meshes for the game must do the same.

Living suits (sets venom, carnage, symbiote_black) are drawn as ps_symbiote_torn() of look_shader_symbiote.h does it, without the free strands; eyes and teeth tear along lens.atlas. The face appears from level 2 on, otherwise at level 3. damage_carnage is made in Venom's rest pose, export.js moves face and head limit back to Carnage's own (factor 1.7 at the head).

The lens belongs to the outline: on the far side it is itself the edge of the head. The new renderer in the game must draw the outline of the eye section too.

## Battle Damage: new shared cloth set, clothes, skin (28 December, noon)

- `new\_base\damage_cloth\` = the shared cloth set of the new renderer (made by `tools\tears\bake.js`, design in `tools\tears\design.js`). Used for `cloth` and for the cloth parts of the mixed sets. New file `top1.dds`: scratches and dirt of level 1, same layout as top2/top3. Missing = none. Today's game only reads hole1-3, grow, skin, top2, top3: there the additional small cuts of level 1 work, the scratches and the dirt of level 1 do not.
- Suits with bare skin: own set by `node tears\bare.js <id> <id>` -> `new\<id>\damage\`.
- Loose clothes (parts.mesh): `node tears\parts.js <id,...|all>` -> `new\<id>\damage\parts_hole1-3, parts_skin, parts_grow, parts_top1-3.dds`, on the layout of parts.dds. LIST in the tool says for every piece (largest first) how it tears: body, coat, cape, hood, '' = stays whole.
- `parts_skin` value 10 of 255 = the opening goes right through (cut out, also on the outline); all other values as before. Today's game shows a dark place there.
- The face below the mask is drawn like all other skin; its picture is brightened by 1/.706 as in the game. Openings show the same skin tone (measured: face 204/140/108, openings 212/148/116, Peter without mask 212/148/116).

- `parts_skin` value 5 of 255 = this piece is only there at level 3 (splinters, bent frame); pieces with `levels` in the parts are shown at the given levels only. Everything else keeps its meaning.
- `new\<id>\damage\face.mesh` = the bare face of this suit when it differs from the face of the set. It goes before the face of the set.
- `ring_b` and other pieces for level 3 are for the new renderer only; they are not put into packages for today's game, which would show both frames at once.

## Lines of living suits in `.mat`

`head <height m> <side m>`: where the head begins at rest (HeadFrom, HeadSide of damage.ini); below that height, or further to the side, a place belongs to the body.
`living <width of the swollen edge m> <r g b edge on the body> <r g b edge on the head> <r g b highlight>`: colours 0..1 as seen. From Lip, Mass, MassHead, Gloss of damage.ini or Tentacles of suit.ini; `lip:'#rrggbb'` in the settings of a costume replaces both edge colours. No `living` line = no living suit.
