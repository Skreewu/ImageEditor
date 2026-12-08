#include "core/ImageProcessor.h"
#include "core/ImageTransform.h"

#include <QColor>
#include <QFuture>
#include <QImage>
#include <QObject>
#include <QtTest/QtTest>

class TestImageProcessor : public QObject {
    Q_OBJECT

private slots:
    void processAsyncAppliesOperation() {
        QImage src(3, 2, QImage::Format_ARGB32);
        src.fill(Qt::black);
        src.setPixel(0, 0, qRgba(10, 20, 30, 255));

        ImageProcessor processor;
        QFuture<QImage> future = processor.processAsync(
            src, [](const QImage& img) { return ImageTransform::flipHorizontal(img); });
        future.waitForFinished();

        const QImage result = future.result();
        QCOMPARE(result.size(), src.size());
        QCOMPARE(result.pixel(2, 0), qRgba(10, 20, 30, 255));
    }

    void processAsyncHandlesNullImageAndEmptyOperation() {
        ImageProcessor processor;

        QFuture<QImage> nullImageFuture = processor.processAsync(
            QImage(), [](const QImage& img) { return ImageTransform::flipVertical(img); });
        nullImageFuture.waitForFinished();
        QVERIFY(nullImageFuture.result().isNull());

        QImage src(2, 2, QImage::Format_ARGB32);
        src.fill(Qt::red);

        QFuture<QImage> emptyOpFuture = processor.processAsync(src, ImageProcessor::FilterOperation{});
        emptyOpFuture.waitForFinished();
        QCOMPARE(emptyOpFuture.result(), src);
    }
};

QTEST_GUILESS_MAIN(TestImageProcessor)
#include "test_image_processor.moc"
