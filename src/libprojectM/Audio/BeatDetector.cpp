#include "BeatDetector.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace libprojectM {
namespace Audio {

namespace {

constexpr float HzPerBin = 44100.0f / static_cast<float>(HistorySamples);

auto Clamp01(float value) -> float
{
    return std::min(std::max(value, 0.0f), 1.0f);
}

auto Bin(float frequency) -> int
{
    return static_cast<int>(std::lround(frequency / HzPerBin));
}

auto Smoothing(float duration, float seconds) -> float
{
    return std::exp(-seconds / duration);
}

} // namespace

void BeatDetector::Update(const History& left, const History& right, size_t start, double secondsSinceLastFrame, float averageLoudness)
{
    // After a pause, only the last part matters.
    auto const seconds = static_cast<float>(std::min(std::max(secondsSinceLastFrame, 0.0), 0.25));
    m_age += seconds;
    m_sinceAnalysis += seconds;

    // With very high frame rates, there would be hardly any difference between two frames.
    if (m_sinceAnalysis >= 0.009f)
    {
        std::vector<float> middle(HistorySamples);
        std::vector<float> side(HistorySamples);
        for (size_t i = 0; i < HistorySamples; i++)
        {
            size_t const index = (start + i) % HistorySamples;
            middle[i] = (left[index] + right[index]) * 0.5f;
            side[i] = (left[index] - right[index]) * 0.5f;
        }

        std::vector<float> middleSpectrum;
        std::vector<float> sideSpectrum;
        m_fft.TimeToFrequencyDomain(middle, middleSpectrum);
        m_fft.TimeToFrequencyDomain(side, sideSpectrum);

        // Bring the music to the loudness of a usual recording. Silence is not amplified.
        float const volume = 128.0f * 0.2f / std::max(averageLoudness, 128.0f * 0.002f);

        std::swap(m_loudness, m_previousLoudness);
        for (size_t i = 0; i < Bins; i++)
        {
            // A sine wave at full volume has a magnitude of 128 * HistorySamples / 4.
            float const magnitude = (middleSpectrum[i] + sideSpectrum[i]) / (32.0f * HistorySamples);
            m_loudness[i] = std::log(1.0f + 1000.0f * volume * magnitude);
        }

        // Levels
        static constexpr std::array<float, 9> limits{{20.0f, 60.0f, 250.0f, 500.0f, 2000.0f, 4000.0f, 6000.0f, 12000.0f, 20000.0f}};
        for (size_t band = 0; band < m_bands.size(); band++)
        {
            float sum{};
            for (int i = Bin(limits[band]); i < Bin(limits[band + 1]); i++)
            {
                sum += middleSpectrum[i] + sideSpectrum[i];
            }
            m_bands[band].Update(sum, m_sinceAnalysis, m_age);
            m_values[Band1 + band] = m_bands[band].relative;
            m_values[Band1Att + band] = m_bands[band].relativeAtt;
        }

        // The lead voice is usually in the center of the stereo image, and it is made of few, loud frequencies.
        float voice{};
        float rest{0.001f};
        for (int i = Bin(250.0f); i < Bin(3500.0f); i++)
        {
            float const neighbors = (middleSpectrum[i - 2] + middleSpectrum[i - 1] + middleSpectrum[i + 1] + middleSpectrum[i + 2]) * 0.25f;
            float const tone = std::max(0.0f, middleSpectrum[i] - neighbors - 2.0f * sideSpectrum[i]);
            voice += tone;
            rest += middleSpectrum[i] + sideSpectrum[i];
        }
        m_voice.Update(voice, m_sinceAnalysis, m_age);
        // Noise reaches about 0.2, songs with a singer 0.25 to 0.35.
        float const clear = Clamp01((voice / rest - 0.2f) / 0.08f);
        m_values[Voice] = voice > 0.0f ? m_voice.relative * clear : 0.0f;
        m_values[VoiceAtt] += (m_values[Voice] - m_values[VoiceAtt]) * (1.0f - Smoothing(0.2f, m_sinceAnalysis));

        // Hits
        // Noise bursts and claps also have low frequencies, a kick drum has more of them than of the high ones.
        float const kick = std::max(0.0f, Rise(30.0f, 130.0f) - 0.7f * Rise(1500.0f, 6000.0f));
        float const all = Rise(30.0f, 16000.0f);
        m_hits[0].Update(all, m_sinceAnalysis);
        m_hits[1].Update(kick, m_sinceAnalysis);
        m_hits[2].Update(std::min(Rise(150.0f, 400.0f), Rise(1500.0f, 6000.0f)), m_sinceAnalysis);
        m_hits[3].Update(Rise(7000.0f, 16000.0f), m_sinceAnalysis);

        // The tempo needs all parts of the spectrum to count as much as we hear them, not mostly the high frequencies.
        float rise{};
        for (float frequency = 40.0f; frequency < 14000.0f; frequency *= 1.26f)
        {
            rise += Rise(frequency, frequency * 1.26f);
        }
        StoreRise(rise, m_sinceAnalysis);

        m_sinceTempo += m_sinceAnalysis;
        if (m_sinceTempo >= 0.2f)
        {
            m_sinceTempo = 0.0f;
            FindTempo();
        }

        m_sinceAnalysis = 0.0f;
    }

    float const fade = Smoothing(0.12f, seconds);
    for (size_t hit = 0; hit < m_hits.size(); hit++)
    {
        m_values[Onset + hit] = m_hits[hit].value;
        m_hits[hit].value *= fade;
    }

    AdvanceBeat(seconds);

    m_values[DawSignatureNumerator] = 4.0f;
    m_values[DawSignatureDenominator] = 4.0f;
}

auto BeatDetector::Values() const -> const ExtraValues&
{
    return m_values;
}

void BeatDetector::Level::Update(float current, float seconds, float age)
{
    // The same speeds as those of the bass, mid and treb values.
    float rate = std::pow(current > average ? 0.2f : 0.5f, 30.0f * seconds);
    average = average * rate + current * (1.0f - rate);

    rate = std::pow(age < 1.0f ? 0.9f : 0.992f, 30.0f * seconds);
    longAverage = longAverage * rate + current * (1.0f - rate);

    relative = longAverage < 0.001f ? 1.0f : current / longAverage;
    relativeAtt = longAverage < 0.001f ? 1.0f : average / longAverage;
}

void BeatDetector::Hit::Update(float rise, float seconds)
{
    last += seconds;
    if (last > 0.1f && rise > 2.0f * mean + 0.05f)
    {
        value = 1.0f;
        last = 0.0f;
    }

    float const rate = Smoothing(1.0f, seconds);
    mean = mean * rate + rise * (1.0f - rate);
}

auto BeatDetector::Rise(float fromHz, float toHz) const -> float
{
    int const from = Bin(fromHz);
    int const to = std::max(Bin(toHz), from + 1);
    float sum{};
    for (int i = from; i < to; i++)
    {
        sum += std::max(0.0f, m_loudness[i] - m_previousLoudness[i]);
    }
    return sum / static_cast<float>(to - from);
}

void BeatDetector::StoreRise(float rise, float seconds)
{
    m_envelopeTime += seconds;
    auto const count = static_cast<int>(m_envelopeTime * EnvelopeRate);
    if (count <= 0)
    {
        // Two frames in the same place, keep the larger one.
        m_envelope.back() = std::max(m_envelope.back(), rise);
        return;
    }
    m_envelopeTime -= static_cast<float>(count) / EnvelopeRate;

    std::move(m_envelope.begin() + count, m_envelope.end(), m_envelope.begin());
    std::fill(m_envelope.end() - count, m_envelope.end(), rise);
    m_envelopeFilled = std::min(m_envelopeFilled + count, EnvelopeSize);
}

void BeatDetector::FindTempo()
{
    constexpr int minLag = EnvelopeRate * 60 / 200;
    constexpr int maxLag = EnvelopeRate * 60 / 60;

    if (m_envelopeFilled < 3 * EnvelopeRate)
    {
        return;
    }

    // Only what is above the average of the surrounding half second counts, slightly smoothed.
    int const size = m_envelopeFilled;
    float const* const envelope = m_envelope.data() + (EnvelopeSize - size);
    std::vector<float> sums(size + 1);
    std::partial_sum(envelope, envelope + size, sums.begin() + 1);
    std::vector<float> peaks(size);
    for (int i = 0; i < size; i++)
    {
        int const from = std::max(0, i - 25);
        int const to = std::min(size, i + 26);
        float const value = (envelope[std::max(0, i - 1)] + 2.0f * envelope[i] + envelope[std::min(size - 1, i + 1)]) * 0.25f;
        peaks[i] = std::max(0.0f, value - (sums[to] - sums[from]) / static_cast<float>(to - from));
    }
    float const mean = std::accumulate(peaks.begin(), peaks.end(), 0.0f) / static_cast<float>(size);

    auto const repetition = [&](int lag) {
        if (lag >= size)
        {
            return 0.0f;
        }
        float sum{};
        for (int i = lag; i < size; i++)
        {
            sum += (peaks[i] - mean) * (peaks[i - lag] - mean);
        }
        return sum / static_cast<float>(size - lag);
    };

    float const energy = repetition(0);
    if (energy < 1.0e-5f)
    {
        m_confidence *= 0.8f;
        return;
    }

    std::vector<float> repetitions(4 * maxLag + 8);
    for (int lag = minLag / 2; lag < static_cast<int>(repetitions.size()); lag++)
    {
        repetitions[lag] = std::max(0.0f, repetition(lag)) / energy;
    }

    // A beat also repeats after two and four of them. Prefer tempos around 120, and the current one.
    int bestLag{minLag};
    float bestScore{-1.0f};
    for (int lag = minLag; lag <= maxLag; lag++)
    {
        auto const around = [&](int position) {
            return std::max({repetitions[position - 1], repetitions[position], repetitions[position + 1]});
        };
        float const octaves = std::log2(60.0f * EnvelopeRate / static_cast<float>(lag) / 120.0f);
        float score = (repetitions[lag] + 0.5f * around(2 * lag) + 0.25f * around(4 * lag)) * std::exp(-1.2f * octaves * octaves);
        if (m_confidence > 0.2f && std::fabs(static_cast<float>(lag) / EnvelopeRate - m_period) < 0.04f * m_period)
        {
            score *= 1.2f;
        }
        if (score > bestScore)
        {
            bestScore = score;
            bestLag = lag;
        }
    }

    // If everything repeats just as well at twice the speed, the beats are the faster ones.
    int const halfLag = (bestLag + 1) / 2;
    if (halfLag >= minLag)
    {
        int const faster = repetitions[halfLag - 1] > repetitions[halfLag] ? halfLag - 1 : halfLag;
        if (repetitions[faster] > 0.95f * repetitions[bestLag])
        {
            bestLag = faster;
        }
    }

    // Four beats are four times as exact as one. Refine the lag with those.
    float exactLag = static_cast<float>(bestLag);
    for (int const beats : {2, 4})
    {
        int const center = static_cast<int>(std::lround(exactLag * static_cast<float>(beats)));
        if (center + beats + 1 >= size)
        {
            break;
        }
        int peak{center};
        for (int lag = center - beats; lag <= center + beats; lag++)
        {
            if (repetitions[lag] > repetitions[peak])
            {
                peak = lag;
            }
        }
        float const before = repetitions[peak - 1];
        float const after = repetitions[peak + 1];
        float const curve = before - 2.0f * repetitions[peak] + after;
        float const offset = curve < -1.0e-6f ? std::min(std::max(0.5f * (before - after) / curve, -0.5f), 0.5f) : 0.0f;
        exactLag = (static_cast<float>(peak) + offset) / static_cast<float>(beats);
    }

    float const confidence = Clamp01((repetitions[bestLag] - 0.15f) / 0.45f) * Clamp01(static_cast<float>(size) / (4.0f * EnvelopeRate));
    bool const isNew = m_confidence < 0.1f;
    m_confidence += (confidence - m_confidence) * 0.3f;
    if (confidence < 0.1f)
    {
        return;
    }

    float const period = exactLag / EnvelopeRate;
    bool const sameTempo = std::fabs(period - m_period) < 0.04f * m_period;
    m_period = sameTempo ? m_period + (period - m_period) * 0.3f : period;

    // Find the position where most of the rises are, the latest ones count more.
    int const steps = std::max(1, static_cast<int>(exactLag));
    int bestStep{};
    float bestSum{-1.0f};
    for (int step = 0; step < steps; step++)
    {
        float sum{};
        float weight{1.0f};
        for (float position = static_cast<float>(size - 1 - step); position >= 0.0f; position -= exactLag)
        {
            sum += weight * peaks[static_cast<size_t>(position)];
            weight *= 0.9f;
        }
        if (sum > bestSum)
        {
            bestSum = sum;
            bestStep = step;
        }
    }

    float error = static_cast<float>(bestStep) / exactLag - m_phase;
    error -= std::round(error);
    if (isNew || !sameTempo)
    {
        m_phase += error;
        m_phase -= std::floor(m_phase);
        error = 0.0f;
    }
    m_phaseError = error;
}

void BeatDetector::AdvanceBeat(float seconds)
{
    m_values[BeatPulse] *= Smoothing(0.15f, seconds);

    // Correct the position by running faster or slower, so it never jumps back.
    float const step = seconds / m_period;
    float const correction = std::min(std::max(m_phaseError * step * 1.5f, -0.5f * step), 0.5f * step);
    m_phaseError -= correction;
    m_phase += step + correction;

    if (m_phase >= 1.0f)
    {
        m_phase -= std::floor(m_phase);
        m_beatCount += 1.0f;
        if (m_confidence > 0.25f)
        {
            m_values[BeatPulse] = 1.0f;
        }
    }

    // Without any beat, there is no position either.
    if (m_confidence < 0.05f)
    {
        m_phase = 0.0f;
    }

    m_values[BeatPhase] = m_phase;
    m_values[BeatBpm] = 60.0f / m_period;
    m_values[BeatConf] = m_confidence;
    m_values[BeatCount] = m_beatCount;
    m_values[BarPhase] = (std::fmod(m_beatCount, 4.0f) + m_phase) * 0.25f;
}

} // namespace Audio
} // namespace libprojectM
