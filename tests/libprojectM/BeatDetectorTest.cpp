#include <gtest/gtest.h>

#include <Audio/BeatDetector.hpp>

#include <cmath>
#include <cstdlib>
#include <functional>

using libprojectM::Audio::BeatDetector;
namespace Audio = libprojectM::Audio;

namespace {

/**
 * Plays a generated signal, and calls a function after each frame.
 */
void Play(BeatDetector& detector, float seconds, int fps, const std::function<float(float)>& signal, const std::function<void(float)>& frame = {}, float loudness = 0.2f)
{
    static BeatDetector::History left;
    static BeatDetector::History right;
    left.fill(0.0f);
    right.fill(0.0f);
    size_t position{};
    size_t total{};
    for (int f = 1; f <= static_cast<int>(seconds * static_cast<float>(fps)); f++)
    {
        for (; total < static_cast<size_t>(f) * 44100 / fps; total++)
        {
            left[position] = right[position] = 128.0f * signal(static_cast<float>(total) / 44100.0f);
            position = (position + 1) % Audio::HistorySamples;
        }
        detector.Update(left, right, position, 1.0 / fps, 128.0f * loudness);
        if (frame)
        {
            frame(static_cast<float>(f) / static_cast<float>(fps));
        }
    }
}

auto Drum(float bpm) -> std::function<float(float)>
{
    return [bpm](float time) {
        float const position = std::fmod(time, 60.0f / bpm);
        return 0.7f * std::exp(-position * 25.0f) * std::sin(6.2831853f * 60.0f * position);
    };
}

} // namespace

TEST(BeatDetector, SilenceHasNoBeat)
{
    BeatDetector detector;
    Play(detector, 6.0f, 60, [](float) { return 0.0f; }, [&](float) {
        EXPECT_FLOAT_EQ(detector.Values()[Audio::BeatPulse], 0.0f);
        EXPECT_FLOAT_EQ(detector.Values()[Audio::Onset], 0.0f);
    });
    EXPECT_FLOAT_EQ(detector.Values()[Audio::BeatConf], 0.0f);
    EXPECT_FLOAT_EQ(detector.Values()[Audio::Voice], 0.0f);
}

TEST(BeatDetector, FindsTempo)
{
    for (float const bpm : {75.0f, 100.0f, 127.8f, 150.0f, 174.0f})
    {
        for (int const fps : {30, 60, 144})
        {
            BeatDetector detector;
            int kicks{};
            float previousCount{-1.0f};
            float previousPhase{};
            float worst{};
            int beats{};
            Play(detector, 14.0f, fps, Drum(bpm), [&](float time) {
                auto const& values = detector.Values();
                if (time > 9.0f)
                {
                    kicks += values[Audio::OnsetKick] == 1.0f ? 1 : 0;
                    float error = values[Audio::BeatPhase] - std::fmod(time * bpm / 60.0f, 1.0f);
                    error -= std::round(error);
                    worst = std::max(worst, std::fabs(error) * 60.0f / bpm);
                    if (previousCount >= 0.0f && values[Audio::BeatCount] != previousCount)
                    {
                        beats++;
                    }
                    else
                    {
                        EXPECT_TRUE(previousCount < 0.0f || values[Audio::BeatPhase] >= previousPhase);
                    }
                    previousCount = values[Audio::BeatCount];
                    previousPhase = values[Audio::BeatPhase];
                }
            });
            EXPECT_NEAR(detector.Values()[Audio::BeatBpm], bpm, 0.008f * bpm);
            EXPECT_TRUE(detector.Values()[Audio::BeatConf] > 0.7f);
            EXPECT_NEAR(static_cast<float>(beats), 5.0f * bpm / 60.0f, 1.1f);
            EXPECT_NEAR(static_cast<float>(kicks), 5.0f * bpm / 60.0f, 1.1f);
            EXPECT_TRUE(worst < 0.05f);
#ifdef BEAT_TEST_VERBOSE
            std::cout << bpm << " at " << fps << ": " << detector.Values()[Audio::BeatBpm] << " conf " << detector.Values()[Audio::BeatConf] << " kicks " << kicks << " beats " << beats << " worst " << worst * 1000 << " ms\n";
#endif
        }
    }
}

TEST(BeatDetector, NoiseHasNoClearBeat)
{
    BeatDetector detector;
    Play(detector, 10.0f, 60, [](float) { return 0.3f * (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX) - 0.5f); });
    EXPECT_TRUE(detector.Values()[Audio::BeatConf] < 0.3f);
}

TEST(BeatDetector, Bands)
{
    BeatDetector detector;
    // Noise first, then only a tone at 3 kHz, which is in band 5.
    Play(detector, 5.0f, 60, [](float) { return 0.1f * (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX) - 0.5f); });
    Play(detector, 0.2f, 60, [](float time) { return 0.1f * std::sin(6.2831853f * 3000.0f * time); });
    auto const& values = detector.Values();
    EXPECT_TRUE(values[Audio::Band1 + 4] > 1.5f);
    EXPECT_TRUE(values[Audio::Band1 + 1] < 0.3f);
    EXPECT_TRUE(values[Audio::Band1 + 7] < 0.3f);
}

TEST(BeatDetector, KickAndSnareInQuietMusic)
{
    BeatDetector detector;
    int kicks{};
    int snares{};
    int wrong{};
    // A kick every half second and a noise burst in between, very quiet.
    Play(detector, 8.0f, 60, [](float time) {
        float const position = std::fmod(time, 0.5f);
        float const noise = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX) - 0.5f;
        return 0.02f * (0.8f * std::exp(-position * 25.0f) * std::sin(6.2831853f * 60.0f * position)
                        + 0.3f * std::exp(-std::fmod(time + 0.25f, 0.5f) * 60.0f) * noise); }, [&](float time) {
        if (time > 4.0f)
        {
            bool const nearKick = std::fmod(time + 0.05f, 0.5f) < 0.2f;
            bool const kick = detector.Values()[Audio::OnsetKick] == 1.0f;
            bool const snare = detector.Values()[Audio::OnsetSnare] == 1.0f;
            kicks += kick;
            snares += snare;
            wrong += (kick && !nearKick) + (snare && nearKick);
        } }, 0.0023f);
    EXPECT_NEAR(static_cast<float>(kicks), 8.0f, 1.1f);
    EXPECT_NEAR(static_cast<float>(snares), 8.0f, 1.1f);
    EXPECT_TRUE(wrong == 0);
}
