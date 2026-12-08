#include "core/curves/CurveModel.h"
#include "core/curves/CurvesProcessor.h"

#include <QImage>
#include <QObject>
#include <QPointF>
#include <QtTest/QtTest>

#include <numeric>
#include <vector>

class TestColorCurves : public QObject {
    Q_OBJECT

private slots:
    void identityCurveMatchesLinearExact() {
        const std::vector<QPointF> linearPoints = {QPointF(0.0, 0.0), QPointF(255.0, 255.0)};
        const CurveModel::EvaluationResult eval = CurveModel::evaluate(linearPoints);

        QVERIFY(CurveModel::isIdentityLut(eval.lut));
        QCOMPARE(eval.lut[0], static_cast<uint8_t>(0));
        QCOMPARE(eval.lut[128], static_cast<uint8_t>(128));
        QCOMPARE(eval.lut[255], static_cast<uint8_t>(255));
        for (int i = 0; i < CurveModel::kLutSize; ++i) {
            QCOMPARE(eval.lut[static_cast<size_t>(i)], static_cast<uint8_t>(i));
        }
    }

    void monotoneCurveStaysMonotoneAndInRange() {
        // Steep S-curve with monotone control points must not overshoot or oscillate.
        const std::vector<QPointF> points = {
            QPointF(0.0, 0.0),
            QPointF(64.0, 10.0),
            QPointF(192.0, 245.0),
            QPointF(255.0, 255.0),
        };
        const CurveModel::EvaluationResult eval = CurveModel::evaluate(points);

        QCOMPARE(eval.lut[0], static_cast<uint8_t>(0));
        QCOMPARE(eval.lut[64], static_cast<uint8_t>(10));
        QCOMPARE(eval.lut[192], static_cast<uint8_t>(245));
        QCOMPARE(eval.lut[255], static_cast<uint8_t>(255));

        for (size_t i = 1; i < eval.lut.size(); ++i) {
            QVERIFY(eval.lut[i] >= eval.lut[i - 1]);
        }
    }

    void edgeCasesEmptySingleAndUnsortedPoints() {
        const CurveModel::EvaluationResult emptyEval = CurveModel::evaluate({});
        QVERIFY(CurveModel::isIdentityLut(emptyEval.lut));

        const CurveModel::EvaluationResult singleEval = CurveModel::evaluate({QPointF(100.0, 77.0)});
        for (uint8_t val : singleEval.lut) {
            QCOMPARE(val, static_cast<uint8_t>(77));
        }

        // Unsorted control points produce the same LUT as sorted ones.
        const std::vector<QPointF> sorted = {
            QPointF(0.0, 20.0), QPointF(128.0, 180.0), QPointF(255.0, 240.0)};
        const std::vector<QPointF> unsorted = {
            QPointF(255.0, 240.0), QPointF(0.0, 20.0), QPointF(128.0, 180.0)};
        QCOMPARE(CurveModel::evaluate(unsorted).lut, CurveModel::evaluate(sorted).lut);
    }

    void computeHistogramsExactCounts() {
        // Null image returns zeroed histograms.
        const CurvesProcessor::ImageHistograms emptyHist =
            CurvesProcessor::computeHistograms(QImage());
        QCOMPARE(std::accumulate(emptyHist.luminance.begin(), emptyHist.luminance.end(), 0), 0);

        QImage img(2, 2, QImage::Format_ARGB32);
        img.setPixel(0, 0, qRgba(255, 0, 0, 255));
        img.setPixel(1, 0, qRgba(0, 255, 0, 128));
        img.setPixel(0, 1, qRgba(0, 0, 255, 64));
        img.setPixel(1, 1, qRgba(255, 255, 255, 255));

        const CurvesProcessor::ImageHistograms hist = CurvesProcessor::computeHistograms(img);
        QCOMPARE(hist.red[0], 2);
        QCOMPARE(hist.red[255], 2);
        QCOMPARE(hist.green[0], 2);
        QCOMPARE(hist.green[255], 2);
        QCOMPARE(hist.blue[0], 2);
        QCOMPARE(hist.blue[255], 2);

        QCOMPARE(std::accumulate(hist.luminance.begin(), hist.luminance.end(), 0), 4);
        QCOMPARE(hist.luminance[255], 1);
    }

    void applyCurvesMasterAndChannelsPreserveAlpha() {
        QImage src(1, 1, QImage::Format_ARGB32);
        src.setPixel(0, 0, qRgba(100, 150, 200, 123));

        // Identity LUT leaves image unchanged.
        const CurvesProcessor::CurvesLuts identity = CurvesProcessor::CurvesLuts::identity();
        QVERIFY(identity.isIdentity());
        QCOMPARE(CurvesProcessor::applyCurves(src, identity), src);

        // Invert Red channel only; Green, Blue, and Alpha must stay untouched.
        CurvesProcessor::CurvesLuts luts = CurvesProcessor::CurvesLuts::identity();
        luts.red = CurveModel::evaluate({QPointF(0.0, 255.0), QPointF(255.0, 0.0)}).lut;
        QVERIFY(!luts.isIdentity());

        const QImage redInverted = CurvesProcessor::applyCurves(src, luts);
        QCOMPARE(redInverted.format(), QImage::Format_ARGB32);
        const QRgb p1 = redInverted.pixel(0, 0);
        QCOMPARE(qRed(p1), 155);
        QCOMPARE(qGreen(p1), 150);
        QCOMPARE(qBlue(p1), 200);
        QCOMPARE(qAlpha(p1), 123);

        // Composition check: master[channel[v]].
        // Red(100) -> 155, then Master halves brightness: 155 -> ~78, 150 -> ~75, 200 -> ~100.
        luts.master = CurveModel::evaluate({QPointF(0.0, 0.0), QPointF(255.0, 128.0)}).lut;
        const QImage composed = CurvesProcessor::applyCurves(src, luts);
        const QRgb p2 = composed.pixel(0, 0);
        QCOMPARE(qRed(p2), static_cast<int>(luts.master[155]));
        QCOMPARE(qGreen(p2), static_cast<int>(luts.master[150]));
        QCOMPARE(qBlue(p2), static_cast<int>(luts.master[200]));
        QCOMPARE(qAlpha(p2), 123);
    }
};

QTEST_GUILESS_MAIN(TestColorCurves)
#include "test_color_curves.moc"
