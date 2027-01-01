# New vehicles: format for the renderer

Metres, y up, z forward, +x is the car's right side (left-handed axes, like the game's meshes). No textures: every surface is a plain colour plus a kind. Winding and frames are the same as in the game meshes they replace.

There are two outputs of the same models:

| Folder | Use | Vertex |
|---|---|---|
| `baked\<name>.ucar` | whole car in one file, corner shade baked in, used by the viewer copy (`viewer\src\props.cpp`, `Props::new_car`) | 7 floats: position, normal, shade 0..1 |
| `parts\<name>.bin/.json` | one entry per loose part, each in the frame of the game's own part | 6 floats: position, normal (no shade) |

## .ucar (little endian)

1. `"UCAR"`, u32 version 1, u32 number of materials, u32 number of distance versions (3), f32 road height, u32 number of parts.
2. Part names, 16 bytes each, zero-filled.
3. Materials, 36 bytes each: name (16 bytes), colour r g b (f32, linear), u32 kind, f32 glow.
4. Per distance version: u32 draws, u32 vertices, u32 indices; draws (u32 material, first index, index count, part); vertices (7 f32); indices (u32).

Place the car so that its road height lies on the street. Whoever draws glass blended should draw kind 2 after the rest.

## parts\*.json

- `cx`: x of the car's middle in the game mesh. The numbers in the .bin are relative to it: add `cx` to x for body parts. `ground`, `wheels` ([name, x, [z, y]]) are in the full frame, `cx` included.
- `parts[]`: `part`, `lod` 0..2, `origin` (already subtracted from the vertices; without `cx`), `tri`, box `lo`/`hi`, `draws[]` with `verts` (byte offset), `nv`, `index` (byte offset), `ni` (u32 indices).
- `mats`: colour `c` (linear), kind `k`, glow `e`. Older exports without `mats` use `tools\mats.js`.
- `taxiwreck` and `checkercab_phys` have `pieces[]` instead of `parts[]`; `piece` is the number in the game's own list. `crane_pieces` names the game mesh of each piece in `mesh`. Their coordinates are final, there is no `cx`.

## Wheels

Parts `wheel_f_r`, `wheel_f_l`, `wheel_r_r`, `wheel_r_l` (crane: `wheel_1_r` ... `wheel_4_l`). In .ucar they already sit in place: turn them about the x axis through the middle of their box. In `parts` one `wheel` is stored about its own middle, for the +x side; for the other side negate x and z (half turn, not a mirror). Vehicles with two sizes also have `wheel_front`. Positions: `WHEELS.md`.

## Doors

`door_fr`, `door_fl`, `door_rr`, `door_rl`, rear doors of vans `door_br`, `door_bl`. Hinge axis is y through `origin`. r is negative x. Door origins come from the game's placement tables (`tools\hinge.js`; sedans in `tools\export.js`). Where the game has no loose door the origin is 0, 0, 0 and the door is simply part of the body.

## Kinds (material k)

| k & 7 | Surface |
|---|---|
| 0 | paint, painted reflection |
| 1 | chrome |
| 2 | glass, see-through |
| 3 | matt (rubber, seats, gaps) |
| 4 | white lamp |
| 5 | rim, bare metal |
| 6 | coloured lamp |
| 7 | lit sign |

Kind 6 with +8 or +16 is a blinking beacon, the two values are the two phases. Glow counts only while lamps are on; signs always glow. The shading is in `viewer\shaders\car.glsl`.

## Colours

Only the material `paint` takes the colour of the traffic car. The viewer multiplies it by 0.66, falling to about 0.415 for white, so that shades stay visible in the sun. Vehicles with a fixed livery (taxi, police, ambulance, security, bus, redcar, story cars, machines) keep the colour in the file.

## Damage

