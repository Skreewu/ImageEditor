#include "core/filters/ChromaticAberrationFilter.h"

#include <QImage>
#include <QObject>
#include <QRgb>
#include <QtTest/QtTest>

#include <algorithm>

namespace {

QImage makeTestImage(int width, int height) {
    QImage img(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int r = (x * 37 + y * 13 + 10) % 256;
            const int g = (x * 19 + y * 41 + 20) % 256;
            const int b = (x * 29 + y * 23 + 30) % 256;
            const int a = 100 + ((x + y) % 150);
            img.setPixel(x, y, qRgba(r, g, b, a));
        }
    }
    return img;
}

} // namespace

class TestChromaticAberration : public QObject {
    Q_OBJECT

private slots:
    void identityAndNullImages() {
        ChromaticAberrationFilter::Params params;
        QVERIFY(params.isIdentity());

        QVERIFY(ChromaticAberrationFilter::apply(QImage(), params).isNull());

        const QImage src = makeTestImage(4, 3);
        QCOMPARE(ChromaticAberrationFilter::apply(src, params), src);

        params.blueOffsetY = -1;
        QVERIFY(!params.isIdentity());
    }

    void singleChannelShiftPreservesOtherChannelsAndAlpha() {
        const QImage src = makeTestImage(5, 4);

        ChromaticAberrationFilter::Params params;
        params.redOffsetX = 2;
        params.redOffsetY = -1;
        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;

        const QImage dst = ChromaticAberrationFilter::apply(src, params);
        QCOMPARE(dst.size(), src.size());
        QCOMPARE(dst.format(), QImage::Format_ARGB32);

        for (int y = 0; y < src.height(); ++y) {
            for (int x = 0; x < src.width(); ++x) {
                const QRgb base = src.pixel(x, y);
                const QRgb out = dst.pixel(x, y);

                const int rx = std::clamp(x - 2, 0, src.width() - 1);
                const int ry = std::clamp(y + 1, 0, src.height() - 1);
                QCOMPARE(qRed(out), qRed(src.pixel(rx, ry)));
                QCOMPARE(qGreen(out), qGreen(base));
                QCOMPARE(qBlue(out), qBlue(base));
                QCOMPARE(qAlpha(out), qAlpha(base));
            }
        }
    }

    void edgeModesClampWrapAndZero() {
        const QImage src = makeTestImage(4, 3);

        ChromaticAberrationFilter::Params params;
        params.redOffsetX = 1;
        params.blueOffsetY = 1;

        // Clamp
        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;
        const QImage clamped = ChromaticAberrationFilter::apply(src, params);
        QCOMPARE(qRed(clamped.pixel(0, 1)), qRed(src.pixel(0, 1)));
        QCOMPARE(qBlue(clamped.pixel(2, 0)), qBlue(src.pixel(2, 0)));

        // Wrap (including large negative offset)
        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Wrap;
        params.greenOffsetX = -5; // -5 mod 4 -> samples x + 5 -> (x + 1) % 4
        const QImage wrapped = ChromaticAberrationFilter::apply(src, params);
        QCOMPARE(qRed(wrapped.pixel(0, 1)), qRed(src.pixel(3, 1)));
        QCOMPARE(qGreen(wrapped.pixel(3, 1)), qGreen(src.pixel(0, 1)));
        QCOMPARE(qBlue(wrapped.pixel(2, 0)), qBlue(src.pixel(2, 2)));

        // Zero
        params.greenOffsetX = 0;
        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Zero;
        const QImage zeroed = ChromaticAberrationFilter::apply(src, params);
        QCOMPARE(qRed(zeroed.pixel(0, 1)), 0);
        QCOMPARE(qGreen(zeroed.pixel(0, 1)), qGreen(src.pixel(0, 1)));
        QCOMPARE(qBlue(zeroed.pixel(2, 0)), 0);
        QCOMPARE(qAlpha(zeroed.pixel(0, 1)), qAlpha(src.pixel(0, 1)));
        QCOMPARE(qAlpha(zeroed.pixel(2, 0)), qAlpha(src.pixel(2, 0)));
    }

    void multithreadedLargeImageConsistency() {
        // Height >= 64 exercises the QtConcurrent::blockingMap stripe path.
        const QImage src = makeTestImage(64, 128);

        ChromaticAberrationFilter::Params params;
        params.redOffsetX = 7;
        params.redOffsetY = -3;
        params.greenOffsetX = -4;
        params.greenOffsetY = 5;
        params.blueOffsetX = 2;
        params.blueOffsetY = 9;
        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;

        const QImage dst = ChromaticAberrationFilter::apply(src, params);
        QCOMPARE(dst.size(), src.size());

        for (int y = 0; y < src.height(); ++y) {
            for (int x = 0; x < src.width(); ++x) {
                const int rx = std::clamp(x - params.redOffsetX, 0, src.width() - 1);
                const int ry = std::clamp(y - params.redOffsetY, 0, src.height() - 1);
                const int gx = std::clamp(x - params.greenOffsetX, 0, src.width() - 1);
                const int gy = std::clamp(y - params.greenOffsetY, 0, src.height() - 1);
                const int bx = std::clamp(x - params.blueOffsetX, 0, src.width() - 1);
                const int by = std::clamp(y - params.blueOffsetY, 0, src.height() - 1);

                const QRgb out = dst.pixel(x, y);
                QCOMPARE(qRed(out), qRed(src.pixel(rx, ry)));
                QCOMPARE(qGreen(out), qGreen(src.pixel(gx, gy)));
                QCOMPARE(qBlue(out), qBlue(src.pixel(bx, by)));
                QCOMPARE(qAlpha(out), qAlpha(src.pixel(x, y)));
            }
        }
    }

    void singlePixelEdgeCase() {
        QImage src(1, 1, QImage::Format_ARGB32);
        src.setPixel(0, 0, qRgba(42, 84, 126, 200));

        ChromaticAberrationFilter::Params params;
        params.redOffsetX = 50;
        params.greenOffsetY = -50;
        params.blueOffsetX = -25;

        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Clamp;
        QCOMPARE(ChromaticAberrationFilter::apply(src, params).pixel(0, 0),
                 qRgba(42, 84, 126, 200));

        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Wrap;
        QCOMPARE(ChromaticAberrationFilter::apply(src, params).pixel(0, 0),
                 qRgba(42, 84, 126, 200));

        params.edgeMode = ChromaticAberrationFilter::EdgeMode::Zero;
        QCOMPARE(ChromaticAberrationFilter::apply(src, params).pixel(0, 0), qRgba(0, 0, 0, 200));
    }
};

QTEST_GUILESS_MAIN(TestChromaticAberration)
#include "test_chromatic_aberration.moc"
