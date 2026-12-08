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
        QImage sourceImage(3, 2, QImage::Format_ARGB32);
        sourceImage.fill(Qt::black);
        sourceImage.setPixel(0, 0, qRgba(10, 20, 30, 255));

        ImageProcessor processor;
        QFuture<QImage> future = processor.processAsync(
            sourceImage, [](const QImage& image) { return ImageTransform::flipHorizontal(image); });
        future.waitForFinished();

        const QImage result = future.result();
        QCOMPARE(result.size(), sourceImage.size());
        QCOMPARE(result.pixel(2, 0), qRgba(10, 20, 30, 255));
    }

    void processAsyncHandlesNullImageAndEmptyOperation() {
        ImageProcessor processor;

        QFuture<QImage> nullImageFuture = processor.processAsync(
            QImage(), [](const QImage& image) { return ImageTransform::flipVertical(image); });
        nullImageFuture.waitForFinished();
        QVERIFY(nullImageFuture.result().isNull());

        QImage sourceImage(2, 2, QImage::Format_ARGB32);
        sourceImage.fill(Qt::red);

        QFuture<QImage> emptyOperationFuture =
            processor.processAsync(sourceImage, ImageProcessor::FilterOperation{});
        emptyOperationFuture.waitForFinished();
        QCOMPARE(emptyOperationFuture.result(), sourceImage);
    }
};

QTEST_GUILESS_MAIN(TestImageProcessor)
#include "test_image_processor.moc"
