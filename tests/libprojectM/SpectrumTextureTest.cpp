#include <gtest/gtest.h>

#include <MilkdropPreset/SpectrumTexture.hpp>

using libprojectM::MilkdropPreset::SpectrumTexture;

TEST(SpectrumTexture, SilenceStaysAtZero)
{
    SpectrumTexture::Spectrum spectrum{};
    SpectrumTexture::Spectrum values{};
    SpectrumTexture::Smooth(spectrum, 0.5f, 0.7f, values);
    for (auto const value : values)
    {
        EXPECT_FLOAT_EQ(value, 0.0f);
    }
}

TEST(SpectrumTexture, RelativeToLoudest)
{
    SpectrumTexture::Spectrum spectrum{};
    spectrum[100] = 50.0f;
    spectrum[200] = 25.0f;
    spectrum[300] = 5.0f;

    // With an attack of 1, the bars rise at once.
    SpectrumTexture::Spectrum values{};
    SpectrumTexture::Smooth(spectrum, 1.0f, 0.7f, values);
    EXPECT_FLOAT_EQ(values[100], 1.0f);
    EXPECT_FLOAT_EQ(values[200], 0.25f);
    EXPECT_FLOAT_EQ(values[300], 0.0f);
    EXPECT_TRUE(values[101] > values[102]);
}

TEST(SpectrumTexture, AttackAndDecay)
{
    SpectrumTexture::Spectrum spectrum{};
    spectrum[100] = 1.0f;

    SpectrumTexture::Spectrum values{};
    SpectrumTexture::Smooth(spectrum, 0.0f, 0.0f, values);
    EXPECT_FLOAT_EQ(values[100], 0.5f);

    values.fill(0.0f);
    values[100] = 1.0f;
    spectrum.fill(0.0f);
    SpectrumTexture::Smooth(spectrum, 0.0f, 0.0f, values);
    EXPECT_FLOAT_EQ(values[100], 0.9f);
}
