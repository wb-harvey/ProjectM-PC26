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

TEST(PCM, LevelsUseBothChannels)
{
    // Sound in one channel is enough. The third sound is the same in both channels, but upside down in one: the mix is silent.
    for (int const test : {0, 1, 2})
    {
        libprojectM::Audio::PCM pcm;
        EXPECT_FALSE(pcm.LeftChannelLevels());
        std::vector<float> sound(1470, 0.0f);
        for (size_t i = 0; i < 735; i++)
        {
            float const sample = 0.5f * std::sin(static_cast<float>(i) * 0.02f);
            sound[i * 2] = test == 1 ? 0.0f : sample;
            sound[i * 2 + 1] = test == 0 ? 0.0f : test == 1 ? sample : -sample;
        }
        pcm.Add(sound.data(), 2, 735);
        pcm.UpdateFrameAudioData(1.0 / 60.0, 0);

        auto const data = pcm.GetFrameAudioData();
        if (test == 2)
        {
            EXPECT_FLOAT_EQ(data.bass, 1.0f);
        }
        else
        {
            EXPECT_GT(data.bass, 10.0f) << "channel " << test;
        }
    }
}

TEST(PCM, LevelsUseLeftChannelOnlyIfSelected)
{
    for (int const channel : {0, 1})
    {
        libprojectM::Audio::PCM pcm;
        pcm.SetLeftChannelLevels(true);
        EXPECT_TRUE(pcm.LeftChannelLevels());
        std::vector<float> sound(1470, 0.0f);
        for (size_t i = 0; i < 735; i++)
        {
            sound[i * 2 + channel] = 0.5f * std::sin(static_cast<float>(i) * 0.02f);
        }
        pcm.Add(sound.data(), 2, 735);
        pcm.UpdateFrameAudioData(1.0 / 60.0, 0);

        // The first sound after silence is far above the average. Without any sound, all values are 1.
        auto const data = pcm.GetFrameAudioData();
        if (channel == 0)
        {
            EXPECT_GT(data.bass, 10.0f);
        }
        else
        {
            EXPECT_FLOAT_EQ(data.bass, 1.0f);
            EXPECT_FLOAT_EQ(data.mid, 1.0f);
            EXPECT_FLOAT_EQ(data.treb, 1.0f);
        }
    }
}

TEST(PCM, LevelsUseAlignedWaveform)
{
    // Calculates the values a second time, with a plain Fourier transform of the waveform handed out for drawing.
    using namespace libprojectM::Audio;
    constexpr double pi = 3.14159265358979323846;
    double const rate = std::sqrt(0.9); // 60 frames per second, less than 50 frames drawn.

    PCM pcm;
    pcm.SetLeftChannelLevels(true);
    double average[3]{};
    size_t position{0};
    for (uint32_t frame = 0; frame < 12; frame++)
    {
        std::vector<float> sound(1470);
        for (size_t i = 0; i < 735; i++, position++)
        {
            auto const t = static_cast<double>(position);
            sound[i * 2] = static_cast<float>(0.4 * std::sin(t * 0.0157) + 0.2 * std::sin(t * 0.0627) + 0.1 * std::sin(t * 0.5015 + std::sin(t * 0.0003)));
            sound[i * 2 + 1] = static_cast<float>(0.3 * std::sin(t * 0.2));
        }
        pcm.Add(sound.data(), 2, 735);
        pcm.UpdateFrameAudioData(1.0 / 60.0, frame);
        auto const data = pcm.GetFrameAudioData();

        // Without a shift, the last samples would be the original ones, which can't be seen here.
        EXPECT_GT(std::abs(data.waveformLeft[0] - 128.0f * sound[(735 - AudioBufferSamples) * 2]), 0.01f) << "not shifted in frame " << frame;

        float const values[3]{data.bass, data.mid, data.treb};
        for (int band = 0; band < 3; band++)
        {
            double sum{0.0};
            for (int bin = SpectrumSamples * band / 6; bin < SpectrumSamples * (band + 1) / 6; bin++)
            {
                double real{0.0};
                double imaginary{0.0};
                for (int i = 0; i < WaveformSamples; i++)
                {
                    double const window = 0.5 - 0.5 * std::cos(2.0 * pi * i / AudioBufferSamples);
                    double const angle = 2.0 * pi * bin * i / (SpectrumSamples * 2);
                    real += data.waveformLeft[i] * window * std::cos(angle);
                    imaginary -= data.waveformLeft[i] * window * std::sin(angle);
                }
                sum += -0.02 * std::log(static_cast<double>(SpectrumSamples - bin) / SpectrumSamples) * std::hypot(real, imaginary);
            }
            average[band] = average[band] * rate + sum * (1.0 - rate);
            EXPECT_NEAR(values[band], sum / average[band], 0.01 * sum / average[band]) << "band " << band << ", frame " << frame;
        }
    }
}

TEST(PCM, NoSamples)
{
    libprojectM::Audio::PCM pcm;
    pcm.Add(static_cast<const float*>(nullptr), 2, 100);
    pcm.UpdateFrameAudioData(1.0 / 60.0, 0);
}
