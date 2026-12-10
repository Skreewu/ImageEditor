#include "core/filters/DitheringFilter.h"

#include <QImage>
#include <QObject>
#include <QRgb>
#include <QtTest/QtTest>

#include <cmath>

class TestDithering : public QObject {
    Q_OBJECT

private slots:
    void nullAndSinglePixelEdgeCases() {
        DitheringFilter::Parameters parameters;
        QVERIFY(DitheringFilter::apply(QImage(), parameters).isNull());

        QImage singlePixel(1, 1, QImage::Format_ARGB32);
        singlePixel.setPixel(0, 0, qRgba(200, 100, 50, 175));

        const DitheringFilter::Algorithm algorithms[3] = {
            DitheringFilter::Algorithm::GrayscaleOnly,
            DitheringFilter::Algorithm::FloydSteinberg,
            DitheringFilter::Algorithm::Atkinson,
        };

        for (DitheringFilter::Algorithm algorithm : algorithms) {
            parameters.algorithm = algorithm;
            const QImage outputImage = DitheringFilter::apply(singlePixel, parameters);
            QCOMPARE(outputImage.size(), QSize(1, 1));
            QCOMPARE(outputImage.format(), QImage::Format_ARGB32);

            const QRgb pixel = outputImage.pixel(0, 0);
            QCOMPARE(qRed(pixel), qGreen(pixel));
            QCOMPARE(qGreen(pixel), qBlue(pixel));
            QCOMPARE(qAlpha(pixel), 175);
        }
    }

    void grayscaleOnlyPreservesAlphaAndMatchesRec601() {
        QImage sourceImage(4, 1, QImage::Format_ARGB32);
        sourceImage.setPixel(0, 0, qRgba(255, 0, 0, 120));
        sourceImage.setPixel(1, 0, qRgba(0, 255, 0, 180));
        sourceImage.setPixel(2, 0, qRgba(0, 0, 255, 210));
        sourceImage.setPixel(3, 0, qRgba(255, 255, 255, 255));

        DitheringFilter::Parameters parameters;
        parameters.algorithm = DitheringFilter::Algorithm::GrayscaleOnly;

        const QImage outputImage = DitheringFilter::apply(sourceImage, parameters);
        QCOMPARE(outputImage.size(), sourceImage.size());

        const int expectedGray[4] = {77, 149, 29, 255};
        const int expectedAlpha[4] = {120, 180, 210, 255};
        for (int x = 0; x < 4; ++x) {
            const QRgb pixel = outputImage.pixel(x, 0);
            QCOMPARE(qRed(pixel), expectedGray[x]);
            QCOMPARE(qGreen(pixel), expectedGray[x]);
            QCOMPARE(qBlue(pixel), expectedGray[x]);
            QCOMPARE(qAlpha(pixel), expectedAlpha[x]);
        }
    }

    void floydSteinbergBinaryPreservesAverageLuminance() {
        QImage sourceImage(64, 64, QImage::Format_ARGB32);
        sourceImage.fill(qRgba(128, 128, 128, 200));

        DitheringFilter::Parameters parameters;
        parameters.algorithm = DitheringFilter::Algorithm::FloydSteinberg;
        parameters.levels = 2;
        parameters.strength = 100;
        parameters.serpentine = true;

        const QImage outputImage = DitheringFilter::apply(sourceImage, parameters);
        QCOMPARE(outputImage.size(), sourceImage.size());

        double brightnessSum = 0.0;
        int blackCount = 0;
        int whiteCount = 0;
        for (int y = 0; y < outputImage.height(); ++y) {
            for (int x = 0; x < outputImage.width(); ++x) {
                const QRgb pixel = outputImage.pixel(x, y);
                const int level = qRed(pixel);
                QCOMPARE(qGreen(pixel), level);
                QCOMPARE(qBlue(pixel), level);
                QCOMPARE(qAlpha(pixel), 200);
                QVERIFY(level == 0 || level == 255);

                brightnessSum += static_cast<double>(level);
                if (level == 0) {
                    ++blackCount;
                } else {
                    ++whiteCount;
                }
            }
        }

        QVERIFY(blackCount > 0);
        QVERIFY(whiteCount > 0);
        const double averageBrightness =
            brightnessSum / static_cast<double>(outputImage.width() * outputImage.height());
        QVERIFY(std::abs(averageBrightness - 128.0) < 3.0);
    }

    void atkinsonBinaryAndMultiLevelQuantization() {
        QImage midGrayImage(32, 32, QImage::Format_ARGB32);
        midGrayImage.fill(qRgba(128, 128, 128, 255));

        DitheringFilter::Parameters parameters;
        parameters.algorithm = DitheringFilter::Algorithm::Atkinson;
        parameters.levels = 2;
        parameters.strength = 100;
        parameters.serpentine = false;

        const QImage atkinsonBinary = DitheringFilter::apply(midGrayImage, parameters);
        int blackCount = 0;
        int whiteCount = 0;
        for (int y = 0; y < atkinsonBinary.height(); ++y) {
            for (int x = 0; x < atkinsonBinary.width(); ++x) {
                const int level = qRed(atkinsonBinary.pixel(x, y));
                QVERIFY(level == 0 || level == 255);
                if (level == 0) {
                    ++blackCount;
                } else {
                    ++whiteCount;
                }
            }
        }
        QVERIFY(blackCount > 0);
        QVERIFY(whiteCount > 0);

        // 4-level quantization produces strictly {0, 85, 170, 255}.
        QImage gradientImage(64, 16, QImage::Format_ARGB32);
        for (int y = 0; y < gradientImage.height(); ++y) {
            for (int x = 0; x < gradientImage.width(); ++x) {
                const int value = x * 4;
                gradientImage.setPixel(x, y, qRgba(value, value, value, 255));
            }
        }

        parameters.algorithm = DitheringFilter::Algorithm::FloydSteinberg;
        parameters.levels = 4;
        const QImage fourLevelOutput = DitheringFilter::apply(gradientImage, parameters);
        for (int y = 0; y < fourLevelOutput.height(); ++y) {
            for (int x = 0; x < fourLevelOutput.width(); ++x) {
                const int level = qRed(fourLevelOutput.pixel(x, y));
                QVERIFY(level == 0 || level == 85 || level == 170 || level == 255);
            }
        }
    }

    void zeroStrengthDisablesErrorDiffusion() {
        QImage sourceImage(16, 16, QImage::Format_ARGB32);
        sourceImage.fill(qRgba(100, 100, 100, 255));

        DitheringFilter::Parameters parameters;
        parameters.algorithm = DitheringFilter::Algorithm::FloydSteinberg;
        parameters.levels = 2;
        parameters.strength = 0;

        const QImage outputImage = DitheringFilter::apply(sourceImage, parameters);
        for (int y = 0; y < outputImage.height(); ++y) {
            for (int x = 0; x < outputImage.width(); ++x) {
                QCOMPARE(qRed(outputImage.pixel(x, y)), 0);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestDithering)
#include "test_dithering.moc"
