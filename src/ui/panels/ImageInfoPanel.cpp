#include "ui/panels/ImageInfoPanel.h"

#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>

#include <cmath>

ImageInfoPanel::ImageInfoPanel(QWidget* parent) : QWidget(parent) {
    auto* formLayout = new QFormLayout(this);
    formLayout->setContentsMargins(8, 8, 8, 8);
    formLayout->setSpacing(6);
    formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);

    auto createValueLabel = [this]() -> QLabel* {
        auto* label = new QLabel(QStringLiteral("-"), this);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
        return label;
    };

    m_fileNameValue = createValueLabel();
    m_resolutionValue = createValueLabel();
    m_formatValue = createValueLabel();
    m_fileSizeValue = createValueLabel();
    m_zoomValue = createValueLabel();

    formLayout->addRow(QStringLiteral("File:"), m_fileNameValue);
    formLayout->addRow(QStringLiteral("Resolution:"), m_resolutionValue);
    formLayout->addRow(QStringLiteral("Format:"), m_formatValue);
    formLayout->addRow(QStringLiteral("File Size:"), m_fileSizeValue);
    formLayout->addRow(QStringLiteral("Zoom:"), m_zoomValue);

    clearInfo();
}

void ImageInfoPanel::updateInfo(const QImage& image, const QString& filePath, double zoomFactor) {
    if (image.isNull()) {
        clearInfo();
        return;
    }

    const QFileInfo fileInfo(filePath);
    if (filePath.isEmpty()) {
        m_fileNameValue->setText(QStringLiteral("Untitled"));
        m_fileNameValue->setToolTip(QString());
        m_fileSizeValue->setText(QStringLiteral("-"));
    } else {
        m_fileNameValue->setText(fileInfo.fileName());
        m_fileNameValue->setToolTip(filePath);
        m_fileSizeValue->setText(fileInfo.exists() ? formatFileSize(fileInfo.size())
                                                   : QStringLiteral("-"));
    }

    m_resolutionValue->setText(QStringLiteral("%1 x %2 px").arg(image.width()).arg(image.height()));
    m_formatValue->setText(formatPixelFormat(image.format()));
    setZoomFactor(zoomFactor);
}

void ImageInfoPanel::setZoomFactor(double zoomFactor) {
    const int percent = static_cast<int>(std::lround(zoomFactor * 100.0));
    m_zoomValue->setText(QStringLiteral("%1%").arg(percent));
}

void ImageInfoPanel::clearInfo() {
    m_fileNameValue->setText(QStringLiteral("-"));
    m_fileNameValue->setToolTip(QString());
    m_resolutionValue->setText(QStringLiteral("-"));
    m_formatValue->setText(QStringLiteral("-"));
    m_fileSizeValue->setText(QStringLiteral("-"));
    m_zoomValue->setText(QStringLiteral("-"));
}

QString ImageInfoPanel::formatFileSize(qint64 bytes) {
    constexpr double kKilobyte = 1024.0;
    constexpr double kMegabyte = 1024.0 * 1024.0;

    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QStringLiteral("%1 KB").arg(static_cast<double>(bytes) / kKilobyte, 0, 'f', 1);
    }
    return QStringLiteral("%1 MB").arg(static_cast<double>(bytes) / kMegabyte, 0, 'f', 2);
}

QString ImageInfoPanel::formatPixelFormat(QImage::Format format) {
    switch (format) {
        case QImage::Format_ARGB32:
            return QStringLiteral("ARGB32 (32-bit)");
        case QImage::Format_RGB32:
            return QStringLiteral("RGB32 (32-bit)");
        case QImage::Format_RGBA8888:
            return QStringLiteral("RGBA8888 (32-bit)");
        case QImage::Format_RGB888:
            return QStringLiteral("RGB888 (24-bit)");
        case QImage::Format_Grayscale8:
            return QStringLiteral("Grayscale8 (8-bit)");
        default:
            return QStringLiteral("Format #%1").arg(static_cast<int>(format));
    }
}
