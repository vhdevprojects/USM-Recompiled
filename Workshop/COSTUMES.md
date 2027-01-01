# Costumes

Every costume is a small program that says which colour a place on the body has. So a pattern runs over every seam, and a costume can be painted again in any size. First do the steps in `README.md`.

All commands here run in `work/ultra/figures/tools`.

## A costume in five minutes

```
node suit.js classic 2048
```

paints the costume `classic` as a draft and draws four pictures into `work/ultra/figures/out`: the one of the mod on the left, yours on the right. Without `2048` it is the final size (4096). Others: `node suit.js venom/<id>`, `node suit.js carnage/<id>`.

1. Open `work/ultra/figures/suits/spider/<id>.js`. It holds only what differs from the general costume. All lines are explained below.
2. Change something, run `suit.js` again, look at the pictures.
3. Costumes with coats, goggles or hair have a folder `<id>.parts`. Run its `build.js` once before `suit.js`: `node ../suits/spider/noir.parts/build.js`.
4. Battle Damage: `node damage.js <id>`. Loose clothes: `node tears/parts.js <id>` first.
5. Pictures for the menu: `node menupics.js <id>`.

Three costumes need lines that are traced from the models of your own game. Make them once:

```
node ../suits/spider/standard_trace.js
node ../suits/spider/arachno_man_trace.js
node ../suits/spider/usm_blacksuit_trace.js
```

## Getting it into the game

- **Graphics "Original" and your own new costumes:** `baked/<hero>/<id>/today/body.dds` and `eye.dds` are the files of a costume folder. Put them with a `suit.ini` into your mod, see [FORMAT.md](../Remastered/docs/FORMAT.md).
- **New graphics, existing costumes:** `node suits.js <id>` in `work/ultra/characters/tools` makes figure, material and pictures in `work/ultra/characters/game`. They belong into `characters` of the mod, or into `replace` of your own mod.

Please draw yourself. Do not put pictures from the internet, films or other games into a costume.

## Settings file

`suits\spider\<id>.js`; every line is optional, shown with the general value.

    module.exports={
     material:'cloth',              // body: cloth metal symbiote leather
     part:'cloth',                  // coat, hat, jacket, back arms
     partTone:{on:true,value:1,saturation:1},   // colour of parts.dds: darker, greyer
     tone:true,                     // blue less violet, slate to neutral black. false = colours exactly as painted
     colors:{'#5064ee':'#3048a8'},  // replace single colours of the painter ("#rrggbb" as in the painter, letter behind it is kept)
     belt:'straight',               // 'point' = red point below the belt (Raimi), 'v' = belt itself forms a V
     red:{arm:.06,glove:.43,boot:-.66},  // red parts of the classic pattern: half width of the red strip on the arm, where glove and boot begin
     sheen:0,                       // 1 = satin shine on blue (No Way Home)
     web:{kind:'slight',            // flat (printed), slight, raised, cord (thick film cord)
      loose:1.35,                   // 1 = mesh as before, larger = wider mesh
      width:.003, color:'#0a0a0c',  // even line width in metres, colour
      height:.0014, gloss:.1,       // only if the four kinds are not enough
      grid:{head:16,headRing:.046,torso:18,torsoRing:.054,arm:8,armRing:.045,leg:8,legRing:.074}},  // exact mesh; head a multiple of 4, others even
     sign:{raise:1,                 // spider symbol: 0 printed, 1 raised
      front:{shape:'raimi',scale:1.1,y:.385},   // other symbol: name from suitart\kern\zeichen.js or {fillM:[..],stroke:[..]} (half, mirrored)
      back:{shape:'raimiBack',scale:1.4,y:.3},
      color:'#c3c9d2w', backColor:'#b02a30'},   // colour of the symbol front / back
     lens:{outline:'game',          // game raimi mcu round slit, or a path 'M.0165 .632L...Z' (right eye, x from the nose, y up) + corners:[numbers of points that stay sharp]
      scale:[.84,.76], move:[.004,-.002], turn:0,   // size; further apart, higher; degrees, + = outer corner up
      frame:.0075, frameTop:.004,   // rim width; how much wider at the upper outside
      frameColor:'#0b0b0e', inset:.004, color:'#e2e6eaw', shade:'#a9b8c8w',
      rim:.0010, depth:.0008,       // rim stands up / lens lies below it (metres; 0 = flat drawn)
      curve:.3, kind:'curved',      // flat curved mesh mirror glass glow
      glow:0, shutter:0},           // 0..1 ; shutter only where the reference SHOWS mechanical lids
     partScale:1,                   // 2 or 4 = larger, smooth picture of coat, hat, jacket, arms
     parts:(im,hard)=>{},           // paint into that picture: im = {w,h,data} (RGBA); hard(x,y,'metal') or hard(x,y,'smooth') marks a point as metal or as smooth (no weave: rubber, glass, buttons)
     hard:(c)=>0,                   // own map of the hard places of the body: 1 = metal plate, 0 = cloth; same c as in the painter (c.x, c.y, c.z, c.ax, c.zone ...). Replaces the old area.dds, 'material' stays cloth
     area:false,                    // ignore the old map of hard places (damage\area.dds): needed when armour and cloth lie elsewhere than in the old painting; the whole body then has 'material'
     oldEyes:false,                 // the old painter draws no eyes and no rim: use it when your paint() draws its own, else a dark arc of the old rim stays at the temple
     paint:(T,old)=>c=>{old.paint(c); /* draw more */ }   // only for special work
    };

