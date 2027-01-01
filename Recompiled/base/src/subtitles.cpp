#include "subtitles.h"

#include "func_wrapper.h"

//0x005BC680
void subtitles_init()
{
    CDECL_CALL(0x005BC680);
}

//0x005BC830
void subtitles_kill()
{
    CDECL_CALL(0x005BC830);
}
