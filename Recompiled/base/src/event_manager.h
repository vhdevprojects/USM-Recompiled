#pragma once

#include "entity_base_vhandle.h"
#include "string_hash.h"

#include <vector.hpp>

struct event;
class event_recipient_entry;
struct event_callback;
struct event_type;
struct script_executable;

namespace event_manager {
extern void create_inst();

extern void clear();

extern bool callback_exists(int id);

extern void delete_inst();

extern event_type *get_event_type(string_hash a1);

extern string_hash register_script_event_type(const char *a2, const char **a3);

extern event_type *register_event_type(string_hash, bool);

extern bool does_script_have_callbacks(const script_executable *a1);

extern void raise_event(string_hash a1, entity_base_vhandle a2);

extern void raise_event(event *event_to_raise, entity_base_vhandle a2);

extern void garbage_collect();

extern void clear_script_callbacks(entity_base_vhandle a1, script_executable *a2);

extern event_recipient_entry *create_event_recipient(string_hash arg0, entity_base_vhandle a2);

extern int add_callback(string_hash a1, entity_base_vhandle a2, void (*cb)(event *, entity_base_vhandle, void *),
                        void *a4, bool a5);

extern void remove_callback(unsigned int a1, string_hash a2, entity_base_vhandle a3);

extern int add_default_callback(string_hash hash_id, void (*a2)(event *, entity_base_vhandle, void *), void *a3,
                                bool a4);

extern int &garbage_index;

extern _std::vector<event_type *> &event_types;

}  // namespace event_manager

extern void process_event_callbacks(event *a1, entity_base_vhandle a2, _std::list<event_callback *> *the_callback_list);

extern void event_manager_patch();
