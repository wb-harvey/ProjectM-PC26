/**
 * @file ThickLine.hpp
 * @brief Draws the smooth lines and soft dots of MilkDrop 3.
 */
#pragma once

#include <Renderer/Mesh.hpp>

#include <vector>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Draws lines and dots with any width in pixels and soft edges.
 *
 * A line is a single strip of triangles, so that transparent lines don't get darker or brighter where two segments meet.
 */
class ThickLine
{
public:
    /**
     * @brief A point of the line.
     */
    struct Vertex {
        Renderer::Point point; //!< Position from -1 to 1.
        Renderer::Color color; //!< The color.
        float thickness{};     //!< The width in pixels.
    };

    ThickLine();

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
     * @brief Removes all triangles.
     * @param capacity The expected number of points.
     */
    void Clear(size_t capacity);

    /**
     * @brief Adds the corner of a triangle.
     */
    void Add(const Vertex& vertex);

    /**
     * @brief Draws the collected triangles.
     */
    void DrawTriangles();

    Renderer::Mesh m_mesh; //!< The triangles to draw.
};

} // namespace MilkdropPreset
} // namespace libprojectM
