#include "ui/filters/DitheringWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

DitheringWidget::DitheringWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    const DitheringFilter::Parameters defaults;

    auto* optionsGroup = new QGroupBox(QStringLiteral("Grayscale & Dithering"), this);
    auto* formLayout = new QFormLayout(optionsGroup);
    formLayout->setContentsMargins(8, 6, 8, 6);
    formLayout->setSpacing(6);

    m_algorithmComboBox = new QComboBox(optionsGroup);
    m_algorithmComboBox->addItem(QStringLiteral("Floyd-Steinberg (Error Diffusion)"),
                                 static_cast<int>(DitheringFilter::Algorithm::FloydSteinberg));
    m_algorithmComboBox->addItem(QStringLiteral("Atkinson (Retro Mac)"),
                                 static_cast<int>(DitheringFilter::Algorithm::Atkinson));
    m_algorithmComboBox->addItem(QStringLiteral("Grayscale Only"),
                                 static_cast<int>(DitheringFilter::Algorithm::GrayscaleOnly));
    formLayout->addRow(QStringLiteral("Mode:"), m_algorithmComboBox);

    auto addSliderRow = [&](const QString& label, int minValue, int maxValue, int initialValue,
                            const QString& suffix, QSlider*& slider, QSpinBox*& spinBox) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        slider = new QSlider(Qt::Horizontal, optionsGroup);
        slider->setRange(minValue, maxValue);
        slider->setValue(initialValue);

        spinBox = new QSpinBox(optionsGroup);
        spinBox->setRange(minValue, maxValue);
        spinBox->setValue(initialValue);
        if (!suffix.isEmpty()) {
            spinBox->setSuffix(suffix);
        }
        spinBox->setMinimumWidth(62);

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

    addSliderRow(QStringLiteral("Levels:"), kMinLevels, kMaxLevels, defaults.levels, QString(),
                 m_levelsSlider, m_levelsSpinBox);
    addSliderRow(QStringLiteral("Strength:"), kMinStrength, kMaxStrength, defaults.strength,
                 QStringLiteral(" %"), m_strengthSlider, m_strengthSpinBox);

    m_serpentineCheckBox = new QCheckBox(QStringLiteral("Serpentine Scan"), optionsGroup);
    m_serpentineCheckBox->setChecked(defaults.serpentine);
    formLayout->addRow(QString(), m_serpentineCheckBox);

    connect(m_algorithmComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() {
                updateDiffusionControlsState();
                notifyChanged();
            });
    connect(m_serpentineCheckBox, &QCheckBox::toggled, this, [this]() { notifyChanged(); });

    rootLayout->addWidget(optionsGroup);
    rootLayout->addStretch(1);

    updateDiffusionControlsState();
}

DitheringFilter::Parameters DitheringWidget::parameters() const {
    DitheringFilter::Parameters result;
    result.algorithm =
        static_cast<DitheringFilter::Algorithm>(m_algorithmComboBox->currentData().toInt());
    result.levels = m_levelsSpinBox->value();
    result.strength = m_strengthSpinBox->value();
    result.serpentine = m_serpentineCheckBox->isChecked();
    return result;
}

bool DitheringWidget::isDefault() const {
    return parameters() == DitheringFilter::Parameters{};
}

void DitheringWidget::reset() {
    resetSilently();
    emit parametersChanged();
}

void DitheringWidget::resetSilently() {
    m_suppressSignals = true;

    const DitheringFilter::Parameters defaults;
    m_algorithmComboBox->setCurrentIndex(0);
    m_levelsSlider->setValue(defaults.levels);
    m_levelsSpinBox->setValue(defaults.levels);
    m_strengthSlider->setValue(defaults.strength);
    m_strengthSpinBox->setValue(defaults.strength);
    m_serpentineCheckBox->setChecked(defaults.serpentine);
    updateDiffusionControlsState();

    m_suppressSignals = false;
}

void DitheringWidget::updateDiffusionControlsState() {
    const auto algorithm =
        static_cast<DitheringFilter::Algorithm>(m_algorithmComboBox->currentData().toInt());
    const bool usesDiffusion = algorithm != DitheringFilter::Algorithm::GrayscaleOnly;

    m_levelsSlider->setEnabled(usesDiffusion);
    m_levelsSpinBox->setEnabled(usesDiffusion);
    m_strengthSlider->setEnabled(usesDiffusion);
    m_strengthSpinBox->setEnabled(usesDiffusion);
    m_serpentineCheckBox->setEnabled(usesDiffusion);
}

void DitheringWidget::notifyChanged() {
    if (!m_suppressSignals) {
        emit parametersChanged();
    }
}
