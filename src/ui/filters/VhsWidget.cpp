#include "ui/filters/VhsWidget.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

VhsWidget::VhsWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    const VhsFilter::Parameters defaults;

    auto* groupBox = new QGroupBox(QStringLiteral("VHS Parameters"), this);
    auto* formLayout = new QFormLayout(groupBox);
    formLayout->setContentsMargins(8, 6, 8, 6);
    formLayout->setSpacing(6);

    auto addSliderRow = [&](const QString& label, int minValue, int maxValue, int initialValue,
                            const QString& suffix, QSlider*& slider, QSpinBox*& spinBox) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        slider = new QSlider(Qt::Horizontal, groupBox);
        slider->setRange(minValue, maxValue);
        slider->setValue(initialValue);

        spinBox = new QSpinBox(groupBox);
        spinBox->setRange(minValue, maxValue);
        spinBox->setValue(initialValue);
        spinBox->setSuffix(suffix);
        spinBox->setMinimumWidth(64);

        connect(slider, &QSlider::valueChanged, this, [this, spinBox](int value) {
            if (spinBox->value() != value) {
                const QSignalBlocker blocker(spinBox);
                spinBox->setValue(value);
            }
            notifyChanged();
        });

        connect(spinBox, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [this, slider](int value) {
                    if (slider->value() != value) {
                        const QSignalBlocker blocker(slider);
                        slider->setValue(value);
                    }
                    notifyChanged();
                });

        row->addWidget(slider, 1);
        row->addWidget(spinBox);
        formLayout->addRow(label, row);
    };

    addSliderRow(QStringLiteral("Line Shift:"), kMinLineShift, kMaxLineShift, defaults.lineShift,
                 QStringLiteral(" px"), m_lineShiftSlider, m_lineShiftSpinBox);
    addSliderRow(QStringLiteral("Noise:"), kMinPercent, kMaxPercent, defaults.noiseIntensity,
                 QStringLiteral(" %"), m_noiseSlider, m_noiseSpinBox);
    addSliderRow(QStringLiteral("Scanlines:"), kMinPercent, kMaxPercent, defaults.scanlineIntensity,
                 QStringLiteral(" %"), m_scanlineSlider, m_scanlineSpinBox);
    addSliderRow(QStringLiteral("Color Bleed:"), kMinColorBleed, kMaxColorBleed,
                 defaults.colorBleed, QStringLiteral(" px"), m_colorBleedSlider,
                 m_colorBleedSpinBox);

    auto* seedRow = new QHBoxLayout();
    seedRow->setContentsMargins(0, 0, 0, 0);
    seedRow->setSpacing(6);

    m_seedSpinBox = new QSpinBox(groupBox);
    m_seedSpinBox->setRange(kMinSeed, kMaxSeed);
    m_seedSpinBox->setValue(defaults.seed);
    connect(m_seedSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this]() { notifyChanged(); });

    m_randomizeSeedButton = new QPushButton(QStringLiteral("Random"), groupBox);
    connect(m_randomizeSeedButton, &QPushButton::clicked, this, &VhsWidget::randomizeSeed);

    seedRow->addWidget(m_seedSpinBox, 1);
    seedRow->addWidget(m_randomizeSeedButton);
    formLayout->addRow(QStringLiteral("Seed:"), seedRow);

    rootLayout->addWidget(groupBox);
    rootLayout->addStretch(1);
}

VhsFilter::Parameters VhsWidget::parameters() const {
    VhsFilter::Parameters result;
    result.lineShift = m_lineShiftSpinBox->value();
    result.noiseIntensity = m_noiseSpinBox->value();
    result.scanlineIntensity = m_scanlineSpinBox->value();
    result.colorBleed = m_colorBleedSpinBox->value();
    result.seed = m_seedSpinBox->value();
    return result;
}

bool VhsWidget::isDefault() const {
    return parameters() == VhsFilter::Parameters{};
}

void VhsWidget::reset() {
    resetSilently();
    emit parametersChanged();
}

void VhsWidget::resetSilently() {
    m_suppressSignals = true;

    const VhsFilter::Parameters defaults;
    m_lineShiftSlider->setValue(defaults.lineShift);
    m_lineShiftSpinBox->setValue(defaults.lineShift);
    m_noiseSlider->setValue(defaults.noiseIntensity);
    m_noiseSpinBox->setValue(defaults.noiseIntensity);
    m_scanlineSlider->setValue(defaults.scanlineIntensity);
    m_scanlineSpinBox->setValue(defaults.scanlineIntensity);
    m_colorBleedSlider->setValue(defaults.colorBleed);
    m_colorBleedSpinBox->setValue(defaults.colorBleed);
    m_seedSpinBox->setValue(defaults.seed);

    m_suppressSignals = false;
}

void VhsWidget::randomizeSeed() {
    const int randomSeed = QRandomGenerator::global()->bounded(kMinSeed, kMaxSeed + 1);
    m_seedSpinBox->setValue(randomSeed);
}

void VhsWidget::notifyChanged() {
    if (!m_suppressSignals) {
        emit parametersChanged();
    }
}
