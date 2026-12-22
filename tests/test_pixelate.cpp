#include "core/filters/PixelateFilter.h"

#include <QImage>
#include <QObject>
#include <QRgb>
#include <QtTest/QtTest>

#include <set>

class TestPixelate : public QObject {
    Q_OBJECT

private slots:
    void identityNullAndSinglePixel() {
        PixelateFilter::Parameters parameters;
        QVERIFY(!parameters.isIdentity());
        QVERIFY(PixelateFilter::apply(QImage(), parameters).isNull());

        QImage sourceImage(4, 4, QImage::Format_ARGB32);
        sourceImage.fill(qRgba(120, 80, 40, 210));

        parameters.blockSize = 1;
        parameters.paletteMode = PixelateFilter::PaletteMode::FullColor;
        QVERIFY(parameters.isIdentity());
        QCOMPARE(PixelateFilter::apply(sourceImage, parameters), sourceImage);

        QImage singlePixel(1, 1, QImage::Format_ARGB32);
        singlePixel.setPixel(0, 0, qRgba(200, 100, 50, 175));

        PixelateFilter::Parameters heavyParameters;
        heavyParameters.blockSize = 16;
        heavyParameters.paletteMode = PixelateFilter::PaletteMode::GameBoy;

        const QImage singleOutput = PixelateFilter::apply(singlePixel, heavyParameters);
        QCOMPARE(singleOutput.size(), QSize(1, 1));
        QCOMPARE(qAlpha(singleOutput.pixel(0, 0)), 175);
    }

    void averageBlockSamplingAveragesColorsAndAlpha() {
        QImage sourceImage(4, 4, QImage::Format_ARGB32);
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                if (x < 2 && y < 2) {
                    // Top-left 2x2 block: two pixels (0,0,0,100) and two pixels (200,100,40,200).
                    const bool firstHalf = (x == 0);
                    sourceImage.setPixel(x, y,
                                         firstHalf ? qRgba(0, 0, 0, 100)
                                                   : qRgba(200, 100, 40, 200));
                } else {
                    sourceImage.setPixel(x, y, qRgba(50, 60, 70, 255));
                }
            }
        }

        PixelateFilter::Parameters parameters;
        parameters.blockSize = 2;
        parameters.samplingMode = PixelateFilter::SamplingMode::Average;
        parameters.paletteMode = PixelateFilter::PaletteMode::FullColor;

        const QImage outputImage = PixelateFilter::apply(sourceImage, parameters);
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 2; ++x) {
                QCOMPARE(outputImage.pixel(x, y), qRgba(100, 50, 20, 150));
            }
        }
    }

    void nearestBlockSamplingUsesCenterPixel() {
        QImage sourceImage(3, 3, QImage::Format_ARGB32);
        sourceImage.fill(qRgba(10, 20, 30, 255));
        sourceImage.setPixel(1, 1, qRgba(220, 180, 90, 200));

        PixelateFilter::Parameters parameters;
        parameters.blockSize = 3;
        parameters.samplingMode = PixelateFilter::SamplingMode::Nearest;
        parameters.paletteMode = PixelateFilter::PaletteMode::FullColor;

        const QImage outputImage = PixelateFilter::apply(sourceImage, parameters);
        for (int y = 0; y < 3; ++y) {
            for (int x = 0; x < 3; ++x) {
                QCOMPARE(outputImage.pixel(x, y), qRgba(220, 180, 90, 200));
            }
        }
    }

    void posterizeLimitsDistinctChannelValues() {
        QImage gradient(256, 4, QImage::Format_ARGB32);
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 256; ++x) {
                gradient.setPixel(x, y, qRgba(x, x, x, 255));
            }
        }

        PixelateFilter::Parameters parameters;
        parameters.blockSize = 1;
        parameters.paletteMode = PixelateFilter::PaletteMode::Posterize;
        parameters.colorLevels = 4;

        const QImage outputImage = PixelateFilter::apply(gradient, parameters);
        std::set<int> distinctReds;
        for (int x = 0; x < 256; ++x) {
            distinctReds.insert(qRed(outputImage.pixel(x, 0)));
        }

        QCOMPARE(static_cast<int>(distinctReds.size()), 4);
        QVERIFY(distinctReds.count(0) == 1);
        QVERIFY(distinctReds.count(255) == 1);
    }

    void retroPalettesAndMultithreadedPathUseExactPaletteColors() {
        // 64x128 with blockSize 4 => 32 block rows (>= 16 triggers QtConcurrent::blockingMap).
        QImage sourceImage(64, 128, QImage::Format_ARGB32);
        for (int y = 0; y < 128; ++y) {
            for (int x = 0; x < 64; ++x) {
                sourceImage.setPixel(x, y, qRgba((x * 4) % 256, (y * 2) % 256, (x + y) % 256, 255));
            }
        }

        PixelateFilter::Parameters parameters;
        parameters.blockSize = 4;
        parameters.paletteMode = PixelateFilter::PaletteMode::GameBoy;

        const QImage firstRun = PixelateFilter::apply(sourceImage, parameters);
        const QImage secondRun = PixelateFilter::apply(sourceImage, parameters);
        QCOMPARE(firstRun, secondRun);

        std::set<QRgb> gameBoyColors;
        for (int y = 0; y < firstRun.height(); ++y) {
            for (int x = 0; x < firstRun.width(); ++x) {
                gameBoyColors.insert(firstRun.pixel(x, y));
            }
        }
        QVERIFY(!gameBoyColors.empty());
        QVERIFY(gameBoyColors.size() <= 4);

        parameters.paletteMode = PixelateFilter::PaletteMode::Pico8;
        const QImage picoOutput = PixelateFilter::apply(sourceImage, parameters);
        std::set<QRgb> picoColors;
        for (int y = 0; y < picoOutput.height(); ++y) {
            for (int x = 0; x < picoOutput.width(); ++x) {
                picoColors.insert(picoOutput.pixel(x, y));
            }
        }
        QVERIFY(!picoColors.empty());
        QVERIFY(picoColors.size() <= 16);
    }
};

QTEST_GUILESS_MAIN(TestPixelate)
#include "test_pixelate.moc"
