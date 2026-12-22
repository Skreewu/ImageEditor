#include "core/filters/JpegDegradationFilter.h"

#include <QImage>
#include <QObject>
#include <QRgb>
#include <QtTest/QtTest>

namespace {

QImage makeTexturedImage(int width, int height) {
    QImage image(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int r = ((x * 29 + y * 13) ^ (x * 7)) % 256;
            const int g = ((x * 17 + y * 31) ^ (y * 11)) % 256;
            const int b = ((x * 41 + y * 19) + 50) % 256;
            const int a = 90 + ((x * 3 + y * 5) % 166);
            image.setPixel(x, y, qRgba(r, g, b, a));
        }
    }
    return image;
}

} // namespace

class TestJpegDegradation : public QObject {
    Q_OBJECT

private slots:
    void identityNullAndSinglePixel() {
        JpegDegradationFilter::Parameters parameters;
        QVERIFY(!parameters.isIdentity());
        QVERIFY(JpegDegradationFilter::apply(QImage(), parameters).isNull());

        const QImage sourceImage = makeTexturedImage(16, 16);
        parameters.quality = JpegDegradationFilter::Parameters::kMaxQuality;
        parameters.resolutionScale = JpegDegradationFilter::Parameters::kMaxResolutionScale;
        parameters.overcook = 0;
        QVERIFY(parameters.isIdentity());
        QCOMPARE(JpegDegradationFilter::apply(sourceImage, parameters), sourceImage);

        QImage singlePixel(1, 1, QImage::Format_ARGB32);
        singlePixel.setPixel(0, 0, qRgba(120, 140, 160, 195));

        JpegDegradationFilter::Parameters heavyParameters;
        heavyParameters.quality = 5;
        heavyParameters.passes = 3;
        heavyParameters.resolutionScale = 50;
        heavyParameters.overcook = 50;

        const QImage singleOutput = JpegDegradationFilter::apply(singlePixel, heavyParameters);
        QCOMPARE(singleOutput.size(), QSize(1, 1));
        QCOMPARE(singleOutput.format(), QImage::Format_ARGB32);
        QCOMPARE(qAlpha(singleOutput.pixel(0, 0)), 195);
    }

    void jpegCompressionProducesArtifactsAndPreservesAlpha() {
        const QImage sourceImage = makeTexturedImage(32, 32);

        JpegDegradationFilter::Parameters parameters;
        parameters.quality = 5;
        parameters.passes = 3;
        parameters.resolutionScale = 100;
        parameters.overcook = 0;

        const QImage firstRun = JpegDegradationFilter::apply(sourceImage, parameters);
        const QImage secondRun = JpegDegradationFilter::apply(sourceImage, parameters);

        QCOMPARE(firstRun.size(), sourceImage.size());
        QCOMPARE(firstRun.format(), QImage::Format_ARGB32);
        QCOMPARE(firstRun, secondRun);
        QVERIFY(firstRun != sourceImage);

        for (int y = 0; y < sourceImage.height(); ++y) {
            for (int x = 0; x < sourceImage.width(); ++x) {
                QCOMPARE(qAlpha(firstRun.pixel(x, y)), qAlpha(sourceImage.pixel(x, y)));
            }
        }
    }

    void resolutionDownscaleDegradesDetailWhileKeepingDimensions() {
        QImage checkerboard(32, 32, QImage::Format_ARGB32);
        for (int y = 0; y < 32; ++y) {
            for (int x = 0; x < 32; ++x) {
                const bool bright = ((x + y) % 2) == 0;
                const int level = bright ? 240 : 20;
                checkerboard.setPixel(x, y, qRgba(level, level, level, 200));
            }
        }

        JpegDegradationFilter::Parameters parameters;
        parameters.quality = 100;
        parameters.passes = 1;
        parameters.resolutionScale = 25;
        parameters.overcook = 0;

        const QImage outputImage = JpegDegradationFilter::apply(checkerboard, parameters);
        QCOMPARE(outputImage.size(), checkerboard.size());
        QVERIFY(outputImage != checkerboard);
        QCOMPARE(qAlpha(outputImage.pixel(10, 10)), 200);
    }

    void contrastBoostIncreasesDynamicRange() {
        QImage sourceImage(16, 16, QImage::Format_ARGB32);
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                if (x < 8) {
                    sourceImage.setPixel(x, y, qRgba(100, 110, 115, 255));
                } else {
                    sourceImage.setPixel(x, y, qRgba(160, 145, 140, 255));
                }
            }
        }

        JpegDegradationFilter::Parameters parameters;
        parameters.quality = 100;
        parameters.passes = 1;
        parameters.resolutionScale = 100;
        parameters.overcook = 80;

        const QImage outputImage = JpegDegradationFilter::apply(sourceImage, parameters);
        QCOMPARE(outputImage.size(), sourceImage.size());

        const QRgb darkSide = outputImage.pixel(2, 8);
        const QRgb brightSide = outputImage.pixel(13, 8);
        QVERIFY(qRed(darkSide) < 100);
        QVERIFY(qRed(brightSide) > 160);
    }

    void outOfRangeParametersAreClampedSafely() {
        const QImage sourceImage = makeTexturedImage(16, 12);

        JpegDegradationFilter::Parameters extremeParameters;
        extremeParameters.quality = -50;
        extremeParameters.passes = 50;
        extremeParameters.resolutionScale = -10;
        extremeParameters.overcook = 500;

        const QImage outputImage = JpegDegradationFilter::apply(sourceImage, extremeParameters);
        QCOMPARE(outputImage.size(), sourceImage.size());
        QCOMPARE(outputImage.format(), QImage::Format_ARGB32);
    }
};

QTEST_GUILESS_MAIN(TestJpegDegradation)
#include "test_jpeg_degradation.moc"
