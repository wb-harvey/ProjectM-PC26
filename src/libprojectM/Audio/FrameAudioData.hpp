/**
 * @file FrameAudioData.hpp
 * @brief Holds all audio data to be used to render a single frame.
 *
 * This includes the actual waveform data, spectrum and beat detection values.
 */
#pragma once

#include "Audio/AudioConstants.hpp"

#include <projectM-4/projectM_cxx_export.h>

#include <array>

namespace libprojectM {
namespace Audio {

/**
 * @brief The beat, onset, band and voice values of MilkDrop 3.
 *
 * The order is also used in the shader header and in AudioVariables.cpp.
 */
enum ExtraValue
{
    BeatPulse,  //!< 1 on each beat, then fades. 0 if there is no clear beat.
    BeatPhase,  //!< Position between two beats, 0 to 1.
    BeatBpm,    //!< Tempo in beats per minute.
    BeatConf,   //!< How sure the detection is that there is a beat, 0 to 1.
    BeatCount,  //!< Goes up by 1 on each beat.
    BarPhase,   //!< Position over four beats, 0 to 1.
    Onset,      //!< 1 on each new hit or note, then fades.
    OnsetKick,  //!< The same for kick drums.
    OnsetSnare, //!< The same for snare drums and claps.
    OnsetHat,   //!< The same for hi-hats.
    Voice,      //!< Level of the lead voice, 1 is the average.
    VoiceAtt,   //!< The same, smoothed.
    Band1,      //!< Level of the first of eight frequency bands, 1 is the average.
    Band1Att = Band1 + 8,     //!< The same, smoothed.
    DawPlay = Band1Att + 8,   //!< Values from a music program. Always 0, except the 4/4 signature.
    DawSignatureNumerator = DawPlay + 5,
    DawSignatureDenominator,
    ExtraValueCount = DawSignatureDenominator + 2 //!< Filled up to a multiple of four.
};

using ExtraValues = std::array<float, ExtraValueCount>;

class PROJECTM_CXX_EXPORT FrameAudioData
{
public:
    float bass{0.f};
    float bassAtt{0.f};
    float mid{0.f};
    float midAtt{0.f};
    float treb{0.f};
    float trebAtt{0.f};
    float trebAbsolute{0.f}; //!< Treble loudness as measured, not relative to previous frames.

    float vol{0.f};
    float volAtt{0.f};

    float secondsSinceLastFrame{0.f}; //!< Duration of the last frame.

    ExtraValues extra{}; //!< The additional values of MilkDrop 3, see ExtraValue.

    std::array<float, WaveformSamples> waveformLeft;
    std::array<float, WaveformSamples> waveformRight;

    std::array<float, SpectrumSamples> spectrumLeft;
    std::array<float, SpectrumSamples> spectrumRight;

    std::array<float, SpectrumSamples> spectrumNormalized{}; //!< Spectrum of both channels for shaders, relative to the average loudness, 0 to 1.
};

} // namespace Audio
} // namespace libprojectM
