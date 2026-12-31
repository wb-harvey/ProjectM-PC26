#include <gtest/gtest.h>

#include <MilkdropPreset/PresetFileParser.hpp>

#include <sstream>

static constexpr auto fileParserTestDataPath{ PROJECTM_TEST_DATA_DIR "/PresetFileParser/" };

using libprojectM::MilkdropPreset::PresetFileParser;

/**
 * Class to make protected function accessible to tests.
 */
class PresetFileParserMock : public PresetFileParser
{
public:
};

TEST(PresetFileParser, ReadEmptyFile)
{
    PresetFileParser parser;
    ASSERT_FALSE(parser.Read(std::string(fileParserTestDataPath) + "parser-empty.milk"));
}

TEST(PresetFileParser, ReadFileWithNullByte)
{
    PresetFileParser parser;
    ASSERT_FALSE(parser.Read(std::string(fileParserTestDataPath) + "parser-nullbyte.milk"));
}

TEST(PresetFileParser, ReadSimpleFile)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));
}

TEST(PresetFileParser, GetRawPresetValues)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    EXPECT_FALSE(values.empty());
}

TEST(PresetFileParser, EmptyValue)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    // Lines with empty values should be stored as such
    ASSERT_FALSE(values.find("empty_value") == values.end());
    EXPECT_EQ(values.at("empty_value"), "");
}

TEST(PresetFileParser, ValueWithSpaceDelimiter)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    ASSERT_TRUE(values.find("value_with_space") != values.end());
    EXPECT_EQ(values.at("value_with_space"), "123");
}

TEST(PresetFileParser, EmptyKey)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    // Lines with empty key should be ignored
    EXPECT_TRUE(values.find("empty_key") == values.end());
}

TEST(PresetFileParser, ReadFileWithRepeatedKey)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-repeatedkey.milk"));

    const auto& values = parser.PresetValues();

    ASSERT_TRUE(values.find("warp") != values.end());
    EXPECT_EQ(values.at("warp"), "0");
}

TEST(PresetFileParser, GetCode)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("per_frame_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\n\nb=1.0;\n");
}

TEST(PresetFileParser, GetCodeWithGap)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("per_frame_gap_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\n");
}

TEST(PresetFileParser, GetCodeWithRepeatedLine)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("per_frame_repeat_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\nb=1.0;\n");
}

TEST(PresetFileParser, GetCodeRepeatedLineFurtherUp)
{
    // As in "BrainStain - re entry": a stray empty line with the same key above the code. Milkdrop uses the line
    // which follows the previous one.
    std::istringstream preset("per_frame_3 \nzoom=1\nper_frame_1=a=1;\nper_frame_2=b=2;\nper_frame_3=c=3;\nper_frame_4=d=4;\n");
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(preset));

    EXPECT_EQ(parser.GetCode("per_frame_"), "a=1;\nb=2;\nc=3;\nd=4;\n");
    EXPECT_EQ(parser.GetEquationCode("per_frame_").Code(), "a=1;\nb=2;\nc=3;\nd=4;");
    EXPECT_EQ(parser.PresetValues().at("per_frame_3"), "");
}

TEST(PresetFileParser, GetCodeRepeatedLineNotBelowPrevious)
{
    // Another key in between: the search starts from the top and finds the first line.
    std::istringstream preset("per_frame_2=first;\nper_frame_1=a=1;\nzoom=1\nper_frame_2=second;\nper_frame_3=c=3;\n");
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(preset));
    EXPECT_EQ(parser.GetCode("per_frame_"), "a=1;\nfirst;\nc=3;\n");

    // A line without a key also separates two lines, one without any delimiter doesn't.
    std::istringstream noKey("warp_2=`first\nwarp_1=`a\n=\nwarp_2=`second\n");
    PresetFileParser noKeyParser;
    ASSERT_TRUE(noKeyParser.Read(noKey));
    EXPECT_EQ(noKeyParser.GetCode("warp_"), "a\nfirst\n");

    std::istringstream noDelimiter("warp_2=`first\nwarp_1=`a\n[section]\n\nwarp_2=`second\n");
    PresetFileParser noDelimiterParser;
    ASSERT_TRUE(noDelimiterParser.Read(noDelimiter));
    EXPECT_EQ(noDelimiterParser.GetCode("warp_"), "a\nsecond\n");
}

