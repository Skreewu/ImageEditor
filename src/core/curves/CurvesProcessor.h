#pragma once

#include "core/curves/CurveModel.h"

#include <QImage>

#include <array>

namespace CurvesProcessor {

enum class Channel { Master = 0, Red = 1, Green = 2, Blue = 3 };

struct CurvesLuts {
    CurveModel::Lut master = CurveModel::identityLut();
    CurveModel::Lut red = CurveModel::identityLut();
    CurveModel::Lut green = CurveModel::identityLut();
    CurveModel::Lut blue = CurveModel::identityLut();

    /// @brief Returns a set of four linear identity LUTs.
    static CurvesLuts identity();

    /// @brief Returns whether all four channel LUTs are identity mappings.
    bool isIdentity() const;
};

using Histogram = std::array<int, CurveModel::kLutSize>;

struct ImageHistograms {
    Histogram luminance{};
    Histogram red{};
    Histogram green{};
    Histogram blue{};
};

/// @brief Computes 256-bin Luminance, Red, Green, and Blue histograms via direct scanLine access.
ImageHistograms computeHistograms(const QImage& image);

/// @brief Applies the composed master and per-channel RGB LUTs to an image, preserving alpha.
QImage applyCurves(const QImage& source, const CurvesLuts& luts);

} // namespace CurvesProcessor