Letters behind a colour: `i` = ink (gets the large black drawn shadows), `w` = stays bright (white, light), `s` = bright area, none = normal.

`frame`, `inset`, `color`, `shade`: without an entry the painter's own value counts (`inset` is .004). These eye settings work for all painters that call `eyes()`. Some draw their eyes themselves (`spectacular`, goggles, `noir`): there use `paint` and call `T.lensAt(c,e,r)` with the distance to the lens edge (e) and to the outer edge of the rim (r), so that rim and depth get their relief.

### Own painting

The painter of a costume: `node bakesuit.js list` names all; the source is in `suitart\spider\*.js`, `suitart\more\*.js`, `suitart\spec`. Copy the `paint` function into your settings file and change it there. `c` is one place on the surface: `c.zone` (head, torso, arm, leg, finger0..4), `c.x c.y c.z`, `c.ax`=|x|, `c.cu`/`c.bu` (across chest/back), `c.fu` (across the face), `c.arm` (angle around the arm). `c.fill(colour)`, `c.shape(d,colour)` (d = distance to the edge, below 0 inside), `c.line(d,width,colour)`, `c.drawWeb(d,{w,color})`. Helpers in `T`: `em`, `front`, `back`, `eyes`, `ink`, `classicRed`, `lin`, `poly`, `join`, `V.shape`. Symbols must go through `T.front(c,shape)` and `T.back(c,shape)`: that is how the script knows what to raise. Only the web colour used most becomes exact lines; others stay in the picture (the script names them).

### Venom and Carnage

They have no web. The script takes today's picture with the new material unless there is `suits\venom\<id>.paint.js` (`module.exports=(outDir,size)=>{ ... }`, writes `body.dds`, `eye.dds`, `mouth.dds` into outDir). Start from `symb_lib.js` and another `.paint.js` in the same folder. Lens relief does not work for these two yet: draw the eyes in the picture.

## Quality list

- Recognisable at once: lenses first. Outline, size, distance and rim as in the reference; two separate eyes, unless the original has them joined; no round blobs at corners, no polygon edges.
- Symbol: shape, size, height, colour, front AND back.
- Web lines: even width, no steps, no dots; mesh width as in the original; raised only where the reference says so; equally strong on head and body.
- Colours: blue not violet, black not slate, no colour lost against today.
- Material per area: cloth, metal, leather, symbiote. Metal calm, few large highlights.
- Seams between head and neck, shoulder and arm, waist and leg: patterns meet.
- Back of the head and below the chin looked at; a wider mesh can make odd shapes there: then set `grid`.
- No white or grey dots, no holes, no spikes. Front, back, head and whole figure looked at.
- Battle Damage 2 and 3 looked at.
- The costume can still be told apart from its closest relative (final_swing / fresh_start, webbed_2002 / classic).

## What comes out, and what the game of today can use already

| File in `baked\spider\<id>` | For |
|---|---|
| `today\body.dds` (2048), `today\eye.dds` (512) | the game as it is: same size and format as now. Brings symbols, clean lines, lens outline, web width, colours, belt |
| `parts.dds` | both (coat and hat colours) |
| `body.dds` (4096, without web lines), `eye.dds` (1024), `web.raw`, `eyeweb.raw`, `web.json` | new renderer only |

