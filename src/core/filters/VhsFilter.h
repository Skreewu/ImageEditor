#pragma once

#include <QImage>

namespace VhsFilter {

struct Parameters {
    int lineShift = 12;
    int noiseIntensity = 25;
    int scanlineIntensity = 25;
    int colorBleed = 4;
    int seed = 1337;

    /// @brief Returns whether all VHS effect intensities are zero (no-op).
    bool isIdentity() const {
        return lineShift == 0 && noiseIntensity == 0 && scanlineIntensity == 0 && colorBleed == 0;
    }

    /// @brief Compares two parameter sets for equality.
    bool operator==(const Parameters& other) const {
        return lineShift == other.lineShift && noiseIntensity == other.noiseIntensity &&
               scanlineIntensity == other.scanlineIntensity && colorBleed == other.colorBleed &&
               seed == other.seed;
    }

    /// @brief Compares two parameter sets for inequality.
    bool operator!=(const Parameters& other) const {
        return !(*this == other);
    }
};

/// @brief Applies a deterministic VHS effect (line shifts, chroma bleed, scanlines, and noise).
QImage apply(const QImage& source, const Parameters& parameters);

} // namespace VhsFilter
