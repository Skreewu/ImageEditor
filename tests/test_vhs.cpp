#include "core/filters/VhsFilter.h"

#include <QImage>
#include <QObject>
#include <QRgb>
#include <QtTest/QtTest>

namespace {

QImage makeTestImage(int width, int height) {
    QImage image(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int r = (x * 23 + y * 11 + 40) % 256;
            const int g = (x * 17 + y * 31 + 60) % 256;
            const int b = (x * 13 + y * 29 + 80) % 256;
            const int a = 110 + ((x + y) % 140);
            image.setPixel(x, y, qRgba(r, g, b, a));
        }
    }
    return image;
}

} // namespace

class TestVhs : public QObject {
    Q_OBJECT

private slots:
    void identityNullAndSinglePixel() {
        VhsFilter::Parameters parameters;
        QVERIFY(!parameters.isIdentity());
        QVERIFY(VhsFilter::apply(QImage(), parameters).isNull());

        const QImage sourceImage = makeTestImage(8, 6);
        parameters.lineShift = 0;
        parameters.noiseIntensity = 0;
        parameters.scanlineIntensity = 0;
        parameters.colorBleed = 0;
        QVERIFY(parameters.isIdentity());
        QCOMPARE(VhsFilter::apply(sourceImage, parameters), sourceImage);

        QImage singlePixel(1, 1, QImage::Format_ARGB32);
        singlePixel.setPixel(0, 0, qRgba(120, 140, 160, 195));

        VhsFilter::Parameters fullParameters;
        fullParameters.lineShift = 30;
        fullParameters.noiseIntensity = 80;
        fullParameters.scanlineIntensity = 100;
        fullParameters.colorBleed = 10;

        const QImage singleOutput = VhsFilter::apply(singlePixel, fullParameters);
        QCOMPARE(singleOutput.size(), QSize(1, 1));
        QCOMPARE(singleOutput.format(), QImage::Format_ARGB32);
        QCOMPARE(qAlpha(singleOutput.pixel(0, 0)), 195);
    }

    void determinismAndAlphaAcrossMultithreadedRuns() {
        // Height >= 64 exercises the QtConcurrent::blockingMap stripe path.
        const QImage sourceImage = makeTestImage(64, 128);

        VhsFilter::Parameters parameters;
        parameters.lineShift = 18;
        parameters.noiseIntensity = 40;
        parameters.scanlineIntensity = 35;
        parameters.colorBleed = 5;
        parameters.seed = 42;

        const QImage firstRun = VhsFilter::apply(sourceImage, parameters);
        const QImage secondRun = VhsFilter::apply(sourceImage, parameters);
        QCOMPARE(firstRun, secondRun);
        QVERIFY(firstRun != sourceImage);

        parameters.seed = 43;
        const QImage differentSeedRun = VhsFilter::apply(sourceImage, parameters);
        QVERIFY(differentSeedRun != firstRun);

        for (int y = 0; y < sourceImage.height(); ++y) {
            for (int x = 0; x < sourceImage.width(); ++x) {
                QCOMPARE(qAlpha(firstRun.pixel(x, y)), qAlpha(sourceImage.pixel(x, y)));
            }
        }
    }

    void scanlinesDarkenOnlyOddRows() {
        QImage sourceImage(8, 6, QImage::Format_ARGB32);
        sourceImage.fill(qRgba(200, 200, 200, 180));

        VhsFilter::Parameters parameters;
        parameters.lineShift = 0;
        parameters.noiseIntensity = 0;
        parameters.scanlineIntensity = 100;
        parameters.colorBleed = 0;

        const QImage outputImage = VhsFilter::apply(sourceImage, parameters);
        for (int y = 0; y < outputImage.height(); ++y) {
            const int expectedLevel = (y % 2 == 1) ? 110 : 200;
            for (int x = 0; x < outputImage.width(); ++x) {
                const QRgb pixel = outputImage.pixel(x, y);
                QCOMPARE(qRed(pixel), expectedLevel);
                QCOMPARE(qGreen(pixel), expectedLevel);
                QCOMPARE(qBlue(pixel), expectedLevel);
                QCOMPARE(qAlpha(pixel), 180);
            }
        }
    }

    void colorBleedShiftsRedAndBlueIndependently() {
        QImage sourceImage(8, 2, QImage::Format_ARGB32);
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 8; ++x) {
                sourceImage.setPixel(x, y, qRgba(x * 30, x * 20, x * 10, 220));
            }
        }

        VhsFilter::Parameters parameters;
        parameters.lineShift = 0;
        parameters.noiseIntensity = 0;
        parameters.scanlineIntensity = 0;
        parameters.colorBleed = 2;

        const QImage outputImage = VhsFilter::apply(sourceImage, parameters);
        const QRgb pixel = outputImage.pixel(3, 0);
        // Red sampled from x + 2 = 5, Green from x = 3, Blue from x - 2 = 1.
        QCOMPARE(qRed(pixel), 5 * 30);
        QCOMPARE(qGreen(pixel), 3 * 20);
        QCOMPARE(qBlue(pixel), 1 * 10);
        QCOMPARE(qAlpha(pixel), 220);
    }
};

QTEST_GUILESS_MAIN(TestVhs)
#include "test_vhs.moc"
