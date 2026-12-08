#include "core/ImageTransform.h"

#include <QColor>
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>
#include <QtTest/QtTest>

namespace {

QImage makePatternImage(int width, int height) {
    QImage image(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image.setPixel(x, y, qRgba(x * 30, y * 40, (x + y) * 15, 255 - x * 10));
        }
    }
    return image;
}

} // namespace

class TestImageTransform : public QObject {
    Q_OBJECT

private slots:
    void rotate90CWAndCCWNonSquare() {
        const QImage sourceImage = makePatternImage(3, 5);

        const QImage rotatedCW = ImageTransform::rotate90CW(sourceImage);
        QCOMPARE(rotatedCW.size(), QSize(5, 3));
        QCOMPARE(rotatedCW.format(), QImage::Format_ARGB32);

        // Top-left (0, 0) moves to top-right (h - 1, 0) = (4, 0).
        QCOMPARE(rotatedCW.pixel(4, 0), sourceImage.pixel(0, 0));
        // Top-right (2, 0) moves to bottom-right (4, 2).
        QCOMPARE(rotatedCW.pixel(4, 2), sourceImage.pixel(2, 0));
        // Bottom-left (0, 4) moves to top-left (0, 0).
        QCOMPARE(rotatedCW.pixel(0, 0), sourceImage.pixel(0, 4));
        // Bottom-right (2, 4) moves to bottom-left (0, 2).
        QCOMPARE(rotatedCW.pixel(0, 2), sourceImage.pixel(2, 4));

        // Rotating CW then CCW returns the exact original image.
        const QImage roundTrip = ImageTransform::rotate90CCW(rotatedCW);
        QCOMPARE(roundTrip, sourceImage);

        // Four 90-degree rotations equal identity.
        QImage fourRotationsCW = sourceImage;
        QImage fourRotationsCCW = sourceImage;
        for (int i = 0; i < 4; ++i) {
            fourRotationsCW = ImageTransform::rotate90CW(fourRotationsCW);
            fourRotationsCCW = ImageTransform::rotate90CCW(fourRotationsCCW);
        }
        QCOMPARE(fourRotationsCW, sourceImage);
        QCOMPARE(fourRotationsCCW, sourceImage);
    }

    void flipHorizontalAndVertical() {
        const QImage sourceImage = makePatternImage(4, 3);

        const QImage flippedHorizontal = ImageTransform::flipHorizontal(sourceImage);
        QCOMPARE(flippedHorizontal.size(), sourceImage.size());
        QCOMPARE(flippedHorizontal.pixel(0, 0), sourceImage.pixel(3, 0));
        QCOMPARE(flippedHorizontal.pixel(3, 2), sourceImage.pixel(0, 2));
        QCOMPARE(ImageTransform::flipHorizontal(flippedHorizontal), sourceImage);

        const QImage flippedVertical = ImageTransform::flipVertical(sourceImage);
        QCOMPARE(flippedVertical.size(), sourceImage.size());
        QCOMPARE(flippedVertical.pixel(0, 0), sourceImage.pixel(0, 2));
        QCOMPARE(flippedVertical.pixel(3, 2), sourceImage.pixel(3, 0));
        QCOMPARE(ImageTransform::flipVertical(flippedVertical), sourceImage);
    }

    void cropValidClampedAndEmpty() {
        const QImage sourceImage = makePatternImage(6, 5);

        const QImage interiorCrop = ImageTransform::crop(sourceImage, QRect(1, 2, 3, 2));
        QCOMPARE(interiorCrop.size(), QSize(3, 2));
        QCOMPARE(interiorCrop.pixel(0, 0), sourceImage.pixel(1, 2));
        QCOMPARE(interiorCrop.pixel(2, 1), sourceImage.pixel(3, 3));

        // Region extending past image bounds is safely clamped.
        const QImage clampedCrop = ImageTransform::crop(sourceImage, QRect(-2, -1, 4, 3));
        QCOMPARE(clampedCrop.size(), QSize(2, 2));
        QCOMPARE(clampedCrop.pixel(0, 0), sourceImage.pixel(0, 0));
        QCOMPARE(clampedCrop.pixel(1, 1), sourceImage.pixel(1, 1));

        // Disjoint or empty regions return the original unchanged image.
        QCOMPARE(ImageTransform::crop(sourceImage, QRect(10, 10, 4, 4)), sourceImage);
        QCOMPARE(ImageTransform::crop(sourceImage, QRect()), sourceImage);
    }

    void resizeSmoothAndFast() {
        const QImage sourceImage = makePatternImage(8, 6);

        const QImage smoothResized =
            ImageTransform::resize(sourceImage, QSize(4, 3), Qt::SmoothTransformation);
        QCOMPARE(smoothResized.size(), QSize(4, 3));
        QCOMPARE(smoothResized.format(), QImage::Format_ARGB32);

        const QImage fastResized =
            ImageTransform::resize(sourceImage, QSize(16, 12), Qt::FastTransformation);
        QCOMPARE(fastResized.size(), QSize(16, 12));
        QCOMPARE(fastResized.format(), QImage::Format_ARGB32);

        // 1x1 edge case and invalid size handling.
        const QImage tinyResized =
            ImageTransform::resize(sourceImage, QSize(1, 1), Qt::FastTransformation);
        QCOMPARE(tinyResized.size(), QSize(1, 1));
        QCOMPARE(ImageTransform::resize(sourceImage, QSize(0, 5)), sourceImage);
        QCOMPARE(ImageTransform::resize(sourceImage, QSize(-3, 4)), sourceImage);
    }
};

QTEST_GUILESS_MAIN(TestImageTransform)
#include "test_image_transform.moc"
