#include "core/filters/PixelSortingFilter.h"

#include <QImage>
#include <QObject>
#include <QRgb>
#include <QtTest/QtTest>

#include <algorithm>
#include <vector>

namespace {

int brightnessOf(QRgb pixel) {
    return (77 * qRed(pixel) + 150 * qGreen(pixel) + 29 * qBlue(pixel) + 128) >> 8;
}

QImage makeDeterministicImage(int width, int height) {
    QImage image(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int r = (x * 53 + y * 29 + 17) % 256;
            const int g = (x * 19 + y * 71 + 43) % 256;
            const int b = (x * 37 + y * 13 + 91) % 256;
            const int a = 120 + ((x + y) % 135);
            image.setPixel(x, y, qRgba(r, g, b, a));
        }
    }
    return image;
}

} // namespace

class TestPixelSorting : public QObject {
    Q_OBJECT

private slots:
    void emptyRangeNullAndSinglePixel() {
        PixelSortingFilter::Parameters parameters;
        QVERIFY(!parameters.isIdentity());
        QVERIFY(PixelSortingFilter::apply(QImage(), parameters).isNull());

        const QImage sourceImage = makeDeterministicImage(6, 4);
        parameters.lowThreshold = 200;
        parameters.highThreshold = 100;
        QVERIFY(parameters.isIdentity());
        QCOMPARE(PixelSortingFilter::apply(sourceImage, parameters), sourceImage);

        QImage singlePixel(1, 1, QImage::Format_ARGB32);
        singlePixel.setPixel(0, 0, qRgba(120, 120, 120, 200));

        PixelSortingFilter::Parameters validParameters;
        validParameters.direction = PixelSortingFilter::Direction::Horizontal;
        QCOMPARE(PixelSortingFilter::apply(singlePixel, validParameters), singlePixel);

        validParameters.direction = PixelSortingFilter::Direction::Vertical;
        QCOMPARE(PixelSortingFilter::apply(singlePixel, validParameters), singlePixel);
    }

    void horizontalIntervalsRespectThresholdsAndOrder() {
        QImage sourceImage(7, 1, QImage::Format_ARGB32);
        sourceImage.setPixel(0, 0, qRgba(10, 10, 10, 255));    // Barrier (< 50)
        sourceImage.setPixel(1, 0, qRgba(180, 180, 180, 200)); // Interval 1
        sourceImage.setPixel(2, 0, qRgba(70, 70, 70, 150));    // Interval 1
        sourceImage.setPixel(3, 0, qRgba(120, 120, 120, 180)); // Interval 1
        sourceImage.setPixel(4, 0, qRgba(250, 250, 250, 255)); // Barrier (> 200)
        sourceImage.setPixel(5, 0, qRgba(160, 160, 160, 210)); // Interval 2
        sourceImage.setPixel(6, 0, qRgba(90, 90, 90, 140));    // Interval 2

        PixelSortingFilter::Parameters parameters;
        parameters.lowThreshold = 50;
        parameters.highThreshold = 200;
        parameters.direction = PixelSortingFilter::Direction::Horizontal;
        parameters.sortOrder = PixelSortingFilter::SortOrder::Ascending;
        parameters.sortMetric = PixelSortingFilter::SortMetric::Brightness;

        const QImage ascendingImage = PixelSortingFilter::apply(sourceImage, parameters);
        QCOMPARE(ascendingImage.pixel(0, 0), sourceImage.pixel(0, 0));
        QCOMPARE(ascendingImage.pixel(1, 0), qRgba(70, 70, 70, 150));
        QCOMPARE(ascendingImage.pixel(2, 0), qRgba(120, 120, 120, 180));
        QCOMPARE(ascendingImage.pixel(3, 0), qRgba(180, 180, 180, 200));
        QCOMPARE(ascendingImage.pixel(4, 0), sourceImage.pixel(4, 0));
        QCOMPARE(ascendingImage.pixel(5, 0), qRgba(90, 90, 90, 140));
        QCOMPARE(ascendingImage.pixel(6, 0), qRgba(160, 160, 160, 210));

        parameters.sortOrder = PixelSortingFilter::SortOrder::Descending;
        const QImage descendingImage = PixelSortingFilter::apply(sourceImage, parameters);
        QCOMPARE(descendingImage.pixel(0, 0), sourceImage.pixel(0, 0));
        QCOMPARE(descendingImage.pixel(1, 0), qRgba(180, 180, 180, 200));
        QCOMPARE(descendingImage.pixel(2, 0), qRgba(120, 120, 120, 180));
        QCOMPARE(descendingImage.pixel(3, 0), qRgba(70, 70, 70, 150));
        QCOMPARE(descendingImage.pixel(4, 0), sourceImage.pixel(4, 0));
        QCOMPARE(descendingImage.pixel(5, 0), qRgba(160, 160, 160, 210));
        QCOMPARE(descendingImage.pixel(6, 0), qRgba(90, 90, 90, 140));
    }

