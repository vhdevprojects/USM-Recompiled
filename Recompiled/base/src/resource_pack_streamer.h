#pragma once

#include "fixedstring.h"
#include "resource_key.h"
#include "resource_pack_location.h"
#include "resource_pack_slot.h"
#include "resource_pack_token.h"

#include <nfl/src/nfl_system.h>

#include <list.hpp>
#include <vector.hpp>

#ifdef TEST_CASE
#include <list>
#endif

struct limited_timer;
struct resource_pack_token;

struct resource_pack_queue_entry {
    fixedstring<8> field_0;
    int field_20;
    bool (*m_callback)(resource_pack_slot::callback_enum, resource_pack_streamer *, resource_pack_slot *,
                       limited_timer *);
    resource_pack_token field_28;

    resource_pack_queue_entry();
};

class resource_pack_streamer {
    bool active;
    bool currently_streaming;

    _std::vector<resource_pack_slot *> *pack_slots;
    resource_key field_8;
    resource_pack_slot *curr_slot;
    int m_slot_index;
    resource_pack_location curr_loc;
    int field_68;

    _std::list<resource_pack_queue_entry> field_6C;

private:
    uint8_t *field_78;
    float field_7C;
    int m_data_size;
    nflRequestID curr_stream_request_id;
    nflRequestID field_88;
    nflFileID curr_file_id;

public:
    resource_pack_streamer();

    ~resource_pack_streamer();

    void init(resource_partition *a2, _std::vector<resource_pack_slot *> *slots);

    auto *get_pack_slots()
    {
        return this->pack_slots;
    }

    bool is_active() const
    {
        return active;
    }

    bool is_disk_idle() const;

    bool is_idle() const;

    void clear();

    bool can_cancel_load(int a2) const;

    void cancel_load(int a2);

    void load_internal(const char *a2, int which_slot_idx,
                       bool (*cb)(resource_pack_slot::callback_enum, resource_pack_streamer *, resource_pack_slot *,
                                  limited_timer *),
                       const resource_pack_token &token);

    void flush(void (*a2)(void));

    void flush(void (*a2)(void), Float a3);

    void frame_advance(Float a2, limited_timer *a3);

    void frame_advance_streaming(Float a2);

    void unload_all();

    void load(const char *a2, int which_slot_idx,
              bool (*cb)(resource_pack_slot::callback_enum, resource_pack_streamer *, resource_pack_slot *,
                         limited_timer *),
              const resource_pack_token *a5);

    void frame_advance_idle(Float a2);

    void unload(resource_pack_slot *s);

    void unload(int which_slot_idx);

    void unload_internal(int which_slot_idx);

    void set_active(bool a2);

    bool all_slots_idle() const;

    void finish_data_read();

    static void stream_request_callback(nflRequestState a1, nflRequestID a2, resource_pack_streamer *which_streamer);
};

extern void resource_pack_streamer_patch();
