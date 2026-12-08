#include "core/ImageHistory.h"

#include <algorithm>

ImageHistory::ImageHistory(int maxSteps) : m_maxSteps(std::max(1, maxSteps)) {}

void ImageHistory::reset(const QImage& initialImage) {
    m_entries.clear();
    if (initialImage.isNull()) {
        m_currentIndex = -1;
        m_savedIndex = -1;
        return;
    }

    m_entries.push_back(Entry{initialImage, QString()});
    m_currentIndex = 0;
    m_savedIndex = 0;
}

void ImageHistory::clear() {
    m_entries.clear();
    m_currentIndex = -1;
    m_savedIndex = -1;
}

void ImageHistory::push(const QImage& image, const QString& description) {
    if (image.isNull()) {
        return;
    }

    if (m_currentIndex < 0) {
        m_entries.clear();
        m_entries.push_back(Entry{image, description});
        m_currentIndex = 0;
        m_savedIndex = -1;
        return;
    }

    m_entries.resize(static_cast<size_t>(m_currentIndex + 1));
    if (m_savedIndex > m_currentIndex) {
        m_savedIndex = -1;
    }

    m_entries.push_back(Entry{image, description});
    ++m_currentIndex;
    enforceLimit();
}

bool ImageHistory::undo() {
    if (!canUndo()) {
        return false;
    }

    --m_currentIndex;
    return true;
}

bool ImageHistory::redo() {
    if (!canRedo()) {
        return false;
    }

    ++m_currentIndex;
    return true;
}

bool ImageHistory::canUndo() const {
    return m_currentIndex > 0;
}

bool ImageHistory::canRedo() const {
    return m_currentIndex >= 0 && m_currentIndex + 1 < static_cast<int>(m_entries.size());
}

const QImage& ImageHistory::currentImage() const {
    static const QImage kEmptyImage;
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_entries.size())) {
        return kEmptyImage;
    }

    return m_entries[static_cast<size_t>(m_currentIndex)].image;
}

QString ImageHistory::undoText() const {
    if (!canUndo()) {
        return QString();
    }

    return m_entries[static_cast<size_t>(m_currentIndex)].description;
}

QString ImageHistory::redoText() const {
    if (!canRedo()) {
        return QString();
    }

    return m_entries[static_cast<size_t>(m_currentIndex + 1)].description;
}

void ImageHistory::markSaved() {
    m_savedIndex = m_currentIndex;
}

bool ImageHistory::isModified() const {
    return m_currentIndex >= 0 && m_currentIndex != m_savedIndex;
}

bool ImageHistory::isEmpty() const {
    return m_entries.empty();
}

void ImageHistory::setMaxSteps(int maxSteps) {
    m_maxSteps = std::max(1, maxSteps);
    enforceLimit();
}

int ImageHistory::maxSteps() const {
    return m_maxSteps;
}

void ImageHistory::enforceLimit() {
    const int maxEntries = m_maxSteps + 1;
    while (static_cast<int>(m_entries.size()) > maxEntries && m_currentIndex > 0) {
        m_entries.erase(m_entries.begin());
        --m_currentIndex;
        if (m_savedIndex >= 0) {
            --m_savedIndex;
        }
    }

    if (static_cast<int>(m_entries.size()) > maxEntries) {
        m_entries.resize(static_cast<size_t>(maxEntries));
        if (m_savedIndex >= static_cast<int>(m_entries.size())) {
            m_savedIndex = -1;
        }
    }
}
