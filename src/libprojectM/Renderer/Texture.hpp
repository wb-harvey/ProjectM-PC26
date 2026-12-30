/**
* @file Texture.hpp
* @brief Defines a class to hold a GPU texture.
*/
#pragma once

#include "Renderer/Sampler.hpp"

#include <string>

namespace libprojectM {
namespace Renderer {

/**
 * @brief Stores a texture in the GPU and manages a few properties and the samplers.
 *
 * This object will take ownership of a single texture and manage the samplers for use in shaders.
 */
class Texture
{
public:
    Texture(const Texture&) = delete;
    auto operator=(const Texture&) -> Texture& = delete;

    /**
     * @brief Constructor. Creates an empty texture with zero size.
     */
    Texture() = default;

    /**
     * @brief Constructor. Allocates a new, empty texture with the given size.
     * @param name Optional name of the texture for referencing in Milkdrop shaders.
     * @param width Width in pixels.
     * @param height Height in pixels.
     * @param isUserTexture true if the texture is an externally-loaded image, false if it's an internal texture.
     */
    explicit Texture(std::string name, int width, int height, bool isUserTexture);

    /**
     * @brief Constructor. Allocates a new, empty texture with the given size and format.
     * @param name Optional name of the texture for referencing in Milkdrop shaders.
     * @param type The type of the texture.
     * @param width Width in pixels.
     * @param height Height in pixels.
     * @param depth Depth in pixels (for 3D textures).
     * @param format The pixel format of the texture and its data.
     * @param isUserTexture true if the texture is an externally-loaded image, false if it's an internal texture.
     */
    explicit Texture(std::string name, TextureType type, int width, int height, int depth,
                     ColorFormat format, bool isUserTexture);

    /**
     * @brief Constructor. Creates a new texture instance from an existing texture of the graphics API.
     * @param name Optional name of the texture for referencing in Milkdrop shaders.
     * @param texID The texture ID.
     * @param type The type of the texture.
     * @param width Width in pixels.
     * @param height Height in pixels.
     * @param isUserTexture true if the texture is an externally-loaded image, false if it's an internal texture.
     * @param owned If true (default), the class takes ownership and will delete the texture when destroyed.
     *              If false, the texture is managed externally and won't be deleted.
     */
    explicit Texture(std::string name, uint32_t texID, TextureType type,
                     int width, int height,
                     bool isUserTexture, bool owned = true);

    /**
     * @brief Constructor. Creates a new texture from image data with the given size and format.
     * @param name Optional name of the texture for referencing in Milkdrop shaders.
     * @param data The texture data to upload.
     * @param type The type of the texture.
     * @param width Width in pixels.
     * @param height Height in pixels.
     * @param depth Depth in pixels (for 3D textures).
     * @param format The pixel format of the texture and its data.
     * @param isUserTexture true if the texture is an externally-loaded image, false if it's an internal texture.
     */
    explicit Texture(std::string name, const void* data, TextureType type, int width, int height, int depth,
                     ColorFormat format, bool isUserTexture);

    Texture(Texture&& other) = default;
    auto operator=(Texture&& other) -> Texture& = default;

    ~Texture();

    /**
     * @brief Binds the texture to the given texture unit.
     * Also resets the last used counter to zero.
     * @param slot The texture unit to bind the texture to.
     * @param sampler An optional sampler to bind in the same slot.
     */
    void Bind(int slot, const Sampler::Ptr& sampler = nullptr) const;

    /**
     * Unbinds the texture to the given texture unit.
     * @param slot The texture unit to unbind the texture from.
     */
    void Unbind(int slot) const;

    /**
     * @brief Returns the ID of the texture in the graphics API.
     * @return The texture ID.
     */
    auto TextureID() const -> uint32_t;

    /**
     * @brief Returns the texture name, e.g. base filename.
     * @return The texture name, for referencing the texture in shader code etc.
     */
    auto Name() const -> const std::string&;

    /**
     * @brief Returns the type of the texture.
     * @return The texture type.
     */
    auto Type() const -> TextureType;

    /**
     * @brief Returns the width of the texture image in pixels.
     * @return The width of the texture image in pixels.
     */
    auto Width() const -> int;

    /**
     * @brief Returns the height of the texture image in pixels.
     * @return The height of the texture image in pixels.
     */
    auto Height() const -> int;

    /**
     * @brief Returns the depth of the texture image in pixels.
     * @return The depth of the texture image in pixels.
     */
    auto Depth() const -> int;

    /**
     * @brief Returns if the texture is user-defined, e.g. loaded from an image.
     * @return true if the texture is a user texture, false if it's an internally generated texture.
     */
    auto IsUserTexture() const -> bool;

    /**
     * @brief Returns true if the texture is empty/unallocated.
     * @return true if the texture is not yet allocated (e.g. the ID 0), false if the object contains a valid texture.
     */
    auto Empty() const -> bool;

    /**
     * @brief Uploads new image data for the texture.
     * @note Automatically binds and unbinds the texture.
     * @param data The new texture image data. Must match the size and format used to create the texture.
     */
    void Update(const void* data) const;

    /**
     * @brief Replaces a part of a flat texture.
     * @note Automatically binds and unbinds the texture.
     * @param x The first column.
     * @param y The first row.
     * @param width The number of columns.
     * @param height The number of rows.
     * @param data The new pixels. Must match the format used to create the texture.
     */
    void UpdateRegion(int x, int y, int width, int height, const void* data) const;

    /**
     * @brief Calculates all mipmap levels from the image.
     * @note Automatically binds and unbinds the texture.
     */
    void GenerateMipmaps() const;

    /**
     * @brief Makes the texture usable without mipmaps, whatever filter is used.
     * @note Automatically binds and unbinds the texture.
     */
    void DisableMipmaps() const;

    /**
     * @brief Sets how the texture is read if it's bound without a sampler.
     * @note Automatically binds and unbinds the texture.
     * @param wrap What the texture shows outside the 0 to 1 range of its coordinates.
     * @param filter How the pixels are filtered.
     */
    void SetSampling(TextureWrap wrap, TextureFilter filter) const;

private:
    /**
     * @brief Creates a new, blank texture with the given size.
     */
    void CreateNewTexture();

    uint32_t m_textureId{0};               //!< The texture ID.
    TextureType m_type{TextureType::None}; //!< The type of the texture.

    std::string m_name;          //!< The texture name for identifying it in shaders.
    int m_width{0};              //!< Texture width in pixels.
    int m_height{0};             //!< Texture height in pixels.
    int m_depth{0};              //!< Texture depth in pixels. Only used for 3D textures.
    bool m_isUserTexture{false}; //!< true if it's a user texture, false if an internal one.
    bool m_owned{true};          //!< true if this class owns the texture and should delete it.

    ColorFormat m_format{ColorFormat::None}; //!< The pixel format.
};

} // namespace Renderer
} // namespace libprojectM
