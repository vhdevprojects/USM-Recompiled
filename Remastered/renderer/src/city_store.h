// city_store.h: the whole city in one file that is mapped from disk and used as it is.
// Little endian, fixed sizes, no pointers: every reference is an index into a table of this file. All tables start at a multiple of 64 bytes.
// The file holds data of the game. It is made on the user's PC by citystore.exe and never goes into a package.
//
// Use: map the file, city_store::view v; if (!v.open(bytes, size)) -> make it again. Then v.parts()[i] and so on.
// A corner in the world = part.m (3 rows of 4) times (x, y, z, 1). Unit: metre. y is up. Same axes as the game.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace city_store {

constexpr char     MAGIC[8] = {'U', 'S', 'M', 'C', 'I', 'T', 'Y', 0};
constexpr uint32_t VERSION = 3;          // any change of a struct below: +1, old files are made again
constexpr uint32_t NONE = 0xFFFFFFFFu;   // "no such entry" for every index

enum table_id : uint32_t { STRINGS, DISTRICTS, GROUPS, MATERIALS, TEXTURES, FRAMES, MESHES, SUBMESHES, VERTICES, INDICES, PARTS, BOXES, CLASSES, PACKS, FAR_BOXES, LIGHTS, WORLD, ITEMS, TABLES };
struct table { uint64_t offset; uint32_t count, stride; };

struct header {
    char     magic[8];
    uint32_t version, header_size;
    uint64_t file_size;
    uint64_t source;                     // sum over names, sizes and content of the packs read: other packs, other number
    uint64_t body_sum;                   // sum over everything behind the header
    float    lo[3], hi[3];               // bounds of all parts of the base state of the open city (no interiors, no variants)
    table    t[24];                      // see table_id
    uint32_t reserved[14];
};
static_assert(sizeof(header) == 504);

// STRINGS: bytes, each text ends with 0. A "name" is a byte offset into them.

struct pack { uint32_t name, size; };    // PACKS: file name without .PCPACK

enum district_kind : uint32_t { CITY, INTERIOR, EVERYWHERE /* one entry at the end: stand-ins of the far city and the sea */ };
struct district {
    uint32_t name;                       // "GK", "GK_V1", "DF_INT_A"
    uint32_t kind;
    uint32_t base;                       // index of the district this one replaces (GK for GK_V1), NONE: it is the base state itself
    uint32_t variant;                    // 0 base state, 1, 2: state of the story. Only one state of a district may be drawn at a time
    uint32_t first_part, part_count;     // parts of a district lie together: region meshes, pieces and boxes, objects
    uint32_t first_group, group_count;
    float    lo[3], hi[3];
    uint32_t pack, reserved;
};
static_assert(sizeof(district) == 64);

// GROUPS: things that come and go together. Shown while the squared distance on the ground (x, z) from the camera to the centre is below distance_sq.
struct group { float x, y, z, distance_sq; uint32_t district, reserved[3]; };
static_assert(sizeof(group) == 32);

// CLASSES: 16 floats, squared distances of the distance classes (pieces). part.distance_class picks one.

// How the game mixes a surface with what is behind it. TEST: mixed by alpha too, but where alpha is 1/255 or less nothing is written, not even depth.
enum blend_mode : uint32_t { SOLID = 0, TEST = 1, MIX = 2, ADD = 3 /* picture * alpha is added: glow, light spots */, SUBTRACT = 4 };

enum material_flags : uint32_t {
    M_TWO_SIDED = 1,                     // the game switches culling off
    M_OVERLAY = 2,                       // the game draws it with a depth bias: lies on another surface, has to come after it
    M_BLEND = 4,                         // blend is 2 or more (masks, glass, fences, dirt, glow); writes depth in the game all the same
    M_NO_TEXTURE = 8,                    // names no texture, or one that is in none of these packs: draw white times tint
    M_UNKNOWN = 16,                      // material not found or of a shader whose layout is not known: raw only
    M_CLAMP_U = 32, M_CLAMP_V = 64,      // edge of the picture is held instead of repeated
    M_TIME_FRAMES = 128,                 // animated picture: frame = (time of day + 4 * counter) % frame_count. Not set: counter % frame_count. counter = 30 a second
    M_MOVES = 256,                       // the picture runs: uv += fraction of (seconds * scroll)
    M_SPECIAL = 512,                     // drawn by the game in steps of its own (light and shadow volumes, two kinds of decals): leave out
};
// Number of materials: any (32 bit index). Do not assume 8,192: the store holds about 16,000, 13,644 of them used in the open city.
struct material {
    uint32_t name, shader;               // shader: name of the game's shader, "usm_building", "smtranslucent", ...
    uint32_t texture, texture2;          // texture2: window / glass / dirt / gloss picture of the shaders that have one
    uint32_t flags, layer;               // layer: number the file gives at 24. No drawing code that uses it was found: do not sort by it
    float    tint[4][4];                 // four colours (red, green, blue, 1), factor on the texture: 0 day, 1 night, 2 rain, 3 sunset (the number at 0x0091E000 of the running game). All 1: no tint
    uint32_t pack;                       // where it comes from
    uint32_t blend;                      // blend_mode
    float    bias;                       // depth bias of the game in its own steps, 0 = none: Direct3D bias and slope factor are both -0.00001 * bias
    float    scroll[2];                  // see M_MOVES
    float    sort_offset;                // blended things: metres added to the distance they are sorted by (10000: first of all, everything else comes over it)
    float    outline[4];                 // us_outline: red, green, blue of the ink line and its thickness factor; thickness 0: no line
    uint32_t raw[36];                    // the first 144 bytes as in the file (places in it are relative to the file, no use as such)
};
static_assert(sizeof(material) == 272);

