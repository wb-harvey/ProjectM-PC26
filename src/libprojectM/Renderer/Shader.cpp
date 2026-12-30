#include "Shader.hpp"

#include <glm/gtc/type_ptr.hpp>

namespace libprojectM {
namespace Renderer {

Shader::Shader()
    : m_shaderProgram(Graphics::Get().CreateProgram())
{
}

Shader::~Shader()
{
    if (m_shaderProgram)
    {
        Graphics::Get().DeleteProgram(m_shaderProgram);
    }
}

void Shader::CompileProgram(const std::string& vertexShaderSource,
                            const std::string& fragmentShaderSource)
{
    Graphics::Get().CompileProgram(m_shaderProgram, vertexShaderSource, fragmentShaderSource);
}

bool Shader::Validate(std::string& validationMessage) const
{
    return Graphics::Get().ValidateProgram(m_shaderProgram, validationMessage);
}

void Shader::Bind() const
{
    if (m_shaderProgram > 0)
    {
        Graphics::Get().UseProgram(m_shaderProgram);
    }
}

void Shader::Unbind()
{
    Graphics::Get().UseProgram(0);
}

void Shader::SetUniformFloat(const char* uniform, float value) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Float, &value);
}

void Shader::SetUniformInt(const char* uniform, int value) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Int, &value);
}

void Shader::SetUniformFloat2(const char* uniform, const glm::vec2& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Float2, glm::value_ptr(values));
}

void Shader::SetUniformInt2(const char* uniform, const glm::ivec2& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Int2, glm::value_ptr(values));
}

void Shader::SetUniformFloat3(const char* uniform, const glm::vec3& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Float3, glm::value_ptr(values));
}

void Shader::SetUniformInt3(const char* uniform, const glm::ivec3& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Int3, glm::value_ptr(values));
}

void Shader::SetUniformFloat4(const char* uniform, const glm::vec4& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Float4, glm::value_ptr(values));
}

void Shader::SetUniformInt4(const char* uniform, const glm::ivec4& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Int4, glm::value_ptr(values));
}

void Shader::SetUniformMat3x4(const char* uniform, const glm::mat3x4& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Mat3x4, glm::value_ptr(values));
}

void Shader::SetUniformMat4x4(const char* uniform, const glm::mat4x4& values) const
{
    Graphics::Get().SetUniform(m_shaderProgram, uniform, UniformType::Mat4x4, glm::value_ptr(values));
}

} // namespace Renderer
} // namespace libprojectM
