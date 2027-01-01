#include <MilkdropPreset/PresetState.hpp>

#include <gtest/gtest.h>

#include <glm/vec4.hpp>

#include <cmath>

using libprojectM::MilkdropPreset::PresetState;

namespace {

/**
 * Converts a position to pixels from the left or top border, rounded to 1/256 as graphics cards do.
 */
auto ToPixels(float position, int size) -> float
{
    return std::round((position + 1.0f) * 0.5f * static_cast<float>(size) * 256.0f) / 256.0f;
}

} // namespace

// Presets draw lines on pixel centers to store values in single rows of the image. If the rounded position is exactly between
// two pixels, the line ends up in the next row, and the shaders read an empty one.
TEST(PixelAlignment, PixelCentersStayInTheirPixel)
{
    for (int const size : {64, 720, 780, 1080, 1440, 2160, 4320})
    {
        auto const alignment = PresetState::PixelAlignment(size, size);

        for (int const pixel : {0, 1, size / 2, size - 2, size - 1})
        {
            float const center = (static_cast<float>(pixel) + 0.5f) / static_cast<float>(size) * 2.0f - 1.0f;

            // In these coordinates, -1 is the top border. In the flipped ones, it is the bottom border.
            auto const position = alignment * PresetState::orthogonalProjection * glm::vec4(center, center, 0.0f, 1.0f);
            auto const flipped = alignment * PresetState::orthogonalProjectionFlipped * glm::vec4(center, -center, 0.0f, 1.0f);

            auto const nextPixel = static_cast<float>(pixel + 1);
            for (float const pixels : {ToPixels(position.x, size), ToPixels(-position.y, size),
                                       ToPixels(flipped.x, size), ToPixels(-flipped.y, size)})
            {
                EXPECT_LT(pixels, nextPixel) << "Pixel " << pixel << " of " << size;
                EXPECT_GT(pixels, nextPixel - 0.01f) << "Pixel " << pixel << " of " << size;
            }
        }
    }
}
