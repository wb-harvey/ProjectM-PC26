#include <Waveforms/WaveformMath.hpp>

#include <gtest/gtest.h>

using libprojectM::MilkdropPreset::Waveforms::WaveformMath;

TEST(WaveformMath, PointsAreLimitedToAThirdOfTheWidth)
{
    EXPECT_EQ(WaveformMath::LimitSamples(480, 1920), 480);
    EXPECT_EQ(WaveformMath::LimitSamples(480, 1440), 480);
    EXPECT_EQ(WaveformMath::LimitSamples(480, 800), 266);
    EXPECT_EQ(WaveformMath::LimitSamples(240, 800), 240);
    EXPECT_EQ(WaveformMath::LimitSamples(240, 600), 200);
    EXPECT_EQ(WaveformMath::LimitSamples(480, 1), 2);
}
