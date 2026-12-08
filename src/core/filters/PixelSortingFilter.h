#pragma once

#include <QImage>

namespace PixelSortingFilter {

enum class Direction { Horizontal = 0, Vertical = 1 };

enum class SortOrder { Ascending = 0, Descending = 1 };

enum class SortMetric { Brightness = 0, Red = 1, Green = 2, Blue = 3 };

struct Parameters {
    int lowThreshold = 60;
    int highThreshold = 200;
    Direction direction = Direction::Horizontal;
    SortOrder sortOrder = SortOrder::Ascending;
    SortMetric sortMetric = SortMetric::Brightness;

    /// @brief Returns whether the threshold range is empty (no pixels will be sorted).
    bool isIdentity() const {
        return lowThreshold > highThreshold;
    }

    /// @brief Compares two parameter sets for equality.
    bool operator==(const Parameters& other) const {
        return lowThreshold == other.lowThreshold && highThreshold == other.highThreshold &&
               direction == other.direction && sortOrder == other.sortOrder &&
               sortMetric == other.sortMetric;
    }

    /// @brief Compares two parameter sets for inequality.
    bool operator!=(const Parameters& other) const {
        return !(*this == other);
    }
};

/// @brief Sorts contiguous pixel intervals matching the brightness threshold range.
QImage apply(const QImage& source, const Parameters& parameters);

} // namespace PixelSortingFilter
