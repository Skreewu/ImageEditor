#pragma once

#include <QImage>
#include <QString>

class ImageDocument {
public:
    /// @brief Constructs an empty image document.
    ImageDocument() = default;

    /// @brief Loads an image from the specified file path.
    bool loadFromFile(const QString& filePath);

    /// @brief Saves the current image to its associated file path.
    bool save();

    /// @brief Saves the current image to the specified file path.
    bool saveToFile(const QString& filePath);

    /// @brief Clears the document and resets all stored state.
    void clear();

    /// @brief Returns the currently stored image.
    const QImage& image() const;

    /// @brief Returns the unmodified original image loaded from disk.
    const QImage& originalImage() const;

    /// @brief Replaces the current image with a new one and marks the document modified.
    void setImage(const QImage& image);

    /// @brief Returns whether the document holds a valid non-empty image.
    bool isEmpty() const;

    /// @brief Returns whether the document has unsaved modifications.
    bool isModified() const;

    /// @brief Explicitly updates the modified state flag.
    void setModified(bool modified);

    /// @brief Returns the source file path of the loaded image.
    const QString& filePath() const;

private:
    QImage m_originalImage;
    QImage m_image;
    QString m_filePath;
    bool m_modified = false;
};
