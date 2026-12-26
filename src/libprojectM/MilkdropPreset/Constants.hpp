/**
 * @file Constants.hpp
 * @brief Holds Milkdrop constants like number of Q variables etc.
 */
#pragma once

namespace libprojectM {
namespace MilkdropPreset {

static constexpr int QVarCount = 64; //!< Number of Q variables available. Milkdrop 2 has 32, MilkDrop 3 has 64.
static constexpr int TVarCount = 8; //!< Number of T variables available.

static constexpr int CustomWaveformCount = 16; //!< Number of custom waveforms (expression-driven) which can be used in a preset. Milkdrop 2 has 4, MilkDrop 3 has 16.
static constexpr int CustomShapeCount = 16; //!< Number of custom shapes (expression-driven) which can be used in a preset. Milkdrop 2 has 4, MilkDrop 3 has 16.
static constexpr int CustomShapeMaxSides = 500; //!< Maximum number of sides of a custom shape. Milkdrop 2 has 100, MilkDrop 3 has 500.

static constexpr int BufferCount = 4; //!< Number of additional images (buffer A to D) a .milk3 preset can draw.

static constexpr int WaveformMaxPoints = 512; //!< Maximum number of waveform points.

} // namespace MilkdropPreset
} // namespace libprojectM
