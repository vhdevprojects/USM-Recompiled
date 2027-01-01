#include "collision_geometry.h"

#include "actor.h"
#include "common.h"
#include "vtbl.h"

VALIDATE_SIZE(collision_geometry, 0x10);

//0x00519580
collision_geometry::collision_geometry()
{
    this->field_8 = false;
    this->field_9 = false;
    this->field_8 = false;
    this->field_9 = true;
    this->field_C = 2;
}

void collision_geometry::finalize(bool a2)
{
    void(__fastcall * func)(void *, void *edx, bool) = CAST(func, get_vfunc(m_vtbl, 0x0));
    func(this, nullptr, a2);
}

//0x005195C0
void collision_geometry::xform(const po &)
{
    this->field_8 = true;
}

void collision_geometry::split_xform(const po &, const po &, const po &, int, int)
{
    ;
}

void collision_geometry::split_xform(const po &, const po &, int)
{
    ;
}

//0x00501FF0
float collision_geometry::get_colgeom_radius()
{
    return this->owner->get_colgeom_radius();
}

//0x00560370
vector3d collision_geometry::get_local_space_bounding_sphere_center()
{
    if constexpr (1) {
        void(__fastcall * func)(collision_geometry *, void *, vector3d *) = CAST(func, get_vfunc(m_vtbl, 0x18));

        vector3d out;
        func(this, nullptr, &out);

        return out;

    } else {
        return vector3d{0, 0, 0};
    }
}

float collision_geometry::get_bounding_sphere_radius()
{
    return 0.0;
}

float collision_geometry::get_core_radius()
{
    return 0.0;
}

//0x005090B0
const vector3d &collision_geometry::get_abs_position() const
{
    assert(owner != nullptr);

    return this->owner->get_abs_position();
}

//0x00502000
vector3d *collision_geometry::get_pivot()
{
    static vector3d ZEROVEC{0, 0, 0};

    return &ZEROVEC;
}

int collision_geometry::get_type()
{
    int(__fastcall * func)(collision_geometry *) = CAST(func, get_vfunc(m_vtbl, 0x2C));

    return func(this);
}

//0x004ACEF0
bool collision_geometry::is_pivot_valid()
{
    return false;
}

//0x005195D0
void collision_geometry::un_mash(generic_mash_header *, void *, generic_mash_data_ptrs *)
{
    this->owner = nullptr;
}

//0x00502010
bool collision_geometry::is_dynamic()
{
    return this->field_9;
}
