#include "ai_tentacle_web_curly.h"

#include "ai_tentacle_info.h"
#include "common.h"
#include "func_wrapper.h"
#include "memory.h"

VALIDATE_SIZE(ai_tentacle_web_curly, 0x54);

//0x00483DE0
ai_tentacle_web_curly::ai_tentacle_web_curly(ai_tentacle_info *a2) : ai_tentacle_dangle(a2)
{
    if constexpr (1) {
        this->m_vtbl = 0x0087F1A4;
        this->field_24 = 0;
        this->field_2C = {};
    } else {
        THISCALL(0x00483DE0, this, a2);
    }
}

//original: operator new at 0x00487AB7, operator delete at 0x00490460 (not the slab allocator)
void *ai_tentacle_web_curly::operator new(size_t size)
{
    return ::operator new(size);
}

void ai_tentacle_web_curly::operator delete(void *ptr, size_t)
{
    ::operator delete(ptr);
}

void ai_tentacle_web_curly::reset_curl()
{
    this->field_50 = -1;
}

//0x00487470
void ai_tentacle_web_curly::setup(vhandle_type<actor> a2, entity_base *a3)
{
    THISCALL(0x00487470, this, a2, a3);
}
