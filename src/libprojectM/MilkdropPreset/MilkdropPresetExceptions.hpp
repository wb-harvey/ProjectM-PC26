#pragma once

#include <string>
#include <exception>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Exception for preset loading errors.
 */
class MilkdropPresetLoadException : public std::exception
{
public:
    inline MilkdropPresetLoadException(std::string message)
        : m_message(std::move(message))
    {
    }

    virtual ~MilkdropPresetLoadException() = default;

    auto what() const noexcept -> const char* override
    {
        return m_message.c_str();
    }

    const std::string& message() const
    {
        return m_message;
    }

private:
    std::string m_message;
};

} // namespace MilkdropPreset
} // namespace libprojectM
