#include "core/ImageProcessor.h"

#include <QtConcurrent/QtConcurrentRun>

QFuture<QImage> ImageProcessor::processAsync(const QImage& source,
                                             const FilterOperation& operation) const {
    return QtConcurrent::run([source, operation]() -> QImage {
        if (source.isNull() || !operation) {
            return source;
        }
        return operation(source);
    });
}
