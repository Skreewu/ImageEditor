#include "core/filters/PixelateFilter.h"

#include <QRgb>
#include <QtConcurrent/QtConcurrentMap>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace {

struct RgbColor {
    int red;
    int green;
    int blue;
};

constexpr std::array<RgbColor, 4> kGameBoyPalette = {{
    {15, 56, 15},
    {48, 98, 48},
    {139, 172, 15},
    {155, 188, 15},
}};

constexpr std::array<RgbColor, 4> kCgaPalette = {{
    {0, 0, 0},
    {85, 255, 255},
    {255, 85, 255},
    {255, 255, 255},
}};

constexpr std::array<RgbColor, 16> kPico8Palette = {{
    {0, 0, 0},
    {29, 43, 83},
    {126, 37, 83},
    {0, 135, 81},
    {171, 82, 54},
    {95, 87, 79},
    {194, 195, 199},
    {255, 241, 232},
    {255, 0, 77},
    {255, 163, 0},
    {255, 236, 39},
    {0, 228, 54},
    {41, 173, 255},
    {131, 118, 156},
    {255, 119, 168},
    {255, 204, 170},
}};

template <size_t N>
QRgb matchNearestPaletteColor(int red, int green, int blue, int alpha,
                              const std::array<RgbColor, N>& palette) {
    int bestDistance = std::numeric_limits<int>::max();
    RgbColor bestColor = palette[0];

    for (const RgbColor& candidate : palette) {
        const int diffRed = red - candidate.red;
        const int diffGreen = green - candidate.green;
        const int diffBlue = blue - candidate.blue;
        const int distance = diffRed * diffRed + diffGreen * diffGreen + diffBlue * diffBlue;
        if (distance < bestDistance) {
            bestDistance = distance;
            bestColor = candidate;
        }
    }

    return qRgba(bestColor.red, bestColor.green, bestColor.blue, alpha);
}

int quantizeChannel(int value, int levels) {
    const int intervals = levels - 1;
    const int bucket = (value * intervals + 127) / 255;
    return std::clamp((bucket * 255 + intervals / 2) / intervals, 0, 255);
}

QRgb quantizeColor(QRgb color, PixelateFilter::PaletteMode paletteMode, int colorLevels) {
    const int red = qRed(color);
    const int green = qGreen(color);
    const int blue = qBlue(color);
    const int alpha = qAlpha(color);

    switch (paletteMode) {
        case PixelateFilter::PaletteMode::FullColor:
            return color;
        case PixelateFilter::PaletteMode::Posterize:
            return qRgba(quantizeChannel(red, colorLevels), quantizeChannel(green, colorLevels),
                         quantizeChannel(blue, colorLevels), alpha);
        case PixelateFilter::PaletteMode::GameBoy: {
            const int luma = (77 * red + 150 * green + 29 * blue + 128) >> 8;
            const size_t shadeIndex =
                static_cast<size_t>(std::clamp((luma * 4) / 256, 0, 3));
            const RgbColor& shade = kGameBoyPalette[shadeIndex];
            return qRgba(shade.red, shade.green, shade.blue, alpha);
        }
        case PixelateFilter::PaletteMode::Cga:
            return matchNearestPaletteColor(red, green, blue, alpha, kCgaPalette);
        case PixelateFilter::PaletteMode::Pico8:
            return matchNearestPaletteColor(red, green, blue, alpha, kPico8Palette);
    }

    return color;
}

} // namespace

namespace PixelateFilter {

QImage apply(const QImage& sourceImage, const Parameters& parameters) {
    if (sourceImage.isNull()) {
        return {};
    }

    if (parameters.isIdentity()) {
        return sourceImage.copy();
    }

    const int blockSize =
        std::clamp(parameters.blockSize, Parameters::kMinBlockSize, Parameters::kMaxBlockSize);
    const int colorLevels = std::clamp(parameters.colorLevels, Parameters::kMinColorLevels,
                                       Parameters::kMaxColorLevels);

    const QImage inputImage = sourceImage.convertToFormat(QImage::Format_ARGB32);
    const int width = inputImage.width();
    const int height = inputImage.height();
    QImage outputImage(width, height, QImage::Format_ARGB32);

    const int blockRowCount = (height + blockSize - 1) / blockSize;

    auto processBlockRow = [&](int blockRow) {
        const int startY = blockRow * blockSize;
        const int endY = std::min(startY + blockSize, height);
        const int centerY = startY + (endY - startY) / 2;

        for (int startX = 0; startX < width; startX += blockSize) {
            const int endX = std::min(startX + blockSize, width);
            QRgb sampledColor = 0;

            if (blockSize == 1 || parameters.samplingMode == SamplingMode::Nearest) {
                const int centerX = startX + (endX - startX) / 2;
                const QRgb* centerLine =
                    reinterpret_cast<const QRgb*>(inputImage.constScanLine(centerY));
                sampledColor = centerLine[centerX];
            } else {
                uint64_t sumRed = 0;
                uint64_t sumGreen = 0;
                uint64_t sumBlue = 0;
                uint64_t sumAlpha = 0;
                const uint64_t pixelCount =
                    static_cast<uint64_t>(endX - startX) * static_cast<uint64_t>(endY - startY);

                for (int y = startY; y < endY; ++y) {
                    const QRgb* line = reinterpret_cast<const QRgb*>(inputImage.constScanLine(y));
                    for (int x = startX; x < endX; ++x) {
                        const QRgb pixel = line[x];
                        sumRed += static_cast<uint64_t>(qRed(pixel));
                        sumGreen += static_cast<uint64_t>(qGreen(pixel));
                        sumBlue += static_cast<uint64_t>(qBlue(pixel));
                        sumAlpha += static_cast<uint64_t>(qAlpha(pixel));
                    }
                }

                const uint64_t halfCount = pixelCount / 2;
                sampledColor = qRgba(static_cast<int>((sumRed + halfCount) / pixelCount),
                                     static_cast<int>((sumGreen + halfCount) / pixelCount),
                                     static_cast<int>((sumBlue + halfCount) / pixelCount),
                                     static_cast<int>((sumAlpha + halfCount) / pixelCount));
            }

            const QRgb finalColor = quantizeColor(sampledColor, parameters.paletteMode, colorLevels);

            for (int y = startY; y < endY; ++y) {
                QRgb* outLine = reinterpret_cast<QRgb*>(outputImage.scanLine(y));
                for (int x = startX; x < endX; ++x) {
                    outLine[x] = finalColor;
                }
            }
        }
    };

    if (blockRowCount >= 16) {
        std::vector<int> blockRows(static_cast<size_t>(blockRowCount));
        for (int i = 0; i < blockRowCount; ++i) {
            blockRows[static_cast<size_t>(i)] = i;
        }
        QtConcurrent::blockingMap(blockRows, processBlockRow);
    } else {
        for (int blockRow = 0; blockRow < blockRowCount; ++blockRow) {
            processBlockRow(blockRow);
        }
    }

    return outputImage;
}

} // namespace PixelateFilter
