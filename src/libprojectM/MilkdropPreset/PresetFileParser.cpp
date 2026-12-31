#include "PresetFileParser.hpp"

#include "Utils.hpp"

#include <FilePath.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <locale>
#include <sstream>
#include <utility>
#include <vector>

namespace libprojectM {
namespace MilkdropPreset {

auto PresetFileParser::Read(const std::string& presetFile) -> bool
{
    std::ifstream presetStream(FilePath::FromString(presetFile).c_str(), std::ios_base::in | std::ios_base::binary);
    return Read(presetStream);
}

auto PresetFileParser::Read(std::istream& presetStream) -> bool
{
    if (!presetStream.good())
    {
        return false;
    }

    presetStream.seekg(0, presetStream.end);
    auto fileSize = presetStream.tellg();
    presetStream.seekg(0, presetStream.beg);

    if (static_cast<size_t>(fileSize) > maxFileSize)
    {
        return false;
    }

    std::vector<char> presetFileContents(fileSize);
    presetStream.read(presetFileContents.data(), fileSize);

    if (presetStream.fail() || presetStream.bad())
    {
        return false;
    }

    size_t startPos{0}; //!< Starting position of current line
    size_t pos{0};      //!< Current read position

    auto parseLineIfDataAvailable = [this, &pos, &startPos, &presetFileContents]() {
        if (pos > startPos)
        {
            auto beg = presetFileContents.begin();
            std::string line(beg + startPos, beg + pos);
            ParseLine(line);
        }
    };

    while (pos < presetFileContents.size())
    {
        switch (presetFileContents[pos])
        {
            case '\r':
            case '\n':
                // EOL, skip over CRLF
                parseLineIfDataAvailable();
                startPos = pos + 1;
                break;

            case '\0':
                // Null char is not expected. Could be a random binary file.
                return false;
        }

        ++pos;
    }

    parseLineIfDataAvailable();

    return !m_presetValues.empty();
}

auto PresetFileParser::FindCodeLines(const std::string& keyPrefix) const -> std::vector<const std::string*>
{
    auto const lowerKey = ToLower(keyPrefix);

    std::vector<const std::string*> codeLines;
    size_t next = m_lines.size(); //!< The line below the previous code line.

    for (int index{1}; index <= 99999; ++index)
    {
        auto const key = lowerKey + std::to_string(index);

        // Same as Milkdrop's _GetLineByName(): Only search from the top if the next line isn't the wanted one.
        if (next >= m_lines.size() || m_lines[next].key != key)
        {
            auto const firstLine = m_firstLines.find(key);
            if (firstLine == m_firstLines.end())
            {
                break;
            }
            next = firstLine->second;
        }

        codeLines.push_back(&m_lines[next].value);
        ++next;
    }

    return codeLines;
}

auto PresetFileParser::GetCode(const std::string& keyPrefix) const -> std::string
{
    std::stringstream code; //!< The parsed code

    for (auto const* codeLine : FindCodeLines(keyPrefix))
    {
        auto line = *codeLine;

        // Remove backtick char in shader code
        if (!line.empty() && line.at(0) == '`')
        {
            line.erase(0, 1);
        }
        code << line << std::endl;
    }

    auto codeStr = code.str();

    return codeStr;
}

namespace {

/**
 * @brief Returns whether two characters at the end and start of two code lines can't be separated.
 *
 * Milkdrop joins the lines without a separator. Where that can merge the two characters into
 * one token, e.g. parts of a name or number, or operators like "+=" or "//", the lines must be
 * joined. Everywhere else, a line break gives the same tokens and keeps the line numbers.
 */
auto MustJoin(char last, char first) -> bool
{
    auto canMerge = [](char character) {
        switch (character)
        {
            case ' ':
            case '\t':
            case '\r':
            case '\n':
            case '\v':
            case '\f':
            case ';':
            case ',':
            case '(':
            case ')':
            case '[':
            case ']':
            case '?':
            case ':':
                return false;
            default:
                return true;
        }
    };

    return canMerge(last) && canMerge(first);
}

/**
 * @brief Replaces everything Milkdrop accepts, but projectM's expression parser doesn't.
 */
void ReplaceMilkdropSyntax(EquationCode& equations)
{
    // MilkDrop 3 has four variables with a dot in their name, which isn't possible in projectM's expression parser.
    auto const isNameCharacter = [](char character) {
        return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
    };
    auto const isSpace = [](char character) {
        return std::isspace(static_cast<unsigned char>(character)) != 0;
    };
    auto const lowerCode = Utils::ToLower(equations.Code());
    std::vector<EquationCode::Replacement> mouseVariables;
    for (size_t pos = lowerCode.find("mouse"); pos != std::string::npos; pos = lowerCode.find("mouse", pos + 5))
    {
        size_t next = pos + 5;
        while (next < lowerCode.size() && isSpace(lowerCode[next]))
        {
            next++;
        }
        if ((pos > 0 && isNameCharacter(lowerCode[pos - 1])) || next >= lowerCode.size() || lowerCode[next] != '.')
        {
            continue;
        }
        next++;
        while (next < lowerCode.size() && isSpace(lowerCode[next]))
        {
            next++;
        }
        if (next < lowerCode.size() && lowerCode[next] >= 'w' && lowerCode[next] <= 'z' &&
            (next + 1 == lowerCode.size() || !isNameCharacter(lowerCode[next + 1])))
        {
            mouseVariables.push_back({pos, next + 1 - pos, std::string("pm_mouse_") + lowerCode[next]});
        }
    }
    equations.Replace(mouseVariables);

    // Milkdrop reads a dot without any digits as zero.
    std::vector<EquationCode::Replacement> loneDots;
    {
        auto const& code = equations.Code();
        auto const isDigitAt = [&code](size_t pos) {
            return pos < code.size() && code[pos] >= '0' && code[pos] <= '9';
        };
        for (size_t pos = code.find_first_of("./"); pos != std::string::npos; pos = code.find_first_of("./", pos + 1))
        {
            if (code[pos] == '/')
            {
                // Skip comments, the ones until the end of the line are already removed.
                if (code.compare(pos, 2, "/*") == 0)
                {
                    pos = code.find("*/", pos + 2);
                    if (pos == std::string::npos)
                    {
                        break;
                    }
                    pos++;
                }
                continue;
            }
            if ((pos == 0 || !isDigitAt(pos - 1)) && !isDigitAt(pos + 1))
            {
                loneDots.push_back({pos, 1, ".0"});
            }
        }
    }
    equations.Replace(loneDots);

    // Inside parentheses, Milkdrop ignores a semicolon in front of an operator: "(a; * b)" is "(a * b)".
    auto const& code = equations.Code();
    int depth{0};
    std::vector<EquationCode::Replacement> ignoredSemicolons;
    for (size_t pos{0}; pos < code.size(); ++pos)
    {
        if (code[pos] == '(')
        {
            ++depth;
        }
        else if (code[pos] == ')')
        {
            depth = std::max(0, depth - 1);
        }
        else if (code[pos] == ';' && depth > 0)
        {
            // All semicolons up to the next other character have the same meaning.
            auto const next = std::min(code.find_first_not_of("; \t\r\n", pos), code.size());
            if (next < code.size() &&
                std::string("+-*/%^&|<>=").find(code[next]) != std::string::npos &&
                code.compare(next, 2, "/*") != 0)
            {
                for (size_t semicolon = pos; semicolon < next; semicolon++)
                {
                    if (code[semicolon] == ';')
                    {
                        ignoredSemicolons.push_back({semicolon, 1, " "});
                    }
                }
            }
            pos = next - 1;
        }
    }
    equations.Replace(ignoredSemicolons);
}

} // anonymous namespace

auto PresetFileParser::GetEquationCode(const std::string& keyPrefix) const -> EquationCode
{
    EquationCode code;

    char lastCharacter{'\n'}; //!< Last character of the code so far.
    int pendingLineBreaks{};   //!< Line breaks between the code so far and the next line with code.

    int index{};
    for (auto const* codeLine : FindCodeLines(keyPrefix))
    {
        const auto& line = *codeLine;
        ++index;

        // Same as Milkdrop's ReadCode() and StripLinefeedCharsAndComments(): Skip a leading backtick and cut off
        // // and \\ comments until the end of the line.
        size_t start = (!line.empty() && line.at(0) == '`') ? 1 : 0;
        size_t end = start;
        while (end < line.length())
        {
            if (end + 1 < line.length() &&
                ((line[end] == '/' && line[end + 1] == '/') || (line[end] == '\\' && line[end + 1] == '\\')))
            {
                break;
            }
            ++end;
        }

        if (index > 1)
        {
            pendingLineBreaks++;
        }

        if (end == start)
        {
            continue;
        }

        // Milkdrop joins the lines without a separator. Keep the line breaks where this gives the same tokens, so
        // compiler errors keep the line numbers of the preset.
        if (code.Empty() || !MustJoin(lastCharacter, line[start]))
        {
            for (; pendingLineBreaks > 0; pendingLineBreaks--)
            {
                code.AppendLineBreak();
            }
        }
        pendingLineBreaks = 0;

        code.Append(line.substr(start, end - start), index, static_cast<int>(start) + 1);
        lastCharacter = line[end - 1];
    }

    ReplaceMilkdropSyntax(code);

    return code;
}

auto PresetFileParser::GetInt(const std::string& key, int defaultValue) const -> int
{
    auto lowerKey = ToLower(key);
    if (m_presetValues.find(lowerKey) != m_presetValues.end())
    {
        try
        {
            return std::stoi(m_presetValues.at(lowerKey));
        }
        catch (std::logic_error&)
        {
        }
    }

    return defaultValue;
}

auto PresetFileParser::GetFloat(const std::string& key, float defaultValue) const -> float
{
    auto lowerKey = ToLower(key);
    if (m_presetValues.find(lowerKey) != m_presetValues.end())
    {
        std::istringstream iss(m_presetValues.at(lowerKey));
        iss.imbue(std::locale("C"));
        float f;
        iss >> f;
        // Values like "nan" or "inf" would spread through all calculations.
        if (iss.fail() || !std::isfinite(f))
        {
            return defaultValue;
        }
        return f;
    }

    return defaultValue;
}

auto PresetFileParser::GetBool(const std::string& key, bool defaultValue) const -> bool
{
    return GetInt(key, static_cast<int>(defaultValue)) > 0;
}

auto PresetFileParser::GetString(const std::string& key, const std::string& defaultValue) const -> std::string
{
    auto lowerKey = ToLower(key);
    if (m_presetValues.find(lowerKey) != m_presetValues.end())
    {
        return m_presetValues.at(lowerKey);
    }

    return defaultValue;
}

const std::map<std::string, std::string>& PresetFileParser::PresetValues() const
{
    return m_presetValues;
}

void PresetFileParser::ParseLine(const std::string& line)
{
    // Search for first delimiter, either space or equal
    auto varNameDelimiterPos = line.find_first_of(" =");

    if (varNameDelimiterPos == std::string::npos)
    {
        // Empty line or no delimiter found, skip.
        return;
    }

    if (varNameDelimiterPos == 0)
    {
        // Delimiter at start of line. It has no key, but as in Milkdrop, it still separates the lines around it.
        m_lines.push_back({});
        return;
    }

    // Convert key to lower case, as INI functions are not case-sensitive.
    std::string varName(ToLower(std::string(line.begin(), line.begin() + varNameDelimiterPos)));
    std::string value(line.begin() + varNameDelimiterPos + 1, line.end());

    // Values use the first occurrence. Code blocks can also use a later one, see FindCodeLines().
    m_presetValues.emplace(varName, value);
    m_firstLines.emplace(varName, m_lines.size());
    m_lines.push_back({std::move(varName), std::move(value)});
}

auto PresetFileParser::ToLower(std::string str) -> std::string
{
    std::transform(str.begin(), str.end(), str.begin(),
                   [](unsigned char c){ return std::tolower(c); }
    );

    return str;
}

} // namespace MilkdropPreset
} // namespace libprojectM
