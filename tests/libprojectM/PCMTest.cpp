#include <gtest/gtest.h>

#include <Audio/AudioConstants.hpp>
#include <Audio/PCM.hpp>

#include <projectM-4/audio.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

TEST(PCM, MaxSamplesIsStoredBufferSize)
{
    EXPECT_EQ(projectm_pcm_get_max_samples(), static_cast<unsigned int>(libprojectM::Audio::AudioBufferSamples));
}

TEST(PCM, RecoversFromInvalidSamples)
{
    for (float const invalid : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), 1.0e38f})
    {
        libprojectM::Audio::PCM pcm;
        std::vector<float> const damaged(1470, invalid);
        pcm.Add(damaged.data(), 2, 735);
        pcm.UpdateFrameAudioData(1.0 / 60.0, 0);

        size_t position{0};
        for (uint32_t frame = 1; frame < 3000; frame++)
        {
            std::vector<float> music(1470);
            for (auto& sample : music)
            {
                sample = 0.5f * std::sin(static_cast<float>(position++) * 0.02f);
            }
            pcm.Add(music.data(), 2, 735);
            pcm.UpdateFrameAudioData(1.0 / 60.0, frame);
        }

        auto const data = pcm.GetFrameAudioData();
        EXPECT_NEAR(data.bass, 1.0f, 0.5f) << invalid;
        EXPECT_NEAR(data.bassAtt, 1.0f, 0.5f) << invalid;
        EXPECT_TRUE(std::isfinite(data.vol)) << invalid;
        EXPECT_GT(*std::max_element(data.spectrumNormalized.begin(), data.spectrumNormalized.end()), 0.1f) << invalid;
        for (auto const value : data.extra)
        {
            EXPECT_TRUE(std::isfinite(value)) << invalid;
        }
    }
}

TEST(PCM, NoSamples)
{
    libprojectM::Audio::PCM pcm;
    pcm.Add(static_cast<const float*>(nullptr), 2, 100);
    pcm.UpdateFrameAudioData(1.0 / 60.0, 0);
}
