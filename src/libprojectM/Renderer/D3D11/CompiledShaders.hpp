#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace libprojectM {
namespace Renderer {

/**
 * @brief Keeps compiled Direct3D shaders in memory, and optionally in a folder.
 *
 * Direct3D's compiler is slow, and most shaders are the same in all instances and presets.
 * Shared by all instances. Can be used in several threads at once, and the folder by several programs.
 */
class CompiledShaders
{
public:
    using Code = std::shared_ptr<const std::vector<uint8_t>>;

    /**
     * @brief Identifies a shader by its source, everything else the result depends on, and the length of both.
     */
    struct Key {
        uint64_t first{};
        uint64_t second{};

        /**
         * @brief Creates a key.
         * @param options The compiler and its settings.
         * @param source The source code.
         */
        Key(const std::string& options, const std::string& source);

        auto operator<(const Key& other) const -> bool
        {
            return std::tie(first, second) < std::tie(other.first, other.second);
        }

        /**
         * @brief Returns the name of the shader's file.
         */
        auto FileName() const -> std::wstring;
    };

    /**
     * @param memoryLimit The largest size of all shaders in memory in bytes.
     * @param folderLimit The largest size of all files in bytes.
     */
    explicit CompiledShaders(size_t memoryLimit = 16 * 1024 * 1024, uint64_t folderLimit = 128 * 1024 * 1024);

    /**
     * @brief Returns the store used by all instances.
     */
    static auto Shared() -> CompiledShaders&;

    /**
     * @brief Sets the folder for the files, and removes the oldest ones if there are too many.
     * @param folder The folder, which is created if needed. If it's empty, shaders are only kept in memory.
     * @return false if no files can be written to this folder. Shaders are only kept in memory then.
     */
    auto SetFolder(std::wstring folder) -> bool;

    /**
     * @brief Returns a shader, or nullptr if it isn't stored.
     */
    auto Get(const Key& key) -> Code;

    /**
     * @brief Stores a shader.
     */
    void Insert(const Key& key, const Code& code);

private:
    using Entry = std::pair<Key, Code>;

    void InsertInMemory(const Key& key, const Code& code);
    auto ReadFile(const Key& key) const -> Code;
    void WriteFile(const Key& key, const std::vector<uint8_t>& code);

    /**
     * @brief Deletes the files not used for the longest time if there are too many. Never touches other files.
     */
    void CleanFolder();

    std::mutex m_mutex;
    size_t m_memoryLimit{};
    uint64_t m_folderLimit{};
    size_t m_memorySize{};
    uint64_t m_folderSize{}; //!< Without the files written by other programs in the meantime.
    std::wstring m_folder;   //!< Ends with a backslash, or is empty.

    std::list<Entry> m_entries; //!< The one used last comes first.
    std::map<Key, std::list<Entry>::iterator> m_entriesByKey;
};

} // namespace Renderer
} // namespace libprojectM
