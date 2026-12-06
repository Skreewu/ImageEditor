#pragma once

#include <QFuture>
#include <QImage>

#include <functional>

class ImageProcessor {
public:
    using FilterOperation = std::function<QImage(const QImage&)>;

    /// @brief Constructs the asynchronous image processor.
    ImageProcessor() = default;

    /// @brief Runs an image processing operation asynchronously in a worker thread.
    QFuture<QImage> processAsync(const QImage& source, const FilterOperation& operation) const;
};
