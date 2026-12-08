#include "core/curves/CurveModel.h"

#include <algorithm>
#include <cmath>

CurveModel::Lut CurveModel::identityLut() {
    Lut lut{};
    for (int i = 0; i < kLutSize; ++i) {
        lut[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
    }
    return lut;
}

bool CurveModel::isIdentityLut(const Lut& lut) {
    for (int i = 0; i < kLutSize; ++i) {
        if (lut[static_cast<size_t>(i)] != static_cast<uint8_t>(i)) {
            return false;
        }
    }
    return true;
}

double CurveModel::cubicHermite(double x, double x0, double x1, double y0, double y1, double m0,
                                double m1) {
    const double h = x1 - x0;
    if (h <= 0.0) {
        return y0;
    }

    const double t = (x - x0) / h;
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
    const double h10 = t3 - 2.0 * t2 + t;
    const double h01 = -2.0 * t3 + 3.0 * t2;
    const double h11 = t3 - t2;
    return h00 * y0 + h10 * (h * m0) + h01 * y1 + h11 * (h * m1);
}

CurveModel::EvaluationResult CurveModel::evaluate(const std::vector<QPointF>& controlPoints) {
    EvaluationResult result;
    result.lut = identityLut();
    result.sortedPoints = controlPoints;

    std::sort(result.sortedPoints.begin(), result.sortedPoints.end(),
              [](const QPointF& a, const QPointF& b) { return a.x() < b.x(); });

    const size_t n = result.sortedPoints.size();
    result.slopes.assign(n, 0.0);

    if (n < 2) {
        if (n == 1) {
            const uint8_t constantValue = static_cast<uint8_t>(std::clamp(
                static_cast<int>(std::lround(result.sortedPoints[0].y())), 0, kMaxLevel));
            result.lut.fill(constantValue);
        }
        return result;
    }

    std::vector<double> xs(n);
    std::vector<double> ys(n);
    for (size_t i = 0; i < n; ++i) {
        xs[i] = std::clamp(result.sortedPoints[i].x(), 0.0, static_cast<double>(kMaxLevel));
        ys[i] = std::clamp(result.sortedPoints[i].y(), 0.0, static_cast<double>(kMaxLevel));
    }

    std::vector<double> h(n - 1);
    std::vector<double> delta(n - 1);
    for (size_t i = 0; i < n - 1; ++i) {
        h[i] = xs[i + 1] - xs[i];
        if (h[i] <= 0.0) {
            h[i] = 1e-6;
        }
        delta[i] = (ys[i + 1] - ys[i]) / h[i];
    }

    auto& m = result.slopes;
    if (n == 2) {
        m[0] = delta[0];
        m[1] = delta[0];
    } else {
        for (size_t i = 1; i < n - 1; ++i) {
            if (delta[i - 1] == 0.0 || delta[i] == 0.0 || (delta[i - 1] * delta[i] <= 0.0)) {
                m[i] = 0.0;
            } else {
                const double w1 = 2.0 * h[i] + h[i - 1];
                const double w2 = h[i] + 2.0 * h[i - 1];
                m[i] = (w1 + w2) / ((w1 / delta[i - 1]) + (w2 / delta[i]));
            }
        }

        // Endpoint tangents with Fritsch-Carlson monotonicity clamp.
        {
            const double h0 = h[0];
            const double h1 = h[1];
            const double d0 = delta[0];
            const double d1 = delta[1];
            double m0 = ((2.0 * h0 + h1) * d0 - h0 * d1) / (h0 + h1);
            if (m0 * d0 <= 0.0) {
                m0 = 0.0;
            } else if (std::abs(m0) > 3.0 * std::abs(d0)) {
                m0 = 3.0 * d0;
            }
            m[0] = m0;
        }
        {
            const double hn1 = h[n - 2];
            const double hn2 = h[n - 3];
            const double dn1 = delta[n - 2];
            const double dn2 = delta[n - 3];
            double mn = ((2.0 * hn1 + hn2) * dn1 - hn1 * dn2) / (hn1 + hn2);
            if (mn * dn1 <= 0.0) {
                mn = 0.0;
            } else if (std::abs(mn) > 3.0 * std::abs(dn1)) {
                mn = 3.0 * dn1;
            }
            m[n - 1] = mn;
        }
    }

    size_t seg = 0;
    for (int xi = 0; xi < kLutSize; ++xi) {
        const double x = static_cast<double>(xi);
        double y = 0.0;

        if (x <= xs.front()) {
            y = ys.front();
        } else if (x >= xs.back()) {
            y = ys.back();
        } else {
            while (seg < n - 2 && x > xs[seg + 1]) {
                ++seg;
            }
            y = cubicHermite(x, xs[seg], xs[seg + 1], ys[seg], ys[seg + 1], m[seg], m[seg + 1]);
        }

        const int clamped = std::clamp(static_cast<int>(std::lround(y)), 0, kMaxLevel);
        result.lut[static_cast<size_t>(xi)] = static_cast<uint8_t>(clamped);
    }

    return result;
}