struct texture {
    uint32_t name, pack;
    uint32_t offset, size;               // place of the DDS in the pack file; the picture itself is not in the store
    uint32_t width, height, mips, format;// format: four letters (DXT1...) or bits a pixel
    uint32_t first_frame, frame_count;   // animated (IFL): textures in FRAMES, one entry for each frame, else 0
    uint64_t sum;                        // of the content
};
static_assert(sizeof(texture) == 48);

enum mesh_flags : uint32_t { MESH_BOX = 1 /* made by us from the numbers of a box piece, see BOXES */, MESH_BONES = 2 };
struct mesh {
    uint32_t name, pack;
    uint32_t first_submesh, submesh_count;
    float    center[3], radius;          // as in the file
    float    lo[3], hi[3];               // from the corners
    uint32_t flags, levels;              // levels: detail levels the file names for this mesh (0 all over the city)
};
static_assert(sizeof(mesh) == 64);

enum submesh_flags : uint32_t { S_NORMALS_FROM_FILE = 1, S_HAS_UV2 = 2, S_HAS_COLOR = 4, S_WINDOWS = 8 /* window wall of a box: facade formula, second picture = second_of(), uv2 is ready */, S_BIAS_1 = 16, S_BIAS_2 = 32 /* depth bias 1 or 2 whatever the material says */,
    S_EXTRA = 64 /* lower cornices of a box house: meant by the game's data but lost by a mistake in its code. Leave out for the picture of today */ };
constexpr uint32_t BOX_SLOT = 16;        // submesh.slot 16..24: surface of a box house, its material is boxes()[part.box].material[slot - 16]
struct submesh {
    uint32_t mesh, material;             // material: use material_of(), a part may replace it
    uint32_t first_index, index_count;   // triangles
    uint32_t first_vertex, vertex_count; // indices count from first_vertex
    uint32_t slot;                       // 0..3: part.replace[slot] takes the place of the material if it is not NONE. 16..24: see BOX_SLOT. NONE: never replaced
    uint32_t flags;
};
static_assert(sizeof(submesh) == 32);

struct vertex {
    float    p[3];
    float    uv[2], uv2[2];              // bit for bit as in the file
    uint32_t color;                      // as in the file (Direct3D colour: alpha in the top byte)
    int16_t  n[3]; int16_t pad;          // normal, 32767 = 1. The city files have none: computed (faces that meet at less than 40 degrees are smoothed)
};
static_assert(sizeof(vertex) == 40);
// INDICES: uint32_t. Front side: normal = (b - a) x (c - a)

enum part_kind : uint8_t { REGION_MESH, PIECE, BOX, OBJECT, FAR_MESH /* stand-in for a large building, seen from afar */, WATER_MESH };
struct part {
    uint64_t id;                         // the same in every run: from district, kind, mesh name and place. Never an address
    uint32_t name;                       // mesh name
    uint32_t mesh, district;
    uint32_t order;                      // in its district and kind: draw small before large, see README "Order"
    uint8_t  kind, distance_class;       // distance_class: pieces 0..15 (CLASSES). Others 255
    uint16_t group;                      // number in the district (0 = none) -> groups()[district.first_group + group]
    uint32_t owner;                      // objects: number of the object in the district; its parts belong together (lamp post and light), see also LIGHTS. FAR_MESH: index of the district it stands in for. Others NONE
    uint32_t replace[4];                 // materials put in place, see submesh.slot
    float    m[12];                      // 3 rows of 4
    float    lo[3], hi[3];               // in the world
    uint32_t box;                        // kind BOX: index into BOXES
    uint32_t object_flags;               // objects: flags the game starts with, see object_flag
    float    covered;                    // FAR_MESH: see far_box.covered. Others 0
    uint32_t entity;                      // objects: number (name_hash) of the name of the whole object in the game, word +0x10 of the running object. Others 0
};
static_assert(sizeof(part) == 136);

