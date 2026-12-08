#pragma once

#include <QImage>
#include <QString>

#include <vector>

class ImageHistory {
public:
    /// @brief Constructs an empty image history with a maximum number of undo steps.
    explicit ImageHistory(int maxSteps = 20);

    /// @brief Resets the history to a single initial image state marked as saved.
    void reset(const QImage& initialImage);

    /// @brief Removes all stored history entries.
    void clear();

    /// @brief Pushes a new edited state onto the history stack and discards redo entries.
    void push(const QImage& image, const QString& description);

    /// @brief Steps backward one state in history if possible.
    bool undo();

    /// @brief Steps forward one state in history if possible.
    bool redo();

    /// @brief Returns whether an undo operation is available.
    bool canUndo() const;

    /// @brief Returns whether a redo operation is available.
    bool canRedo() const;

    /// @brief Returns the active image snapshot, or a null image if history is empty.
    const QImage& currentImage() const;

    /// @brief Returns the description of the next action to undo.
    QString undoText() const;

    /// @brief Returns the description of the next action to redo.
    QString redoText() const;

    /// @brief Marks the current state as matching the file saved on disk.
    void markSaved();

    /// @brief Returns whether the current state differs from the last saved state.
    bool isModified() const;

    /// @brief Returns whether the history contains no entries.
    bool isEmpty() const;

    /// @brief Updates the maximum number of undo steps retained in memory.
    void setMaxSteps(int maxSteps);

    /// @brief Returns the configured maximum number of undo steps.
    int maxSteps() const;

private:
    struct Entry {
        QImage image;
        QString description;
    };

    /// @brief Trims excess history entries to stay within m_maxSteps.
    void enforceLimit();

    std::vector<Entry> m_entries;
    int m_currentIndex = -1;
    int m_savedIndex = -1;
    int m_maxSteps = 20;
};
