#include "core/filters/PixelSortingFilter.h"

#include <QRgb>
#include <QThread>
#include <QtConcurrent/QtConcurrentMap>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace PixelSortingFilter {

namespace {

QImage ensureArgb32(const QImage& image) {
    if (image.isNull() || image.format() == QImage::Format_ARGB32) {
        return image;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
}

inline int computeBrightness(QRgb pixel) {
    return (77 * qRed(pixel) + 150 * qGreen(pixel) + 29 * qBlue(pixel) + 128) >> 8;
}

inline uint16_t computeSortKey(QRgb pixel, SortMetric metric) {
    switch (metric) {
        case SortMetric::Brightness:
            return static_cast<uint16_t>(computeBrightness(pixel));
        case SortMetric::Red:
            return static_cast<uint16_t>(qRed(pixel));
        case SortMetric::Green:
            return static_cast<uint16_t>(qGreen(pixel));
        case SortMetric::Blue:
            return static_cast<uint16_t>(qBlue(pixel));
    }
    return 0;
}

using KeyedPixel = std::pair<uint16_t, QRgb>;

void sortIntervalBuffer(std::vector<KeyedPixel>& buffer, SortOrder order) {
    if (order == SortOrder::Ascending) {
        std::sort(buffer.begin(), buffer.end(),
                  [](const KeyedPixel& a, const KeyedPixel& b) { return a.first < b.first; });
    } else {
        std::sort(buffer.begin(), buffer.end(),
                  [](const KeyedPixel& a, const KeyedPixel& b) { return a.first > b.first; });
    }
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

    const int lowThreshold = std::clamp(parameters.lowThreshold, 0, 255);
    const int highThreshold = std::clamp(parameters.highThreshold, 0, 255);
    if (lowThreshold > highThreshold) {
        return sourceImage;
    }

    if ((parameters.direction == Direction::Horizontal && width <= 1) ||
        (parameters.direction == Direction::Vertical && height <= 1)) {
        return sourceImage;
    }

    QImage outputImage = sourceImage.copy();
    uint8_t* outputData = outputImage.bits();
    const qsizetype outputStride = outputImage.bytesPerLine();
    const int threadCount = std::max(1, QThread::idealThreadCount());

    if (parameters.direction == Direction::Horizontal) {
        auto processRowStripe = [&](const std::pair<int, int>& rowRange) {
            std::vector<KeyedPixel> intervalBuffer;
            intervalBuffer.reserve(static_cast<size_t>(width));

            for (int y = rowRange.first; y < rowRange.second; ++y) {
                auto* line = reinterpret_cast<QRgb*>(outputData + y * outputStride);
                int x = 0;
                while (x < width) {
                    const int brightness = computeBrightness(line[x]);
                    if (brightness < lowThreshold || brightness > highThreshold) {
                        ++x;
                        continue;
                    }

                    const int startX = x;
                    intervalBuffer.clear();
                    while (x < width) {
                        const QRgb pixel = line[x];
                        const int currentBrightness = computeBrightness(pixel);
                        if (currentBrightness < lowThreshold ||
                            currentBrightness > highThreshold) {
                            break;
                        }
                        intervalBuffer.emplace_back(computeSortKey(pixel, parameters.sortMetric),
                                                    pixel);
                        ++x;
                    }

                    if (intervalBuffer.size() > 1) {
                        sortIntervalBuffer(intervalBuffer, parameters.sortOrder);
                        for (size_t i = 0; i < intervalBuffer.size(); ++i) {
                            line[startX + static_cast<int>(i)] = intervalBuffer[i].second;
                        }
                    }
                }
            }
        };

        if (height < 64 || threadCount == 1) {
            processRowStripe({0, height});
            return outputImage;
        }

        const int stripeCount = std::min(height, threadCount * 2);
        const int rowsPerStripe = (height + stripeCount - 1) / stripeCount;
        std::vector<std::pair<int, int>> stripes;
        stripes.reserve(static_cast<size_t>(stripeCount));
        for (int startRow = 0; startRow < height; startRow += rowsPerStripe) {
            stripes.emplace_back(startRow, std::min(height, startRow + rowsPerStripe));
        }

        QtConcurrent::blockingMap(stripes, processRowStripe);
        return outputImage;
    }

    // Vertical pixel sorting along columns.
    auto processColumnStripe = [&](const std::pair<int, int>& columnRange) {
        std::vector<KeyedPixel> intervalBuffer;
        intervalBuffer.reserve(static_cast<size_t>(height));

        for (int x = columnRange.first; x < columnRange.second; ++x) {
            int y = 0;
            while (y < height) {
                const QRgb firstPixel = reinterpret_cast<const QRgb*>(outputData + y * outputStride)[x];
                const int brightness = computeBrightness(firstPixel);
                if (brightness < lowThreshold || brightness > highThreshold) {
                    ++y;
                    continue;
                }

                const int startY = y;
                intervalBuffer.clear();
                while (y < height) {
                    const QRgb pixel =
                        reinterpret_cast<const QRgb*>(outputData + y * outputStride)[x];
                    const int currentBrightness = computeBrightness(pixel);
                    if (currentBrightness < lowThreshold || currentBrightness > highThreshold) {
                        break;
                    }
                    intervalBuffer.emplace_back(computeSortKey(pixel, parameters.sortMetric), pixel);
                    ++y;
                }

                if (intervalBuffer.size() > 1) {
                    sortIntervalBuffer(intervalBuffer, parameters.sortOrder);
                    for (size_t i = 0; i < intervalBuffer.size(); ++i) {
                        auto* line = reinterpret_cast<QRgb*>(
                            outputData + (startY + static_cast<int>(i)) * outputStride);
                        line[x] = intervalBuffer[i].second;
                    }
                }
            }
        }
    };

    if (width < 64 || threadCount == 1) {
        processColumnStripe({0, width});
        return outputImage;
    }

    const int stripeCount = std::min(width, threadCount * 2);
    const int columnsPerStripe = (width + stripeCount - 1) / stripeCount;
    std::vector<std::pair<int, int>> stripes;
    stripes.reserve(static_cast<size_t>(stripeCount));
    for (int startColumn = 0; startColumn < width; startColumn += columnsPerStripe) {
        stripes.emplace_back(startColumn, std::min(width, startColumn + columnsPerStripe));
    }

    QtConcurrent::blockingMap(stripes, processColumnStripe);
    return outputImage;
}

} // namespace PixelSortingFilter
