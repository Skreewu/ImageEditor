#include "ui/dialogs/ResizeDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

ResizeDialog::ResizeDialog(const QSize& currentSize, QWidget* parent)
    : QDialog(parent), m_originalSize(currentSize) {
    setWindowTitle(QStringLiteral("Resize Image"));
    setModal(true);
    setMinimumWidth(340);

    const int safeWidth = std::clamp(currentSize.width(), kMinDimension, kMaxDimension);
    const int safeHeight = std::clamp(currentSize.height(), kMinDimension, kMaxDimension);
    m_aspectRatio = static_cast<double>(safeWidth) / static_cast<double>(safeHeight);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setSpacing(10);

    auto* currentLabel = new QLabel(
        QStringLiteral("Current size: %1 x %2 px").arg(safeWidth).arg(safeHeight), this);
    rootLayout->addWidget(currentLabel);

    auto* formLayout = new QFormLayout();
    formLayout->setSpacing(8);

    m_widthSpinBox = new QSpinBox(this);
    m_widthSpinBox->setRange(kMinDimension, kMaxDimension);
    m_widthSpinBox->setSuffix(QStringLiteral(" px"));
    m_widthSpinBox->setValue(safeWidth);

    m_heightSpinBox = new QSpinBox(this);
    m_heightSpinBox->setRange(kMinDimension, kMaxDimension);
    m_heightSpinBox->setSuffix(QStringLiteral(" px"));
    m_heightSpinBox->setValue(safeHeight);

    m_keepAspectCheckBox = new QCheckBox(QStringLiteral("Keep aspect ratio"), this);
    m_keepAspectCheckBox->setChecked(true);

    m_interpolationComboBox = new QComboBox(this);
    m_interpolationComboBox->addItem(QStringLiteral("Smooth (Bilinear / Bicubic)"),
                                     static_cast<int>(Qt::SmoothTransformation));
    m_interpolationComboBox->addItem(QStringLiteral("Nearest Neighbor (Pixel Art)"),
                                     static_cast<int>(Qt::FastTransformation));

    formLayout->addRow(QStringLiteral("Width:"), m_widthSpinBox);
    formLayout->addRow(QStringLiteral("Height:"), m_heightSpinBox);
    formLayout->addRow(QString(), m_keepAspectCheckBox);
    formLayout->addRow(QStringLiteral("Interpolation:"), m_interpolationComboBox);
    rootLayout->addLayout(formLayout);

    m_scaleSummaryLabel = new QLabel(this);
    rootLayout->addWidget(m_scaleSummaryLabel);

    auto* buttonBox =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    rootLayout->addWidget(buttonBox);

    connect(m_widthSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &ResizeDialog::onWidthChanged);
    connect(m_heightSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &ResizeDialog::onHeightChanged);
    connect(m_keepAspectCheckBox, &QCheckBox::toggled, this, &ResizeDialog::onKeepAspectToggled);

    updateScaleSummary();
}

QSize ResizeDialog::targetSize() const {
    return QSize(m_widthSpinBox->value(), m_heightSpinBox->value());
}

Qt::TransformationMode ResizeDialog::transformationMode() const {
    return static_cast<Qt::TransformationMode>(m_interpolationComboBox->currentData().toInt());
}

void ResizeDialog::onWidthChanged(int newWidth) {
    if (m_keepAspectCheckBox->isChecked()) {
        const int linkedHeight = std::clamp(
            static_cast<int>(std::lround(static_cast<double>(newWidth) / m_aspectRatio)),
            kMinDimension, kMaxDimension);
        const QSignalBlocker blocker(m_heightSpinBox);
        m_heightSpinBox->setValue(linkedHeight);
    }

    updateScaleSummary();
}

void ResizeDialog::onHeightChanged(int newHeight) {
    if (m_keepAspectCheckBox->isChecked()) {
        const int linkedWidth = std::clamp(
            static_cast<int>(std::lround(static_cast<double>(newHeight) * m_aspectRatio)),
            kMinDimension, kMaxDimension);
        const QSignalBlocker blocker(m_widthSpinBox);
        m_widthSpinBox->setValue(linkedWidth);
    }

    updateScaleSummary();
}

void ResizeDialog::onKeepAspectToggled(bool checked) {
    if (checked) {
        onWidthChanged(m_widthSpinBox->value());
    }
}

void ResizeDialog::updateScaleSummary() {
    const double scaleX = m_originalSize.width() > 0
                              ? (static_cast<double>(m_widthSpinBox->value()) * 100.0) /
                                    static_cast<double>(m_originalSize.width())
                              : 100.0;
    const double scaleY = m_originalSize.height() > 0
                              ? (static_cast<double>(m_heightSpinBox->value()) * 100.0) /
                                    static_cast<double>(m_originalSize.height())
                              : 100.0;

    m_scaleSummaryLabel->setText(QStringLiteral("Scale: %1% x %2%")
                                     .arg(scaleX, 0, 'f', 1)
                                     .arg(scaleY, 0, 'f', 1));
}
