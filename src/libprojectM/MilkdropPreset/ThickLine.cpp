#include "ThickLine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace libprojectM {
namespace MilkdropPreset {

ThickLine::ThickLine()
{
    RenderItem::Init();
}

void ThickLine::InitVertexAttrib()
{
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(ColoredPoint), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ColoredPoint), reinterpret_cast<void*>(offsetof(ColoredPoint, r)));
}

void ThickLine::DrawLine(const std::vector<Vertex>& vertices, bool isLoop, int width, int height)
{
    float const scaleX = static_cast<float>(width) * 0.5f;
    float const scaleY = static_cast<float>(height) * 0.5f;

    // Points in the same place have no direction, leave them out.
    std::vector<Vertex> points;
    points.reserve(vertices.size() + 1);
    for (auto vertex : vertices)
    {
        vertex.point.x *= scaleX;
        vertex.point.y *= scaleY;
        if (!std::isfinite(vertex.point.x) || !std::isfinite(vertex.point.y))
        {
            continue;
        }
        if (points.empty() || std::hypot(vertex.point.x - points.back().point.x, vertex.point.y - points.back().point.y) > 0.05f)
        {
            points.push_back(vertex);
        }
    }
    if (isLoop && points.size() > 2)
    {
        points.push_back(points.front());
    }
    if (points.size() < 2)
    {
        DrawDots(vertices, width, height);
        return;
    }

    auto const count = points.size();
    bool const closed = isLoop && count > 3;

    // The normal of the segment starting at a point.
    std::vector<Point> normals(count - 1);
    for (size_t i = 0; i + 1 < count; i++)
    {
        float const x = points[i + 1].point.x - points[i].point.x;
        float const y = points[i + 1].point.y - points[i].point.y;
        float const length = std::max(std::hypot(x, y), 1.0e-6f);
        normals[i] = Point(-y / length, x / length);
    }

    // Four points across the line: the soft edge, the full color, the full color and the other soft edge.
    std::vector<std::array<ColoredPoint, 4>> rows(count);
    for (size_t i = 0; i < count; i++)
    {
        auto const& before = i > 0 ? normals[i - 1] : (closed ? normals.back() : normals.front());
        auto const& after = i + 1 < count ? normals[i] : (closed ? normals.front() : normals.back());

        // At a corner, the edges meet further outside. Limit this for very sharp ones.
        Point normal(before.x + after.x, before.y + after.y);
        float const length = std::hypot(normal.x, normal.y);
        if (length < 1.0e-3f)
        {
            normal = after;
        }
        else
        {
            normal.x /= length;
            normal.y /= length;
            float const stretch = 1.0f / std::max(normal.x * after.x + normal.y * after.y, 0.5f);
            normal.x *= stretch;
            normal.y *= stretch;
        }

        // Lines thinner than a pixel get more transparent instead.
        float const thickness = std::max(points[i].thickness, 0.0f);
        float const half = std::max(thickness, 1.0f) * 0.5f;
        std::array<float, 4> const offsets{{-half - 0.5f, -half + 0.5f, half - 0.5f, half + 0.5f}};
        for (size_t edge = 0; edge < 4; edge++)
        {
            auto& point = rows[i][edge];
            point = points[i].point;
            point.x = (point.x + normal.x * offsets[edge]) / scaleX;
            point.y = (point.y + normal.y * offsets[edge]) / scaleY;
            point.a = edge == 0 || edge == 3 ? 0.0f : point.a * std::min(thickness, 1.0f);
        }
    }

    m_triangles.clear();
    m_triangles.reserve((count - 1) * 18);
    for (size_t i = 0; i + 1 < count; i++)
    {
        for (size_t edge = 0; edge < 3; edge++)
        {
            m_triangles.insert(m_triangles.end(), {rows[i][edge], rows[i][edge + 1], rows[i + 1][edge],
                                                   rows[i][edge + 1], rows[i + 1][edge + 1], rows[i + 1][edge]});
        }
    }
    DrawTriangles();
}

void ThickLine::DrawDots(const std::vector<Vertex>& vertices, int width, int height)
{
    constexpr int corners{16};
    float const scaleX = static_cast<float>(width) * 0.5f;
    float const scaleY = static_cast<float>(height) * 0.5f;

    m_triangles.clear();
    m_triangles.reserve(vertices.size() * corners * 9);
    for (auto const& vertex : vertices)
    {
        if (!std::isfinite(vertex.point.x) || !std::isfinite(vertex.point.y))
        {
            continue;
        }

        float const thickness = std::max(vertex.thickness, 0.0f);
        float const half = std::max(thickness, 1.0f) * 0.5f;

        auto const at = [&](int corner, float radius, float alpha) {
            float const angle = 6.2831853f * static_cast<float>(corner % corners) / static_cast<float>(corners);
            auto point = vertex.point;
            point.x += std::cos(angle) * radius / scaleX;
            point.y += std::sin(angle) * radius / scaleY;
            point.a *= alpha * std::min(thickness, 1.0f);
            return point;
        };

        for (int corner = 0; corner < corners; corner++)
        {
            auto const inner = at(corner, half - 0.5f, 1.0f);
            auto const innerNext = at(corner + 1, half - 0.5f, 1.0f);
            auto const outer = at(corner, half + 0.5f, 0.0f);
            auto const outerNext = at(corner + 1, half + 0.5f, 0.0f);
            m_triangles.insert(m_triangles.end(), {at(0, 0.0f, 1.0f), inner, innerNext,
                                                   inner, outer, innerNext,
                                                   outer, outerNext, innerNext});
        }
    }
    DrawTriangles();
}

void ThickLine::DrawTriangles()
{
    if (m_triangles.empty())
    {
        return;
    }

    glBindVertexArray(m_vaoID);
    glBindBuffer(GL_ARRAY_BUFFER, m_vboID);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof(ColoredPoint) * m_triangles.size()), m_triangles.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_triangles.size()));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

} // namespace MilkdropPreset
} // namespace libprojectM
