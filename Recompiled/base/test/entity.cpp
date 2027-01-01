#include <gtest/gtest.h>

#include <entity.h>
#include <entity_handle_manager.h>
#include <oldmath_po.h>

TEST(Entity, Construct)
{
    entity_handle_manager::create_inst();

    {
        const string_hash hero_hash(to_hash("hero"));

        uint32_t flags{};
        entity ent{hero_hash, flags};

        EXPECT_EQ(ent.get_id(), hero_hash);
    }

    entity_handle_manager::delete_inst();
}
