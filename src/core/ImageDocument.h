#pragma once

#include "core/ImageHistory.h"

#include <QImage>
#include <QString>

class ImageDocument {
public:
    /// @brief Constructs an empty image document.
    ImageDocument() = default;

    /// @brief Loads an image from the specified file path and resets undo history.
    bool loadFromFile(const QString& filePath);

    /// @brief Saves the current image to its associated file path.
    /// @param quality Optional lossy compression quality (1..100) for JPEG/WebP; -1 uses default.
    bool save(int quality = -1);

    /// @brief Saves the current image to the specified file path.
    /// @param quality Optional lossy compression quality (1..100) for JPEG/WebP; -1 uses default.
    bool saveToFile(const QString& filePath, int quality = -1);

    /// @brief Clears the document and resets all stored state and history.
    void clear();

    /// @brief Returns the currently active image.
    const QImage& image() const;

    /// @brief Returns the unmodified original image loaded from disk.
    const QImage& originalImage() const;

    /// @brief Replaces the current image with a new one as a generic edit step.
    void setImage(const QImage& image);

    /// @brief Commits an edited image to the undo history with a descriptive label.
    void applyEdit(const QImage& image, const QString& description);

    /// @brief Reverts to the previous state in the undo history.
    bool undo();

    /// @brief Advances to the next state in the undo history.
    bool redo();

    /// @brief Returns whether an undo step is available.
    bool canUndo() const;

    /// @brief Returns whether a redo step is available.
    bool canRedo() const;

    /// @brief Returns the description of the next undoable edit.
    QString undoText() const;

    /// @brief Returns the description of the next redoable edit.
    QString redoText() const;

    /// @brief Configures the maximum number of undo steps kept in memory.
    void setHistoryLimit(int maxSteps);

    /// @brief Returns the maximum number of undo steps kept in memory.
    int historyLimit() const;

    /// @brief Returns whether the document holds a valid non-empty image.
    bool isEmpty() const;

    /// @brief Returns whether the document has unsaved modifications.
    bool isModified() const;

    /// @brief Returns the source file path of the loaded image.
    const QString& filePath() const;

private:
    QImage m_originalImage;
    ImageHistory m_history;
    QString m_filePath;
};
