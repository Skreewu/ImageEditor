#include "ui/filters/VhsWidget.h"

#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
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

    m_groupBox = new QGroupBox(this);
    auto* formLayout = new QFormLayout(m_groupBox);
    formLayout->setContentsMargins(8, 6, 8, 6);
    formLayout->setSpacing(6);

    auto addSliderRow = [&](QLabel*& label, int minValue, int maxValue, int initialValue,
                            const QString& suffix, QSlider*& slider, QSpinBox*& spinBox) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        label = new QLabel(m_groupBox);

        slider = new QSlider(Qt::Horizontal, m_groupBox);
        slider->setRange(minValue, maxValue);
        slider->setValue(initialValue);

        spinBox = new QSpinBox(m_groupBox);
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

    addSliderRow(m_lineShiftLabel, kMinLineShift, kMaxLineShift, defaults.lineShift, QString(),
                 m_lineShiftSlider, m_lineShiftSpinBox);
    addSliderRow(m_noiseLabel, kMinPercent, kMaxPercent, defaults.noiseIntensity,
                 QStringLiteral(" %"), m_noiseSlider, m_noiseSpinBox);
    addSliderRow(m_scanlineLabel, kMinPercent, kMaxPercent, defaults.scanlineIntensity,
                 QStringLiteral(" %"), m_scanlineSlider, m_scanlineSpinBox);
    addSliderRow(m_colorBleedLabel, kMinColorBleed, kMaxColorBleed, defaults.colorBleed, QString(),
                 m_colorBleedSlider, m_colorBleedSpinBox);

    auto* seedRow = new QHBoxLayout();
    seedRow->setContentsMargins(0, 0, 0, 0);
    seedRow->setSpacing(6);

    m_seedLabel = new QLabel(m_groupBox);
    m_seedSpinBox = new QSpinBox(m_groupBox);
    m_seedSpinBox->setRange(kMinSeed, kMaxSeed);
    m_seedSpinBox->setValue(defaults.seed);
    connect(m_seedSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this]() { notifyChanged(); });

    m_randomizeSeedButton = new QPushButton(m_groupBox);
    connect(m_randomizeSeedButton, &QPushButton::clicked, this, &VhsWidget::randomizeSeed);

    seedRow->addWidget(m_seedSpinBox, 1);
    seedRow->addWidget(m_randomizeSeedButton);
    formLayout->addRow(m_seedLabel, seedRow);

    rootLayout->addWidget(m_groupBox);
    rootLayout->addStretch(1);

    retranslateUi();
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

void VhsWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void VhsWidget::retranslateUi() {
    m_groupBox->setTitle(tr("VHS Parameters"));
    m_lineShiftLabel->setText(tr("Line Shift:"));
    m_noiseLabel->setText(tr("Noise:"));
    m_scanlineLabel->setText(tr("Scanlines:"));
    m_colorBleedLabel->setText(tr("Color Bleed:"));
    m_seedLabel->setText(tr("Seed:"));
    m_randomizeSeedButton->setText(tr("Random"));

    const QString pixelSuffix = tr(" px");
    m_lineShiftSpinBox->setSuffix(pixelSuffix);
    m_colorBleedSpinBox->setSuffix(pixelSuffix);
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
