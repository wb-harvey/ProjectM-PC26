#pragma once

#include "Renderer/Graphics.hpp"

namespace libprojectM {
namespace Renderer {

/**
 * @brief Wraps a vertex array object.
 * Creates, destroys and binds a single VAO.
 */
class VertexArray
{
public:
    /**
     * Constructor. Creates a new VAO.
     */
    VertexArray()
    {
        m_vaoID = Graphics::Get().CreateVertexArray();
    }

    /**
     * Destructor. Deletes the stored VAO.
     */
    virtual ~VertexArray()
    {
        Graphics::Get().DeleteVertexArray(m_vaoID);
        m_vaoID = 0;
    }

    /**
     * Binds the stored VAO.
     */
    void Bind() const
    {
        Graphics::Get().BindVertexArray(m_vaoID);
    }

    /**
     * Binds the default VAO with ID 0.
     */
    static void Unbind()
    {
        Graphics::Get().BindVertexArray(0);
    }

private:
    uint32_t m_vaoID{0}; //!< The vertex array object ID for this mesh's vertex data.

};


} // namespace Renderer
} // namespace libprojectM
