#include "AudioVariables.hpp"

#include "Utils.hpp"

#include <algorithm>
#include <cctype>

namespace libprojectM {
namespace MilkdropPreset {

// In the order of Audio::ExtraValue.
static constexpr std::array<const char*, 35> variableNames{{
    "beat_pulse", "beat_phase", "beat_bpm", "beat_conf", "beat_count", "bar_phase",
    "onset", "onset_kick", "onset_snare", "onset_hat", "voice", "voice_att",
    "band1", "band2", "band3", "band4", "band5", "band6",
    "band7", "band8", "band1_att", "band2_att", "band3_att", "band4_att",
    "band5_att", "band6_att", "band7_att", "band8_att", "daw_play", "daw_bpm",
    "daw_pos", "daw_time", "daw_bar", "daw_sig_num", "daw_sig_den",
}};

auto AudioVariables::FindAssigned(const std::string& code) -> Names
{
    auto const isNameCharacter = [](char character) {
        return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
    };

    Names assigned;
    for (size_t position = 0; position < code.size();)
    {
        if (!isNameCharacter(code[position]))
        {
            position++;
            continue;
        }

        size_t const start = position;
        while (position < code.size() && isNameCharacter(code[position]))
        {
            position++;
        }

        // An assignment is "=", or an operator followed by "=", but not "==".
        size_t next = position;
        while (next < code.size() && std::isspace(static_cast<unsigned char>(code[next])) != 0)
        {
            next++;
        }
        if (next < code.size() && std::string("+-*/%|&^").find(code[next]) != std::string::npos)
        {
            next++;
        }
        if (next >= code.size() || code[next] != '=' || (next + 1 < code.size() && code[next + 1] == '='))
        {
            continue;
        }

        std::string const name = Utils::ToLower(code.substr(start, position - start));
        auto const found = std::find(variableNames.begin(), variableNames.end(), name);
        if (found != variableNames.end())
        {
            assigned.set(static_cast<size_t>(found - variableNames.begin()));
        }
    }

    return assigned;
}

void AudioVariables::Register(projectm_eval_context* context)
{
    for (size_t i = 0; i < variableNames.size(); i++)
    {
        m_variables[i] = projectm_eval_context_register_variable(context, variableNames[i]);
    }
}

void AudioVariables::Load(const Audio::ExtraValues& values, const Names& ownNames)
{
    for (size_t i = 0; i < variableNames.size(); i++)
    {
        if (m_variables[i] != nullptr && !ownNames[i])
        {
            *m_variables[i] = static_cast<PRJM_EVAL_F>(values[i]);
        }
    }
}

} // namespace MilkdropPreset
} // namespace libprojectM
