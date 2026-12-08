#include "core/filters/ChromaticAberrationFilter.h"

#include <QImage>
#include <QObject>
#include <QRgb>
#include <QtTest/QtTest>

#include <algorithm>

namespace {

QImage makeTestImage(int width, int height) {
    QImage image(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int r = (x * 37 + y * 13 + 10) % 256;
            const int g = (x * 19 + y * 41 + 20) % 256;
            const int b = (x * 29 + y * 23 + 30) % 256;
            const int a = 100 + ((x + y) % 150);
            image.setPixel(x, y, qRgba(r, g, b, a));
        }
    }
    return image;
}

} // namespace

class TestChromaticAberration : public QObject {
    Q_OBJECT

private slots:
    void identityAndNullImages() {
        ChromaticAberrationFilter::Parameters parameters;
        QVERIFY(parameters.isIdentity());

        QVERIFY(ChromaticAberrationFilter::apply(QImage(), parameters).isNull());

        const QImage sourceImage = makeTestImage(4, 3);
        QCOMPARE(ChromaticAberrationFilter::apply(sourceImage, parameters), sourceImage);

        parameters.blueOffsetY = -1;
        QVERIFY(!parameters.isIdentity());
    }

    void singleChannelShiftPreservesOtherChannelsAndAlpha() {
        const QImage sourceImage = makeTestImage(5, 4);

        ChromaticAberrationFilter::Parameters parameters;
        parameters.redOffsetX = 2;
        parameters.redOffsetY = -1;
        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;

        const QImage outputImage = ChromaticAberrationFilter::apply(sourceImage, parameters);
        QCOMPARE(outputImage.size(), sourceImage.size());
        QCOMPARE(outputImage.format(), QImage::Format_ARGB32);

        for (int y = 0; y < sourceImage.height(); ++y) {
            for (int x = 0; x < sourceImage.width(); ++x) {
                const QRgb basePixel = sourceImage.pixel(x, y);
                const QRgb outputPixel = outputImage.pixel(x, y);

                const int redX = std::clamp(x - 2, 0, sourceImage.width() - 1);
                const int redY = std::clamp(y + 1, 0, sourceImage.height() - 1);
                QCOMPARE(qRed(outputPixel), qRed(sourceImage.pixel(redX, redY)));
                QCOMPARE(qGreen(outputPixel), qGreen(basePixel));
                QCOMPARE(qBlue(outputPixel), qBlue(basePixel));
                QCOMPARE(qAlpha(outputPixel), qAlpha(basePixel));
            }
        }
    }

    void edgeModesClampWrapAndZero() {
        const QImage sourceImage = makeTestImage(4, 3);

        ChromaticAberrationFilter::Parameters parameters;
        parameters.redOffsetX = 1;
        parameters.blueOffsetY = 1;

        // Clamp
        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;
        const QImage clampedImage = ChromaticAberrationFilter::apply(sourceImage, parameters);
        QCOMPARE(qRed(clampedImage.pixel(0, 1)), qRed(sourceImage.pixel(0, 1)));
        QCOMPARE(qBlue(clampedImage.pixel(2, 0)), qBlue(sourceImage.pixel(2, 0)));

        // Wrap (including large negative offset)
        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Wrap;
        parameters.greenOffsetX = -5;
        const QImage wrappedImage = ChromaticAberrationFilter::apply(sourceImage, parameters);
        QCOMPARE(qRed(wrappedImage.pixel(0, 1)), qRed(sourceImage.pixel(3, 1)));
        QCOMPARE(qGreen(wrappedImage.pixel(3, 1)), qGreen(sourceImage.pixel(0, 1)));
        QCOMPARE(qBlue(wrappedImage.pixel(2, 0)), qBlue(sourceImage.pixel(2, 2)));

        // Zero
        parameters.greenOffsetX = 0;
        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Zero;
        const QImage zeroedImage = ChromaticAberrationFilter::apply(sourceImage, parameters);
        QCOMPARE(qRed(zeroedImage.pixel(0, 1)), 0);
        QCOMPARE(qGreen(zeroedImage.pixel(0, 1)), qGreen(sourceImage.pixel(0, 1)));
        QCOMPARE(qBlue(zeroedImage.pixel(2, 0)), 0);
        QCOMPARE(qAlpha(zeroedImage.pixel(0, 1)), qAlpha(sourceImage.pixel(0, 1)));
        QCOMPARE(qAlpha(zeroedImage.pixel(2, 0)), qAlpha(sourceImage.pixel(2, 0)));
    }

    void multithreadedLargeImageConsistency() {
        // Height >= 64 exercises the QtConcurrent::blockingMap stripe path.
        const QImage sourceImage = makeTestImage(64, 128);

        ChromaticAberrationFilter::Parameters parameters;
        parameters.redOffsetX = 7;
        parameters.redOffsetY = -3;
        parameters.greenOffsetX = -4;
        parameters.greenOffsetY = 5;
        parameters.blueOffsetX = 2;
        parameters.blueOffsetY = 9;
        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;

        const QImage outputImage = ChromaticAberrationFilter::apply(sourceImage, parameters);
        QCOMPARE(outputImage.size(), sourceImage.size());

        for (int y = 0; y < sourceImage.height(); ++y) {
            for (int x = 0; x < sourceImage.width(); ++x) {
                const int redX = std::clamp(x - parameters.redOffsetX, 0, sourceImage.width() - 1);
                const int redY =
                    std::clamp(y - parameters.redOffsetY, 0, sourceImage.height() - 1);
                const int greenX =
                    std::clamp(x - parameters.greenOffsetX, 0, sourceImage.width() - 1);
                const int greenY =
                    std::clamp(y - parameters.greenOffsetY, 0, sourceImage.height() - 1);
                const int blueX =
                    std::clamp(x - parameters.blueOffsetX, 0, sourceImage.width() - 1);
                const int blueY =
                    std::clamp(y - parameters.blueOffsetY, 0, sourceImage.height() - 1);

                const QRgb outputPixel = outputImage.pixel(x, y);
                QCOMPARE(qRed(outputPixel), qRed(sourceImage.pixel(redX, redY)));
                QCOMPARE(qGreen(outputPixel), qGreen(sourceImage.pixel(greenX, greenY)));
                QCOMPARE(qBlue(outputPixel), qBlue(sourceImage.pixel(blueX, blueY)));
                QCOMPARE(qAlpha(outputPixel), qAlpha(sourceImage.pixel(x, y)));
            }
        }
    }

    void singlePixelEdgeCase() {
        QImage sourceImage(1, 1, QImage::Format_ARGB32);
        sourceImage.setPixel(0, 0, qRgba(42, 84, 126, 200));

        ChromaticAberrationFilter::Parameters parameters;
        parameters.redOffsetX = 50;
        parameters.greenOffsetY = -50;
        parameters.blueOffsetX = -25;

        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;
        QCOMPARE(ChromaticAberrationFilter::apply(sourceImage, parameters).pixel(0, 0),
                 qRgba(42, 84, 126, 200));

        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Wrap;
        QCOMPARE(ChromaticAberrationFilter::apply(sourceImage, parameters).pixel(0, 0),
                 qRgba(42, 84, 126, 200));

        parameters.edgeMode = ChromaticAberrationFilter::EdgeMode::Zero;
        QCOMPARE(ChromaticAberrationFilter::apply(sourceImage, parameters).pixel(0, 0),
                 qRgba(0, 0, 0, 200));
    }
};

QTEST_GUILESS_MAIN(TestChromaticAberration)
#include "test_chromatic_aberration.moc"
