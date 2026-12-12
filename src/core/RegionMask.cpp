#include "core/RegionMask.h"

#include <QRgb>

#include <cstdint>
#include <cstring>

namespace RegionMask {

namespace {

QImage ensureArgb32(const QImage& image) {
    if (image.isNull() || image.format() == QImage::Format_ARGB32) {
        return image;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
}

void copyRectRows(const QImage& sourceImage, const QPoint& sourceOrigin, QImage& destinationImage,
                  const QPoint& destinationOrigin, const QSize& copySize) {
    const int copyWidth = copySize.width();
    const int copyHeight = copySize.height();
    if (copyWidth <= 0 || copyHeight <= 0) {
        return;
    }

    const size_t rowByteCount = static_cast<size_t>(copyWidth) * sizeof(QRgb);
    for (int y = 0; y < copyHeight; ++y) {
        const auto* sourceLine =
            reinterpret_cast<const QRgb*>(sourceImage.constScanLine(sourceOrigin.y() + y)) +
            sourceOrigin.x();
        auto* destinationLine =
            reinterpret_cast<QRgb*>(destinationImage.scanLine(destinationOrigin.y() + y)) +
            destinationOrigin.x();
        std::memcpy(destinationLine, sourceLine, rowByteCount);
    }
}

} // namespace

QImage applyToRegion(const QImage& source, const QRect& region, bool inverted,
                     ApplicationMode mode, const ImageProcessor::FilterOperation& operation) {
    if (source.isNull() || !operation) {
        return source;
    }

    const QImage sourceImage = ensureArgb32(source);
    const QRect validRegion = region.intersected(sourceImage.rect());
    if (!validRegion.isValid() || validRegion.isEmpty()) {
        return ensureArgb32(operation(sourceImage));
    }

    if (validRegion == sourceImage.rect()) {
        return inverted ? sourceImage : ensureArgb32(operation(sourceImage));
    }

    if (!inverted && mode == ApplicationMode::CropAndPaste) {
        const QImage croppedSource = sourceImage.copy(validRegion);
        const QImage processedRegion = ensureArgb32(operation(croppedSource));
        if (processedRegion.isNull() || processedRegion.size() != validRegion.size()) {
            return sourceImage;
        }

        QImage outputImage = sourceImage.copy();
        copyRectRows(processedRegion, QPoint(0, 0), outputImage, validRegion.topLeft(),
                     validRegion.size());
        return outputImage;
    }

    const QImage processedFull = ensureArgb32(operation(sourceImage));
    if (processedFull.isNull() || processedFull.size() != sourceImage.size()) {
        return sourceImage;
    }

    if (inverted) {
        QImage outputImage = processedFull.copy();
        copyRectRows(sourceImage, validRegion.topLeft(), outputImage, validRegion.topLeft(),
                     validRegion.size());
        return outputImage;
    }

    QImage outputImage = sourceImage.copy();
    copyRectRows(processedFull, validRegion.topLeft(), outputImage, validRegion.topLeft(),
                 validRegion.size());
    return outputImage;
}

} // namespace RegionMask
