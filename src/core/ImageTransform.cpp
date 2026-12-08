#include "core/ImageTransform.h"

#include <QRgb>

namespace ImageTransform {

namespace {

QImage ensureArgb32(const QImage& image) {
    if (image.isNull() || image.format() == QImage::Format_ARGB32) {
        return image;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
}

} // namespace

QImage crop(const QImage& source, const QRect& region) {
    if (source.isNull()) {
        return source;
    }

    const QRect clamped = region.intersected(source.rect());
    if (!clamped.isValid() || clamped.isEmpty()) {
        return source;
    }

    return ensureArgb32(source.copy(clamped));
}

QImage resize(const QImage& source, const QSize& newSize, Qt::TransformationMode mode) {
    if (source.isNull() || !newSize.isValid() || newSize.isEmpty()) {
        return source;
    }

    if (source.size() == newSize) {
        return ensureArgb32(source);
    }

    return ensureArgb32(source.scaled(newSize, Qt::IgnoreAspectRatio, mode));
}

QImage rotate90CW(const QImage& source) {
    if (source.isNull()) {
        return source;
    }

    const QImage sourceImage = ensureArgb32(source);
    const int sourceWidth = sourceImage.width();
    const int sourceHeight = sourceImage.height();
    QImage outputImage(sourceHeight, sourceWidth, QImage::Format_ARGB32);

    for (int y = 0; y < sourceHeight; ++y) {
        const auto* sourceLine = reinterpret_cast<const QRgb*>(sourceImage.constScanLine(y));
        const int outputX = sourceHeight - 1 - y;
        for (int x = 0; x < sourceWidth; ++x) {
            auto* outputLine = reinterpret_cast<QRgb*>(outputImage.scanLine(x));
            outputLine[outputX] = sourceLine[x];
        }
    }

    return outputImage;
}

QImage rotate90CCW(const QImage& source) {
    if (source.isNull()) {
        return source;
    }

    const QImage sourceImage = ensureArgb32(source);
    const int sourceWidth = sourceImage.width();
    const int sourceHeight = sourceImage.height();
    QImage outputImage(sourceHeight, sourceWidth, QImage::Format_ARGB32);

    for (int y = 0; y < sourceHeight; ++y) {
        const auto* sourceLine = reinterpret_cast<const QRgb*>(sourceImage.constScanLine(y));
        for (int x = 0; x < sourceWidth; ++x) {
            const int outputY = sourceWidth - 1 - x;
            auto* outputLine = reinterpret_cast<QRgb*>(outputImage.scanLine(outputY));
            outputLine[y] = sourceLine[x];
        }
    }

    return outputImage;
}

QImage flipHorizontal(const QImage& source) {
    if (source.isNull()) {
        return source;
    }

    return ensureArgb32(source.mirrored(true, false));
}

QImage flipVertical(const QImage& source) {
    if (source.isNull()) {
        return source;
    }

    return ensureArgb32(source.mirrored(false, true));
}

} // namespace ImageTransform
