#include "core/filters/VhsFilter.h"

#include <QRgb>
#include <QThread>
#include <QtConcurrent/QtConcurrentMap>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

namespace VhsFilter {

namespace {

QImage ensureArgb32(const QImage& image) {
    if (image.isNull() || image.format() == QImage::Format_ARGB32) {
        return image;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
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

    const int lineShift = std::clamp(parameters.lineShift, 0, 60);
    const int noiseIntensity = std::clamp(parameters.noiseIntensity, 0, 100);
    const int scanlineIntensity = std::clamp(parameters.scanlineIntensity, 0, 100);
    const int colorBleed = std::clamp(parameters.colorBleed, 0, 20);
    const uint32_t baseSeed = static_cast<uint32_t>(parameters.seed);

    // Precompute deterministic per-row horizontal offsets and tracking-glitch bands.
    std::vector<int> rowShifts(static_cast<size_t>(height), 0);
    std::vector<uint8_t> glitchBandMask(static_cast<size_t>(height), 0);

    if (lineShift > 0) {
        std::mt19937 scheduleGenerator(baseSeed ^ 0x9E3779B9u);
        std::uniform_real_distribution<double> phaseDistribution(0.0, 6.28318530718);
        const double wavePhase = phaseDistribution(scheduleGenerator);

        const int microJitterMax = std::max(1, lineShift / 6);
        std::uniform_int_distribution<int> jitterDistribution(-microJitterMax, microJitterMax);
        std::uniform_int_distribution<int> jitterChanceDistribution(0, 99);

        for (int y = 0; y < height; ++y) {
            const double waveOffset =
                std::sin(static_cast<double>(y) * 0.045 + wavePhase) * (lineShift * 0.14);
            int shift = static_cast<int>(std::lround(waveOffset));
            if (jitterChanceDistribution(scheduleGenerator) < 20) {
                shift += jitterDistribution(scheduleGenerator);
            }
            rowShifts[static_cast<size_t>(y)] = shift;
        }

        // Add distinct horizontal tracking-glitch bands.
        const int bandCount = std::clamp(height / 85, 1, 14);
        std::uniform_int_distribution<int> rowDistribution(0, height - 1);
        std::uniform_int_distribution<int> bandHeightDistribution(2, std::min(14, std::max(2, height / 20)));
        std::uniform_int_distribution<int> bandShiftDistribution(-lineShift, lineShift);

        for (int band = 0; band < bandCount; ++band) {
            const int startY = rowDistribution(scheduleGenerator);
            const int bandHeight = bandHeightDistribution(scheduleGenerator);
            int bandOffset = bandShiftDistribution(scheduleGenerator);
            if (std::abs(bandOffset) < std::max(2, lineShift / 3)) {
                bandOffset = (bandOffset >= 0 ? 1 : -1) * std::max(2, lineShift / 2);
            }

            const int endY = std::min(height, startY + bandHeight);
            for (int y = startY; y < endY; ++y) {
                rowShifts[static_cast<size_t>(y)] += bandOffset;
                glitchBandMask[static_cast<size_t>(y)] = 1;
            }
        }
    }

    QImage outputImage(sourceImage.size(), QImage::Format_ARGB32);
    const uint8_t* sourceData = sourceImage.constBits();
    const qsizetype sourceStride = sourceImage.bytesPerLine();
    uint8_t* outputData = outputImage.bits();
    const qsizetype outputStride = outputImage.bytesPerLine();

    const float oddRowMultiplier =
        1.0f - (static_cast<float>(scanlineIntensity) / 100.0f) * 0.45f;
    const int baseNoiseRange = (noiseIntensity * 85) / 100;

    auto processStripe = [&](const std::pair<int, int>& rowRange) {
        for (int y = rowRange.first; y < rowRange.second; ++y) {
            const auto* sourceLine = reinterpret_cast<const QRgb*>(sourceData + y * sourceStride);
            auto* outputLine = reinterpret_cast<QRgb*>(outputData + y * outputStride);

            const int shift = rowShifts[static_cast<size_t>(y)];
            const bool insideGlitchBand = glitchBandMask[static_cast<size_t>(y)] != 0;
            const float scanlineFactor = (scanlineIntensity > 0 && (y % 2 == 1))
                                             ? oddRowMultiplier
                                             : 1.0f;

            // Deterministic per-row PRNG so multithreading produces identical results.
            std::mt19937 rowGenerator(baseSeed ^ (static_cast<uint32_t>(y) * 2654435761u));
            const int rowNoiseRange = insideGlitchBand
                                          ? std::min(120, baseNoiseRange + 20)
                                          : baseNoiseRange;
            std::uniform_int_distribution<int> lumaNoiseDistribution(-rowNoiseRange, rowNoiseRange);
            std::uniform_int_distribution<int> chromaNoiseDistribution(-rowNoiseRange / 3,
                                                                       rowNoiseRange / 3);
            std::uniform_int_distribution<int> dropoutChanceDistribution(0, 999);
            std::uniform_int_distribution<int> dropoutLengthDistribution(2, 8);

            int dropoutRemaining = 0;
            const int dropoutThreshold =
                noiseIntensity >= 15
                    ? (insideGlitchBand ? (noiseIntensity / 4) : (noiseIntensity / 25))
                    : 0;

            for (int x = 0; x < width; ++x) {
                const int baseX = std::clamp(x - shift, 0, width - 1);
                const int redX = std::clamp(baseX + colorBleed, 0, width - 1);
                const int blueX = std::clamp(baseX - colorBleed, 0, width - 1);

                int r = qRed(sourceLine[redX]);
                int g = qGreen(sourceLine[baseX]);
                int b = qBlue(sourceLine[blueX]);
                const int alpha = qAlpha(sourceLine[x]);

                if (scanlineFactor < 1.0f) {
                    r = static_cast<int>(std::lround(static_cast<float>(r) * scanlineFactor));
                    g = static_cast<int>(std::lround(static_cast<float>(g) * scanlineFactor));
                    b = static_cast<int>(std::lround(static_cast<float>(b) * scanlineFactor));
                }

                if (noiseIntensity > 0) {
                    if (dropoutRemaining > 0) {
                        r = std::min(255, r + 150);
                        g = std::min(255, g + 150);
                        b = std::min(255, b + 150);
                        --dropoutRemaining;
                    } else if (dropoutThreshold > 0 &&
                               dropoutChanceDistribution(rowGenerator) < dropoutThreshold) {
                        dropoutRemaining = dropoutLengthDistribution(rowGenerator);
                        r = std::min(255, r + 170);
                        g = std::min(255, g + 170);
                        b = std::min(255, b + 170);
                    } else if (rowNoiseRange > 0) {
                        const int lumaNoise = lumaNoiseDistribution(rowGenerator);
                        r += lumaNoise + chromaNoiseDistribution(rowGenerator);
                        g += lumaNoise;
                        b += lumaNoise + chromaNoiseDistribution(rowGenerator);
                    }
                }

                outputLine[x] = qRgba(std::clamp(r, 0, 255), std::clamp(g, 0, 255),
                                      std::clamp(b, 0, 255), alpha);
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

} // namespace VhsFilter
