// Battle damage on the worn costume (cast: damage.cpp gives the numbers). Same rules as torn(), metal() and ps_symbiote_torn() of the mod, on the refined pictures.
// Pictures: distance to the edge of the openings of level 1 to 3 (BC4, .5 = edge, 1 = .04 m), when a point opens (grow.rgb) and noise along the edge (grow.a), skin below, what lies on top (r kind, g cover, b when, a shade)
struct Torn { vec4 body,head,how,how2,mass,massHead,gloss,line; ivec4 pic[6]; uint spotAt,restAt,part,pad; UintBuf spots; uvec2 pad2; };
// body: how far the openings of level 1..3 are, w closing. head: the same, w level at which the face shows. how: HeadFrom, HeadSide, width of the swollen lip, body 0..3 as time runs. how2: head 0..3, kind (1 cloth 2 mixed 3 armour 4 living), helmet, seconds
layout(buffer_reference,scalar) readonly buffer TornBuf { Torn d[]; };
#define TORN F.torn.d
#define SKIN_L vec3(.910,.635,.500) // those of the mod, without the darkening of its material (.71): the tone of Peter himself
#define SKIN_D vec3(.620,.402,.331)
#define SKIN_S vec3(.402,.219,.212)
#define SKIN_P vec3(.180,.080,.085)
#define SKIN_W vec3(.508,.247,.204)