TEST(PresetFileParser, GetCodeMultilineComment)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("multiline_comment_");
    EXPECT_EQ(code, "r = 1.0; /* Comment...\ng = 1.0;\n... ends here */b = 1.0;\n");
}

TEST(PresetFileParser, GetEquationCodeMilkdropSyntax)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    EXPECT_EQ(parser.GetEquationCode("no_such_code_").Code(), "");

    // Words split across two lines are joined again.
    EXPECT_EQ(parser.GetEquationCode("split_").Code(), "k1 = is_beat*equal(index%2,0);");

    // A dot without any digits is a zero.
    EXPECT_EQ(parser.GetEquationCode("lone_dot_").Code(), "y=if(c,.0-.4,1.);\nz=.0+.5;");

    // A semicolon in front of an operator is ignored inside parentheses only.
    EXPECT_EQ(parser.GetEquationCode("semicolon_").Code(), "x=if(1,a=b  * (c);;\n d=1;,0);-y;");
}

TEST(PresetFileParser, GetCodeShaderSyntax)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("warp_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\nb=1.0;\n");
}

TEST(PresetFileParser, GetEquationCodeKeepsLinesThatEndWithSeparators)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    // Joining after a ";" gives the same tokens as a line break, so the line numbers are kept.
    EXPECT_EQ(parser.GetEquationCode("per_frame_").Code(), "r=1.0;\ng=1.0;\n\nb=1.0;");
}

TEST(PresetFileParser, GetEquationCodeWithGap)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    EXPECT_EQ(parser.GetEquationCode("per_frame_gap_").Code(), "r=1.0;\ng=1.0;");
}

TEST(PresetFileParser, GetEquationCodeStripsComments)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    EXPECT_EQ(parser.GetEquationCode("per_frame_trim_").Code(), "  r = 1.0;\n g = 1.0;\n\n               \n    b = \n          1.0;");
}

TEST(PresetFileParser, GetEquationCodeKeepsMultilineComment)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    EXPECT_EQ(parser.GetEquationCode("multiline_comment_").Code(), "r = 1.0; /* Comment...g = 1.0;\n... ends here */b = 1.0;");
}

TEST(PresetFileParser, GetEquationCodeRejoinsWrappedNamesAndNumbers)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    EXPECT_EQ(parser.GetEquationCode("per_frame_split_").Code(), "x=above(treb,treb_att)+0.25;");
    EXPECT_EQ(parser.GetEquationCode("per_frame_part_").Code(), "k1 = is_beat*2;");
}

TEST(PresetFileParser, GetEquationCodeJoinsOperators)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    // "+" and "=" must become "+=", as in Milkdrop.
    EXPECT_EQ(parser.GetEquationCode("per_frame_operator_").Code(), "x=1;\nx+=2;");
}

TEST(PresetFileParser, GetEquationCodeStripsBacktick)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    EXPECT_EQ(parser.GetEquationCode("warp_").Code(), "r=1.0;\ng=1.0;\nb=1.0;");
}

TEST(PresetFileParser, GetEquationCodeMapsLocationsOfJoinedLines)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    // "x=above(treb,t" + "reb_att)+0.2" + "5;" is one code line. The compiler counts columns from 0 in the first line.
    auto code = parser.GetEquationCode("per_frame_split_");
    auto location = code.PresetLocation(1, 0); // "x"
    EXPECT_EQ(location.line, 1);
    EXPECT_EQ(location.column, 1);
    location = code.PresetLocation(1, 15); // "e" of "reb_att", in the second line
    EXPECT_EQ(location.line, 2);
    EXPECT_EQ(location.column, 2);
    location = code.PresetLocation(1, 27); // ";" in the third line
    EXPECT_EQ(location.line, 3);
    EXPECT_EQ(location.column, 2);
}

TEST(PresetFileParser, GetEquationCodeMapsLocationsOfSeparateLines)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    // Later lines count the line break as column 1, so the first character is in column 2.
    auto code = parser.GetEquationCode("per_frame_");
    auto location = code.PresetLocation(4, 2); // "=" of "b=1.0;"
    EXPECT_EQ(location.line, 4);
    EXPECT_EQ(location.column, 2);
    location = code.PresetLocation(3, 1); // the empty line
    EXPECT_EQ(location.line, 3);
    EXPECT_EQ(location.column, 1);

    // The backtick isn't part of the code, but counts as a preset column.
    code = parser.GetEquationCode("warp_");
    location = code.PresetLocation(2, 1);
    EXPECT_EQ(location.line, 2);
    EXPECT_EQ(location.column, 2);
}

