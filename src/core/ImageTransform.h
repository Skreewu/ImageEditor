#pragma once

#include <QImage>
#include <QRect>
#include <QSize>
#include <Qt>

namespace ImageTransform {

/// @brief Crops the image to the intersection of region with the image bounds.
QImage crop(const QImage& source, const QRect& region);

/// @brief Resizes the image to newSize using the specified interpolation mode.
QImage resize(const QImage& source, const QSize& newSize,
              Qt::TransformationMode mode = Qt::SmoothTransformation);

/// @brief Rotates the image 90 degrees clockwise using direct pixel access.
QImage rotate90CW(const QImage& source);

/// @brief Rotates the image 90 degrees counter-clockwise using direct pixel access.
QImage rotate90CCW(const QImage& source);

/// @brief Flips the image horizontally (left-to-right).
QImage flipHorizontal(const QImage& source);

/// @brief Flips the image vertically (top-to-bottom).
QImage flipVertical(const QImage& source);

} // namespace ImageTransform
