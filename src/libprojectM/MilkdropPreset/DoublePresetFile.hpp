/**
 * @file DoublePresetFile.hpp
 * @brief Reads the .milk2 files of MilkDrop 3.
 */
#pragma once

#include "BlendPattern.hpp"

#include <string>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Splits a double preset into its two presets, the blend settings and the sprite.
 *
 * A .milk2 file is plain text. A short header with the blend settings is followed by two complete presets, each between
 * a [PRESETn_BEGIN] and a [PRESETn_END] line, and sometimes a sprite between [SPRITE1_BEGIN] and [SPRITE1_END].
 */
class DoublePresetFile
{
public:
    static constexpr size_t maxFileSize = 0x200000; //!< Maximum size of a double preset. Used for sanity checks.

    /**
     * @brief Checks if the given data is a double preset.
     * @param data The contents of a preset file.
     * @return true if the data contains two presets, false if not.
     */
    static auto IsDoublePreset(const std::string& data) -> bool;

    /**
     * @brief Splits the given file contents.
     * @param data The contents of a preset file.
     * @return true if the data was split successfully, false if it isn't a double preset.
     */
    [[nodiscard]] auto Read(const std::string& data) -> bool;

    /**
     * @brief Returns the blend settings.
     * @return The blend settings.
     */
    auto Blend() const -> const BlendSettings&;

    /**
     * @brief Returns the data of the first preset, which is an ordinary .milk file.
     * @return The preset data.
     */
    auto FirstPreset() const -> const std::string&;

    /**
     * @brief Returns the data of the second preset, which is an ordinary .milk file.
     * @return The preset data.
     */
    auto SecondPreset() const -> const std::string&;

    /**
     * @brief Returns the sprite settings.
     * @return The sprite settings, or an empty string if there is no sprite.
     */
    auto Sprite() const -> const std::string&;

private:
    BlendSettings m_blend;      //!< The blend settings.
    std::string m_firstPreset;  //!< The first preset.
    std::string m_secondPreset; //!< The second preset.
    std::string m_sprite;       //!< The sprite settings.
};

} // namespace MilkdropPreset
} // namespace libprojectM
