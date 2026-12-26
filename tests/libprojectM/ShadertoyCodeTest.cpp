#include <gtest/gtest.h>

#include <MilkdropPreset/ShadertoyCode.hpp>

using libprojectM::MilkdropPreset::ShadertoyCode;

TEST(ShadertoyCode, DetectsMainImage)
{
    EXPECT_TRUE(ShadertoyCode::IsMainImage("void mainImage (out vec4 c, in vec2 p) {}"));
    EXPECT_FALSE(ShadertoyCode::IsMainImage("// mainImage()\nshader_body { }"));
    EXPECT_FALSE(ShadertoyCode::IsMainImage("/* void mainImage() */ float x;"));
    EXPECT_FALSE(ShadertoyCode::IsMainImage("void mainImage(){}\nshader_body { }"));
}

TEST(ShadertoyCode, TranslatesNames)
{
    EXPECT_EQ(ShadertoyCode::Translate("vec3 a=mix(fract(b),c,.5);"), "float3 a=lerp(frac(b),c,.5);");
    EXPECT_EQ(ShadertoyCode::Translate("precision highp float;\nhighp vec2 pass;"), "\n float2 _st_pass;");
    EXPECT_EQ(ShadertoyCode::Translate("mod(a, 1.e3)"), "_st_mod(a, 1.e3)");
}

TEST(ShadertoyCode, KeepsMembersAndPartsOfNames)
{
    EXPECT_EQ(ShadertoyCode::Translate("a.mix + mymix + mix2 + 1.0.xx"), "a.mix + mymix + mix2 + 1.0.xx");
}

TEST(ShadertoyCode, FindsTextureSizes)
{
    std::string const channels = "#define iChannel0 sampler_fc_bufA\n#define TEX iChannel0\n";
    std::string const kept = "#define iChannel0 sampler_fc_bufA\n#define TEX iChannel0\n";
    EXPECT_EQ(ShadertoyCode::Translate(channels + "texelFetch(iChannel0, p, 0)"), kept + "_st_texelFetch(texsize_bufA, iChannel0, p, 0)");
    EXPECT_EQ(ShadertoyCode::Translate(channels + "textureSize(TEX, 0)"), kept + "_st_textureSize(texsize_bufA, TEX, 0)");
    EXPECT_EQ(ShadertoyCode::Translate(channels + "iChannelResolution[0].xy"), kept + "float3(texsize_bufA.xy, 1.0).xy");
    EXPECT_EQ(ShadertoyCode::Translate("texelFetch(s, p, 0)"), "_st_texelFetch(_b0, s, p, 0)");
}

TEST(ShadertoyCode, PrefixesHeader)
{
    auto const header = ShadertoyCode::PrefixHeader("uniform float4 _c3;\n#define bass _c3.x\n#define get_fft(pos) (pos)\n#define get_fft_hz(f) get_fft((f) / 2.0)\n#define tex2d tex2D\n#define M_PI 3.14\n");
    EXPECT_NE(header.find("uniform float4 _c3;\n#define md_bass _c3.x\n#define md_get_fft(pos) (pos)\n#define md_get_fft_hz(f) md_get_fft((f) / 2.0)\n#define tex2d tex2D\n#define M_PI 3.14\n"), std::string::npos);
}
