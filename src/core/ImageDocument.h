#pragma once

#include <QImage>
#include <QString>

class ImageDocument {
public:
    /// @brief Constructs an empty image document.
    ImageDocument() = default;

    /// @brief Loads an image from the specified file path.
    bool loadFromFile(const QString& filePath);

    /// @brief Saves the current image to the specified file path.
    bool saveToFile(const QString& filePath) const;

    /// @brief Returns the currently stored image.
    const QImage& image() const;

    /// @brief Replaces the current image with a new one.
    void setImage(const QImage& image);

    /// @brief Returns whether the document holds a valid non-empty image.
    bool isEmpty() const;

    /// @brief Returns the source file path of the loaded image.
    const QString& filePath() const;

private:
    QImage m_image;
    QString m_filePath;
};
