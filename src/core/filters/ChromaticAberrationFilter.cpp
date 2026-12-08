#include "core/filters/ChromaticAberrationFilter.h"

#include <QRgb>
#include <QThread>
#include <QtConcurrent/QtConcurrentMap>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace ChromaticAberrationFilter {

namespace {

QImage ensureArgb32(const QImage& image) {
    if (image.isNull() || image.format() == QImage::Format_ARGB32) {
        return image;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
}

inline int resolveCoord(int coord, int limit, EdgeMode mode) {
    if (coord >= 0 && coord < limit) {
        return coord;
    }

    switch (mode) {
        case EdgeMode::Clamp:
            return std::clamp(coord, 0, limit - 1);
        case EdgeMode::Wrap: {
            const int mod = coord % limit;
            return mod < 0 ? mod + limit : mod;
        }
        case EdgeMode::Zero:
            return -1;
    }

    return -1;
}

} // namespace

QImage apply(const QImage& source, const Params& params) {
    if (source.isNull() || params.isIdentity()) {
        return source;
    }

    const QImage src = ensureArgb32(source);
    const int width = src.width();
    const int height = src.height();
    if (width <= 0 || height <= 0) {
        return src;
    }

    QImage dst(src.size(), QImage::Format_ARGB32);
    const uint8_t* srcData = src.constBits();
    const qsizetype srcStride = src.bytesPerLine();
    uint8_t* dstData = dst.bits();
    const qsizetype dstStride = dst.bytesPerLine();

    auto processStripe = [&](const std::pair<int, int>& range) {
        for (int y = range.first; y < range.second; ++y) {
            const auto* baseRow = reinterpret_cast<const QRgb*>(srcData + y * srcStride);
            auto* dstRow = reinterpret_cast<QRgb*>(dstData + y * dstStride);

            const int rY = resolveCoord(y - params.redOffsetY, height, params.edgeMode);
            const int gY = resolveCoord(y - params.greenOffsetY, height, params.edgeMode);
            const int bY = resolveCoord(y - params.blueOffsetY, height, params.edgeMode);

            const auto* rRow =
                rY >= 0 ? reinterpret_cast<const QRgb*>(srcData + rY * srcStride) : nullptr;
            const auto* gRow =
                gY >= 0 ? reinterpret_cast<const QRgb*>(srcData + gY * srcStride) : nullptr;
            const auto* bRow =
                bY >= 0 ? reinterpret_cast<const QRgb*>(srcData + bY * srcStride) : nullptr;

            for (int x = 0; x < width; ++x) {
                int r = 0;
                if (rRow) {
                    const int rX = resolveCoord(x - params.redOffsetX, width, params.edgeMode);
                    if (rX >= 0) {
                        r = qRed(rRow[rX]);
                    }
                }

                int g = 0;
                if (gRow) {
                    const int gX = resolveCoord(x - params.greenOffsetX, width, params.edgeMode);
                    if (gX >= 0) {
                        g = qGreen(gRow[gX]);
                    }
                }

                int b = 0;
                if (bRow) {
                    const int bX = resolveCoord(x - params.blueOffsetX, width, params.edgeMode);
                    if (bX >= 0) {
                        b = qBlue(bRow[bX]);
                    }
                }

                dstRow[x] = qRgba(r, g, b, qAlpha(baseRow[x]));
            }
        }
    };

    const int threadCount = std::max(1, QThread::idealThreadCount());
    if (height < 64 || threadCount == 1) {
        processStripe({0, height});
        return dst;
    }

    const int stripeCount = std::min(height, threadCount * 2);
    const int rowsPerStripe = (height + stripeCount - 1) / stripeCount;
    std::vector<std::pair<int, int>> stripes;
    stripes.reserve(static_cast<size_t>(stripeCount));
    for (int start = 0; start < height; start += rowsPerStripe) {
        stripes.emplace_back(start, std::min(height, start + rowsPerStripe));
    }

    QtConcurrent::blockingMap(stripes, processStripe);
    return dst;
}

} // namespace ChromaticAberrationFilter
