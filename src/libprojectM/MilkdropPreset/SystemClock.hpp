#pragma once

#include <string>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Local date and time, for the clock variables of BeatDrop and "iDate".
 */
struct SystemClock {
    int year{0};
    int month{0};   //!< 1 to 12.
    int day{0};     //!< 1 to 31.
    int weekday{0}; //!< 1 (Monday) to 7 (Sunday).
    int hour{0};
    int minute{0};
    int second{0};
    int milliseconds{0};

    /**
     * @brief Returns the current local date and time. All values are 0 if the time is unknown.
     */
    static auto Now() -> SystemClock;

    /**
     * @brief Returns the seconds since midnight, including the fraction.
     */
    auto TotalSeconds() const -> double;

    /**
     * @brief Checks if equations set a variable. Its value then belongs to the preset, not to the clock.
     * @param code The equations.
     * @param name The variable name, in lower case.
     * @return true if the code has an assignment to this variable.
     */
    static auto IsAssigned(const std::string& code, const std::string& name) -> bool;
};

} // namespace MilkdropPreset
} // namespace libprojectM
