/**
 * @file BeatDetector.hpp
 * @brief Finds the tempo, single hits, frequency bands and the lead voice in the music.
 */
#pragma once

#include "Audio/FrameAudioData.hpp"
#include "Audio/MilkdropFFT.hpp"

#include <projectM-4/projectM_cxx_export.h>

#include <array>
#include <cstddef>
#include <vector>

namespace libprojectM {
namespace Audio {

/**
 * @brief Calculates the beat, onset, band and voice values of MilkDrop 3.
 *
 * The meaning of the values follows the MilkDrop 3.40 manual, the way they are calculated is projectM's own.
 *
 * Hits are sudden rises in the spectrum. The tempo is the interval at which the rises of the last seconds repeat best,
 * and the beats are then placed where most of the rises are. A sample rate of 44.1 kHz is assumed for the frequencies.
 */
class PROJECTM_CXX_EXPORT BeatDetector
{
public:
    using History = std::array<float, HistorySamples>;

    /**
     * @brief Calculates the values for the next frame.
     * @param left Circular buffer with the latest samples of the left channel, -128 to 128.
     * @param right Circular buffer with the latest samples of the right channel.
     * @param start The index of the oldest sample.
     * @param secondsSinceLastFrame Time passed since the last frame.
     * @param averageLoudness Average loudness of the last seconds, so that quiet music gives the same results.
     */
    void Update(const History& left, const History& right, size_t start, double secondsSinceLastFrame, float averageLoudness);

    /**
     * @brief Returns the current values.
     * @return The values, in the order of ExtraValue.
     */
    auto Values() const -> const ExtraValues&;

private:
    static constexpr int Bins = HistorySamples / 2;       //!< Number of frequencies.
    static constexpr int EnvelopeRate = 100;              //!< Stored rises per second.
    static constexpr int EnvelopeSize = 8 * EnvelopeRate; //!< Number of stored rises, for eight seconds.

    /**
     * @brief The level of a part of the spectrum, relative to its average in this song.
     */
    struct Level {
        void Update(float current, float seconds, float age);

        float average{};     //!< Smoothed level.
        float longAverage{}; //!< Average over several seconds.
        float relative{};    //!< Current level, 1 is the average.
        float relativeAtt{}; //!< Smoothed level, 1 is the average.
    };

    /**
     * @brief Finds hits in a part of the spectrum.
     */
    struct Hit {
        void Update(float rise, float seconds);

        float mean{};        //!< The average rise.
        float last{1.0f};    //!< Seconds since the last hit.
        float value{};       //!< 1 on a hit, then fades.
    };

    /**
     * @brief Returns the average rise since the last analysis.
     */
    auto Rise(float fromHz, float toHz) const -> float;

    /**
     * @brief Stores a new rise for the tempo detection.
     */
    void StoreRise(float rise, float seconds);

    /**
     * @brief Finds the tempo and the position of the last beat.
     */
    void FindTempo();

    /**
     * @brief Moves on to the current position between the beats.
     */
    void AdvanceBeat(float seconds);

    MilkdropFFT m_fft{HistorySamples, Bins, false}; //!< The spectrum analyzer.

    ExtraValues m_values{{0.0f, 0.0f, 120.0f}}; //!< The current values.

    float m_age{};         //!< Seconds since the start.
    float m_sinceAnalysis{}; //!< Seconds since the last analysis.

    std::vector<float> m_loudness = std::vector<float>(Bins);         //!< Logarithmic spectrum.
    std::vector<float> m_previousLoudness = std::vector<float>(Bins); //!< Logarithmic spectrum of the previous analysis.

    std::array<Level, 8> m_bands; //!< The frequency bands.
    Level m_voice;                //!< The lead voice.
    std::array<Hit, 4> m_hits;    //!< Any hit, kick, snare, hi-hat.

    std::vector<float> m_envelope = std::vector<float>(EnvelopeSize); //!< The latest rises, oldest first.
    float m_envelopeTime{};   //!< Seconds not yet stored in the envelope.
    int m_envelopeFilled{};   //!< Number of valid values.
    float m_sinceTempo{};     //!< Seconds since the last tempo detection.

    float m_period{0.5f};   //!< Seconds between two beats.
    float m_confidence{};   //!< How sure the last detection was, 0 to 1.
    float m_phase{};        //!< Position between two beats.
    float m_phaseError{};   //!< Difference to the detected position, -0.5 to 0.5.
    float m_beatCount{};    //!< Number of beats.
};

} // namespace Audio
} // namespace libprojectM
