#include "core/ImageDocument.h"

#include <QFileInfo>

#include <algorithm>

bool ImageDocument::loadFromFile(const QString& filePath) {
    QImage loaded(filePath);
    if (loaded.isNull()) {
        return false;
    }

    m_originalImage = loaded.convertToFormat(QImage::Format_ARGB32);
    m_history.reset(m_originalImage);
    m_filePath = filePath;
    return true;
}

bool ImageDocument::save(int quality) {
    if (m_filePath.isEmpty()) {
        return false;
    }

    return saveToFile(m_filePath, quality);
}

bool ImageDocument::saveToFile(const QString& filePath, int quality) {
    if (isEmpty() || filePath.isEmpty()) {
        return false;
    }

    const QString extension = QFileInfo(filePath).suffix().toLower();
    const bool isLossyFormat = extension == QStringLiteral("jpg") ||
                               extension == QStringLiteral("jpeg") ||
                               extension == QStringLiteral("webp");
    const int effectiveQuality = (isLossyFormat && quality >= 0) ? std::clamp(quality, 1, 100) : -1;

    if (!image().save(filePath, nullptr, effectiveQuality)) {
        return false;
    }

    m_filePath = filePath;
    m_history.markSaved();
    return true;
}

void ImageDocument::clear() {
    m_originalImage = QImage();
    m_history.clear();
    m_filePath.clear();
}

const QImage& ImageDocument::image() const {
    return m_history.currentImage();
}

const QImage& ImageDocument::originalImage() const {
    return m_originalImage;
}

void ImageDocument::setImage(const QImage& image) {
    applyEdit(image, QStringLiteral("Edit"));
}

void ImageDocument::applyEdit(const QImage& image, const QString& description) {
    if (image.isNull()) {
        return;
    }

    const QImage normalized = image.format() == QImage::Format_ARGB32
                                  ? image
                                  : image.convertToFormat(QImage::Format_ARGB32);

    if (m_history.isEmpty()) {
        m_originalImage = normalized;
        m_history.reset(normalized);
        return;
    }

    m_history.push(normalized, description);
}

bool ImageDocument::undo() {
    return m_history.undo();
}

bool ImageDocument::redo() {
    return m_history.redo();
}

bool ImageDocument::canUndo() const {
    return m_history.canUndo();
}

bool ImageDocument::canRedo() const {
    return m_history.canRedo();
}

QString ImageDocument::undoText() const {
    return m_history.undoText();
}

QString ImageDocument::redoText() const {
    return m_history.redoText();
}

void ImageDocument::setHistoryLimit(int maxSteps) {
    m_history.setMaxSteps(maxSteps);
}

int ImageDocument::historyLimit() const {
    return m_history.maxSteps();
}

bool ImageDocument::isEmpty() const {
    return m_history.isEmpty();
}

bool ImageDocument::isModified() const {
    return m_history.isModified();
}

const QString& ImageDocument::filePath() const {
    return m_filePath;
}
