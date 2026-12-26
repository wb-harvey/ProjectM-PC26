#include "Factory.hpp"

#include "DoublePreset.hpp"
#include "DoublePresetFile.hpp"
#include "IdlePreset.hpp"
#include "MilkdropPreset.hpp"

#include <FilePath.hpp>

#include <fstream>
#include <iterator>

namespace libprojectM {
namespace MilkdropPreset {

namespace {

/**
 * @brief Creates a double preset if the data contains one, no matter which file extension it has.
 * @param stream The preset data. If it isn't a double preset, it can be read from the start again.
 * @return The double preset, or nullptr for all other data.
 */
auto TryLoadDoublePreset(std::istream& stream) -> std::unique_ptr<::libprojectM::Preset>
{
    if (!stream.good())
    {
        return nullptr;
    }

    std::string const contents{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};

    DoublePresetFile file;
    if (file.Read(contents))
    {
        return std::make_unique<DoublePreset>(file);
    }

    stream.clear();
    stream.seekg(0, std::istream::beg);
    return nullptr;
}

} // namespace

std::unique_ptr<::libprojectM::Preset> Factory::LoadPresetFromFile(const std::string& filename)
{
    std::string path;
    auto protocol = PresetFactory::Protocol(filename, path);
    if (protocol == "idle")
    {
        return IdlePresets::allocate();
    }
    else if (protocol == "" || protocol == "file")
    {
        std::ifstream stream(FilePath::FromString(path).c_str(), std::ios_base::in | std::ios_base::binary);
        auto doublePreset = TryLoadDoublePreset(stream);
        if (doublePreset)
        {
            doublePreset->SetFilename(path.substr(path.find_last_of("/\\") + 1));
            return doublePreset;
        }
        return std::make_unique<MilkdropPreset>(path);
    }
    else
    {
        // ToDO: Throw unsupported protocol exception instead to provide more information.
        return nullptr;
    }
}

std::unique_ptr<Preset> Factory::LoadPresetFromStream(std::istream& data)
{
    auto doublePreset = TryLoadDoublePreset(data);
    if (doublePreset)
    {
        return doublePreset;
    }
    return std::make_unique<MilkdropPreset>(data);
}

} // namespace MilkdropPreset
} // namespace libprojectM
