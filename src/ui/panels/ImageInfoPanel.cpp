#include "ui/panels/ImageInfoPanel.h"

#include <QEvent>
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

    m_fileNameTitleLabel = new QLabel(this);
    m_resolutionTitleLabel = new QLabel(this);
    m_formatTitleLabel = new QLabel(this);
    m_fileSizeTitleLabel = new QLabel(this);
    m_zoomTitleLabel = new QLabel(this);

    m_fileNameValue = createValueLabel();
    m_resolutionValue = createValueLabel();
    m_formatValue = createValueLabel();
    m_fileSizeValue = createValueLabel();
    m_zoomValue = createValueLabel();

    formLayout->addRow(m_fileNameTitleLabel, m_fileNameValue);
    formLayout->addRow(m_resolutionTitleLabel, m_resolutionValue);
    formLayout->addRow(m_formatTitleLabel, m_formatValue);
    formLayout->addRow(m_fileSizeTitleLabel, m_fileSizeValue);
    formLayout->addRow(m_zoomTitleLabel, m_zoomValue);

    retranslateUi();
    clearInfo();
}

void ImageInfoPanel::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void ImageInfoPanel::retranslateUi() {
    m_fileNameTitleLabel->setText(tr("File:"));
    m_resolutionTitleLabel->setText(tr("Resolution:"));
    m_formatTitleLabel->setText(tr("Format:"));
    m_fileSizeTitleLabel->setText(tr("File Size:"));
    m_zoomTitleLabel->setText(tr("Zoom:"));

    if (!m_lastImage.isNull()) {
        updateInfo(m_lastImage, m_lastFilePath, m_lastZoomFactor);
    }
}

void ImageInfoPanel::updateInfo(const QImage& image, const QString& filePath, double zoomFactor) {
    if (image.isNull()) {
        clearInfo();
        return;
    }

    m_lastImage = image;
    m_lastFilePath = filePath;
    m_lastZoomFactor = zoomFactor;

    const QFileInfo fileInfo(filePath);
    if (filePath.isEmpty()) {
        m_fileNameValue->setText(tr("Untitled"));
        m_fileNameValue->setToolTip(QString());
        m_fileSizeValue->setText(QStringLiteral("-"));
    } else {
        m_fileNameValue->setText(fileInfo.fileName());
        m_fileNameValue->setToolTip(filePath);
        m_fileSizeValue->setText(fileInfo.exists() ? formatFileSize(fileInfo.size())
                                                   : QStringLiteral("-"));
    }

    m_resolutionValue->setText(tr("%1 x %2 px").arg(image.width()).arg(image.height()));
    m_formatValue->setText(formatPixelFormat(image.format()));
    setZoomFactor(zoomFactor);
}

void ImageInfoPanel::setZoomFactor(double zoomFactor) {
    m_lastZoomFactor = zoomFactor;
    const int percent = static_cast<int>(std::lround(zoomFactor * 100.0));
    m_zoomValue->setText(QStringLiteral("%1%").arg(percent));
}

void ImageInfoPanel::clearInfo() {
    m_lastImage = QImage();
    m_lastFilePath.clear();
    m_lastZoomFactor = 1.0;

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
        return tr("%1 B").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return tr("%1 KB").arg(static_cast<double>(bytes) / kKilobyte, 0, 'f', 1);
    }
    return tr("%1 MB").arg(static_cast<double>(bytes) / kMegabyte, 0, 'f', 2);
}

QString ImageInfoPanel::formatPixelFormat(QImage::Format format) {
    switch (format) {
        case QImage::Format_ARGB32:
            return tr("ARGB32 (32-bit)");
        case QImage::Format_RGB32:
            return tr("RGB32 (32-bit)");
        case QImage::Format_RGBA8888:
            return tr("RGBA8888 (32-bit)");
        case QImage::Format_RGB888:
            return tr("RGB888 (24-bit)");
        case QImage::Format_Grayscale8:
            return tr("Grayscale8 (8-bit)");
        default:
            return tr("Format #%1").arg(static_cast<int>(format));
    }
}
