#include <MilkdropPreset/SystemClock.hpp>

#include <gtest/gtest.h>

using libprojectM::MilkdropPreset::SystemClock;

TEST(SystemClock, ValuesInRange)
{
    auto const clock = SystemClock::Now();
    EXPECT_TRUE(clock.year >= 2026);
    EXPECT_TRUE(clock.month >= 1 && clock.month <= 12);
    EXPECT_TRUE(clock.day >= 1 && clock.day <= 31);
    EXPECT_TRUE(clock.weekday >= 1 && clock.weekday <= 7);
    EXPECT_TRUE(clock.milliseconds >= 0 && clock.milliseconds < 1000);
    EXPECT_TRUE(clock.TotalSeconds() >= 0.0 && clock.TotalSeconds() < 86401.0);
}

TEST(SystemClock, SecondsSinceMidnight)
{
    SystemClock clock;
    clock.hour = 13;
    clock.minute = 2;
    clock.second = 3;
    clock.milliseconds = 500;
    EXPECT_DOUBLE_EQ(clock.TotalSeconds(), 46923.5);
}

TEST(SystemClock, FindsAssignments)
{
    EXPECT_TRUE(SystemClock::IsAssigned("day = 5;", "day"));
    EXPECT_TRUE(SystemClock::IsAssigned("q1=1;Second+=1;", "second"));
    EXPECT_TRUE(SystemClock::IsAssigned("day=", "day"));
    EXPECT_FALSE(SystemClock::IsAssigned("q1 = day;", "day"));
    EXPECT_FALSE(SystemClock::IsAssigned("q1 = if(day == 5, 1, 0);", "day"));
    EXPECT_FALSE(SystemClock::IsAssigned("today = 5; day2 = 1;", "day"));
    EXPECT_FALSE(SystemClock::IsAssigned("q1 = day", "day"));
    EXPECT_FALSE(SystemClock::IsAssigned("", "day"));
}
