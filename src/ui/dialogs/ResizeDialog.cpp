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

    m_widthSpin = new QSpinBox(this);
    m_widthSpin->setRange(kMinDimension, kMaxDimension);
    m_widthSpin->setSuffix(QStringLiteral(" px"));
    m_widthSpin->setValue(safeWidth);

    m_heightSpin = new QSpinBox(this);
    m_heightSpin->setRange(kMinDimension, kMaxDimension);
    m_heightSpin->setSuffix(QStringLiteral(" px"));
    m_heightSpin->setValue(safeHeight);

    m_keepAspectCheck = new QCheckBox(QStringLiteral("Keep aspect ratio"), this);
    m_keepAspectCheck->setChecked(true);

    m_interpolationCombo = new QComboBox(this);
    m_interpolationCombo->addItem(QStringLiteral("Smooth (Bilinear / Bicubic)"),
                                  static_cast<int>(Qt::SmoothTransformation));
    m_interpolationCombo->addItem(QStringLiteral("Nearest Neighbor (Pixel Art)"),
                                  static_cast<int>(Qt::FastTransformation));

    formLayout->addRow(QStringLiteral("Width:"), m_widthSpin);
    formLayout->addRow(QStringLiteral("Height:"), m_heightSpin);
    formLayout->addRow(QString(), m_keepAspectCheck);
    formLayout->addRow(QStringLiteral("Interpolation:"), m_interpolationCombo);
    rootLayout->addLayout(formLayout);

    m_scaleSummaryLabel = new QLabel(this);
    rootLayout->addWidget(m_scaleSummaryLabel);

    auto* buttonBox =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    rootLayout->addWidget(buttonBox);

    connect(m_widthSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &ResizeDialog::onWidthChanged);
    connect(m_heightSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &ResizeDialog::onHeightChanged);
    connect(m_keepAspectCheck, &QCheckBox::toggled, this, &ResizeDialog::onKeepAspectToggled);

    updateScaleSummary();
}

QSize ResizeDialog::targetSize() const {
    return QSize(m_widthSpin->value(), m_heightSpin->value());
}

Qt::TransformationMode ResizeDialog::transformationMode() const {
    return static_cast<Qt::TransformationMode>(m_interpolationCombo->currentData().toInt());
}

void ResizeDialog::onWidthChanged(int newWidth) {
    if (m_keepAspectCheck->isChecked()) {
        const int linkedHeight = std::clamp(
            static_cast<int>(std::lround(static_cast<double>(newWidth) / m_aspectRatio)),
            kMinDimension, kMaxDimension);
        const QSignalBlocker blocker(m_heightSpin);
        m_heightSpin->setValue(linkedHeight);
    }

    updateScaleSummary();
}

void ResizeDialog::onHeightChanged(int newHeight) {
    if (m_keepAspectCheck->isChecked()) {
        const int linkedWidth = std::clamp(
            static_cast<int>(std::lround(static_cast<double>(newHeight) * m_aspectRatio)),
            kMinDimension, kMaxDimension);
        const QSignalBlocker blocker(m_widthSpin);
        m_widthSpin->setValue(linkedWidth);
    }

    updateScaleSummary();
}

void ResizeDialog::onKeepAspectToggled(bool checked) {
    if (checked) {
        onWidthChanged(m_widthSpin->value());
    }
}

void ResizeDialog::updateScaleSummary() {
    const double scaleX = m_originalSize.width() > 0
                              ? (static_cast<double>(m_widthSpin->value()) * 100.0) /
                                    static_cast<double>(m_originalSize.width())
                              : 100.0;
    const double scaleY = m_originalSize.height() > 0
                              ? (static_cast<double>(m_heightSpin->value()) * 100.0) /
                                    static_cast<double>(m_originalSize.height())
                              : 100.0;

    m_scaleSummaryLabel->setText(QStringLiteral("Scale: %1% x %2%")
                                     .arg(scaleX, 0, 'f', 1)
                                     .arg(scaleY, 0, 'f', 1));
}