TEST(PresetFileParser, GetIntValid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetInt("nVideoEchoOrientation", 0), 3);
}

TEST(PresetFileParser, GetIntInvalid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetInt("nSomeWeirdStuff", 123), 123);
}

TEST(PresetFileParser, GetIntDefault)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetInt("RandomKey", 123), 123);
}

TEST(PresetFileParser, GetFloatValid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_FLOAT_EQ(parser.GetFloat("fVideoEchoAlpha", 0), 0.5f);
}

TEST(PresetFileParser, GetFloatInvalid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_FLOAT_EQ(parser.GetFloat("fSomeWeirdStuff", 123.0f), 123.0f);
}

TEST(PresetFileParser, GetFloatDefault)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_FLOAT_EQ(parser.GetFloat("RandomKey", 123.0f), 123.0f);
}

TEST(PresetFileParser, GetBooleanValid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetBool("bAdditiveWaves", false), true);
}

TEST(PresetFileParser, GetBooleanInvalid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetBool("bSomeWeirdStuff", true), true);
}

TEST(PresetFileParser, GetBooleanDefault)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetBool("RandomKey", true), true);
}

TEST(PresetFileParser, MouseVariables)
{
    PresetFileParser parser;
    std::istringstream preset("per_frame_1=x=mouse.x; y = MOUSE . Y;\nper_frame_2=mymouse.x=1;\n");
    ASSERT_TRUE(parser.Read(preset));

    auto const code = parser.GetEquationCode("per_frame_").Code();
    EXPECT_TRUE(code.find("x=pm_mouse_x;") != std::string::npos);
    EXPECT_TRUE(code.find("pm_mouse_y") != std::string::npos);
    EXPECT_TRUE(code.find("mymouse") != std::string::npos);
}

TEST(PresetFileParser, ReplacedSyntaxKeepsLocations)
{
    PresetFileParser parser;
    std::istringstream preset("per_frame_1=x=mouse.x;y=foo;\nper_frame_2=z=.*bar;\n");
    ASSERT_TRUE(parser.Read(preset));

    auto const code = parser.GetEquationCode("per_frame_");
    EXPECT_EQ(code.Code(), "x=pm_mouse_x;y=foo;\nz=.0*bar;");
    // The start of the second line, before anything was replaced in it.
    auto const location = code.PresetLocation(2, 1);
    EXPECT_EQ(location.line, 2);
    EXPECT_EQ(location.column, 1);
}

TEST(PresetFileParser, GetFloatNotFinite)
{
    PresetFileParser parser;
    std::istringstream stream("a=nan\nb=-inf\nc=1e400\nd=1e30\n");
    ASSERT_TRUE(parser.Read(stream));

    EXPECT_FLOAT_EQ(parser.GetFloat("a", 123.0f), 123.0f);
    EXPECT_FLOAT_EQ(parser.GetFloat("b", 123.0f), 123.0f);
    EXPECT_FLOAT_EQ(parser.GetFloat("c", 123.0f), 123.0f);
    EXPECT_FLOAT_EQ(parser.GetFloat("d", 123.0f), 1.0e30f);
}

TEST(PresetFileParser, ManySemicolonsAndDots)
{
    PresetFileParserMock parser;
    std::string const count(400000, ';');
    std::string dots;
    for (int i = 0; i < 200000; i++)
    {
        dots += ".;";
    }
    std::stringstream preset("per_frame_1=a=(1" + count + ");\nper_pixel_1=" + dots + "\nwave_0_per_point1=a=(b; ; * c;; d)\n");
    ASSERT_TRUE(parser.Read(preset));
    EXPECT_EQ(parser.GetEquationCode("per_frame_").Code(), "a=(1" + count + ");");
    EXPECT_EQ(parser.GetEquationCode("per_pixel_").Code().size(), 600000U);
    EXPECT_EQ(parser.GetEquationCode("wave_0_per_point").Code(), "a=(b    * c;; d)");
}
