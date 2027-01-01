#pragma once

#include "ai_param_types.h"
#include "float.hpp"
#include "mash.h"
#include "mvector.h"
#include "string_hash.h"
#include "variance_variable.h"
#include "vector3d.h"

#include <variant>

struct entity_base_vhandle;
struct from_mash_in_place_constructor;

namespace ai {

struct param_block {
    struct param_data {
    private:
        union U {
            int i;
            float f;
            string_hash hash;
            char *str;
            vector3d *vec3;
            variance_variable<float> *float_variance;
            entity_base_vhandle *ent;
            void *ptr;
        } m_union = {};
        param_types my_type;
        string_hash m_name;

    public:
        param_data();

        param_data(from_mash_in_place_constructor *a2);

        ~param_data();

        void operator delete(void *ptr, size_t size);

        void initialize(mash::allocation_scope a2);

        void finalize(mash::allocation_scope);

        void destruct_mashed_class();

        string_hash get_name() const
        {
            return m_name;
        }

        void custom_unmash(mash_info_struct *a2, void *a3);

        void unmash(mash_info_struct *a1, void *a3);

        int get_data_int();

        float get_data_float() const;

        string_hash get_data_hash() const;

        const char *get_data_fixedstring() const;

        vector3d *get_data_vector3d() const;

        variance_variable<float> *get_data_float_variance() const;

        void *get_data_pointer() const;

        int get_data_type() const
        {
            return this->my_type;
        }

        void set_data_float(float a2);

        void set_data_float_variance(const variance_variable<float> &a2);

        void set_data_vector3d(const vector3d &a2);

        void set_data_entity(entity_base_vhandle &a2);

        void set_data_fixedstring(char *);

        void set_data_pointer(void *a2);

        bool deep_compare(const param_block::param_data *a2) const;
    };

    struct param_data_array {
        mVector<param_block::param_data> field_0;
        param_block::param_data *field_14;

        param_data_array(from_mash_in_place_constructor *);

        ~param_data_array();

        void initialize(mash::allocation_scope);

        void destruct_mashed_class();

        void finalize(mash::allocation_scope)
        {
            this->field_14 = nullptr;
        }

        param_data *common_find_data(string_hash a2);

        void unmash(mash_info_struct *, void *);
    };

    int field_0;
    param_data_array *param_array;
    bool field_8;
    char pad[3];

    param_block();

    param_block(from_mash_in_place_constructor *a2);

    ~param_block();

    void finalize(mash::allocation_scope a3);

    void copy_from_pb_override(const param_block &a1);

    void unmash(mash_info_struct *a1, void *a3);

    void add_param(string_hash a2, param_types a3, const void *a4, string_hash a5);

    bool does_parameter_exist(string_hash a2) const;

    bool does_parameter_match(const param_block::param_data *a2) const;

    void destruct_mashed_class();

    int get_parameter_data_type(string_hash a2) const;

    string_hash get_pb_hash(string_hash a3) const;

    variance_variable<float> *get_pb_float_variance(string_hash a2);

    vector3d *get_pb_vector3d(string_hash a2);

    const char *get_pb_fixedstring(string_hash a2) const;

    void set_pb_fixedstring(string_hash a2, const char *a3, bool a4);

    void set_pb_int(string_hash a2, int a3, bool a4);

    void set_pb_float(string_hash a2, Float a3, bool a4);

    float get_pb_float(string_hash a2);

    int get_pb_int(string_hash a2);

    int get_optional_pb_int(string_hash a2, const int &a3, bool *a4) const;

    float get_optional_pb_float(string_hash a2, const float &a3, bool *a4) const;

    const char *get_optional_pb_fixedstring(string_hash a2, const char *a3, bool *a4) const;
};
}  // namespace ai

extern void param_block_patch();
