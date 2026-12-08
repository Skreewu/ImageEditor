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
        const CurveModel::EvaluationResult evaluation = CurveModel::evaluate(linearPoints);

        QVERIFY(CurveModel::isIdentityLut(evaluation.lut));
        QCOMPARE(evaluation.lut[0], static_cast<uint8_t>(0));
        QCOMPARE(evaluation.lut[128], static_cast<uint8_t>(128));
        QCOMPARE(evaluation.lut[255], static_cast<uint8_t>(255));
        for (int i = 0; i < CurveModel::kLutSize; ++i) {
            QCOMPARE(evaluation.lut[static_cast<size_t>(i)], static_cast<uint8_t>(i));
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
        const CurveModel::EvaluationResult evaluation = CurveModel::evaluate(points);

        QCOMPARE(evaluation.lut[0], static_cast<uint8_t>(0));
        QCOMPARE(evaluation.lut[64], static_cast<uint8_t>(10));
        QCOMPARE(evaluation.lut[192], static_cast<uint8_t>(245));
        QCOMPARE(evaluation.lut[255], static_cast<uint8_t>(255));

        for (size_t i = 1; i < evaluation.lut.size(); ++i) {
            QVERIFY(evaluation.lut[i] >= evaluation.lut[i - 1]);
        }
    }

    void edgeCasesEmptySingleAndUnsortedPoints() {
        const CurveModel::EvaluationResult emptyEvaluation = CurveModel::evaluate({});
        QVERIFY(CurveModel::isIdentityLut(emptyEvaluation.lut));

        const CurveModel::EvaluationResult singleEvaluation =
            CurveModel::evaluate({QPointF(100.0, 77.0)});
        for (uint8_t value : singleEvaluation.lut) {
            QCOMPARE(value, static_cast<uint8_t>(77));
        }

        // Unsorted control points produce the same LUT as sorted ones.
        const std::vector<QPointF> sortedPoints = {
            QPointF(0.0, 20.0), QPointF(128.0, 180.0), QPointF(255.0, 240.0)};
        const std::vector<QPointF> unsortedPoints = {
            QPointF(255.0, 240.0), QPointF(0.0, 20.0), QPointF(128.0, 180.0)};
        QCOMPARE(CurveModel::evaluate(unsortedPoints).lut, CurveModel::evaluate(sortedPoints).lut);
    }

    void computeHistogramsExactCounts() {
        // Null image returns zeroed histograms.
        const CurvesProcessor::ImageHistograms emptyHistograms =
            CurvesProcessor::computeHistograms(QImage());
        QCOMPARE(
            std::accumulate(emptyHistograms.luminance.begin(), emptyHistograms.luminance.end(), 0),
            0);

        QImage image(2, 2, QImage::Format_ARGB32);
        image.setPixel(0, 0, qRgba(255, 0, 0, 255));
        image.setPixel(1, 0, qRgba(0, 255, 0, 128));
        image.setPixel(0, 1, qRgba(0, 0, 255, 64));
        image.setPixel(1, 1, qRgba(255, 255, 255, 255));

        const CurvesProcessor::ImageHistograms histograms =
            CurvesProcessor::computeHistograms(image);
        QCOMPARE(histograms.red[0], 2);
        QCOMPARE(histograms.red[255], 2);
        QCOMPARE(histograms.green[0], 2);
        QCOMPARE(histograms.green[255], 2);
        QCOMPARE(histograms.blue[0], 2);
        QCOMPARE(histograms.blue[255], 2);

        QCOMPARE(std::accumulate(histograms.luminance.begin(), histograms.luminance.end(), 0), 4);
        QCOMPARE(histograms.luminance[255], 1);
    }

    void applyCurvesMasterAndChannelsPreserveAlpha() {
        QImage sourceImage(1, 1, QImage::Format_ARGB32);
        sourceImage.setPixel(0, 0, qRgba(100, 150, 200, 123));

        // Identity LUT leaves image unchanged.
        const CurvesProcessor::CurvesLuts identity = CurvesProcessor::CurvesLuts::identity();
        QVERIFY(identity.isIdentity());
        QCOMPARE(CurvesProcessor::applyCurves(sourceImage, identity), sourceImage);

        // Invert Red channel only; Green, Blue, and Alpha must stay untouched.
        CurvesProcessor::CurvesLuts luts = CurvesProcessor::CurvesLuts::identity();
        luts.red = CurveModel::evaluate({QPointF(0.0, 255.0), QPointF(255.0, 0.0)}).lut;
        QVERIFY(!luts.isIdentity());

        const QImage redInvertedImage = CurvesProcessor::applyCurves(sourceImage, luts);
        QCOMPARE(redInvertedImage.format(), QImage::Format_ARGB32);
        const QRgb invertedPixel = redInvertedImage.pixel(0, 0);
        QCOMPARE(qRed(invertedPixel), 155);
        QCOMPARE(qGreen(invertedPixel), 150);
        QCOMPARE(qBlue(invertedPixel), 200);
        QCOMPARE(qAlpha(invertedPixel), 123);

        // Composition check: master[channel[v]].
        luts.master = CurveModel::evaluate({QPointF(0.0, 0.0), QPointF(255.0, 128.0)}).lut;
        const QImage composedImage = CurvesProcessor::applyCurves(sourceImage, luts);
        const QRgb composedPixel = composedImage.pixel(0, 0);
        QCOMPARE(qRed(composedPixel), static_cast<int>(luts.master[155]));
        QCOMPARE(qGreen(composedPixel), static_cast<int>(luts.master[150]));
        QCOMPARE(qBlue(composedPixel), static_cast<int>(luts.master[200]));
        QCOMPARE(qAlpha(composedPixel), 123);
    }
};

QTEST_GUILESS_MAIN(TestColorCurves)
#include "test_color_curves.moc"
