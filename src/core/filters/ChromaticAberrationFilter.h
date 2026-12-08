#pragma once

#include <QImage>

namespace ChromaticAberrationFilter {

enum class EdgeMode { Clamp = 0, Wrap = 1, Zero = 2 };

struct Parameters {
    int redOffsetX = 0;
    int redOffsetY = 0;
    int greenOffsetX = 0;
    int greenOffsetY = 0;
    int blueOffsetX = 0;
    int blueOffsetY = 0;
    EdgeMode edgeMode = EdgeMode::Clamp;

    /// @brief Returns whether all channel offsets are zero (no-op).
    bool isIdentity() const {
        return redOffsetX == 0 && redOffsetY == 0 && greenOffsetX == 0 && greenOffsetY == 0 &&
               blueOffsetX == 0 && blueOffsetY == 0;
    }
};

/// @brief Shifts R, G, and B channels independently along X and Y axes, preserving alpha.
QImage apply(const QImage& source, const Parameters& parameters);

} // namespace ChromaticAberrationFilter
