#pragma once

#include "UserSprites/Sprite.hpp"

#include <Renderer/RenderContext.hpp>

#include <cstdint>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace libprojectM {
namespace UserSprites {

class SpriteManager
{
public:
    using SpriteIdentifier = uint32_t;

    /**
     * @brief Spawns a new sprite.
     * @param type The type name of the sprite.
     * @param spriteData The sprite code/data, depending on the type.
     * @return A unique, non-zero identifier if the sprite was successfully spawned, or zero if an error occurred.
     */
    auto Spawn(const std::string& type,
               const std::string& spriteData,
               const Renderer::RenderContext& renderContext) -> SpriteIdentifier;

    /**
     * @brief Draws all active sprites.
     * @param audioData The frame audio data structure.
     * @param renderContext The current frame's rendering context.
     * @param outputFramebufferObject Framebuffer object the sprite will be rendered to.
     * @param presets The active preset, plus eventually the transitioning one. Used for the burn-in effect.
     */
    void Draw(const Audio::FrameAudioData& audioData,
              const Renderer::RenderContext& renderContext,
              uint32_t outputFramebufferObject,
              Sprite::PresetList presets);

    /**
     * @brief Destroys a single active sprite.
     *
     * If spriteIdentifier is invalid, no action will be taken.
     *
     * @param spriteIdentifier The identifier of the sprite to destroy.
     */
    void Destroy(SpriteIdentifier spriteIdentifier);

    /**
     * @brief Destroys all active sprites.
     *
     * Sprites will be removed when drawing the next frame.
     */
    void DestroyAll();

    /**
     * @brief Returns the current number of active sprites.
     * @return The current number of active sprites.
     */
    auto ActiveSpriteCount() const -> uint32_t;

    /**
     * @brief Returns a set of identifiers for all active sprites.
     * @return A vector with the identifiers of all active sprites.
     */
    auto ActiveSpriteIdentifiers() const -> std::vector<SpriteIdentifier>;

    /**
     * @brief Sets the number of available sprite slots, e.g. the number of concurrently active sprites.
     * If there are more active sprites than the newly set limit, the oldest sprites will be destroyed
     * in order until the new limit is matched.
     * @param slots The maximum number of active sprites. 0 disables user sprites. Default is 16.
     */
    void SpriteSlots(uint32_t slots);

    /**
     * @brief Returns the currently set maximum number of active sprites.
     * @return The maximum number of active sprites.
     */
    auto SpriteSlots() const -> uint32_t;

    /**
     * @brief Returns the current value of a variable in a user sprite's expression code.
     * @param spriteIdentifier The sprite ID to retrieve the value for.
     * @param variableName The variable to retrieve the value for.
     * @return The value of the requested variable and sprite.
     */
    auto GetSpriteVariableValue(SpriteIdentifier spriteIdentifier, const std::string& variableName) const -> double;

    /**
     * @brief Set the value of a variable in a user sprite's expression code.
     * @param spriteIdentifier The sprite ID to set the value for.
     * @param variableName The variable to set the value for.
     * @param value The new value.
     */
    void SetSpriteVariableValue(SpriteIdentifier spriteIdentifier, const std::string& variableName, double value);

    /**
     * @brief Frees everything that belongs to the graphics device, but remembers the sprites.
     */
    void ReleaseGraphics();

    /**
     * @brief Creates the remembered sprites again with the current graphics device. They start from the beginning.
     */
    void RestoreGraphics(const Renderer::RenderContext& renderContext);

private:
    /// A sprite, and what is needed to create it again.
    struct ActiveSprite {
        SpriteIdentifier identifier{};
        Sprite::Ptr sprite;                     //!< The sprite, or nullptr after ReleaseGraphics().
        std::string type;                       //!< The type name.
        std::string data;                       //!< The sprite code/data.
        std::map<std::string, double> variables; //!< The variables set by the application.
    };

    /**
     * Returns the lowest free ID, starting at 1.
     * @return The lowest available/unused sprite ID.
     */
    SpriteIdentifier GetLowestFreeIdentifier();

    uint32_t m_spriteSlots{16};                     //!< Max number of active sprites.
    std::set<SpriteIdentifier> m_spriteIdentifiers; //!< Set to keep track of ordered sprite IDs.
    std::list<ActiveSprite> m_sprites;              //!< Active sprites with their identifier.
};

} // namespace UserSprites
} // namespace libprojectM
