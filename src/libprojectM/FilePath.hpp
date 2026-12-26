/**
 * @file FilePath.hpp
 * @brief Converts between the file names used in the programming interface and those of the operating system.
 */
#pragma once

#include <exception>
#include <string>

// Fall back to boost if compiler doesn't support C++17
#include PROJECTM_FILESYSTEM_INCLUDE

namespace libprojectM {
namespace FilePath {

namespace filesystem = PROJECTM_FILESYSTEM_NAMESPACE::filesystem;

/**
 * @brief Converts a string to a path.
 *
 * Windows uses the code page of the system for all strings, which only has the characters of a few languages. UTF-8 can
 * be used as well here: if a file or folder with that name exists, it is preferred.
 *
 * @param name The name, in UTF-8 or in the code page of the system.
 * @return The path.
 */
inline auto FromString(const std::string& name) -> filesystem::path
{
#if defined(_WIN32) && !defined(PROJECTM_FILESYSTEM_USE_BOOST)
    try
    {
        auto path = filesystem::u8path(name);
        std::error_code error;
        if (filesystem::exists(path, error))
        {
            return path;
        }
    }
    catch (const std::exception&)
    {
        // Not UTF-8.
    }
#endif
    return filesystem::path(name);
}

/**
 * @brief Converts a path to a string, which FromString() can convert back.
 * @param path The path.
 * @return The name in the code page of the system, or in UTF-8 if it has other characters.
 */
inline auto ToString(const filesystem::path& path) -> std::string
{
#if defined(_WIN32) && !defined(PROJECTM_FILESYSTEM_USE_BOOST)
    try
    {
        return path.string();
    }
    catch (const std::exception&)
    {
        auto const name = path.u8string();
        return {name.begin(), name.end()};
    }
#else
    return path.string();
#endif
}

/**
 * @brief Calls a function for each regular file in a folder.
 *
 * A file or folder which can't be read is skipped, and doesn't end the search.
 *
 * @param folder The folder.
 * @param recursive true to include all subfolders.
 * @param callback A function with a path as the only parameter.
 */
template<class Callback>
void ForEachFile(const filesystem::path& folder, bool recursive, Callback callback)
{
#ifdef PROJECTM_FILESYSTEM_USE_BOOST
    boost::system::error_code error;
#else
    std::error_code error;
#endif
    auto const visit = [&callback](const filesystem::path& path) {
        try
        {
            if (filesystem::is_regular_file(path))
            {
                callback(path);
            }
        }
        catch (const std::exception&)
        {
        }
    };

    auto const options = filesystem::directory_options::skip_permission_denied;
    if (recursive)
    {
        for (filesystem::recursive_directory_iterator entry(folder, options, error), end; !error && entry != end; entry.increment(error))
        {
            visit(entry->path());
        }
    }
    else
    {
        for (filesystem::directory_iterator entry(folder, options, error), end; !error && entry != end; entry.increment(error))
        {
            visit(entry->path());
        }
    }
}

} // namespace FilePath
} // namespace libprojectM
