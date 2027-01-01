#include "traffic_signal_mgr.h"

#include "func_wrapper.h"

simple_timer &traffic_signal_mgr::m_state_timer = var<simple_timer>(0x0095CAA0);

traffic_signal_mgr::traffic_signal_mgr() {}

//0x005565F0
void traffic_signal_mgr::frame_advance(Float a1)
{
    m_state_timer -= a1;

    if (m_state_timer.get_time() <= 0.0) {
        switch_to_next_state();
    }
}

//0x005528D0
void traffic_signal_mgr::switch_to_next_state()
{
    CDECL_CALL(0x005528D0);
}

//0x0054E140
void traffic_signal_mgr::add_traffic_light(entity *a1, bool a2)
{
    void (*func)(entity *, bool) = CAST(func, 0x0054E140);
    func(a1, a2);
}
