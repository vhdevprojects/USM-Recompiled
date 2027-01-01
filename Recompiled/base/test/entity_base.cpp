#include <gtest/gtest.h>

#include <entity_base.h>
#include <entity_handle_manager.h>
#include <oldmath_po.h>

TEST(EntityBase, Construct)
{
    entity_handle_manager::create_inst();

    {
        const string_hash hero_hash(to_hash("hero"));

        uint32_t flags{};
        bool a4{};
        entity_base parent{hero_hash, flags, a4};

        EXPECT_EQ(parent.get_id(), hero_hash);
    }

    entity_handle_manager::delete_inst();
}

TEST(EntityBase, GetRelPo)
{
    entity_handle_manager::create_inst();

    {
        const string_hash hero_hash(to_hash("hero"));

        uint32_t flags{};
        bool a4{};
        entity_base parent{hero_hash, flags, a4};

        EXPECT_EQ(parent.get_id(), hero_hash);

        *parent.my_rel_po = po{};
    }

    entity_handle_manager::delete_inst();
}

TEST(EntityBase, GetAbsPo)
{
    entity_handle_manager::create_inst();

    {
        const string_hash parent_hash(to_hash("parent"));
        const string_hash child_hash(to_hash("child"));

        uint32_t flags{};
        bool a4{};
        entity_base parent{parent_hash, flags, a4};
        entity_base child{child_hash, flags, a4};

        parent.my_rel_po->set_position(vector3d{10.0f, 0.0f, 0.0f});
        child.my_rel_po->set_position(vector3d{0.0f, 5.0f, 0.0f});

        EXPECT_EQ(parent.get_abs_po().get_position(), vector3d(10.0f, 0.0f, 0.0f));
        EXPECT_EQ(child.get_abs_po().get_position(), vector3d(0.0f, 5.0f, 0.0f));

        child.set_parent(&parent);

        EXPECT_EQ(child.get_parent(), &parent);
        EXPECT_EQ(parent.get_first_child(), &child);
        EXPECT_EQ(child.get_abs_po().get_position(), vector3d(10.0f, 5.0f, 0.0f));
    }

    entity_handle_manager::delete_inst();
}