    void verticalSortingRespectsBarriers() {
        QImage sourceImage(2, 6, QImage::Format_ARGB32);
        // Column 0: interval [0..2], barrier at y=3, interval [4..5]
        sourceImage.setPixel(0, 0, qRgba(190, 190, 190, 255));
        sourceImage.setPixel(0, 1, qRgba(80, 80, 80, 255));
        sourceImage.setPixel(0, 2, qRgba(140, 140, 140, 255));
        sourceImage.setPixel(0, 3, qRgba(15, 15, 15, 255));
        sourceImage.setPixel(0, 4, qRgba(170, 170, 170, 255));
        sourceImage.setPixel(0, 5, qRgba(95, 95, 95, 255));

        // Column 1: full column inside thresholds
        const int column1Values[6] = {150, 60, 195, 110, 75, 130};
        for (int y = 0; y < 6; ++y) {
            const int level = column1Values[y];
            sourceImage.setPixel(1, y, qRgba(level, level, level, 255));
        }

        PixelSortingFilter::Parameters parameters;
        parameters.lowThreshold = 50;
        parameters.highThreshold = 200;
        parameters.direction = PixelSortingFilter::Direction::Vertical;
        parameters.sortOrder = PixelSortingFilter::SortOrder::Ascending;

        const QImage outputImage = PixelSortingFilter::apply(sourceImage, parameters);

        QCOMPARE(qRed(outputImage.pixel(0, 0)), 80);
        QCOMPARE(qRed(outputImage.pixel(0, 1)), 140);
        QCOMPARE(qRed(outputImage.pixel(0, 2)), 190);
        QCOMPARE(qRed(outputImage.pixel(0, 3)), 15);
        QCOMPARE(qRed(outputImage.pixel(0, 4)), 95);
        QCOMPARE(qRed(outputImage.pixel(0, 5)), 170);

        const int expectedColumn1[6] = {60, 75, 110, 130, 150, 195};
        for (int y = 0; y < 6; ++y) {
            QCOMPARE(qRed(outputImage.pixel(1, y)), expectedColumn1[y]);
        }
    }

    void sortMetricsRedGreenBlue() {
        QImage sourceImage(3, 1, QImage::Format_ARGB32);
        sourceImage.setPixel(0, 0, qRgba(180, 80, 100, 255));
        sourceImage.setPixel(1, 0, qRgba(80, 180, 100, 255));
        sourceImage.setPixel(2, 0, qRgba(100, 100, 180, 255));

        PixelSortingFilter::Parameters parameters;
        parameters.lowThreshold = 50;
        parameters.highThreshold = 200;
        parameters.direction = PixelSortingFilter::Direction::Horizontal;
        parameters.sortOrder = PixelSortingFilter::SortOrder::Ascending;

        parameters.sortMetric = PixelSortingFilter::SortMetric::Red;
        const QImage sortedByRed = PixelSortingFilter::apply(sourceImage, parameters);
        QCOMPARE(qRed(sortedByRed.pixel(0, 0)), 80);
        QCOMPARE(qRed(sortedByRed.pixel(1, 0)), 100);
        QCOMPARE(qRed(sortedByRed.pixel(2, 0)), 180);

        parameters.sortMetric = PixelSortingFilter::SortMetric::Green;
        const QImage sortedByGreen = PixelSortingFilter::apply(sourceImage, parameters);
        QCOMPARE(qGreen(sortedByGreen.pixel(0, 0)), 80);
        QCOMPARE(qGreen(sortedByGreen.pixel(1, 0)), 100);
        QCOMPARE(qGreen(sortedByGreen.pixel(2, 0)), 180);

        parameters.sortMetric = PixelSortingFilter::SortMetric::Blue;
        const QImage sortedByBlue = PixelSortingFilter::apply(sourceImage, parameters);
        QCOMPARE(qBlue(sortedByBlue.pixel(0, 0)), 100);
        QCOMPARE(qBlue(sortedByBlue.pixel(1, 0)), 100);
        QCOMPARE(qBlue(sortedByBlue.pixel(2, 0)), 180);
    }

