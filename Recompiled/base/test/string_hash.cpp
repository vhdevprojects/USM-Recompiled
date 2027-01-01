#include <gtest/gtest.h>

#include <os_developer_options.h>
#include <string_hash_dictionary.h>

TEST(StringHash, Construct)
{
    string_hash hash{};
    EXPECT_EQ(0, hash.source_hash_code);
}

#ifdef SETUP_STANDALONE_SYSTEM

TEST(StringHash, ConstructWithString)
{
    os_developer_options::os_developer_init();

    g_platform = NL_PLATFORM_PC;

    string_hash_dictionary::create_inst();

    string_hash hash{"ultimate_spiderman"};
    EXPECT_TRUE(hash.source_hash_code != 0);
}

#endif

TEST(StringHash, Check)
{
    const std::string strings[] = {"Fakeroot Entropy Compressed",
                                   "TorsoHead OneNeck Entropy Compressed",
                                   "TorsoHead TwoNeck Entropy Compressed",
                                   "Legs&Feet Entropy Compressed",
                                   "Legs&Feet IK Entropy Compressed",
                                   "Arms&Hands Entropy Compressed",
                                   "Arm&Hands IK Entropy Compressed",
                                   "UpLeftTent_1",
                                   "UpRightTent_1",
                                   "LowLeftTent_1",
                                   "LowRightTent_1",
                                   "Tongue_1'",
                                   "Tentacles Compressed",
                                   "Five Finger Top 2 Knuckle Curl Entropy Compressed",
                                   "Five Finger Individual Finger Curl Entropy Compressed",
                                   "Five Finger Reduced-size Angular Entropy Compressed",
                                   "Five Finger Full-Rotational Entropy Compressed"};

    for (auto str : strings) {
        printf("0x%08X\n", int(to_hash(str.c_str())));
    }

    EXPECT_EQ(0x70EA5DF2, to_hash("TorsoHead OneNeck Entropy Compressed"));
}