// The object flags that say something about drawing (entity.m_flags of the game). Of the others only the names 0x80 "walkable" and 0x4000 "collision on" are known.
enum object_flag : uint32_t { OF_GRAPHICS = 0x100, OF_VISIBLE = 0x200, OF_CASTS_SHADOW = 0x40000 };

// BOXES: simple houses made of squares of 5 m. Their meshes are complete: made by the rule of the game's code (0x00408A70), one submesh for each surface.
enum box_surface : uint32_t { B_WALL_BLANK, B_CORNER_EDGE, B_PARAPET_INSIDE, B_PARAPET_OUTSIDE, B_COPING, B_ROOF, B_WALL_WINDOWS, B_CORNICE, B_WINDOWS /* only a second picture on 6 */ };
enum box_flags : uint32_t { BF_BLANK_PZ = 1, BF_BLANK_MX = 2, BF_BLANK_MZ = 4, BF_BLANK_PX = 8 /* side (+z, -x, -z, +x) without windows */, BF_COPING = 16, BF_EDGES = 32, BF_PARAPET = 64 };
struct box { uint32_t squares_x, squares_y, squares_z, flags, rows /* squares between two cornices, 0: none */; float size[3]; uint32_t material[9]; };
static_assert(sizeof(box) == 68);

// FAR_BOXES: the plain city behind the real one. A box is drawn while it is farther than world.far_hide from the camera on the ground, or the camera is higher than 300 m.
struct far_box {
    float    center[3], size[3];         // metres, whole edges
    float    m[4];                       // turn: x = m[0] * a + m[1] * b, z = m[2] * a + m[3] * b for the corner (a, b)
    float    color[4];                   // factor on the colour of world.far_wall and far_roof
    float    covered;                    // 0..1: share of its ground plan over which the open city has a surface at least half as high above the box's foot as the box itself
    uint32_t group;                      // the game tests boxes in 79 groups
    uint32_t district;                   // the district (base state) that has most parts within 40 m to 80 m, NONE: none has
};
static_assert(sizeof(far_box) == 68);

enum light_type : uint32_t { POINT, SPOT, DIRECTIONAL };
struct light {                           // LIGHTS: the light sources the city brings along. The game lights figures with them; the city itself has its light in the corner colours
    float    p[3]; uint32_t type;
    float    down[3];                    // DIRECTIONAL: where the light goes
    uint32_t district, owner;            // owner: as in part, so a light finds its lamp
    float    color[4], ambient[4], add[4];
    float    range_near, range_far;      // full strength up to near, none from far on
    float    cone_near, cone_far;        // SPOT; -0.01: not used
    float    contrast, scale[3];
    uint32_t category, light_flags, object_flags, texture;
    uint32_t part;                       // the light burns only while this part is shown: its lamp, or without a lamp the first part of its district
};
static_assert(sizeof(light) == 136);

struct world {                           // WORLD: one entry
    uint32_t water_mesh, water_material; // the game puts the mesh at (camera x, water_height, camera z) in every picture
    uint32_t water_waves, water_glint[4], water_mask;  // TEXTURES. waves: animated. glint: one for each time of day. mask: where there is sea (alpha)
    float    water_height, water_uv;     // uv of the waves = place in the world * water_uv
    float    mask_x0, mask_x1, mask_z0, mask_z1;       // mask: u = (x - x0) / (x1 - x0), v = (z - z0) / (z1 - z0)
    float    water_a[4][4], water_b[4][4], water_spec[4][4];  // by time of day: two colours mixed by the angle of view, colour of the glint
    uint32_t far_wall, far_roof;         // MATERIALS of the far boxes
    float    far_hide, far_mesh_from, far_end;         // metres: 167, 147, 3000
    float    frames_per_second;          // of animated pictures: 30
};
static_assert(sizeof(world) == 272);

// ITEMS: what is to be drawn, one row for one draw: a submesh of a part, or some triangles of it. All parts, also those of other states and interiors: use the state of the part.
// Order: solid, with holes, blended. The first two by place, the blended ones by district and in the order of the game.
// A fixed winner where surfaces lie in one plane (made once, see src/order.h; without it rounding decides anew in every picture):
//   rank 0 stays exactly where it is, marks and shadows of the game lie on it. Rank N: N * 4 mm against dir and N steps of depth behind.
//   layer 1..3 (dirt, posters; depth bias of the game): 1.5 mm * layer along dir, less 0.5 mm * rank (at most 1.2 mm), and nearer by its bias.
//   Rows without I_TWO_SIDED are shown from the front only (the game culls them): their back often lies in one plane with a picture that faces the other way.
// A row that is moved either has I_BY_NORMAL (checked: each corner moves along its own normal, dir is 0, 0) or holds triangles of one direction only and moves along dir.
enum item_flags : uint16_t { I_MIRRORED = 1, I_TWO_SIDED = 2, I_ONE_SIDE = 4 /* two sided for the game, but something else shows on the back of it: show it from its front only */, I_HOLES = 8, I_BLENDED = 16, I_START_HIDDEN = 32, I_BY_NORMAL = 64 /* moved row of several directions: the normal of every corner is the normal of its face here, move along that one */,
    I_LIFT = 128 /* two sided, its back partly in one plane with the front of another: 1.5 mm along dir (or by normal), and one step of depth nearer for who sees its front, one step farther for who sees its back. Only with rank 0, layer 0 */ };
