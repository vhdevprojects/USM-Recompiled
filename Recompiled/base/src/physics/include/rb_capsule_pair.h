#pragma once

struct rigid_body_sphere_list;

struct rb_capsule_pair {
    rigid_body_sphere_list *field_0;
    rigid_body_sphere_list *field_4;

    void do_test();
};
