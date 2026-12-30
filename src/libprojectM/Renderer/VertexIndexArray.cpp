#include "Renderer/VertexIndexArray.hpp"

namespace libprojectM {
namespace Renderer {

VertexIndexArray::VertexIndexArray()
{
    m_veabID = Graphics::Get().CreateBuffer();
}

VertexIndexArray::VertexIndexArray(VertexBufferUsage usage)
    : m_vboUsage(usage)
{
    m_veabID = Graphics::Get().CreateBuffer();
}

VertexIndexArray::~VertexIndexArray()
{
    Graphics::Get().DeleteBuffer(m_veabID);
}

void VertexIndexArray::Bind() const
{
    Graphics::Get().BindBuffer(BufferType::Indices, m_veabID);
}

void VertexIndexArray::Unbind()
{
    Graphics::Get().BindBuffer(BufferType::Indices, 0);
}

auto VertexIndexArray::Get() -> std::vector<uint32_t>&
{
    return m_indices;
}

auto VertexIndexArray::Get() const -> const std::vector<uint32_t>&
{
    return m_indices;
}

void VertexIndexArray::Set(const std::vector<uint32_t>& buffer)
{
    m_indices = buffer;
}

auto VertexIndexArray::VertexIndex(size_t index) -> uint32_t
{
    return m_indices.at(index);
}

auto VertexIndexArray::VertexIndex(size_t index) const -> uint32_t
{
    return m_indices.at(index);
}

void VertexIndexArray::SetVertexIndex(size_t index, uint32_t value)
{
    m_indices.at(index) = value;
}

auto VertexIndexArray::Empty() const -> bool
{
    return m_indices.empty();
}

auto VertexIndexArray::Size() const -> size_t
{
    return m_indices.size();
}

void VertexIndexArray::Resize(size_t size)
{
    m_indices.resize(size);
}

void VertexIndexArray::Resize(size_t size, uint32_t value)
{
    m_indices.resize(size, value);
}

void VertexIndexArray::MakeContinuous()
{
    for (size_t index = 0; index < m_indices.size(); index++)
    {
        m_indices.at(index) = index;
    }
}

void VertexIndexArray::Update()
{
    Bind();

    if (m_indices.empty())
    {
        return;
    }

    if (m_veabSize == m_indices.size())
    {
        Graphics::Get().UpdateBufferData(BufferType::Indices, sizeof(uint32_t) * m_indices.size(), m_indices.data());
    }
    else
    {
        Graphics::Get().SetBufferData(BufferType::Indices, sizeof(uint32_t) * m_indices.size(), m_indices.data(), m_vboUsage);
        m_veabSize = m_indices.size();
    }
}

auto VertexIndexArray::operator[](size_t index) -> uint32_t&
{
    return m_indices.at(index);
}

auto VertexIndexArray::operator[](size_t index) const -> uint32_t
{
    return m_indices.at(index);
}

} // namespace Renderer
} // namespace libprojectM
