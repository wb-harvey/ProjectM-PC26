#include "PresetFileParser.hpp"

#include <FilePath.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <regex>
#include <sstream>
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

auto PresetFileParser::GetCode(const std::string& keyPrefix) const -> std::string
{
    std::stringstream code;                        //!< The parsed code
    std::string key(keyPrefix.length() + 5, '\0'); //!< Allocate a string that can hold up to 5 digits.

    key.replace(0, keyPrefix.length(), keyPrefix);

    for (int index{1}; index <= 99999; ++index)
    {
        key.replace(keyPrefix.length(), 5, std::to_string(index));
        if (m_presetValues.find(key) == m_presetValues.end())
        {
            break;
        }

        auto line = m_presetValues.at(key);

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

auto PresetFileParser::GetExpressionCode(const std::string& keyPrefix) const -> std::string
{
    auto const code = GetCode(keyPrefix);

    std::string expression;
    expression.reserve(code.size());

    bool inComment{false};
    for (size_t pos{0}; pos < code.size(); ++pos)
    {
        auto const isLineEnd = code[pos] == '\n';

        if (inComment)
        {
            inComment = !isLineEnd;
        }
        else if (code.compare(pos, 2, "//") == 0 || code.compare(pos, 2, "\\\\") == 0)
        {
            inComment = true;
        }
        else if (!isLineEnd)
        {
            expression.push_back(code[pos]);
        }
    }

    // MilkDrop 3 has four variables with a dot in their name, which isn't possible in projectM's expression parser.
    static const std::regex mouseVariable("\\bmouse\\s*\\.\\s*([xyzw])\\b", std::regex::icase | std::regex::optimize);
    expression = std::regex_replace(expression, mouseVariable, "pm_mouse_$1");

    // Milkdrop reads a dot without any digits as zero.
    auto const isDigitAt = [&expression](size_t pos) {
        return pos < expression.size() && expression[pos] >= '0' && expression[pos] <= '9';
    };
    std::string withDigits;
    withDigits.reserve(expression.size() + 16);
    for (size_t pos{0}; pos < expression.size(); ++pos)
    {
        auto const hasDigitBefore = !withDigits.empty() && withDigits.back() >= '0' && withDigits.back() <= '9';
        withDigits.push_back(expression[pos]);
        if (expression[pos] == '.' && !hasDigitBefore && !isDigitAt(pos + 1))
        {
            withDigits.push_back('0');
        }
    }
    expression = std::move(withDigits);

    // Inside parentheses, Milkdrop ignores a semicolon in front of an operator: "(a; * b)" is "(a * b)".
    int depth{0};
    for (size_t pos{0}; pos < expression.size(); ++pos)
    {
        if (expression[pos] == '(')
        {
            ++depth;
        }
        else if (expression[pos] == ')')
        {
            depth = std::max(0, depth - 1);
        }
        else if (expression[pos] == ';' && depth > 0)
        {
            // All semicolons up to the next other character have the same meaning.
            auto const next = std::min(expression.find_first_not_of("; \t", pos), expression.size());
            if (next < expression.size() &&
                std::string("+-*/%^&|<>=").find(expression[next]) != std::string::npos &&
                expression.compare(next, 2, "/*") != 0)
            {
                std::replace(expression.begin() + static_cast<std::ptrdiff_t>(pos), expression.begin() + static_cast<std::ptrdiff_t>(next), ';', ' ');
            }
            pos = next - 1;
        }
    }

    return expression;
}

auto PresetFileParser::GetInt(const std::string& key, int defaultValue) const -> int
{
    if (m_presetValues.find(key) != m_presetValues.end())
    {
        try
        {
            return std::stoi(m_presetValues.at(key));
        }
        catch (std::logic_error&)
        {
        }
    }

    return defaultValue;
}

auto PresetFileParser::GetFloat(const std::string& key, float defaultValue) const -> float
{
    if (m_presetValues.find(key) != m_presetValues.end())
    {
        try
        {
            // Values like "nan" or "inf" would spread through all calculations.
            auto const value = std::stof(m_presetValues.at(key));
            return std::isfinite(value) ? value : defaultValue;
        }
        catch (std::logic_error&)
        {
        }
    }

    return defaultValue;
}

auto PresetFileParser::GetBool(const std::string& key, bool defaultValue) const -> bool
{
    return GetInt(key, static_cast<int>(defaultValue)) > 0;
}

auto PresetFileParser::GetString(const std::string& key, const std::string& defaultValue) const -> std::string
{
    if (m_presetValues.find(key) != m_presetValues.end())
    {
        return m_presetValues.at(key);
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

    if (varNameDelimiterPos == std::string::npos || varNameDelimiterPos == 0)
    {
        // Empty line, delimiter at start of line or no delimiter found, skip.
        return;
    }

    std::string varName(line.begin(), line.begin() + varNameDelimiterPos);
    std::string value(line.begin() + varNameDelimiterPos + 1, line.end());

    // Only add first occurrence to mimic Milkdrop behaviour
    if (!varName.empty() && m_presetValues.find(varName) == m_presetValues.end())
    {
        m_presetValues.emplace(std::move(varName), std::move(value));
    }
}

} // namespace MilkdropPreset
} // namespace libprojectM
