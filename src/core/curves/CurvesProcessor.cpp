#include "core/curves/CurvesProcessor.h"

#include <QRgb>

#include <algorithm>
#include <cstdint>

namespace CurvesProcessor {

namespace {

QImage ensureArgb32(const QImage& image) {
    if (image.isNull() || image.format() == QImage::Format_ARGB32) {
        return image;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
}

} // namespace

CurvesLuts CurvesLuts::identity() {
    return CurvesLuts{};
}

bool CurvesLuts::isIdentity() const {
    return CurveModel::isIdentityLut(master) && CurveModel::isIdentityLut(red) &&
           CurveModel::isIdentityLut(green) && CurveModel::isIdentityLut(blue);
}

ImageHistograms computeHistograms(const QImage& image) {
    ImageHistograms histograms;
    if (image.isNull()) {
        return histograms;
    }

    const QImage src = ensureArgb32(image);
    const int width = src.width();
    const int height = src.height();

    for (int y = 0; y < height; ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        for (int x = 0; x < width; ++x) {
            const QRgb pixel = line[x];
            const int r = qRed(pixel);
            const int g = qGreen(pixel);
            const int b = qBlue(pixel);
            // Rec. 601 integer approximation: 0.299*R + 0.587*G + 0.114*B
            const int luma = std::clamp((77 * r + 150 * g + 29 * b + 128) >> 8, 0,
                                        CurveModel::kMaxLevel);

            ++histograms.luminance[static_cast<size_t>(luma)];
            ++histograms.red[static_cast<size_t>(r)];
            ++histograms.green[static_cast<size_t>(g)];
            ++histograms.blue[static_cast<size_t>(b)];
        }
    }

    return histograms;
}

QImage applyCurves(const QImage& source, const CurvesLuts& luts) {
    if (source.isNull() || luts.isIdentity()) {
        return source;
    }

    const QImage src = ensureArgb32(source);
    QImage dst(src.size(), QImage::Format_ARGB32);

    // Pre-compose per-channel LUTs with the master luminance curve: final = master[channel[v]].
    CurveModel::Lut composedR{};
    CurveModel::Lut composedG{};
    CurveModel::Lut composedB{};
    for (size_t i = 0; i < CurveModel::kLutSize; ++i) {
        composedR[i] = luts.master[luts.red[i]];
        composedG[i] = luts.master[luts.green[i]];
        composedB[i] = luts.master[luts.blue[i]];
    }

    const int width = src.width();
    const int height = src.height();
    for (int y = 0; y < height; ++y) {
        const auto* srcLine = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        auto* dstLine = reinterpret_cast<QRgb*>(dst.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const QRgb pixel = srcLine[x];
            const int r = composedR[static_cast<size_t>(qRed(pixel))];
            const int g = composedG[static_cast<size_t>(qGreen(pixel))];
            const int b = composedB[static_cast<size_t>(qBlue(pixel))];
            dstLine[x] = qRgba(r, g, b, qAlpha(pixel));
        }
    }

    return dst;
}

} // namespace CurvesProcessor
