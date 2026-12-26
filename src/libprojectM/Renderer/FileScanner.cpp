#include "FileScanner.hpp"

#include "FilePath.hpp"
#include "Utils.hpp"

#include <algorithm>
#include <cctype>

namespace libprojectM {
namespace Renderer {

FileScanner::FileScanner(const std::vector<std::string>& rootDirs, std::vector<std::string>& extensions)
    : _rootDirs(rootDirs)
    , _extensions(extensions)
{
    // Convert all extensions to lower-case.
    for (auto& extension : _extensions)
    {
        Utils::ToLowerInPlace(extension);
    }
}

void FileScanner::Scan(ScanCallback callback)
{
    for (const auto& currentPath : _rootDirs)
    {
        try
        {
            FilePath::ForEachFile(FilePath::FromString(currentPath), true, [this, &callback](const FilePath::filesystem::path& file) {
                // Match the lower-case extension of the file with the provided list of valid extensions.
                auto const extension = Utils::ToLower(FilePath::ToString(file.extension()));
                if (std::find(_extensions.begin(), _extensions.end(), extension) != _extensions.end())
                {
                    callback(FilePath::ToString(file), FilePath::ToString(file.stem()));
                }
            });
        }
        catch (std::exception&)
        {
            // ToDo: Log error. We ignore it for now.
        }
    }
}

} // namespace Renderer
} // namespace libprojectM
