#include <gtest/gtest.h>

#include <MilkdropPreset/DoublePresetFile.hpp>

#include <string>

using libprojectM::MilkdropPreset::DoublePresetFile;

namespace {

const std::string header =
    "MILKDROP_PRESET_VERSION=300\r\n"
    "blending_pattern=Stars2 \r\n"
    "blending_progress=0.35\r\n"
    "blending_direction=-1\r\n"
    "random_1=0.1\r\n"
    "random_5=0.9\r\n";

const std::string presets =
    "[PRESET1_BEGIN]\r\n"
    "NAME1=First.milk\r\n"
    "[preset00]\r\n"
    "zoom=1.1\r\n"
    "[PRESET1_END]\r\n"
    "[PRESET2_BEGIN]\r\n"
    "[preset00]\r\n"
    "zoom=1.2\r\n"
    "[PRESET2_END]\r\n";

const std::string sprite =
    "[SPRITE1_BEGIN]\r\n"
    "img=picture.jpg\r\n"
    "[SPRITE1_END]\r\n";

auto Contains(const std::string& text, const std::string& part) -> bool
{
    return text.find(part) != std::string::npos;
}

} // namespace

TEST(DoublePresetFile, Detection)
{
    EXPECT_TRUE(DoublePresetFile::IsDoublePreset(header + presets));
    EXPECT_TRUE(DoublePresetFile::IsDoublePreset(presets));
    EXPECT_FALSE(DoublePresetFile::IsDoublePreset(""));
    EXPECT_FALSE(DoublePresetFile::IsDoublePreset("[preset00]\nzoom=1.1\n"));
    EXPECT_FALSE(DoublePresetFile::IsDoublePreset("[PRESET1_BEGIN]\nzoom=1.1\n"));

    // Markers only count at the start of a line.
    EXPECT_FALSE(DoublePresetFile::IsDoublePreset("a=[PRESET1_BEGIN]\nb=[PRESET2_BEGIN]\n"));
}

TEST(DoublePresetFile, Settings)
{
    DoublePresetFile file;
    ASSERT_TRUE(file.Read(header + presets));
    EXPECT_EQ(file.Blend().pattern, "stars2");
    EXPECT_FLOAT_EQ(file.Blend().progress, 0.35f);
    EXPECT_EQ(file.Blend().direction, -1);
    EXPECT_FLOAT_EQ(file.Blend().random[0], 0.1f);
    EXPECT_FLOAT_EQ(file.Blend().random[1], 0.5f);
    EXPECT_FLOAT_EQ(file.Blend().random[4], 0.9f);
}

TEST(DoublePresetFile, DefaultSettings)
{
    DoublePresetFile file;
    ASSERT_TRUE(file.Read(presets));
    EXPECT_EQ(file.Blend().pattern, "zoom");
    EXPECT_FLOAT_EQ(file.Blend().progress, 0.5f);
    EXPECT_EQ(file.Blend().direction, 1);
}

TEST(DoublePresetFile, ProgressIsLimited)
{
    DoublePresetFile file;
    ASSERT_TRUE(file.Read("blending_progress=7\n" + presets));
    EXPECT_FLOAT_EQ(file.Blend().progress, 1.0f);
}

TEST(DoublePresetFile, PresetsAreSeparated)
{
    DoublePresetFile file;
    ASSERT_TRUE(file.Read(header + presets));
    EXPECT_TRUE(Contains(file.FirstPreset(), "zoom=1.1"));
    EXPECT_FALSE(Contains(file.FirstPreset(), "zoom=1.2"));
    EXPECT_TRUE(Contains(file.SecondPreset(), "zoom=1.2"));
    EXPECT_FALSE(Contains(file.SecondPreset(), "zoom=1.1"));
    EXPECT_FALSE(Contains(file.SecondPreset(), "PRESET2_END"));
}

TEST(DoublePresetFile, MissingEndMarkers)
{
    DoublePresetFile file;
    ASSERT_TRUE(file.Read("[PRESET1_BEGIN]\nzoom=1.1\n[PRESET2_BEGIN]\nzoom=1.2\n"));
    EXPECT_FALSE(Contains(file.FirstPreset(), "zoom=1.2"));
    EXPECT_TRUE(Contains(file.SecondPreset(), "zoom=1.2"));
}

TEST(DoublePresetFile, Sprite)
{
    // The sprite is only used if the header says so.
    DoublePresetFile file;
    ASSERT_TRUE(file.Read(header + presets + sprite));
    EXPECT_TRUE(file.Sprite().empty());
    ASSERT_TRUE(file.Read(header + "sprite=1\r\n" + presets + sprite));
    EXPECT_TRUE(Contains(file.Sprite(), "img=picture.jpg"));
}

TEST(DoublePresetFile, OrdinaryPresetIsRefused)
{
    DoublePresetFile file;
    EXPECT_FALSE(file.Read("[preset00]\nzoom=1.1\n"));
}
