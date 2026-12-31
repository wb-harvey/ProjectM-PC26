#include "UserSprites/SpriteManager.hpp"

#include "UserSprites/Factory.hpp"
#include "UserSprites/SpriteException.hpp"

#include <Renderer/Shader.hpp>

#include <algorithm>

namespace libprojectM {
namespace UserSprites {

auto SpriteManager::Spawn(const std::string& type,
                          const std::string& spriteData,
                          const Renderer::RenderContext& renderContext) -> uint32_t
{
    // If user set the limit to zero, don't bother.
    if (m_spriteSlots == 0)
    {
        return 0;
    }

    auto sprite = Factory::CreateSprite(type);

    if (!sprite)
    {
        return 0;
    }

    try
    {
        sprite->Init(spriteData, renderContext);
    }
    catch (SpriteException& ex)
    {
        return 0;
    }
    catch (Renderer::ShaderException& ex)
    {
        return 0;
    }
    catch (...)
    {
        return 0;
    }

    auto spriteIdentifier = GetLowestFreeIdentifier();

    // Already at max sprites, destroy the oldest sprite to make room.
    if (m_sprites.size() == m_spriteSlots)
    {
        Destroy(m_sprites.front().identifier);
    }

    m_sprites.push_back({spriteIdentifier, std::move(sprite), type, spriteData, {}});
    m_spriteIdentifiers.insert(spriteIdentifier);

    return spriteIdentifier;
}

void SpriteManager::Draw(const Audio::FrameAudioData& audioData,
                         const Renderer::RenderContext& renderContext,
                         uint32_t outputFramebufferObject,
                         Sprite::PresetList presets)
{
    std::vector<SpriteIdentifier> toDestroy;

    for (auto& active : m_sprites)
    {
        if (!active.sprite)
        {
            continue;
        }

        active.sprite->Draw(audioData, renderContext, outputFramebufferObject, presets);

        if (active.sprite->Done())
        {
            toDestroy.push_back(active.identifier);
        }
    }

    for (auto id : toDestroy)
    {
        Destroy(id);
    }
}

void SpriteManager::Destroy(SpriteIdentifier spriteIdentifier)
{
    if (m_spriteIdentifiers.find(spriteIdentifier) == m_spriteIdentifiers.end())
    {
        return;
    }

    m_spriteIdentifiers.erase(spriteIdentifier);
    m_sprites.remove_if([spriteIdentifier](const auto& active) {
        return active.identifier == spriteIdentifier;
    });
}

void SpriteManager::DestroyAll()
{
    m_spriteIdentifiers.clear();
    m_sprites.clear();
}

auto SpriteManager::ActiveSpriteCount() const -> uint32_t
{
    return m_sprites.size();
}

auto SpriteManager::ActiveSpriteIdentifiers() const -> std::vector<SpriteIdentifier>
{
    std::vector<SpriteIdentifier> identifierList;
    for (auto& active : m_sprites)
    {
        identifierList.emplace_back(active.identifier);
    }

    return identifierList;
}

void SpriteManager::SpriteSlots(uint32_t slots)
{
    m_spriteSlots = slots;

    // Remove excess sprites if limit was lowered
    while (m_sprites.size() > slots)
    {
        m_spriteIdentifiers.erase(m_sprites.front().identifier);
        m_sprites.pop_front();
    }
}

auto SpriteManager::SpriteSlots() const -> uint32_t
{
    return m_spriteSlots;
}

auto SpriteManager::GetSpriteVariableValue(SpriteIdentifier spriteIdentifier, const std::string& variableName) const -> double
{
    if (m_spriteIdentifiers.find(spriteIdentifier) == m_spriteIdentifiers.end())
    {
        return 0.0;
    }

    for (const auto& active : m_sprites)
    {
        if (active.identifier == spriteIdentifier && active.sprite)
        {
            return active.sprite->GetVariableValue(variableName);
        }
    }

    return 0.0;
}

void SpriteManager::SetSpriteVariableValue(SpriteIdentifier spriteIdentifier, const std::string& variableName, double value)
{
    if (m_spriteIdentifiers.find(spriteIdentifier) == m_spriteIdentifiers.end())
    {
        return;
    }

    for (auto& active : m_sprites)
    {
        if (active.identifier == spriteIdentifier)
        {
            active.variables[variableName] = value;
            if (active.sprite)
            {
                active.sprite->SetVariableValue(variableName, value);
            }
        }
    }
}

void SpriteManager::ReleaseGraphics()
{
    for (auto& active : m_sprites)
    {
        active.sprite.reset();
    }
}

void SpriteManager::RestoreGraphics(const Renderer::RenderContext& renderContext)
{
    std::vector<SpriteIdentifier> toDestroy;

    for (auto& active : m_sprites)
    {
        try
        {
            auto sprite = Factory::CreateSprite(active.type);
            sprite->Init(active.data, renderContext);
            for (auto const& variable : active.variables)
            {
                sprite->SetVariableValue(variable.first, variable.second);
            }
            active.sprite = std::move(sprite);
        }
        catch (...)
        {
            toDestroy.push_back(active.identifier);
        }
    }

    for (auto id : toDestroy)
    {
        Destroy(id);
    }
}

auto SpriteManager::GetLowestFreeIdentifier() -> SpriteIdentifier
{
    SpriteIdentifier lowestId = 0;

    for (const auto& spriteId : m_spriteIdentifiers)
    {
        if (spriteId > lowestId + 1)
        {
            return lowestId + 1;
        }

        lowestId = spriteId;
    }

    return lowestId + 1;
}

} // namespace UserSprites
} // namespace libprojectM
