#include "ThickLine.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace libprojectM {
namespace MilkdropPreset {

ThickLine::ThickLine()
    : m_mesh(Renderer::VertexBufferUsage::StreamDraw, true, false)
{
    m_mesh.SetRenderPrimitiveType(Renderer::Mesh::PrimitiveType::Triangles);
}

void ThickLine::Clear(size_t capacity)
{
    m_mesh.Vertices().Get().clear();
    m_mesh.Colors().Get().clear();
    m_mesh.Vertices().Get().reserve(capacity);
    m_mesh.Colors().Get().reserve(capacity);
}

void ThickLine::Add(const Vertex& vertex)
{
    m_mesh.Vertices().Get().push_back(vertex.point);
    m_mesh.Colors().Get().push_back(vertex.color);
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
        vertex.point = {vertex.point.X() * scaleX, vertex.point.Y() * scaleY};
        if (!std::isfinite(vertex.point.X()) || !std::isfinite(vertex.point.Y()))
        {
            continue;
        }
        if (points.empty() || std::hypot(vertex.point.X() - points.back().point.X(), vertex.point.Y() - points.back().point.Y()) > 0.05f)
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
    std::vector<Renderer::Point> normals(count - 1);
    for (size_t i = 0; i + 1 < count; i++)
    {
        float const x = points[i + 1].point.X() - points[i].point.X();
        float const y = points[i + 1].point.Y() - points[i].point.Y();
        float const length = std::max(std::hypot(x, y), 1.0e-6f);
        normals[i] = Renderer::Point(-y / length, x / length);
    }

    // Four points across the line: the soft edge, the full color, the full color and the other soft edge.
    std::vector<std::array<Vertex, 4>> rows(count);
    for (size_t i = 0; i < count; i++)
    {
        auto const& before = i > 0 ? normals[i - 1] : (closed ? normals.back() : normals.front());
        auto const& after = i + 1 < count ? normals[i] : (closed ? normals.front() : normals.back());

        // At a corner, the edges meet further outside. Limit this for very sharp ones.
        Renderer::Point normal(before.X() + after.X(), before.Y() + after.Y());
        float const length = std::hypot(normal.X(), normal.Y());
        if (length < 1.0e-3f)
        {
            normal = after;
        }
        else
        {
            normal = {normal.X() / length, normal.Y() / length};
            float const stretch = 1.0f / std::max(normal.X() * after.X() + normal.Y() * after.Y(), 0.5f);
            normal = {normal.X() * stretch, normal.Y() * stretch};
        }

        // Lines thinner than a pixel get more transparent instead.
        float const thickness = std::max(points[i].thickness, 0.0f);
        float const half = std::max(thickness, 1.0f) * 0.5f;
        std::array<float, 4> const offsets{{-half - 0.5f, -half + 0.5f, half - 0.5f, half + 0.5f}};
        for (size_t edge = 0; edge < 4; edge++)
        {
            auto& corner = rows[i][edge];
            corner = points[i];
            corner.point = {(corner.point.X() + normal.X() * offsets[edge]) / scaleX,
                            (corner.point.Y() + normal.Y() * offsets[edge]) / scaleY};
            corner.color.SetA(edge == 0 || edge == 3 ? 0.0f : corner.color.A() * std::min(thickness, 1.0f));
        }
    }

    Clear((count - 1) * 18);
    for (size_t i = 0; i + 1 < count; i++)
    {
        for (size_t edge = 0; edge < 3; edge++)
        {
            for (auto const* corner : {&rows[i][edge], &rows[i][edge + 1], &rows[i + 1][edge],
                                       &rows[i][edge + 1], &rows[i + 1][edge + 1], &rows[i + 1][edge]})
            {
                Add(*corner);
            }
        }
    }
    DrawTriangles();
}

void ThickLine::DrawDots(const std::vector<Vertex>& vertices, int width, int height)
{
    constexpr int corners{16};
    float const scaleX = static_cast<float>(width) * 0.5f;
    float const scaleY = static_cast<float>(height) * 0.5f;

    Clear(vertices.size() * corners * 9);
    for (auto const& vertex : vertices)
    {
        if (!std::isfinite(vertex.point.X()) || !std::isfinite(vertex.point.Y()))
        {
            continue;
        }

        float const thickness = std::max(vertex.thickness, 0.0f);
        float const half = std::max(thickness, 1.0f) * 0.5f;

        auto const at = [&](int corner, float radius, float alpha) {
            float const angle = 6.2831853f * static_cast<float>(corner % corners) / static_cast<float>(corners);
            auto result = vertex;
            result.point = {vertex.point.X() + std::cos(angle) * radius / scaleX,
                            vertex.point.Y() + std::sin(angle) * radius / scaleY};
            result.color.SetA(vertex.color.A() * alpha * std::min(thickness, 1.0f));
            return result;
        };

        for (int corner = 0; corner < corners; corner++)
        {
            auto const inner = at(corner, half - 0.5f, 1.0f);
            auto const innerNext = at(corner + 1, half - 0.5f, 1.0f);
            auto const outer = at(corner, half + 0.5f, 0.0f);
            auto const outerNext = at(corner + 1, half + 0.5f, 0.0f);
            for (auto const& point : {at(0, 0.0f, 1.0f), inner, innerNext,
                                      inner, outer, innerNext,
                                      outer, outerNext, innerNext})
            {
                Add(point);
            }
        }
    }
    DrawTriangles();
}

void ThickLine::DrawTriangles()
{
    if (m_mesh.Vertices().Empty())
    {
        return;
    }

    m_mesh.Indices().Resize(m_mesh.VertexCount());
    m_mesh.Indices().MakeContinuous();
    m_mesh.Update();
    m_mesh.Draw();
    Renderer::Mesh::Unbind();
}

} // namespace MilkdropPreset
} // namespace libprojectM
