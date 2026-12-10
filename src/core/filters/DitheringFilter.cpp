#include "core/filters/DitheringFilter.h"

#include <QRgb>

#include <algorithm>
#include <cmath>
#include <vector>

namespace DitheringFilter {

namespace {

QImage ensureArgb32(const QImage& image) {
    if (image.isNull() || image.format() == QImage::Format_ARGB32) {
        return image;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
}

QImage convertToGrayscaleOnly(const QImage& sourceImage) {
    const int width = sourceImage.width();
    const int height = sourceImage.height();
    QImage outputImage(sourceImage.size(), QImage::Format_ARGB32);

    for (int y = 0; y < height; ++y) {
        const auto* sourceLine = reinterpret_cast<const QRgb*>(sourceImage.constScanLine(y));
        auto* outputLine = reinterpret_cast<QRgb*>(outputImage.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const QRgb pixel = sourceLine[x];
            const int gray = std::clamp(
                (77 * qRed(pixel) + 150 * qGreen(pixel) + 29 * qBlue(pixel) + 128) >> 8, 0, 255);
            outputLine[x] = qRgba(gray, gray, gray, qAlpha(pixel));
        }
    }

    return outputImage;
}

} // namespace

QImage apply(const QImage& source, const Parameters& parameters) {
    if (source.isNull()) {
        return source;
    }

    const QImage sourceImage = ensureArgb32(source);
    const int width = sourceImage.width();
    const int height = sourceImage.height();
    if (width <= 0 || height <= 0) {
        return sourceImage;
    }

    if (parameters.algorithm == Algorithm::GrayscaleOnly) {
        return convertToGrayscaleOnly(sourceImage);
    }

    const int levels = std::clamp(parameters.levels, 2, 16);
    const int strength = std::clamp(parameters.strength, 0, 100);
    const float diffusionScale = static_cast<float>(strength) / 100.0f;
    const float quantizationStep = 255.0f / static_cast<float>(levels - 1);

    std::vector<float> luminanceBuffer(static_cast<size_t>(width) * static_cast<size_t>(height));
    for (int y = 0; y < height; ++y) {
        const auto* sourceLine = reinterpret_cast<const QRgb*>(sourceImage.constScanLine(y));
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            const QRgb pixel = sourceLine[x];
            luminanceBuffer[rowOffset + static_cast<size_t>(x)] =
                0.299f * static_cast<float>(qRed(pixel)) +
                0.587f * static_cast<float>(qGreen(pixel)) +
                0.114f * static_cast<float>(qBlue(pixel));
        }
    }

    auto distributeError = [&](int targetX, int targetY, float delta) {
        if (targetX >= 0 && targetX < width && targetY < height) {
            luminanceBuffer[static_cast<size_t>(targetY) * static_cast<size_t>(width) +
                            static_cast<size_t>(targetX)] += delta;
        }
    };

    QImage outputImage(sourceImage.size(), QImage::Format_ARGB32);

    for (int y = 0; y < height; ++y) {
        const auto* sourceLine = reinterpret_cast<const QRgb*>(sourceImage.constScanLine(y));
        auto* outputLine = reinterpret_cast<QRgb*>(outputImage.scanLine(y));
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(width);

        const bool reverseRow = parameters.serpentine && (y % 2 == 1);
        const int xStart = reverseRow ? (width - 1) : 0;
        const int xEnd = reverseRow ? -1 : width;
        const int xStep = reverseRow ? -1 : 1;

        for (int x = xStart; x != xEnd; x += xStep) {
            const float oldValue =
                std::clamp(luminanceBuffer[rowOffset + static_cast<size_t>(x)], 0.0f, 255.0f);
            const float quantizedValue = std::round(oldValue / quantizationStep) * quantizationStep;
            const int outputGray =
                std::clamp(static_cast<int>(std::lround(quantizedValue)), 0, 255);

            outputLine[x] = qRgba(outputGray, outputGray, outputGray, qAlpha(sourceLine[x]));

            if (strength == 0) {
                continue;
            }

            const float error = (oldValue - quantizedValue) * diffusionScale;
            if (parameters.algorithm == Algorithm::FloydSteinberg) {
                distributeError(x + xStep, y, error * (7.0f / 16.0f));
                distributeError(x - xStep, y + 1, error * (3.0f / 16.0f));
                distributeError(x, y + 1, error * (5.0f / 16.0f));
                distributeError(x + xStep, y + 1, error * (1.0f / 16.0f));
            } else if (parameters.algorithm == Algorithm::Atkinson) {
                const float eighth = error / 8.0f;
                distributeError(x + xStep, y, eighth);
                distributeError(x + 2 * xStep, y, eighth);
                distributeError(x - xStep, y + 1, eighth);
                distributeError(x, y + 1, eighth);
                distributeError(x + xStep, y + 1, eighth);
                distributeError(x, y + 2, eighth);
            }
        }
    }

    return outputImage;
}

} // namespace DitheringFilter
