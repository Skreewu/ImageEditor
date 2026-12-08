#include "core/ImageTransform.h"

#include <QColor>
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>
#include <QtTest/QtTest>

namespace {

QImage makePatternImage(int width, int height) {
    QImage img(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            img.setPixel(x, y, qRgba(x * 30, y * 40, (x + y) * 15, 255 - x * 10));
        }
    }
    return img;
}

} // namespace

class TestImageTransform : public QObject {
    Q_OBJECT

private slots:
    void rotate90CWAndCCWNonSquare() {
        const QImage src = makePatternImage(3, 5);

        const QImage cw = ImageTransform::rotate90CW(src);
        QCOMPARE(cw.size(), QSize(5, 3));
        QCOMPARE(cw.format(), QImage::Format_ARGB32);

        // Top-left (0, 0) moves to top-right (h - 1, 0) = (4, 0).
        QCOMPARE(cw.pixel(4, 0), src.pixel(0, 0));
        // Top-right (2, 0) moves to bottom-right (4, 2).
        QCOMPARE(cw.pixel(4, 2), src.pixel(2, 0));
        // Bottom-left (0, 4) moves to top-left (0, 0).
        QCOMPARE(cw.pixel(0, 0), src.pixel(0, 4));
        // Bottom-right (2, 4) moves to bottom-left (0, 2).
        QCOMPARE(cw.pixel(0, 2), src.pixel(2, 4));

        // Rotating CW then CCW returns the exact original image.
        const QImage roundTrip = ImageTransform::rotate90CCW(cw);
        QCOMPARE(roundTrip, src);

        // Four 90-degree rotations equal identity.
        QImage fourCW = src;
        QImage fourCCW = src;
        for (int i = 0; i < 4; ++i) {
            fourCW = ImageTransform::rotate90CW(fourCW);
            fourCCW = ImageTransform::rotate90CCW(fourCCW);
        }
        QCOMPARE(fourCW, src);
        QCOMPARE(fourCCW, src);
    }

    void flipHorizontalAndVertical() {
        const QImage src = makePatternImage(4, 3);

        const QImage fh = ImageTransform::flipHorizontal(src);
        QCOMPARE(fh.size(), src.size());
        QCOMPARE(fh.pixel(0, 0), src.pixel(3, 0));
        QCOMPARE(fh.pixel(3, 2), src.pixel(0, 2));
        QCOMPARE(ImageTransform::flipHorizontal(fh), src);

        const QImage fv = ImageTransform::flipVertical(src);
        QCOMPARE(fv.size(), src.size());
        QCOMPARE(fv.pixel(0, 0), src.pixel(0, 2));
        QCOMPARE(fv.pixel(3, 2), src.pixel(3, 0));
        QCOMPARE(ImageTransform::flipVertical(fv), src);
    }

    void cropValidClampedAndEmpty() {
        const QImage src = makePatternImage(6, 5);

        const QImage interior = ImageTransform::crop(src, QRect(1, 2, 3, 2));
        QCOMPARE(interior.size(), QSize(3, 2));
        QCOMPARE(interior.pixel(0, 0), src.pixel(1, 2));
        QCOMPARE(interior.pixel(2, 1), src.pixel(3, 3));

        // Region extending past image bounds is safely clamped.
        const QImage clamped = ImageTransform::crop(src, QRect(-2, -1, 4, 3));
        QCOMPARE(clamped.size(), QSize(2, 2));
        QCOMPARE(clamped.pixel(0, 0), src.pixel(0, 0));
        QCOMPARE(clamped.pixel(1, 1), src.pixel(1, 1));

        // Disjoint or empty regions return the original unchanged image.
        QCOMPARE(ImageTransform::crop(src, QRect(10, 10, 4, 4)), src);
        QCOMPARE(ImageTransform::crop(src, QRect()), src);
    }

    void resizeSmoothAndFast() {
        const QImage src = makePatternImage(8, 6);

        const QImage smooth =
            ImageTransform::resize(src, QSize(4, 3), Qt::SmoothTransformation);
        QCOMPARE(smooth.size(), QSize(4, 3));
        QCOMPARE(smooth.format(), QImage::Format_ARGB32);

        const QImage fast = ImageTransform::resize(src, QSize(16, 12), Qt::FastTransformation);
        QCOMPARE(fast.size(), QSize(16, 12));
        QCOMPARE(fast.format(), QImage::Format_ARGB32);

        // 1x1 edge case and invalid size handling.
        const QImage tiny = ImageTransform::resize(src, QSize(1, 1), Qt::FastTransformation);
        QCOMPARE(tiny.size(), QSize(1, 1));
        QCOMPARE(ImageTransform::resize(src, QSize(0, 5)), src);
        QCOMPARE(ImageTransform::resize(src, QSize(-3, 4)), src);
    }
};

QTEST_GUILESS_MAIN(TestImageTransform)
#include "test_image_transform.moc"
