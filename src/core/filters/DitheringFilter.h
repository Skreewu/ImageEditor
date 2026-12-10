#pragma once

#include <QImage>

namespace DitheringFilter {

enum class Algorithm { GrayscaleOnly = 0, FloydSteinberg = 1, Atkinson = 2 };

struct Parameters {
    Algorithm algorithm = Algorithm::FloydSteinberg;
    int levels = 2;
    int strength = 100;
    bool serpentine = true;

    /// @brief Compares two parameter sets for equality.
    bool operator==(const Parameters& other) const {
        return algorithm == other.algorithm && levels == other.levels &&
               strength == other.strength && serpentine == other.serpentine;
    }

    /// @brief Compares two parameter sets for inequality.
    bool operator!=(const Parameters& other) const {
        return !(*this == other);
    }
};

/// @brief Converts an image to grayscale and optionally applies error-diffusion dithering.
QImage apply(const QImage& source, const Parameters& parameters);

} // namespace DitheringFilter
