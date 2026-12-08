#pragma once

#include <QPointF>

#include <array>
#include <cstdint>
#include <vector>

class CurveModel {
public:
    static constexpr int kLutSize = 256;
    static constexpr int kMaxLevel = kLutSize - 1;

    using Lut = std::array<uint8_t, kLutSize>;

    struct EvaluationResult {
        Lut lut;
        std::vector<QPointF> sortedPoints;
        std::vector<double> slopes;
    };

    /// @brief Returns the linear identity LUT where lut[i] == i.
    static Lut identityLut();

    /// @brief Returns whether the given LUT equals the identity mapping.
    static bool isIdentityLut(const Lut& lut);

    /// @brief Computes a monotone Fritsch-Carlson cubic Hermite LUT and segment slopes.
    /// @param controlPoints Points in brightness space: x in [0, 255], y in [0, 255].
    static EvaluationResult evaluate(const std::vector<QPointF>& controlPoints);

private:
    /// @brief Evaluates a cubic Hermite polynomial on segment [x0, x1].
    static double cubicHermite(double x, double x0, double x1, double y0, double y1, double m0,
                               double m1);
};
