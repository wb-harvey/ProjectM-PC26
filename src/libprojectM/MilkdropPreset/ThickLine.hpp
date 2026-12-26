/**
 * @file ThickLine.hpp
 * @brief Draws the smooth lines and soft dots of MilkDrop 3.
 */
#pragma once

#include <Renderer/RenderItem.hpp>

#include <vector>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Draws lines and dots with any width in pixels and soft edges.
 *
 * A line is a single strip of triangles, so that transparent lines don't get darker or brighter where two segments meet.
 */
class ThickLine : public Renderer::RenderItem
{
public:
    /**
     * @brief A point of the line.
     */
    struct Vertex {
        ColoredPoint point; //!< Position from -1 to 1, and color.
        float thickness{};  //!< The width in pixels.
    };

    ThickLine();

    void InitVertexAttrib() override;

    /**
     * @brief Draws a line. Shader and blend mode have to be set by the caller.
     * @param vertices The points.
     * @param isLoop true to connect the last with the first point.
     * @param width The width of the image in pixels.
     * @param height The height of the image in pixels.
     */
    void DrawLine(const std::vector<Vertex>& vertices, bool isLoop, int width, int height);

    /**
     * @brief Draws round dots. Shader and blend mode have to be set by the caller.
     * @param vertices The points.
     * @param width The width of the image in pixels.
     * @param height The height of the image in pixels.
     */
    void DrawDots(const std::vector<Vertex>& vertices, int width, int height);

private:
    /**
     * @brief Draws the collected triangles.
     */
    void DrawTriangles();

    std::vector<ColoredPoint> m_triangles; //!< The triangles to draw.
};

} // namespace MilkdropPreset
} // namespace libprojectM
