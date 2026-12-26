#include "ShadertoyCode.hpp"

#include "Utils.hpp"

#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <sstream>

namespace libprojectM {
namespace MilkdropPreset {

namespace {

bool IsNameStart(char character)
{
    return std::isalpha(static_cast<unsigned char>(character)) || character == '_';
}

bool IsNamePart(char character)
{
    return std::isalnum(static_cast<unsigned char>(character)) || character == '_';
}

/**
 * @brief Calls a function for each name in the code, and copies everything else.
 * Members and swizzles, e.g. the "xy" in "uv.xy", are left alone.
 * @param replace Gets the name and the position after it, which can be moved to skip more code. Returns the new text.
 */
template<class Replace>
std::string ReplaceNames(const std::string& code, Replace replace)
{
    std::string result;
    result.reserve(code.size() + code.size() / 4);

    size_t position = 0;
    while (position < code.size())
    {
        char const character = code[position];
        bool const isNumber = std::isdigit(static_cast<unsigned char>(character)) ||
                              (character == '.' && position + 1 < code.size() && std::isdigit(static_cast<unsigned char>(code[position + 1])));
        size_t end = position + 1;

        if (isNumber)
        {
            // Skips "1.5e3f" or ".5" as a whole. In "1..xx" the second dot starts a swizzle.
            bool hasDot = character == '.';
            while (end < code.size() && (IsNamePart(code[end]) || (code[end] == '.' && !hasDot)))
            {
                hasDot = hasDot || code[end] == '.';
                end++;
            }
            result.append(code, position, end - position);
        }
        else if (IsNameStart(character))
        {
            while (end < code.size() && IsNamePart(code[end]))
            {
                end++;
            }
            std::string const name = code.substr(position, end - position);
            auto const before = result.find_last_not_of(" \t\r\n");
            if (before != std::string::npos && result[before] == '.')
            {
                result.append(name);
            }
            else
            {
                result.append(replace(name, end));
            }
        }
        else
        {
            result.push_back(character);
        }
        position = end;
    }

    return result;
}

size_t SkipSpaces(const std::string& code, size_t position)
{
    while (position < code.size() && std::isspace(static_cast<unsigned char>(code[position])))
    {
        position++;
    }
    return position;
}

std::string ReadName(const std::string& code, size_t position)
{
    size_t end = position;
    while (end < code.size() && IsNamePart(code[end]))
    {
        end++;
    }
    return code.substr(position, end - position);
}

/**
 * @brief Finds the texture size which belongs to a sampler, or to a macro like iChannel0.
 * @return The name of the uniform. The size of the image is used if the sampler isn't known.
 */
std::string TextureSizeName(std::string name, const std::map<std::string, std::string>& macros)
{
    for (int depth = 0; depth < 8 && macros.count(name); depth++)
    {
        name = macros.at(name);
    }

    if (name.compare(0, 8, "sampler_") != 0)
    {
        return "_b0";
    }

    name.erase(0, 8);
    if (name.length() > 3 && name[2] == '_')
    {
        name.erase(0, 3);
    }
    return "texsize_" + name;
}

} // namespace

auto ShadertoyCode::IsMainImage(const std::string& code) -> bool
{
    static const std::regex mainImage("\\bmainImage\\s*\\(", std::regex::optimize);

    std::string const stripped = Utils::StripComments(code);
    return stripped.find("shader_body") == std::string::npos && std::regex_search(stripped, mainImage);
}

auto ShadertoyCode::Translate(const std::string& code) -> std::string
{
    static const std::map<std::string, std::string> names{
        {"vec2", "float2"}, {"vec3", "float3"}, {"vec4", "float4"},
        {"ivec2", "int2"}, {"ivec3", "int3"}, {"ivec4", "int4"},
        {"bvec2", "bool2"}, {"bvec3", "bool3"}, {"bvec4", "bool4"},
        {"mat2", "float2x2"}, {"mat3", "float3x3"}, {"mat4", "float4x4"},
        {"mix", "lerp"}, {"fract", "frac"}, {"inversesqrt", "rsqrt"},
        {"dFdx", "ddx"}, {"dFdy", "ddy"},
        {"highp", ""}, {"mediump", ""}, {"lowp", ""},
        {"mod", "_st_mod"}, {"atan", "_st_atan"},
        {"texture", "_st_texture"}, {"textureLod", "_st_textureLod"}, {"textureGrad", "_st_textureGrad"},
        {"lessThan", "_st_lessThan"}, {"lessThanEqual", "_st_lessThanEqual"},
        {"greaterThan", "_st_greaterThan"}, {"greaterThanEqual", "_st_greaterThanEqual"},
        {"equal", "_st_equal"}, {"notEqual", "_st_notEqual"},
        // These are only reserved in HLSL.
        {"pass", "_st_pass"}, {"technique", "_st_technique"}, {"register", "_st_register"},
        {"half", "_st_half"}, {"cbuffer", "_st_cbuffer"}, {"tbuffer", "_st_tbuffer"}};
    static const std::regex macro("#[ \\t]*define[ \\t]+(\\w+)[ \\t]+(\\w+)[ \\t]*(?=\\r|\\n|$)", std::regex::optimize);

    std::string const stripped = Utils::StripComments(code);

    std::map<std::string, std::string> macros;
    for (std::sregex_iterator match(stripped.begin(), stripped.end(), macro), end; match != end; ++match)
    {
        macros[(*match)[1]] = (*match)[2];
    }

    return ReplaceNames(stripped, [&](const std::string& name, size_t& position) -> std::string {
        if (name == "precision")
        {
            // "precision highp float;"
            auto const end = stripped.find(';', position);
            if (end != std::string::npos)
            {
                position = end + 1;
            }
            return {};
        }

        if (name == "texelFetch" || name == "textureSize")
        {
            // Both need the size of the texture, which can't be read from a sampler in HLSL.
            size_t const parenthesis = SkipSpaces(stripped, position);
            if (parenthesis >= stripped.size() || stripped[parenthesis] != '(')
            {
                return name;
            }
            auto const sampler = ReadName(stripped, SkipSpaces(stripped, parenthesis + 1));
            position = parenthesis + 1;
            return "_st_" + name + "(" + TextureSizeName(sampler, macros) + ", ";
        }

        if (name == "iChannelResolution" || name == "iChannelTime")
        {
            size_t const bracket = SkipSpaces(stripped, position);
            if (bracket >= stripped.size() || stripped[bracket] != '[')
            {
                return name;
            }
            size_t const digit = SkipSpaces(stripped, bracket + 1);
            size_t const end = stripped.find(']', digit);
            if (end == std::string::npos)
            {
                return name;
            }
            position = end + 1;
            if (name == "iChannelTime")
            {
                return "iTime";
            }
            return "float3(" + TextureSizeName(std::string("iChannel") + stripped[digit], macros) + ".xy, 1.0)";
        }

        auto const translated = names.find(name);
        return translated != names.end() ? translated->second : name;
    });
}

auto ShadertoyCode::PrefixHeader(const std::string& header) -> std::string
{
    static const std::regex define("^#define[ \\t]+([a-z]\\w*)", std::regex::optimize);

    std::vector<std::string> lines;
    std::istringstream stream(header);
    for (std::string line; std::getline(stream, line);)
    {
        lines.push_back(line);
    }

    std::set<std::string> values;
    std::smatch match;
    for (auto const& line : lines)
    {
        if (std::regex_search(line, match, define))
        {
            std::string const name = match[1];
            if (name.compare(0, 8, "sampler_") != 0 && name.compare(0, 3, "tex") != 0)
            {
                values.insert(name);
            }
        }
    }
    values.insert("texsize");

    std::string result;
    for (auto const& line : lines)
    {
        if (line.compare(0, 7, "#define") == 0)
        {
            result.append(ReplaceNames(line, [&values](const std::string& name, size_t&) {
                return values.count(name) ? "md_" + name : name;
            }));
        }
        else
        {
            result.append(line);
        }
        result.push_back('\n');
    }

    result.append("#define md_rand_frame rand_frame\n"
                  "#define md_rand_preset rand_preset\n");
    return result;
}

auto ShadertoyCode::Values() -> std::string
{
    return "uniform float4 _b0; // .xy = size of the image being drawn, .zw = 1 / size\n"
           "uniform float4 _b1; // .x = seconds since the preset started, .y = seconds since the last frame, .z = frame, .w = fps\n"
           "uniform float4 _b2; // mouse in pixels from the bottom left: .xy = last position while the button was down, .zw = click\n"
           "uniform float4 _b3; // year, month (0..11), day, seconds of the day\n"
           "#define iResolution float3(_b0.xy, 1.0)\n"
           "#define iTime _b1.x\n"
           "#define iTimeDelta _b1.y\n"
           "#define iFrame int(_b1.z)\n"
           "#define iFrameRate _b1.w\n"
           "#define iMouse _b2\n"
           "#define iDate _b3\n"
           "#define iSampleRate 44100.0\n";
}

auto ShadertoyCode::Functions() -> std::string
{
    // Shadertoy has 0 at the bottom of a texture, all others at the top.
    std::string functions{
        "float4 _st_texture(sampler2D s, float2 p) { return tex2D(s, float2(p.x, 1.0 - p.y)); }\n"
        "float4 _st_texture(sampler3D s, float3 p) { return tex3D(s, p); }\n"
        "float4 _st_textureLod(sampler2D s, float2 p, float l) { return tex2Dlod(s, float4(p.x, 1.0 - p.y, 0.0, l)); }\n"
        "float4 _st_textureGrad(sampler2D s, float2 p, float2 x, float2 y) { return tex2Dgrad(s, float2(p.x, 1.0 - p.y), float2(x.x, -x.y), float2(y.x, -y.y)); }\n"
        "float4 _st_texelFetch(float4 size, sampler2D s, float2 p, float l) {\n"
        "    float2 t = (p + 0.5) * size.zw * exp2(l);\n"
        "    return tex2Dlod(s, float4(t.x, 1.0 - t.y, 0.0, l));\n"
        "}\n"
        "int2 _st_textureSize(float4 size, sampler2D s, float l) { return int2(floor(size.xy * exp2(-l) + 0.01)); }\n"};

    for (std::string const type : {"float", "float2", "float3", "float4"})
    {
        functions.append(type + " _st_mod(" + type + " x, " + type + " y) { return x - y * floor(x / y); }\n");
        functions.append(type + " _st_atan(" + type + " x) { return atan(x); }\n");
        functions.append(type + " _st_atan(" + type + " y, " + type + " x) { return atan2(y, x); }\n");
        if (type != "float")
        {
            functions.append(type + " _st_mod(" + type + " x, float y) { return x - y * floor(x / y); }\n");
        }
    }

    static const std::pair<const char*, const char*> comparisons[]{
        {"lessThan", "<"}, {"lessThanEqual", "<="}, {"greaterThan", ">"}, {"greaterThanEqual", ">="}, {"equal", "=="}, {"notEqual", "!="}};
    for (auto const& comparison : comparisons)
    {
        for (int size = 2; size <= 4; size++)
        {
            auto const count = std::to_string(size);
            functions.append("bool" + count + " _st_" + comparison.first + "(float" + count + " a, float" + count + " b) { return bool" + count + "(");
            for (int i = 0; i < size; i++)
            {
                std::string const component{"xyzw"[i]};
                functions.append((i ? ", a." : "a.") + component + " " + comparison.second + " b." + component);
            }
            functions.append("); }\n");
        }
    }

    return functions;
}

} // namespace MilkdropPreset
} // namespace libprojectM
