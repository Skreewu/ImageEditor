#pragma once

#include <QImage>
#include <QString>
#include <QWidget>

class QLabel;

class ImageInfoPanel : public QWidget {
    Q_OBJECT

public:
    /// @brief Constructs the image metadata display panel.
    explicit ImageInfoPanel(QWidget* parent = nullptr);

    /// @brief Updates all metadata fields for the currently loaded image.
    void updateInfo(const QImage& image, const QString& filePath, double zoomFactor);

    /// @brief Updates only the zoom factor display.
    void setZoomFactor(double zoomFactor);

    /// @brief Resets all metadata fields to their empty state.
    void clearInfo();

protected:
    /// @brief Retranslates labels when the application language changes.
    void changeEvent(QEvent* event) override;

private:
    /// @brief Updates all translatable UI labels for the active language.
    void retranslateUi();

    /// @brief Formats a byte count into a human-readable string.
    static QString formatFileSize(qint64 bytes);

    /// @brief Converts a QImage pixel format enum into a readable label.
    static QString formatPixelFormat(QImage::Format format);

    QLabel* m_fileNameTitleLabel = nullptr;
    QLabel* m_resolutionTitleLabel = nullptr;
    QLabel* m_formatTitleLabel = nullptr;
    QLabel* m_fileSizeTitleLabel = nullptr;
    QLabel* m_zoomTitleLabel = nullptr;

    QLabel* m_fileNameValue = nullptr;
    QLabel* m_resolutionValue = nullptr;
    QLabel* m_formatValue = nullptr;
    QLabel* m_fileSizeValue = nullptr;
    QLabel* m_zoomValue = nullptr;

    QImage m_lastImage;
    QString m_lastFilePath;
    double m_lastZoomFactor = 1.0;
};
