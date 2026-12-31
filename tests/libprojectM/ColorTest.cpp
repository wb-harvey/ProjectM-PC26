#include <Renderer/Color.hpp>

#include <gtest/gtest.h>

#include <limits>

using libprojectM::Renderer::Color;

TEST(Color, ToByteStepsCutsDown)
{
    EXPECT_FLOAT_EQ(Color::ToByteSteps(0.0), 0.0f);
    EXPECT_FLOAT_EQ(Color::ToByteSteps(1.0), 1.0f);
    EXPECT_FLOAT_EQ(Color::ToByteSteps(0.01), 2.0f / 255.0f);
    EXPECT_FLOAT_EQ(Color::ToByteSteps(0.5), 127.0f / 255.0f);
}

TEST(Color, ToByteStepsWrapsAround)
{
    EXPECT_FLOAT_EQ(Color::ToByteSteps(1.5), 126.0f / 255.0f);
    EXPECT_FLOAT_EQ(Color::ToByteSteps(-0.5), 129.0f / 255.0f);
}

TEST(Color, ToByteStepsIgnoresInvalidValues)
{
    EXPECT_FLOAT_EQ(Color::ToByteSteps(1.0e30), 0.0f);
    EXPECT_FLOAT_EQ(Color::ToByteSteps(std::numeric_limits<double>::infinity()), 0.0f);
    EXPECT_FLOAT_EQ(Color::ToByteSteps(std::numeric_limits<double>::quiet_NaN()), 0.0f);
}
