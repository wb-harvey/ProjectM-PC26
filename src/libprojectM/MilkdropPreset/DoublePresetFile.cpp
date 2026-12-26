#include "DoublePresetFile.hpp"

#include "PresetFileParser.hpp"
#include "Utils.hpp"

#include <algorithm>
#include <sstream>

namespace libprojectM {
namespace MilkdropPreset {

namespace {

/**
 * @brief Finds a marker at the start of a line.
 */
auto FindMarker(const std::string& data, const std::string& marker, size_t start = 0) -> size_t
{
    for (auto pos = data.find(marker, start); pos != std::string::npos; pos = data.find(marker, pos + 1))
    {
        if (pos == 0 || data[pos - 1] == '\n' || data[pos - 1] == '\r')
        {
            return pos;
        }
    }
    return std::string::npos;
}

/**
 * @brief Returns the text between two markers. If the end marker is missing, the text ends at the given limit.
 */
auto Between(const std::string& data, const std::string& beginMarker, const std::string& endMarker, size_t limit) -> std::string
{
    auto begin = FindMarker(data, beginMarker);
    if (begin == std::string::npos)
    {
        return {};
    }
    begin += beginMarker.length();
    auto const end = std::min(limit, FindMarker(data, endMarker, begin));
    return end <= begin ? std::string() : data.substr(begin, end == std::string::npos ? end : end - begin);
}

} // namespace

auto DoublePresetFile::IsDoublePreset(const std::string& data) -> bool
{
    auto const first = FindMarker(data, "[PRESET1_BEGIN]");
    return first != std::string::npos && FindMarker(data, "[PRESET2_BEGIN]", first) != std::string::npos;
}

auto DoublePresetFile::Read(const std::string& data) -> bool
{
    if (data.size() > maxFileSize || !IsDoublePreset(data))
    {
        return false;
    }

    m_firstPreset = Between(data, "[PRESET1_BEGIN]", "[PRESET1_END]", FindMarker(data, "[PRESET2_BEGIN]"));
    m_secondPreset = Between(data, "[PRESET2_BEGIN]", "[PRESET2_END]", std::string::npos);

    std::istringstream header(data.substr(0, FindMarker(data, "[PRESET1_BEGIN]")));
    PresetFileParser parser;
    m_blend = {};
    m_sprite.clear();
    if (!parser.Read(header))
    {
        // No settings at all, use the defaults.
        return true;
    }

    // Trailing spaces and unknown letter cases don't matter.
    auto pattern = Utils::ToLower(parser.GetString("blending_pattern", m_blend.pattern));
    pattern.erase(std::remove_if(pattern.begin(), pattern.end(), [](char character) { return character == ' ' || character == '\t'; }),
                  pattern.end());
    m_blend.pattern = pattern;
    m_blend.progress = std::min(1.0f, std::max(0.0f, parser.GetFloat("blending_progress", m_blend.progress)));
    m_blend.direction = parser.GetInt("blending_direction", m_blend.direction);
    for (size_t i = 0; i < m_blend.random.size(); i++)
    {
        m_blend.random[i] = parser.GetFloat("random_" + std::to_string(i + 1), m_blend.random[i]);
    }

    // The sprite of the double preset follows the second preset. Sprites inside of the presets aren't used.
    auto const secondEnd = FindMarker(data, "[PRESET2_END]");
    if (parser.GetInt("sprite", 0) == 1 && secondEnd != std::string::npos)
    {
        m_sprite = data.substr(secondEnd);
    }

    return true;
}

auto DoublePresetFile::Blend() const -> const BlendSettings&
{
    return m_blend;
}

auto DoublePresetFile::FirstPreset() const -> const std::string&
{
    return m_firstPreset;
}

auto DoublePresetFile::SecondPreset() const -> const std::string&
{
    return m_secondPreset;
}

auto DoublePresetFile::Sprite() const -> const std::string&
{
    return m_sprite;
}

} // namespace MilkdropPreset
} // namespace libprojectM
