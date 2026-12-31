#include "Audio/PCM.hpp"

#include <mutex>

#include <algorithm>
#include <cmath>

namespace libprojectM {
namespace Audio {

namespace {

/**
 * @brief Replaces invalid samples with silence and limits the others.
 * The averages used to detect the volume would never recover from an infinite value or NaN, and only slowly from a
 * very large one. Normal samples are between -1 and 1.
 */
auto SafeSample(float sample) -> float
{
    constexpr float limit{10.0f};
    return std::isfinite(sample) ? std::min(std::max(sample, -limit), limit) : 0.0f;
}

} // namespace

template<
    int signalAmplitude,
    int signalOffset,
    typename SampleType>
void PCM::AddToBuffer(
    SampleType const* const samples,
    uint32_t channels,
    size_t const sampleCount)
{
    if (samples == nullptr || channels == 0 || sampleCount == 0)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(m_pcmMutex);
    for (size_t i = 0; i < sampleCount; i++)
    {
        size_t const bufferOffset = (m_start + i) % AudioBufferSamples;
        m_inputBufferL[bufferOffset] = 128.0f * SafeSample((static_cast<float>(samples[0 + i * channels]) - float(signalOffset)) / float(signalAmplitude));
        if (channels > 1)
        {
            m_inputBufferR[bufferOffset] = 128.0f * SafeSample((static_cast<float>(samples[1 + i * channels]) - float(signalOffset)) / float(signalAmplitude));
        }
        else
        {
            m_inputBufferR[bufferOffset] = m_inputBufferL[bufferOffset];
        }

        size_t const historyOffset = (m_historyStart + i) % HistorySamples;
        m_historyL[historyOffset] = m_inputBufferL[bufferOffset];
        m_historyR[historyOffset] = m_inputBufferR[bufferOffset];
    }
    m_start = (m_start + sampleCount) % AudioBufferSamples;
    m_historyStart = (m_historyStart + sampleCount) % HistorySamples;
}

void PCM::Add(float const* const samples, uint32_t channels, size_t const count)
{
    AddToBuffer<1, 0>(samples, channels, count);
}
void PCM::Add(uint8_t const* const samples, uint32_t channels, size_t const count)
{
    AddToBuffer<128, 128>(samples, channels, count);
}
void PCM::Add(int16_t const* const samples, uint32_t channels, size_t const count)
{
    AddToBuffer<32768, 0>(samples, channels, count);
}

void PCM::UpdateFrameAudioData(double secondsSinceLastFrame, uint32_t frame)
{
    // 1. Copy audio data from input buffer (lock to prevent tearing with audio thread writes)
    {
        std::lock_guard<std::mutex> lock(m_pcmMutex);
        CopyNewWaveformData(m_inputBufferL, m_waveformL);
        CopyNewWaveformData(m_inputBufferR, m_waveformR);
    }

    // 2. Update spectrum analyzer data for both channels
    UpdateSpectrum(m_waveformL, m_spectrumL);
    UpdateSpectrum(m_waveformR, m_spectrumR);

    // The mix has to be made before the channels are aligned, as each of them is shifted by a different distance.
    bool const leftChannelLevels = m_leftChannelLevels;
    WaveformBuffer mixedWaveform{};
    if (!leftChannelLevels)
    {
        for (size_t sample = 0; sample < AudioBufferSamples; sample++)
        {
            mixedWaveform[sample] = 0.5f * (m_waveformL[sample] + m_waveformR[sample]);
        }
    }

    // 3. Align waveforms
    m_alignL.Align(m_waveformL);
    m_alignR.Align(m_waveformR);

    // 4. Update beat detection values. They come from the aligned mix of both channels, as in MilkDrop 2 Web, or from the
    // aligned left channel, as in MilkDrop for Windows. Many presets add these values up over time, so small differences
    // would change the whole picture.
    if (!leftChannelLevels)
    {
        m_alignMix.Align(mixedWaveform);
    }
    SpectrumBuffer levelSpectrum{};
    UpdateLevelSpectrum(leftChannelLevels ? m_waveformL : mixedWaveform, levelSpectrum);
    m_bass.Update(levelSpectrum, secondsSinceLastFrame, frame);
    m_middles.Update(levelSpectrum, secondsSinceLastFrame, frame);
    m_treble.Update(levelSpectrum, secondsSinceLastFrame, frame);

    UpdateNormalizedSpectrum(secondsSinceLastFrame);
    m_beatDetector.Update(m_historyL, m_historyR, m_historyStart, secondsSinceLastFrame, m_averageLoudness);
    m_secondsSinceLastFrame = static_cast<float>(secondsSinceLastFrame);
}

void PCM::SetLeftChannelLevels(bool enabled)
{
    m_leftChannelLevels = enabled;
}

auto PCM::LeftChannelLevels() const -> bool
{
    return m_leftChannelLevels;
}

auto PCM::GetFrameAudioData() const -> FrameAudioData
{
    FrameAudioData data{};

    std::copy(m_waveformL.begin(), m_waveformL.begin() + WaveformSamples, data.waveformLeft.begin());
    std::copy(m_waveformR.begin(), m_waveformR.begin() + WaveformSamples, data.waveformRight.begin());
    std::copy(m_spectrumL.begin(), m_spectrumL.begin() + SpectrumSamples, data.spectrumLeft.begin());
    std::copy(m_spectrumR.begin(), m_spectrumR.begin() + SpectrumSamples, data.spectrumRight.begin());

    data.spectrumNormalized = m_spectrumNormalized;

    data.bass = m_bass.CurrentRelative();
    data.mid = m_middles.CurrentRelative();
    data.treb = m_treble.CurrentRelative();
    data.trebAbsolute = m_treble.Current();

    data.bassAtt = m_bass.AverageRelative();
    data.midAtt = m_middles.AverageRelative();
    data.trebAtt = m_treble.AverageRelative();

    data.vol = (data.bass + data.mid + data.treb) * 0.333f;
    data.volAtt = (data.bassAtt + data.midAtt + data.trebAtt) * 0.333f;

    data.secondsSinceLastFrame = m_secondsSinceLastFrame;
    data.extra = m_beatDetector.Values();

    return data;
}

void PCM::UpdateSpectrum(const WaveformBuffer& waveformData, SpectrumBuffer& spectrumData)
{
    std::vector<float> waveformSamples(AudioBufferSamples);
    std::vector<float> spectrumValues;

    size_t oldI{0};
    for (size_t i = 0; i < AudioBufferSamples; i++)
    {
        // Damp the input into the FFT a bit, to reduce high-frequency noise:
        waveformSamples[i] = 0.5f * (waveformData[i] + waveformData[oldI]);
        oldI = i;
    }

    m_fft.TimeToFrequencyDomain(waveformSamples, spectrumValues);

    std::copy(spectrumValues.begin(), spectrumValues.end(), spectrumData.begin());
}

void PCM::UpdateLevelSpectrum(const WaveformBuffer& alignedWaveform, SpectrumBuffer& spectrumData)
{
    // The samples are not damped here, and the unused ones after the aligned part (zeros) are included.
    std::vector<float> const waveformSamples(alignedWaveform.begin(), alignedWaveform.end());
    std::vector<float> spectrumValues;

    m_fft.TimeToFrequencyDomain(waveformSamples, spectrumValues);

    std::copy(spectrumValues.begin(), spectrumValues.end(), spectrumData.begin());
}

void PCM::UpdateNormalizedSpectrum(double secondsSinceLastFrame)
{
    // The rules and numbers in here were found by measuring what MilkDrop 3.40 shows for known sounds.
    constexpr size_t count = SpectrumSamples * 2;
    constexpr float quietest = 128.0f * 0.0005f;
    auto const seconds = static_cast<float>(std::min(std::max(secondsSinceLastFrame, 0.0), 0.25));

    std::vector<float> samples(count);
    size_t const start = m_historyStart.load() + HistorySamples - count;
    float energy{};
    for (size_t i = 0; i < count; i++)
    {
        size_t const index = (start + i) % HistorySamples;
        samples[i] = (m_historyL[index] + m_historyR[index]) * 0.5f;
        energy += samples[i] * samples[i];
    }

    // An automatic volume: it follows louder music within about two seconds, and quieter music more slowly.
    float const loudness = std::sqrt(energy / static_cast<float>(count));
    if (loudness > quietest)
    {
        m_secondsWithSound += seconds;
    }
    float const duration = loudness > m_averageLoudness ? std::min(2.0f, std::max(0.05f, m_secondsWithSound)) : 5.0f;
    m_averageLoudness += (loudness - m_averageLoudness) * (1.0f - std::exp(-seconds / duration));

    std::vector<float> spectrum;
    m_plainFft.TimeToFrequencyDomain(samples, spectrum);
    for (size_t i = 0; i < SpectrumSamples; i++)
    {
        // A sine wave with an amplitude of 1 has a magnitude of a quarter of the sample count.
        float const amplitude = spectrum[i] * 4.0f / static_cast<float>(count);
        float const frequency = (static_cast<float>(i) + 0.5f) * 22050.0f / SpectrumSamples;
        float const lowCut = std::min(1.0f, frequency / 600.0f);
        float const value = 2.1f * lowCut * amplitude / std::max(m_averageLoudness, quietest) - 0.03f;
        m_spectrumNormalized[i] = std::min(std::max(value, 0.0f), 1.0f);
    }
}

void PCM::CopyNewWaveformData(const WaveformBuffer& source, WaveformBuffer& destination)
{
    auto const bufferStartIndex = m_start;

    for (size_t i = 0; i < AudioBufferSamples; i++)
    {
        destination[i] = source[(bufferStartIndex + i) % AudioBufferSamples];
    }
}


} // namespace Audio
} // namespace libprojectM
