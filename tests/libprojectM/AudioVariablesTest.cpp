#include <gtest/gtest.h>

#include <MilkdropPreset/AudioVariables.hpp>

using libprojectM::MilkdropPreset::AudioVariables;
namespace Audio = libprojectM::Audio;

TEST(AudioVariables, ReadingIsNoAssignment)
{
    EXPECT_TRUE(AudioVariables::FindAssigned("x = beat_phase; y = if(band1 == 2, voice, onset*2);").none());
    EXPECT_TRUE(AudioVariables::FindAssigned("myband1 = 1; band1x = 2; band9 = 3;").none());
    EXPECT_TRUE(AudioVariables::FindAssigned("").none());
}

TEST(AudioVariables, FindsAssignments)
{
    auto const names = AudioVariables::FindAssigned("band1=1; Band3 = 2; voice += 1; daw_sig_den *= 2;");
    EXPECT_EQ(static_cast<int>(names.count()), 4);
    EXPECT_TRUE(names[Audio::Band1]);
    EXPECT_TRUE(names[Audio::Band1 + 2]);
    EXPECT_TRUE(names[Audio::Voice]);
    EXPECT_TRUE(names[Audio::DawSignatureDenominator]);
}
