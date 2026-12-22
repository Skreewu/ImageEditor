#pragma once

#include <QImage>

namespace PixelateFilter {

enum class SamplingMode { Average = 0, Nearest = 1 };

enum class PaletteMode {
    FullColor = 0,
    Posterize = 1,
    GameBoy = 2,
    Cga = 3,
    Pico8 = 4
};

struct Parameters {
    static constexpr int kMinBlockSize = 1;
    static constexpr int kMaxBlockSize = 64;
    static constexpr int kMinColorLevels = 2;
    static constexpr int kMaxColorLevels = 16;

    int blockSize = 8;
    SamplingMode samplingMode = SamplingMode::Average;
    PaletteMode paletteMode = PaletteMode::FullColor;
    int colorLevels = 6;

    /// @brief Returns whether the current parameters represent a no-op configuration.
    bool isIdentity() const {
        return blockSize <= kMinBlockSize && paletteMode == PaletteMode::FullColor;
    }

    /// @brief Compares two parameter sets for equality.
    bool operator==(const Parameters& other) const {
        return blockSize == other.blockSize && samplingMode == other.samplingMode &&
               paletteMode == other.paletteMode && colorLevels == other.colorLevels;
    }

    /// @brief Compares two parameter sets for inequality.
    bool operator!=(const Parameters& other) const {
        return !(*this == other);
    }
};

/// @brief Applies block pixelation and optional color palette quantization to sourceImage.
QImage apply(const QImage& sourceImage, const Parameters& parameters);

} // namespace PixelateFilter