`<name>` whole, `_d1` scratched, `_d2` dented, `_d3` heavily damaged, same parts and same frames in all four, so stages can be mixed part by part. `_d4` crushed one-piece wreck (mod00, taxi, storywreck; `carwreck` is the game's carwreck000), `_d5` burnt out (taxi). Bus, open ambulance, box truck, machines, site office and toy have no damage stages.

## Distances

Version 0 up to 18 m, version 1 up to 65 m, version 2 beyond. At most the six nearest cars use version 0. Typical triangles: 30-49,000 / 13-23,000 / 4-8,000; damaged up to 60,000 near. Machines are heavier (backhoe 57,000 / 36,000 / 18,000).

## Which file replaces what

| File | Game mesh |
|---|---|
| mod00..mod22 | vcl_modcar: first digit nose, second digit tail. mod00 also for mh_parkcar |
| police, taxi | police sedan, vcl_checkercab |
| suv00..suv22 | vcl_modsuv: first digit nose, second digit tail |
| storysuv | vcl_tam_suv |
| storywreck_d4 | vcl_tam_carwreck |
| bigsuv | vcl_blingsuv |
| boxy | vcl_hummer (own neutral pickup of the same size) |
| limo, redcar | limousine, vcl_redcar |
| saloon, saloonbig | vcl_sablecar_traffic, vcl_sablecar |
| ambulance | ambulance; for gf_ambulance move it by (0.978, -0.46, 2.687) |
| ambulanceopen | ambulance_broken |
| security | vcl_armored_car |
| boxtruck, bus | boxtrucka000, bus |
| carwreck, taxiwreck, checkercab_phys | carwreck000, the two taxi wrecks |
| backhoe | all three backhoes |
| bulldozer, siteoffice, toyfire | bulldozer, ij_dock_trailer, toy fire engine |
| crane | crane of the NH level, one piece |
| crane_pieces | gn_wreckingball000, 001, 003, 004 |

`taxiburst` is only for pictures. Collision is never changed.

The bus has no damage stages: the game holds only its static mesh, its collision and a scene entry for it, with no entity table, no damage meshes and no loose parts, so the game cannot damage it.

## Colours in traffic (suggestion)

Shares for cars that take a traffic colour: dark grey and black 28 %, silver and mid grey 20 %, blue 15 %, red 12 %, white 10 %, green 7 %, brown and beige 5 %, others 3 %. Never place two white cars next to each other or one behind the other: if the neighbour is white, draw the colour again. Taxis come on top with their fixed yellow, about one car in six.

## Special vehicles

Motorcycle, Sable and Trask helicopters, Sable airlift, Venom carrier and helicarrier are not new models. They are the game's own meshes, refined by `tools/refine.js` with the settings in `src/special.js`: rounder outlines and bevelled edges, with the same names, frames, sections and textures. The dark van is a new neutral model of our own, `darkvan` (stages `_d1` to `_d3`), without emblem. It shares only outer size, wheel positions and road height (-0.999) with `vcl_shieldvan000`. `src/shieldvan.js` is an unused draft; do not bake it.

`node tools/bakespecial.js [filter]` writes one pair of files per game mesh to `special/`:

- `<mesh>.bin`: for each of the three versions first the corners (8 floats: position, normal, texture coordinate), then the indices (uint32, three per triangle).
- `<mesh>.json`: pack, stride (32 bytes) and per version the number of corners and triangles, the byte offsets of both blocks, and the sections (material, shader, texture name, first index, index count).

Version 0 is for close up, 1 for the middle distance, 2 has the original triangles with smooth normals. Each mesh stays in its own frame, so the placement tables of the game (type 4) apply unchanged. Textures are not copied; load them from the game by name. Sections with a `transl` shader (rotor blur, jets) need blending. `vcl_venom_carrier004` is only a flat shadow and is left empty.

### Whole vehicles for the viewer

`node tools/assemble.js [filter]` puts the refined meshes together by the game's placement tables, adds our own parts and writes `special/<name>.uspc` for motorcycle, sablecopter, traskcopter, helicarrier, venomcarrier and airlift. Own parts: spoked wheels, tyres and cooling fins (motorcycle), seats and dash (Sable helicopter), position lamps (red left, green right, white tail). The glass of the Trask helicopter is cut out of the game's window texture by its rectangle.

Viewer commands: `special <name> x y z yaw [on] [stand]`; `stand` means that y is the ground below the vehicle. Kind 11 is blended (rotor blur, jets). Fine versions stay longer on large things (`Mover::big`). Kind 12 is the plating of the large ship (stronger drawn lines, light from the water below, lit openings), kind 19 its jets.

Turning parts (`USP2` files): after the materials comes the number of turning parts, each with pivot (3 floats), axis (uint32: 0 x, 1 y, 2 z) and speed (float, radians per second). Every draw has a fourth number: 0 is the body, n is turning part n. The viewer turns rotors and fans all the time. Wheels of a vehicle placed with `stand` keep still; driving special vehicles are not built in.

The airlift is placed by the 23 matrices at 0x780 of its table, in the order of the mesh numbers. Parents: 6, 11, 9, 10 on 3; 7 on 6; 12 on 11; 8 on 7; 13 on 12; 19, 21 on 18; 20 on 19; 22 on 21; the rest on the body. 8, 13, 20 and 22 are the fans. The `lite` meshes are the same craft at 0.66 of the size.

## Memory and card time

Measured on 2026-12-28 in the city viewer with these changes, 1600x900 at double size, day, dry, 20 different vehicles near and 40 far in one street, all standing:

- Memory on the card: 48.6 MB for the 20 kinds with all three distance versions. More vehicles of the same kind and paint share it.
- Card time per picture: 11.2 to 13.1 ms without vehicles, 11.9 to 13.7 ms with them. The difference is about as large as the spread between runs.
- Processor time per picture: 0.36 to 0.50 ms without, 0.55 to 0.90 ms with. Draw calls: 25 without, 1403 with.
- Not measured: 3440x1440, night with all lamps, driving traffic, the game itself.

## Night

Kinds 0 and 3 may glow a little with the lamps (value `e` of the material): bus cabin and seats, stripe and lettering of the ambulance, police paint. The viewer adds real lights for the blinking lamps of police and ambulance and for the bus cabin (`car_lights` in `viewer/src/props.cpp`). They blink in step with the lamps in `car.glsl`.

## Driving data: drive\vehicles.bin (made by tools\drive.js, readable copy vehicles.json)
"VEH1", u32 count, then for each vehicle (134 baked cars with all damage stages, and the motorcycle): name[24], f32 ground, forward (+1, or -1 for the backhoe), wheelbase, largest steering angle (radians); u32 wheels, lamps, lights.
Wheel: part[16], f32 middle xyz, radius, share of the steering (0 fixed, 1 full; crane axle 3 is .62).
Lamp: material[16], u32 role, u32 version (0..2, 9 = all), f32 side (+1 = +x, -1 = -x), front (1/0), box low xyz, box high xyz, inner and outer edge.
Roles: 1 headlamp, 2 rear, 3 rear with indicator in the outer third, 4 indicator, 5 reverse, 6 emergency, 7 marker, 8 front lamp or housing with indicator in the outer third.
Light: u32 use (lamp bit), f32 xyz, direction, colour, range, cone. Lamp bits: 1 headlamps, 2 brake, 4 left, 8 right, 16 reverse, 32 emergency.
In the viewer a corner of a lamp carries u = role*2 + (1 if on the +x side), v = 0..1 from the inner to the outer edge. After baking cars again run: node tools\drive.js

Sides: axes are left-handed with z forward, so +x is the RIGHT side of a car that drives towards +z. The lights with use 4 lie on +x and those with 8 on -x; the viewer (src\drive.cpp, Props::drive) exchanges bits 4 and 8 and negates the steering once. Do not turn the data round as well. The backhoe drives towards -z: there +x is its left side.
