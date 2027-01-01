#pragma once

#include "string_hash_entry.h"

#include "os_file.h"

template <typename T>
struct mAvlTree;

struct ghetto_mash_file_header;

namespace string_hash_dictionary {

extern mAvlTree<string_hash_entry> *&entries;
extern mAvlTree<string_hash_entry> *&prereg_entries;

extern const char *&default_dictionary_filename;
extern const char *&dictionary_extension;

extern const char *&file_header_identifier_string;

extern ghetto_mash_file_header *&header;

extern uint8_t *&mash_image_buffer;

extern const char *&textfile_extension;

extern const char *&hard_log_filename;

extern os_file &_hard_log;

extern bool &is_setup;

//0x0053DE30
#ifdef TEST_CASE
[[nodiscard]] extern string_hash register_string(const char *str);
#else
extern string_hash register_string(const char *str);
#endif

extern bool is_loaded();

extern bool exists(uint32_t a1);

extern const char *lookup_string(string_hash a1);

extern bool register_in_tree(mAvlTree<string_hash_entry> *a1, const char *str, const string_hash &a3);

extern void create_inst();

extern void delete_inst();

extern void clear();

extern void save_dictionary(const char *a1);

extern bool read(const char *a1);

extern void load_dictionary(const char *a1);

extern void hard_log_string(const char *a1, const string_hash &a2);

extern mString figure_out_filename(const char *a2, const char *dict_filename, const char *dict_ext);

extern void create_new_dictionary();

extern void write_text(const char *a1);
}  // namespace string_hash_dictionary

void string_hash_dictionary_patch();
