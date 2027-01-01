#include "ai_cover_marker.h"

#include "common.h"

VALIDATE_SIZE(ai_cover_marker, 0x78u);

#if !STANDALONE_SYSTEM

simple_list<ai_cover_marker *> &ai_cover_marker::all_cover_markers = var<simple_list<ai_cover_marker *>>(0x0095ACB8);

#else

simple_list<ai_cover_marker *> &ai_cover_marker::all_cover_markers = []() -> auto & {
    static simple_list<ai_cover_marker *> g_all_cover_markers{};
    return g_all_cover_markers;
}();

#endif


//@unchecked
//0x004FA8A0
ai_cover_marker::ai_cover_marker(const string_hash &a2, int a3) : marker(a2, a3)
{
    TRACE("ai_cover_marker::ai_cover_marker");

    this->m_vtbl = 0x00884BB0;

    all_cover_markers.push_back(this);
    this->field_74 = {0};
}
