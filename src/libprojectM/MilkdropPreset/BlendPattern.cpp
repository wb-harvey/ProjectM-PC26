#include "BlendPattern.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace libprojectM {
namespace MilkdropPreset {

namespace {

constexpr double SquareRoot2{1.41421};
constexpr double FullCircle{6.28};
constexpr double HalfCircle{3.14159};

/**
 * @brief Everything the patterns need to know about a single mesh point.
 */
struct MeshPoint {
    double u{};        //!< Horizontal position, 0 (left) to 1.
    double v{};        //!< Vertical position, 0 (bottom) to 1.
    double x{};        //!< Horizontal distance from the center, aspect-corrected.
    double y{};        //!< Vertical distance from the center, aspect-corrected.
    double distance{}; //!< Distance from the center.
    double angle{};    //!< Angle around the center.
};

/**
 * @brief The value of a pattern at one point, and how to turn it into a weight.
 */
struct PatternValue {
    double value{};      //!< The pattern value.
    double range{1.0};   //!< The range of values passed while the blend progresses from 0 to 1.
    double edge{};       //!< The width of the soft edge between both presets.
    bool isWeight{};     //!< true if value already is the final weight.
};

/**
 * @brief The position along a line through the picture, 0 to 1.
 */
auto AlongLine(double u, double v, double aspectX, double aspectY, double angle) -> double
{
    return (u * aspectX - 0.5) * std::cos(angle) + (v * aspectY - 0.5) * std::sin(angle);
}

} // namespace

auto BlendPattern::Weights(const BlendSettings& settings, int gridX, int gridY, double aspectX, double aspectY) -> std::vector<float>
{
    auto const& name = settings.pattern;
    auto const progress = static_cast<double>(settings.progress);
    std::array<double, 5> random{};
    std::copy(settings.random.begin(), settings.random.end(), random.begin());

    int const columns = gridX + 1;
    int const rows = gridY + 1;
    double const softEdge = 0.02 + 0.14 * random[0] + 0.34 * random[1];

    bool const isPlasma = name == "plasma" || name == "plasma2" || name == "plasma3";
    std::vector<double> plasma;
    if (isPlasma)
    {
        plasma = Plasma(settings, gridX, gridY, aspectX, aspectY);
    }

    auto const directed = [&settings](double value) {
        return settings.direction == -1 ? 1.0 - value : value;
    };

    // The additions of 90 below are meant as degrees by MilkDrop 3, but used as radians.
    auto const patternValue = [&](const MeshPoint& point, int index) -> PatternValue {
        double const u = point.u;
        double const v = point.v;
        double const x = point.x;
        double const y = point.y;
        double const distance = point.distance;
        double const angle = point.angle;

        if (isPlasma)
        {
            return {plasma[index], 1.0, name == "plasma" ? 0.12 + 0.13 * random[0] : 0.25 + 0.15 * random[0], false};
        }
        if (name == "side")
        {
            return {AlongLine(u, v, aspectX, aspectY, FullCircle * random[0]) / std::sqrt(2.0) + 0.5, 1.0, 0.1 + 0.2 * random[1], false};
        }
        if (name == "vertical")
        {
            return {AlongLine(u, v, aspectX, aspectY, FullCircle) / std::sqrt(2.0) + 0.5, 1.0, 0.2, false};
        }
        if (name == "horizontal")
        {
            // MilkDrop 3 swaps columns and rows here, but not the order of the points. This gives the edge its small steps.
            double const column = static_cast<double>(index / rows) / gridX;
            double const row = static_cast<double>(index % rows) / gridY;
            return {AlongLine(column, row, aspectX, aspectY, FullCircle) / std::sqrt(2.0) + 0.5, 1.0, 0.2, false};
        }
        if (name == "curtain")
        {
            return {std::sin((AlongLine(u, v, aspectX, aspectY, FullCircle) + 0.5) * HalfCircle) * 0.5 + 0.5, 1.0, 0.3, false};
        }
        if (name == "cercle")
        {
            return {directed(SquareRoot2 * distance), 1.0, softEdge, false};
        }
        if (name == "square")
        {
            return {SquareRoot2 * std::max(std::abs(x), std::abs(y)), 1.0, softEdge, false};
        }
        if (name == "snail" || name == "snail2")
        {
            return {std::cos(angle + distance * (name == "snail" ? 10.0 : 25.0) - 0.2) * distance, 2.0, softEdge, false};
        }
        if (name == "snail3")
        {
            return {std::sin(angle + distance * 50.0 + 0.5) * distance, 2.0, softEdge, false};
        }
        if (name == "triangle")
        {
            return {directed(std::abs(x) + std::abs(y)), 1.0, softEdge, false};
        }
        if (name == "donuts")
        {
            return {std::sin(10.0 * distance + 90.0), 3.0, softEdge, false};
        }
        if (name == "corner")
        {
            double const fromCorner = SquareRoot2 * std::hypot((u - 0.25) * aspectX, (v - 0.15) * aspectY);
            return {directed(std::min(1.0, std::max(0.0, fromCorner))), 1.0, softEdge, false};
        }
        if (name == "patches")
        {
            return {directed((std::cos(10.0 * y) + std::sin(10.0 * x)) * 0.25 + 0.5), 1.0, softEdge, false};
        }
        if (name == "checkerboard")
        {
            return {std::cos(10.0 * v * aspectY + 90.0) * std::sin(10.0 * (u - 1.0) * aspectX + 90.0), 3.0, softEdge, false};
        }
        if (name == "bubbles")
        {
            double const dots = std::cos(0.5 * random[3] + 10.0 * y) *
                                std::sin(10.0 * (u - 10.0 * random[0]) * aspectX + 0.5 * random[2]);
            return {7.0 * progress + 2.0 * dots - 2.0, 1.0, softEdge, true};
        }
        if (name == "stars" || name == "stars2")
        {
            return {std::sin((name == "stars" ? 5.0 : 10.0) * angle + 90.0), 3.0, softEdge, false};
        }
        if (name == "clock")
        {
            return {std::sin(angle), 3.0, softEdge, false};
        }
        if (name == "nuclear")
        {
            return {std::sin(3.0 * angle), 3.0, softEdge, false};
        }
        if (name == "arrow")
        {
            return {std::sin(std::cos(4.0 * std::atanh(y)) + std::atanh(x)) * 0.5 + 0.5, 1.0, softEdge, false};
        }
        if (name == "cisor")
        {
            return {std::sin(5.0 * std::atan2(v * aspectY, (u - 1.0) * aspectX) + 90.0), 3.0, softEdge, false};
        }
        if (name == "wave")
        {
            return {std::sin(10.0 * std::hypot((u - 1.0) * aspectX, v * aspectY) + 90.0), 3.0, softEdge, false};
        }
        if (name == "linesvertical")
        {
            return {7.0 * progress + 2.0 * std::sin(60.0 * random[0] * x) - 2.0, 1.0, softEdge, true};
        }
        if (name == "lineshorizontal")
        {
            return {7.0 * progress + 2.0 * std::sin(60.0 * random[0] * y) - 2.0, 1.0, softEdge, true};
        }
        if (name == "cross" || name == "cross2")
        {
            double const value = 2.0 * std::min(std::abs(x), std::abs(y));
            if (name == "cross2" && value >= 0.3)
            {
                return {0.0, 1.0, softEdge, true};
            }
            return {value, 1.0, softEdge, false};
        }

        // "zoom" and everything unknown.
        return {progress, 1.0, softEdge, true};
    };

    std::vector<float> weights(static_cast<size_t>(columns) * rows);
    for (int row = 0; row < rows; row++)
    {
        for (int column = 0; column < columns; column++)
        {
            MeshPoint point;
            point.u = static_cast<double>(column) / gridX;
            point.v = static_cast<double>(row) / gridY;
            point.x = (point.u - 0.5) * aspectX;
            point.y = (point.v - 0.5) * aspectY;
            point.distance = std::hypot(point.x, point.y);
            point.angle = std::atan2(point.y, point.x);

            int const index = row * columns + column;
            auto const pattern = patternValue(point, index);
            double const weight = pattern.isWeight
                                      ? pattern.value
                                      : ((pattern.range + pattern.edge) * progress + pattern.value - 1.0) / pattern.edge;
            weights[index] = static_cast<float>(std::min(1.0, std::max(0.0, weight)));
        }
    }

    return weights;
}

auto BlendPattern::Plasma(const BlendSettings& settings, int gridX, int gridY, double aspectX, double aspectY) -> std::vector<double>
{
    std::array<double, 5> offset{};
    for (size_t i = 0; i < offset.size(); i++)
    {
        offset[i] = 2.0 * static_cast<double>(settings.random[i]) - 1.0;
    }

    std::vector<double> values(static_cast<size_t>(gridX + 1) * (gridY + 1));
    auto const at = [&values, gridX](int x, int y) -> double& {
        return values[static_cast<size_t>(y) * (gridX + 1) + x];
    };

    at(0, 0) = settings.random[1];
    at(gridX, 0) = settings.random[2];
    at(0, gridY) = settings.random[3];
    at(gridX, gridY) = settings.random[4];

    // Unlike the plasma of Milkdrop 2, there's nothing random here. The same preset always has the same pattern.
    std::function<void(int, int, int, int, double)> const subdivide = [&](int left, int right, int bottom, int top, double step) {
        int const middleX = (left + right) / 2;
        int const middleY = (bottom + top) / 2;
        double const bottomLeft = at(left, bottom);
        double const bottomRight = at(right, bottom);
        double const topLeft = at(left, top);
        double const topRight = at(right, top);

        if (top - bottom > 1)
        {
            if (left == 0)
            {
                at(left, middleY) = (bottomLeft + topLeft) / 2.0 + offset[0] * step * aspectY;
            }
            at(right, middleY) = (bottomRight + topRight) / 2.0 + offset[1] * step * aspectY;
        }
        if (right - left > 1)
        {
            if (bottom == 0)
            {
                at(middleX, bottom) = (bottomLeft + bottomRight) / 2.0 + offset[2] * step * aspectX;
            }
            at(middleX, top) = (topLeft + topRight) / 2.0 + offset[3] * step * aspectX;
        }
        if (top - bottom > 1 && right - left > 1)
        {
            at(middleX, middleY) = (at(middleX, bottom) + at(middleX, top) + at(left, middleY) + at(right, middleY)) / 4.0 + offset[4] * step;

            subdivide(left, middleX, bottom, middleY, step / 2.0);
            subdivide(middleX, right, bottom, middleY, step / 2.0);
            subdivide(left, middleX, middleY, top, step / 2.0);
            subdivide(middleX, right, middleY, top, step / 2.0);
        }
    };
    bool const isPlasma3 = settings.pattern == "plasma3";
    subdivide(0, gridX, 0, gridY, isPlasma3 ? 0.75 : 0.25);

    // Finding the range doesn't work with invalid numbers.
    std::replace_if(values.begin(), values.end(), [](double value) { return !std::isfinite(value); }, 0.0);

    // Stretch to 0..1.
    auto const range = std::minmax_element(values.begin(), values.end());
    double lowest = *range.first;
    double highest = *range.second;
    if (isPlasma3)
    {
        lowest = std::min(lowest, values[0] / 2.0);
        highest = std::max(highest, values[0] / 2.0);
    }
    double const scale = highest > lowest ? 1.0 / (highest - lowest) : 0.0;

    for (auto& value : values)
    {
        value = (value - lowest) * scale;
        if (settings.pattern != "plasma")
        {
            value = std::sin(2.0 * value);
        }
    }

    return values;
}

} // namespace MilkdropPreset
} // namespace libprojectM