Only with the new renderer: rounder figures, raised lines and symbols, rim and depth of the lenses, lens materials, shutters, weave, folds, metal and symbiote surface.

## Known limits

- Knees in the deepest crouch are still lumpy; that is the mesh, not the costume.
- Extra parts (hair, tendrils, collar, back arms) are not made here: list them with effort.

`web.raw`: see `work/ultra/figures/FORMAT.md`.

## New costumes
A costume the game does not have yet: one line in `tools\newsuits.js` (id, name, costume that stands in for mesh and "Today"); the painting comes from `suits\spider\<id>.js`. Menu pictures and suit.ini for it are not made yet.

## Own web lines
A painter that overrides `c.web` must also set `c.sd` (side of the line, true / false) and `c.kn` (beside a knot), otherwise thin lines break into dots. The lowest bit of R in web.raw is the side, the lowest bit of G the knot.

## Painting on the refined mesh (default)
The picture is painted on the refined body that is really shown, so emblem ends and borders stay clean. `fine:false` in the settings goes back to the coarse body.

## Extra parts and hard places
- Own new parts: `suits\spider\<id>.parts\` with `parts.mesh`, `parts.dds` and, if wanted, `parts.json {"flat":[numbers]}`. Flat parts keep their exact shape and their own normals (goggles, claws). They show in the new half and in the damage pictures only.
- Lay the edge of a `hard` zone under a black line: the map has 1024 texels and frays visibly in the open.
- `hard(x,y,'metal')` in `parts()` only for small bright places (buttons, buckles, rings). On large soft areas it turns mottled and shiny.
- Pointed lenses: glass and frame as two outlines of their own with `V.smooth(path,[corners])`, never "glass plus a width". Example: `suits\spider\standard.js`, GL and FR. Check with `node headviews.js <id>` after `KEEP=1 node suit.js <id> 2048`.

`poly()` with half an outline is mirrored: if it does not start and end at x = 0, the middle is filled as well. For an area beside the middle use `shape` with fill and `sym`.
The relief of the parts is the alpha channel of parts.dds (128 = neutral, darker = ink). It keeps the old drawing unless `parts(p, ...)` writes it: `p.data[(y*p.w+x)*4+3]`.

## Battle Damage of loose clothes

Rule: vests, jackets, hoods, coats, capes and trousers must be torn too at level 2 and 3 (tears, frayed hem, dirt), and level 1 must be visible from the front. `node tears\parts.js <id>` makes it. Run it again after every change of parts.mesh, and check LIST in `tools\tears\parts.js` first: the pieces are counted by size, so new geometry can change their order (`comps(id)` lists them). Then `node damage.js <id>` for the pictures.

## Hard things: goggles, glass, helmets

- LIST in `tools\tears\parts.js` knows, besides body, coat, cape and hood: `hard` (never torn like cloth: scratches at 1, bare edges at 2, dent and rough edge at 3), `glass:R` (cracks at 1 and 2, broken open at 3) and `glass:L` (cracks only). R is the torn side, +x, left in a front picture.
- Order: `parts.js <id>`, then `goggles.js <id>` (the tear of the mask round the goggles and the face behind the glass; the splinters come from parts.js), then `damage.js <id>`. Again after every change of parts.mesh or glass.js.
- `build.js` of the parts can give `levels`: a piece shown at levels 0-2 and another one at 3 (night_monkey: frame_a, frame_b).
- Suits whose whole head is a hard helmet use the armor set and open like armour. Damage marks may only grow from level to level.
- Heads of several suits on one sheet: `KEEP=1 node heads.js <name> <ids>`; `LEVELS=3` = only that level; `EXPORT=0` = use the exports that are there; `SIZE=640`.
- Hands of standard: after `standard_trace.js` always `node suits/spider/standard_palm.js` (draws palm and back anew, the trace leaves loops there).
- Costumes on the game's own special models (usm_wrestling, usm_blacksuit, arachno_man) are drawn on the standard body; "Today" is their own old model (`model` in tools\newsuits.js).
- `area:false` in the settings: the look ignores the old map of hard places; Battle Damage then breaks as one material (armor set: metal everywhere, mixed sets: cloth everywhere). `oldBreaks:true` beside it: damage still follows the old map (velocity: mask breaks like metal).
