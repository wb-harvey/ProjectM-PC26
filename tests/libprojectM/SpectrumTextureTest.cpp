#include <gtest/gtest.h>

#include <MilkdropPreset/SpectrumTexture.hpp>

using libprojectM::MilkdropPreset::SpectrumTexture;

TEST(SpectrumTexture, SilenceStaysAtZero)
{
    SpectrumTexture::Spectrum spectrum{};
    SpectrumTexture::Spectrum values{};
    SpectrumTexture::Smooth(spectrum, 0.5f, 0.7f, 1.0f / 60.0f, values);
    for (auto const value : values)
    {
        EXPECT_FLOAT_EQ(value, 0.0f);
    }
}

TEST(SpectrumTexture, PeaksStayThenFall)
{
    SpectrumTexture::Spectrum values{};
    SpectrumTexture::Spectrum peaks{};
    SpectrumTexture::Spectrum ages{};
    values[100] = 0.8f;
    SpectrumTexture::HoldPeaks(values, 0.5f, 0.75f, 0.1f, peaks, ages);
    EXPECT_FLOAT_EQ(peaks[100], 0.8f);

    values[100] = 0.1f;
    for (int i = 0; i < 7; i++)
    {
        SpectrumTexture::HoldPeaks(values, 0.5f, 0.75f, 0.1f, peaks, ages);
    }
    EXPECT_FLOAT_EQ(peaks[100], 0.8f);

    SpectrumTexture::HoldPeaks(values, 0.5f, 0.75f, 0.1f, peaks, ages);
    EXPECT_TRUE(peaks[100] < 0.8f && peaks[100] > 0.5f);
    for (int i = 0; i < 50; i++)
    {
        SpectrumTexture::HoldPeaks(values, 0.5f, 0.75f, 0.1f, peaks, ages);
    }
    EXPECT_FLOAT_EQ(peaks[100], 0.1f);
}

TEST(SpectrumTexture, AttackAndDecay)
{
    SpectrumTexture::Spectrum spectrum{};
    spectrum[100] = 1.0f;

    SpectrumTexture::Spectrum values{};
    SpectrumTexture::Smooth(spectrum, 0.0f, 0.7f, 1.0f / 60.0f, values);
    EXPECT_NEAR(values[100], 0.5f, 0.001f);

    // With an attack of 1, the bars rise at once.
    values.fill(0.0f);
    SpectrumTexture::Smooth(spectrum, 1.0f, 0.7f, 1.0f / 60.0f, values);
    EXPECT_FLOAT_EQ(values[100], 1.0f);
    EXPECT_FLOAT_EQ(values[101], 0.0f);

    // The speed does not depend on the frame rate.
    for (int const fps : {30, 60, 144})
    {
        values.fill(1.0f);
        spectrum.fill(0.0f);
        for (int i = 0; i < fps; i++)
        {
            SpectrumTexture::Smooth(spectrum, 0.5f, 0.9f, 1.0f / static_cast<float>(fps), values);
        }
        EXPECT_NEAR(values[100], 0.1526f, 0.001f);
    }

    // With a decay of 1, they stay.
    values.fill(1.0f);
    SpectrumTexture::Smooth(spectrum, 0.5f, 1.0f, 1.0f / 60.0f, values);
    EXPECT_FLOAT_EQ(values[100], 1.0f);
}
