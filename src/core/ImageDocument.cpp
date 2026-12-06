#include "core/ImageDocument.h"

bool ImageDocument::loadFromFile(const QString& filePath) {
    QImage loaded(filePath);
    if (loaded.isNull()) {
        return false;
    }

    m_image = loaded.convertToFormat(QImage::Format_ARGB32);
    m_filePath = filePath;
    return true;
}

bool ImageDocument::saveToFile(const QString& filePath) const {
    if (m_image.isNull()) {
        return false;
    }

    return m_image.save(filePath);
}

const QImage& ImageDocument::image() const {
    return m_image;
}

void ImageDocument::setImage(const QImage& image) {
    m_image = image;
}

bool ImageDocument::isEmpty() const {
    return m_image.isNull();
}

const QString& ImageDocument::filePath() const {
    return m_filePath;
}
