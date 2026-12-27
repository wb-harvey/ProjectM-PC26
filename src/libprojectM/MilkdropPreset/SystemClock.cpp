#include "SystemClock.hpp"

#include <cctype>
#include <chrono>
#include <cstring>
#include <ctime>

namespace libprojectM {
namespace MilkdropPreset {

auto SystemClock::Now() -> SystemClock
{
    auto const now = std::chrono::system_clock::now();
    std::time_t const seconds = std::chrono::system_clock::to_time_t(now);
    std::tm date{};
#ifdef _WIN32
    bool const isValid = localtime_s(&date, &seconds) == 0;
#else
    bool const isValid = localtime_r(&seconds, &date) != nullptr;
#endif

    SystemClock clock;
    if (isValid)
    {
        auto const fraction = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
        clock.year = date.tm_year + 1900;
        clock.month = date.tm_mon + 1;
        clock.day = date.tm_mday;
        clock.weekday = date.tm_wday == 0 ? 7 : date.tm_wday;
        clock.hour = date.tm_hour;
        clock.minute = date.tm_min;
        clock.second = date.tm_sec;
        clock.milliseconds = static_cast<int>(fraction);
    }
    return clock;
}

auto SystemClock::TotalSeconds() const -> double
{
    return hour * 3600.0 + minute * 60.0 + second + milliseconds * 0.001;
}

auto SystemClock::IsAssigned(const std::string& code, const std::string& name) -> bool
{
    auto const isNameCharacter = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '.';
    };

    for (size_t start = 0; start + name.length() <= code.length(); ++start)
    {
        // Variable names are not case-sensitive in equations.
        size_t length = 0;
        while (length < name.length() && std::tolower(static_cast<unsigned char>(code[start + length])) == name[length])
        {
            ++length;
        }
        size_t pos = start + length;
        if (length < name.length() || (start > 0 && isNameCharacter(code[start - 1])) ||
            (pos < code.length() && isNameCharacter(code[pos])))
        {
            continue;
        }

        while (pos < code.length() && std::isspace(static_cast<unsigned char>(code[pos])) != 0)
        {
            ++pos;
        }
        if (pos < code.length() && std::strchr("+-*/%|&^", code[pos]) != nullptr)
        {
            ++pos;
        }
        if (pos < code.length() && code[pos] == '=' && (pos + 1 == code.length() || code[pos + 1] != '='))
        {
            return true;
        }
    }
    return false;
}

} // namespace MilkdropPreset
} // namespace libprojectM
