#include "core/filters/JpegDegradationFilter.h"

#include <QBuffer>
#include <QByteArray>
#include <QRgb>

#include <algorithm>
#include <cmath>

namespace {

int clampByte(double value) {
    return std::clamp(static_cast<int>(std::lround(value)), 0, 255);
}

QImage applyContrastAndSaturation(const QImage& sourceImage, double strength) {
    const double saturationFactor = 1.0 + strength * 1.4;
    const double contrastFactor = 1.0 + strength * 0.9;

    QImage adjusted = sourceImage.convertToFormat(QImage::Format_RGB32);
    const int width = adjusted.width();
    const int height = adjusted.height();

    for (int y = 0; y < height; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(adjusted.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const QRgb pixel = line[x];
            const double red = static_cast<double>(qRed(pixel));
            const double green = static_cast<double>(qGreen(pixel));
            const double blue = static_cast<double>(qBlue(pixel));

            const double luma = 0.299 * red + 0.587 * green + 0.114 * blue;

            const double saturatedRed = luma + (red - luma) * saturationFactor;
            const double saturatedGreen = luma + (green - luma) * saturationFactor;
            const double saturatedBlue = luma + (blue - luma) * saturationFactor;

            const int finalRed = clampByte(128.0 + (saturatedRed - 128.0) * contrastFactor);
            const int finalGreen = clampByte(128.0 + (saturatedGreen - 128.0) * contrastFactor);
            const int finalBlue = clampByte(128.0 + (saturatedBlue - 128.0) * contrastFactor);

            line[x] = qRgb(finalRed, finalGreen, finalBlue);
        }
    }

    return adjusted;
}

QImage applyUnsharpSharpen(const QImage& sourceImage, double amount) {
    const QImage input = sourceImage.convertToFormat(QImage::Format_RGB32);
    const int width = input.width();
    const int height = input.height();
    if (width < 3 || height < 3 || amount <= 0.0) {
        return input;
    }

    QImage output(width, height, QImage::Format_RGB32);

    for (int y = 0; y < height; ++y) {
        const QRgb* prevLine =
            reinterpret_cast<const QRgb*>(input.constScanLine(std::max(0, y - 1)));
        const QRgb* currLine = reinterpret_cast<const QRgb*>(input.constScanLine(y));
        const QRgb* nextLine =
            reinterpret_cast<const QRgb*>(input.constScanLine(std::min(height - 1, y + 1)));
        QRgb* outLine = reinterpret_cast<QRgb*>(output.scanLine(y));

        for (int x = 0; x < width; ++x) {
            const int leftX = std::max(0, x - 1);
            const int rightX = std::min(width - 1, x + 1);

            const QRgb center = currLine[x];
            const QRgb top = prevLine[x];
            const QRgb bottom = nextLine[x];
            const QRgb left = currLine[leftX];
            const QRgb right = currLine[rightX];

            const double neighborRed =
                (qRed(top) + qRed(bottom) + qRed(left) + qRed(right)) * 0.25;
            const double neighborGreen =
                (qGreen(top) + qGreen(bottom) + qGreen(left) + qGreen(right)) * 0.25;
            const double neighborBlue =
                (qBlue(top) + qBlue(bottom) + qBlue(left) + qBlue(right)) * 0.25;

            const int finalRed = clampByte(qRed(center) + (qRed(center) - neighborRed) * amount);
            const int finalGreen =
                clampByte(qGreen(center) + (qGreen(center) - neighborGreen) * amount);
            const int finalBlue =
                clampByte(qBlue(center) + (qBlue(center) - neighborBlue) * amount);

            outLine[x] = qRgb(finalRed, finalGreen, finalBlue);
        }
    }

    return output;
}

} // namespace

namespace JpegDegradationFilter {

QImage apply(const QImage& sourceImage, const Parameters& parameters) {
    if (sourceImage.isNull()) {
        return {};
    }

    if (parameters.isIdentity()) {
        return sourceImage.copy();
    }

    const int clampedQuality =
        std::clamp(parameters.quality, Parameters::kMinQuality, Parameters::kMaxQuality);
    const int clampedPasses =
        std::clamp(parameters.passes, Parameters::kMinPasses, Parameters::kMaxPasses);
    const int clampedScale = std::clamp(parameters.resolutionScale, Parameters::kMinResolutionScale,
                                        Parameters::kMaxResolutionScale);
    const int clampedOvercook =
        std::clamp(parameters.overcook, Parameters::kMinOvercook, Parameters::kMaxOvercook);

    const bool hasAlpha = sourceImage.hasAlphaChannel();
    const QImage originalArgb =
        hasAlpha ? sourceImage.convertToFormat(QImage::Format_ARGB32) : QImage();

    QImage workingImage = sourceImage.convertToFormat(QImage::Format_RGB32);
    const QSize originalSize = workingImage.size();

    if (clampedScale < Parameters::kMaxResolutionScale) {
        const int scaledWidth = std::max(
            1, static_cast<int>(std::lround(originalSize.width() * (clampedScale / 100.0))));
        const int scaledHeight = std::max(
            1, static_cast<int>(std::lround(originalSize.height() * (clampedScale / 100.0))));
        workingImage = workingImage.scaled(scaledWidth, scaledHeight, Qt::IgnoreAspectRatio,
                                           Qt::SmoothTransformation);
    }

    if (clampedOvercook > 0) {
        const double strength = static_cast<double>(clampedOvercook) / 100.0;
        workingImage = applyContrastAndSaturation(workingImage, strength);
        workingImage = applyUnsharpSharpen(workingImage, strength * 1.2);
    }

    if (clampedQuality < Parameters::kMaxQuality) {
        QByteArray encodedBytes;
        for (int pass = 0; pass < clampedPasses; ++pass) {
            encodedBytes.clear();
            QBuffer buffer(&encodedBytes);
            buffer.open(QIODevice::WriteOnly);
            if (!workingImage.save(&buffer, "JPEG", clampedQuality)) {
                break;
            }
            buffer.close();

            QImage decoded = QImage::fromData(encodedBytes, "JPEG");
            if (decoded.isNull()) {
                break;
            }
            workingImage = decoded.convertToFormat(QImage::Format_RGB32);
        }
    }

    if (workingImage.size() != originalSize) {
        workingImage = workingImage.scaled(originalSize, Qt::IgnoreAspectRatio,
                                           Qt::SmoothTransformation);
    }

    if (!hasAlpha) {
        return workingImage.convertToFormat(QImage::Format_ARGB32);
    }

    QImage outputImage = workingImage.convertToFormat(QImage::Format_ARGB32);
    const int width = outputImage.width();
    const int height = outputImage.height();
    for (int y = 0; y < height; ++y) {
        const QRgb* alphaLine = reinterpret_cast<const QRgb*>(originalArgb.constScanLine(y));
        QRgb* outputLine = reinterpret_cast<QRgb*>(outputImage.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const QRgb pixel = outputLine[x];
            outputLine[x] = qRgba(qRed(pixel), qGreen(pixel), qBlue(pixel), qAlpha(alphaLine[x]));
        }
    }

    return outputImage;
}

} // namespace JpegDegradationFilter