    void multithreadedHorizontalAndVerticalConsistency() {
        // Both dimensions >= 64 exercise the QtConcurrent::blockingMap stripe paths.
        const QImage sourceImage = makeDeterministicImage(80, 96);

        PixelSortingFilter::Parameters parameters;
        parameters.lowThreshold = 60;
        parameters.highThreshold = 200;
        parameters.sortOrder = PixelSortingFilter::SortOrder::Ascending;
        parameters.sortMetric = PixelSortingFilter::SortMetric::Brightness;

        // Horizontal pass verification.
        parameters.direction = PixelSortingFilter::Direction::Horizontal;
        const QImage horizontalOutput = PixelSortingFilter::apply(sourceImage, parameters);
        QCOMPARE(horizontalOutput.size(), sourceImage.size());

        for (int y = 0; y < sourceImage.height(); ++y) {
            int x = 0;
            while (x < sourceImage.width()) {
                const int sourceBrightness = brightnessOf(sourceImage.pixel(x, y));
                if (sourceBrightness < parameters.lowThreshold ||
                    sourceBrightness > parameters.highThreshold) {
                    QCOMPARE(horizontalOutput.pixel(x, y), sourceImage.pixel(x, y));
                    ++x;
                    continue;
                }

                std::vector<QRgb> sourceInterval;
                std::vector<QRgb> outputInterval;
                int previousBrightness = -1;
                while (x < sourceImage.width()) {
                    const QRgb sourcePixel = sourceImage.pixel(x, y);
                    const int currentBrightness = brightnessOf(sourcePixel);
                    if (currentBrightness < parameters.lowThreshold ||
                        currentBrightness > parameters.highThreshold) {
                        break;
                    }
                    const QRgb outputPixel = horizontalOutput.pixel(x, y);
                    const int outputBrightness = brightnessOf(outputPixel);
                    QVERIFY(outputBrightness >= previousBrightness);
                    previousBrightness = outputBrightness;
                    sourceInterval.push_back(sourcePixel);
                    outputInterval.push_back(outputPixel);
                    ++x;
                }

                std::sort(sourceInterval.begin(), sourceInterval.end());
                std::sort(outputInterval.begin(), outputInterval.end());
                QCOMPARE(outputInterval, sourceInterval);
            }
        }

        // Vertical pass verification.
        parameters.direction = PixelSortingFilter::Direction::Vertical;
        const QImage verticalOutput = PixelSortingFilter::apply(sourceImage, parameters);
        QCOMPARE(verticalOutput.size(), sourceImage.size());

        for (int x = 0; x < sourceImage.width(); ++x) {
            int y = 0;
            while (y < sourceImage.height()) {
                const int sourceBrightness = brightnessOf(sourceImage.pixel(x, y));
                if (sourceBrightness < parameters.lowThreshold ||
                    sourceBrightness > parameters.highThreshold) {
                    QCOMPARE(verticalOutput.pixel(x, y), sourceImage.pixel(x, y));
                    ++y;
                    continue;
                }

                std::vector<QRgb> sourceInterval;
                std::vector<QRgb> outputInterval;
                int previousBrightness = -1;
                while (y < sourceImage.height()) {
                    const QRgb sourcePixel = sourceImage.pixel(x, y);
                    const int currentBrightness = brightnessOf(sourcePixel);
                    if (currentBrightness < parameters.lowThreshold ||
                        currentBrightness > parameters.highThreshold) {
                        break;
                    }
                    const QRgb outputPixel = verticalOutput.pixel(x, y);
                    const int outputBrightness = brightnessOf(outputPixel);
                    QVERIFY(outputBrightness >= previousBrightness);
                    previousBrightness = outputBrightness;
                    sourceInterval.push_back(sourcePixel);
                    outputInterval.push_back(outputPixel);
                    ++y;
                }

                std::sort(sourceInterval.begin(), sourceInterval.end());
                std::sort(outputInterval.begin(), outputInterval.end());
                QCOMPARE(outputInterval, sourceInterval);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestPixelSorting)
#include "test_pixel_sorting.moc"
