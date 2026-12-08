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

inline int resolveCoordinate(int coordinate, int limit, EdgeMode mode) {
    if (coordinate >= 0 && coordinate < limit) {
        return coordinate;
    }

    switch (mode) {
        case EdgeMode::Clamp:
            return std::clamp(coordinate, 0, limit - 1);
        case EdgeMode::Wrap: {
            const int remainder = coordinate % limit;
            return remainder < 0 ? remainder + limit : remainder;
        }
        case EdgeMode::Zero:
            return -1;
    }

    return -1;
}

} // namespace

QImage apply(const QImage& source, const Parameters& parameters) {
    if (source.isNull() || parameters.isIdentity()) {
        return source;
    }

    const QImage sourceImage = ensureArgb32(source);
    const int width = sourceImage.width();
    const int height = sourceImage.height();
    if (width <= 0 || height <= 0) {
        return sourceImage;
    }

    QImage outputImage(sourceImage.size(), QImage::Format_ARGB32);
    const uint8_t* sourceData = sourceImage.constBits();
    const qsizetype sourceStride = sourceImage.bytesPerLine();
    uint8_t* outputData = outputImage.bits();
    const qsizetype outputStride = outputImage.bytesPerLine();

    auto processStripe = [&](const std::pair<int, int>& range) {
        for (int y = range.first; y < range.second; ++y) {
            const auto* baseLine = reinterpret_cast<const QRgb*>(sourceData + y * sourceStride);
            auto* outputLine = reinterpret_cast<QRgb*>(outputData + y * outputStride);

            const int redY = resolveCoordinate(y - parameters.redOffsetY, height,
                                               parameters.edgeMode);
            const int greenY = resolveCoordinate(y - parameters.greenOffsetY, height,
                                                 parameters.edgeMode);
            const int blueY = resolveCoordinate(y - parameters.blueOffsetY, height,
                                                parameters.edgeMode);

            const auto* redLine =
                redY >= 0 ? reinterpret_cast<const QRgb*>(sourceData + redY * sourceStride)
                          : nullptr;
            const auto* greenLine =
                greenY >= 0 ? reinterpret_cast<const QRgb*>(sourceData + greenY * sourceStride)
                            : nullptr;
            const auto* blueLine =
                blueY >= 0 ? reinterpret_cast<const QRgb*>(sourceData + blueY * sourceStride)
                           : nullptr;

            for (int x = 0; x < width; ++x) {
                int r = 0;
                if (redLine) {
                    const int redX = resolveCoordinate(x - parameters.redOffsetX, width,
                                                       parameters.edgeMode);
                    if (redX >= 0) {
                        r = qRed(redLine[redX]);
                    }
                }

                int g = 0;
                if (greenLine) {
                    const int greenX = resolveCoordinate(x - parameters.greenOffsetX, width,
                                                         parameters.edgeMode);
                    if (greenX >= 0) {
                        g = qGreen(greenLine[greenX]);
                    }
                }

                int b = 0;
                if (blueLine) {
                    const int blueX = resolveCoordinate(x - parameters.blueOffsetX, width,
                                                        parameters.edgeMode);
                    if (blueX >= 0) {
                        b = qBlue(blueLine[blueX]);
                    }
                }

                outputLine[x] = qRgba(r, g, b, qAlpha(baseLine[x]));
            }
        }
    };

    const int threadCount = std::max(1, QThread::idealThreadCount());
    if (height < 64 || threadCount == 1) {
        processStripe({0, height});
        return outputImage;
    }

    const int stripeCount = std::min(height, threadCount * 2);
    const int rowsPerStripe = (height + stripeCount - 1) / stripeCount;
    std::vector<std::pair<int, int>> stripes;
    stripes.reserve(static_cast<size_t>(stripeCount));
    for (int startRow = 0; startRow < height; startRow += rowsPerStripe) {
        stripes.emplace_back(startRow, std::min(height, startRow + rowsPerStripe));
    }

    QtConcurrent::blockingMap(stripes, processStripe);
    return outputImage;
}

} // namespace ChromaticAberrationFilter
