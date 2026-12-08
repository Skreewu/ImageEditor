#include "core/ImageDocument.h"

bool ImageDocument::loadFromFile(const QString& filePath) {
    QImage loaded(filePath);
    if (loaded.isNull()) {
        return false;
    }

    m_originalImage = loaded.convertToFormat(QImage::Format_ARGB32);
    m_image = m_originalImage;
    m_filePath = filePath;
    m_modified = false;
    return true;
}

bool ImageDocument::save() {
    if (m_filePath.isEmpty()) {
        return false;
    }

    return saveToFile(m_filePath);
}

bool ImageDocument::saveToFile(const QString& filePath) {
    if (m_image.isNull() || filePath.isEmpty()) {
        return false;
    }

    if (!m_image.save(filePath)) {
        return false;
    }

    m_filePath = filePath;
    m_modified = false;
    return true;
}

void ImageDocument::clear() {
    m_originalImage = QImage();
    m_image = QImage();
    m_filePath.clear();
    m_modified = false;
}

const QImage& ImageDocument::image() const {
    return m_image;
}

const QImage& ImageDocument::originalImage() const {
    return m_originalImage;
}

void ImageDocument::setImage(const QImage& image) {
    m_image = image;
    m_modified = !m_image.isNull();
}

bool ImageDocument::isEmpty() const {
    return m_image.isNull();
}

bool ImageDocument::isModified() const {
    return m_modified;
}

void ImageDocument::setModified(bool modified) {
    m_modified = modified;
}

const QString& ImageDocument::filePath() const {
    return m_filePath;
}
