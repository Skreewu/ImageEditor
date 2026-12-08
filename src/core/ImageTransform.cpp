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

    const QImage src = ensureArgb32(source);
    const int srcWidth = src.width();
    const int srcHeight = src.height();
    QImage dst(srcHeight, srcWidth, QImage::Format_ARGB32);

    for (int y = 0; y < srcHeight; ++y) {
        const auto* srcLine = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        const int dstX = srcHeight - 1 - y;
        for (int x = 0; x < srcWidth; ++x) {
            auto* dstLine = reinterpret_cast<QRgb*>(dst.scanLine(x));
            dstLine[dstX] = srcLine[x];
        }
    }

    return dst;
}

QImage rotate90CCW(const QImage& source) {
    if (source.isNull()) {
        return source;
    }

    const QImage src = ensureArgb32(source);
    const int srcWidth = src.width();
    const int srcHeight = src.height();
    QImage dst(srcHeight, srcWidth, QImage::Format_ARGB32);

    for (int y = 0; y < srcHeight; ++y) {
        const auto* srcLine = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        for (int x = 0; x < srcWidth; ++x) {
            const int dstY = srcWidth - 1 - x;
            auto* dstLine = reinterpret_cast<QRgb*>(dst.scanLine(dstY));
            dstLine[y] = srcLine[x];
        }
    }

    return dst;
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
