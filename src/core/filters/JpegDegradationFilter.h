#pragma once

#include <QImage>

namespace JpegDegradationFilter {

struct Parameters {
    static constexpr int kMinQuality = 1;
    static constexpr int kMaxQuality = 100;
    static constexpr int kMinPasses = 1;
    static constexpr int kMaxPasses = 10;
    static constexpr int kMinResolutionScale = 10;
    static constexpr int kMaxResolutionScale = 100;
    static constexpr int kMinOvercook = 0;
    static constexpr int kMaxOvercook = 100;

    int quality = 15;
    int passes = 2;
    int resolutionScale = 100;
    int overcook = 0;

    /// @brief Returns whether the current parameters represent a no-op configuration.
    bool isIdentity() const {
        return quality >= kMaxQuality && resolutionScale >= kMaxResolutionScale && overcook <= 0;
    }

    /// @brief Compares two parameter sets for equality.
    bool operator==(const Parameters& other) const {
        return quality == other.quality && passes == other.passes &&
               resolutionScale == other.resolutionScale && overcook == other.overcook;
    }

    /// @brief Compares two parameter sets for inequality.
    bool operator!=(const Parameters& other) const {
        return !(*this == other);
    }
};

/// @brief Applies repeated lossy JPEG recompression, optional downscaling, and contrast boost.
QImage apply(const QImage& sourceImage, const Parameters& parameters);

} // namespace JpegDegradationFilter