struct item {
    uint32_t part;                       // matrix and state
    uint32_t object;                     // one number for each placed thing (the first of its parts)
    uint32_t district, submesh, material;// material: already material_of()
    uint32_t first_index, index_count, first_vertex;
    float    center[3], radius;          // in the world, of these triangles
    int16_t  dir[2];                     // direction of the face in the world, octahedral, 32767 = 1
    uint8_t  rank, layer;
    uint16_t flags;
    uint32_t reserved[2];
};
static_assert(sizeof(item) == 64);

struct view {
    const uint8_t* base = nullptr;
    const header& head() const { return *reinterpret_cast<const header*>(base); }
    bool open(const void* p, uint64_t size)
    {
        base = static_cast<const uint8_t*>(p);
        if (size < sizeof(header) || memcmp(base, MAGIC, 8) || head().version != VERSION || head().header_size != sizeof(header) || head().file_size != size) return false;
        static constexpr uint32_t S[TABLES] = {1, sizeof(district), sizeof(group), sizeof(material), sizeof(texture), 4, sizeof(mesh), sizeof(submesh), sizeof(vertex), 4, sizeof(part), sizeof(box), 4, sizeof(pack), sizeof(far_box), sizeof(light), sizeof(world), sizeof(item)};
        for (uint32_t i = 0; i < TABLES; ++i) if (head().t[i].stride != S[i] || head().t[i].offset % 64 || head().t[i].offset + (uint64_t)head().t[i].count * S[i] > size) return false;
        return true;
    }
    template <class T> const T* at(table_id i) const { return reinterpret_cast<const T*>(base + head().t[i].offset); }
    uint32_t count(table_id i) const { return head().t[i].count; }
    const char* text(uint32_t name) const { return reinterpret_cast<const char*>(base) + head().t[STRINGS].offset + name; }
    const district* districts() const { return at<district>(DISTRICTS); }
    const group*    groups() const { return at<group>(GROUPS); }
    const material* materials() const { return at<material>(MATERIALS); }
    const texture*  textures() const { return at<texture>(TEXTURES); }
    const uint32_t* frames() const { return at<uint32_t>(FRAMES); }
    const mesh*     meshes() const { return at<mesh>(MESHES); }
    const submesh*  submeshes() const { return at<submesh>(SUBMESHES); }
    const vertex*   vertices() const { return at<vertex>(VERTICES); }
    const uint32_t* indices() const { return at<uint32_t>(INDICES); }
    const part*     parts() const { return at<part>(PARTS); }
    const box*      boxes() const { return at<box>(BOXES); }
    const float*    classes() const { return at<float>(CLASSES); }
    const pack*     packs() const { return at<pack>(PACKS); }
    // false: the game keeps this object invisible at the start (bodies that only collide, damaged things that a mission shows later)
    bool shown(const part& p) const { return p.kind != OBJECT || (p.object_flags & (OF_GRAPHICS | OF_VISIBLE)) == (OF_GRAPHICS | OF_VISIBLE); }
    const far_box*  far_boxes() const { return at<far_box>(FAR_BOXES); }
    const light*    lights() const { return at<light>(LIGHTS); }
    const item*     items() const { return at<item>(ITEMS); }
    const world&    whole() const { return *at<world>(WORLD); }
    uint32_t material_of(const part& p, const submesh& s) const
    {
        if (s.slot < 4) return p.replace[s.slot] != NONE ? p.replace[s.slot] : s.material;
        return s.slot >= BOX_SLOT && s.slot != NONE ? boxes()[p.box].material[s.slot - BOX_SLOT] : s.material;
    }
    // second picture of a surface: windows behind a facade, dirt, gloss
    uint32_t second_of(const part& p, const submesh& s) const
    {
        const uint32_t m = s.flags & S_WINDOWS ? boxes()[p.box].material[B_WINDOWS] : material_of(p, s);
        return m == NONE ? NONE : s.flags & S_WINDOWS ? materials()[m].texture : materials()[m].texture2;
    }
};

}  // namespace city_store
