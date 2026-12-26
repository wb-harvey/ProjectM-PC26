#include <gtest/gtest.h>

#include <MilkdropPreset/BlendPattern.hpp>

#include <string>
#include <vector>

using libprojectM::MilkdropPreset::BlendPattern;
using libprojectM::MilkdropPreset::BlendSettings;

namespace {

const std::vector<std::string> allPatterns{
    "zoom", "side", "vertical", "horizontal", "curtain", "cercle", "square", "snail", "snail2", "snail3",
    "triangle", "donuts", "corner", "patches", "checkerboard", "bubbles", "stars", "stars2", "clock", "nuclear",
    "arrow", "cisor", "wave", "linesvertical", "lineshorizontal", "cross", "cross2", "plasma", "plasma2", "plasma3"};

auto Settings(const std::string& pattern, float progress) -> BlendSettings
{
    BlendSettings settings;
    settings.pattern = pattern;
    settings.progress = progress;
    settings.random = {{0.3f, 0.6f, 0.2f, 0.9f, 0.4f}};
    return settings;
}

} // namespace

TEST(BlendPattern, WeightsAreValid)
{
    for (const auto& pattern : allPatterns)
    {
        for (float const progress : {0.0f, 0.25f, 0.5f, 1.0f})
        {
            auto const weights = BlendPattern::Weights(Settings(pattern, progress), 48, 36, 1.0, 0.5625);
            ASSERT_EQ(weights.size(), static_cast<size_t>(49 * 37));
            for (auto const weight : weights)
            {
                // Also false for NaN.
                ASSERT_TRUE(weight >= 0.0f && weight <= 1.0f);
            }
        }
    }
}

TEST(BlendPattern, AllPatternsAreDifferent)
{
    std::vector<std::vector<float>> results;
    for (const auto& pattern : allPatterns)
    {
        auto const weights = BlendPattern::Weights(Settings(pattern, 0.4f), 48, 36, 1.0, 0.5625);
        for (const auto& other : results)
        {
            EXPECT_TRUE(weights != other);
        }
        results.push_back(weights);
    }
}

TEST(BlendPattern, ZoomIsAnEvenMix)
{
    for (auto const weight : BlendPattern::Weights(Settings("zoom", 0.25f), 8, 6, 1.0, 1.0))
    {
        EXPECT_FLOAT_EQ(weight, 0.25f);
    }
}

TEST(BlendPattern, UnknownPatternIsAnEvenMix)
{
    EXPECT_TRUE(BlendPattern::Weights(Settings("unknown", 0.7f), 8, 6, 1.0, 1.0) ==
                BlendPattern::Weights(Settings("zoom", 0.7f), 8, 6, 1.0, 1.0));
}

TEST(BlendPattern, CircleDirection)
{
    // The weights grow from the center to the corners, or the other way round.
    auto settings = Settings("cercle", 0.5f);
    auto weights = BlendPattern::Weights(settings, 48, 36, 1.0, 1.0);
    EXPECT_FLOAT_EQ(weights[18 * 49 + 24], 0.0f);
    EXPECT_FLOAT_EQ(weights[0], 1.0f);

    settings.direction = -1;
    weights = BlendPattern::Weights(settings, 48, 36, 1.0, 1.0);
    EXPECT_FLOAT_EQ(weights[18 * 49 + 24], 1.0f);
    EXPECT_FLOAT_EQ(weights[0], 0.0f);
}

TEST(BlendPattern, PlasmaIsRepeatable)
{
    EXPECT_TRUE(BlendPattern::Weights(Settings("plasma", 0.5f), 48, 36, 1.0, 1.0) ==
                BlendPattern::Weights(Settings("plasma", 0.5f), 48, 36, 1.0, 1.0));
}
