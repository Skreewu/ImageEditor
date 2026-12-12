#pragma once

#include "core/ImageProcessor.h"

#include <QImage>
#include <QRect>

namespace RegionMask {

enum class ApplicationMode {
    /// Crops the region before running the operation and blits the result back.
    /// Keeps sorting intervals and error diffusion strictly inside the selection boundary.
    CropAndPaste = 0,

    /// Runs the operation on the full image and copies only pixels inside the region.
    /// Avoids edge clamping artifacts on shift-based filters (Chromatic Aberration, VHS).
    FullImageMask = 1
};

/// @brief Applies an image operation restricted to region (or outside region when inverted).
QImage applyToRegion(const QImage& source, const QRect& region, bool inverted,
                     ApplicationMode mode, const ImageProcessor::FilterOperation& operation);

} // namespace RegionMask
