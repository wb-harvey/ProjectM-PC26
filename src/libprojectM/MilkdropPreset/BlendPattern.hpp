/**
 * @file BlendPattern.hpp
 * @brief The patterns which divide the picture between the two halves of a MilkDrop 3 double preset.
 */
#pragma once

#include <array>
#include <string>
#include <vector>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief The settings of a blend, as stored in a double preset.
 */
struct BlendSettings {
    std::string pattern{"zoom"};                             //!< The name of the pattern.
    float progress{0.5f};                                    //!< How much of the second preset is visible, 0 to 1.
    int direction{1};                                        //!< -1 reverses some of the patterns.
    std::array<float, 5> random{{0.5f, 0.5f, 0.5f, 0.5f, 0.5f}}; //!< Random values from 0 to 1, set when the preset was saved.
};

/**
 * @brief Calculates the weight of the second preset for each point of the warp mesh.
 */
class BlendPattern
{
public:
    /**
     * @brief Calculates the weights.
     *
     * Unknown pattern names are drawn as "zoom", an even mix of both presets.
     *
     * @param settings The blend settings.
     * @param gridX The number of mesh cells on the X axis.
     * @param gridY The number of mesh cells on the Y axis.
     * @param aspectX The X aspect ratio, 1 or less.
     * @param aspectY The Y aspect ratio, 1 or less.
     * @return (gridX + 1) * (gridY + 1) values from 0 (first preset) to 1 (second preset), line by line from the bottom left.
     */
    static auto Weights(const BlendSettings& settings, int gridX, int gridY, double aspectX, double aspectY) -> std::vector<float>;

private:
    static auto Plasma(const BlendSettings& settings, int gridX, int gridY, double aspectX, double aspectY) -> std::vector<double>;
};

} // namespace MilkdropPreset
} // namespace libprojectM
