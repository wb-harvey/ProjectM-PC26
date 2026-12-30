#include "EquationCode.hpp"

#include <algorithm>
#include <utility>

namespace libprojectM {
namespace MilkdropPreset {

EquationCode::EquationCode(std::string code)
    : m_code(std::move(code))
{
}

EquationCode::EquationCode(const char* code)
    : m_code(code != nullptr ? code : "")
{
}

auto EquationCode::Code() const -> const std::string&
{
    return m_code;
}

auto EquationCode::Empty() const -> bool
{
    return m_code.empty();
}

void EquationCode::Append(const std::string& text, int presetLine, int presetColumn)
{
    if (text.empty())
    {
        return;
    }

    m_segments.push_back({m_currentLine, m_currentLineLength + 1, presetLine, presetColumn});
    m_code.append(text);
    m_currentLineLength += static_cast<int>(text.length());
}

void EquationCode::AppendLineBreak()
{
    m_code.push_back('\n');
    m_currentLine++;
    m_currentLineLength = 0;
}

void EquationCode::Replace(const std::vector<Replacement>& replacements)
{
    if (replacements.empty())
    {
        return;
    }

    auto const findLineStarts = [](const std::string& code) {
        std::vector<size_t> starts{0};
        for (size_t pos = code.find('\n'); pos != std::string::npos; pos = code.find('\n', pos + 1))
        {
            starts.push_back(pos + 1);
        }
        return starts;
    };

    auto const oldLineStarts = findLineStarts(m_code);

    std::string newCode;
    newCode.reserve(m_code.size() + replacements.size());
    std::vector<size_t> newPositions; // Positions of all segments in the new code.
    newPositions.reserve(m_segments.size());

    size_t oldPosition{0};
    auto const addSegmentsBefore = [&](size_t end) {
        // Everything from oldPosition to end is copied unchanged.
        while (newPositions.size() < m_segments.size())
        {
            auto const& segment = m_segments[newPositions.size()];
            auto const position = oldLineStarts.at(static_cast<size_t>(segment.codeLine) - 1) + static_cast<size_t>(segment.codeColumn) - 1;
            if (position >= end)
            {
                break;
            }
            newPositions.push_back(newCode.size() + (position > oldPosition ? position - oldPosition : 0));
        }
    };

    for (auto const& replacement : replacements)
    {
        addSegmentsBefore(replacement.position + 1);
        newCode.append(m_code, oldPosition, replacement.position - oldPosition);
        newCode.append(replacement.text);
        oldPosition = replacement.position + replacement.length;
        auto const removedStart = m_code.begin() + static_cast<std::ptrdiff_t>(replacement.position);
        newCode.append(static_cast<size_t>(std::count(removedStart, removedStart + static_cast<std::ptrdiff_t>(replacement.length), '\n')), '\n');
    }
    addSegmentsBefore(std::string::npos);
    newCode.append(m_code, oldPosition, std::string::npos);
    m_code = std::move(newCode);

    auto const newLineStarts = findLineStarts(m_code);
    size_t line{0};
    for (size_t index = 0; index < m_segments.size(); index++)
    {
        while (line + 1 < newLineStarts.size() && newLineStarts[line + 1] <= newPositions[index])
        {
            line++;
        }
        m_segments[index].codeLine = static_cast<int>(line) + 1;
        m_segments[index].codeColumn = static_cast<int>(newPositions[index] - newLineStarts[line]) + 1;
    }
    m_currentLine = static_cast<int>(newLineStarts.size());
    m_currentLineLength = static_cast<int>(m_code.size() - newLineStarts.back());
}

auto EquationCode::PresetLocation(int compilerLine, int compilerColumn) const -> Location
{
    // 1-based column in the code line.
    const int codeColumn = compilerLine <= 1 ? compilerColumn + 1 : compilerColumn;

    // The last part that starts at or before the location.
    const Segment* match{nullptr};
    for (const auto& segment : m_segments)
    {
        if (segment.codeLine < compilerLine ||
            (segment.codeLine == compilerLine && segment.codeColumn <= codeColumn))
        {
            match = &segment;
        }
    }

    // Without a map, the code lines are the preset lines.
    if (match == nullptr)
    {
        return {compilerLine, codeColumn};
    }

    // A line without code of its own, e.g. an empty line: count lines from the last part.
    if (match->codeLine < compilerLine)
    {
        return {match->presetLine + (compilerLine - match->codeLine), codeColumn};
    }

    return {match->presetLine, match->presetColumn + (codeColumn - match->codeColumn)};
}

auto EquationCode::FormatPresetLocation(int compilerLine, int compilerColumn) const -> std::string
{
    const auto location = PresetLocation(compilerLine, compilerColumn);
    return "(L" + std::to_string(location.line) + " C" + std::to_string(location.column) + ")";
}

} // namespace MilkdropPreset
} // namespace libprojectM
