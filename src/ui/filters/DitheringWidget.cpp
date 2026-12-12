#include "ui/filters/DitheringWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

DitheringWidget::DitheringWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    const DitheringFilter::Parameters defaults;

    m_optionsGroup = new QGroupBox(this);
    auto* formLayout = new QFormLayout(m_optionsGroup);
    formLayout->setContentsMargins(8, 6, 8, 6);
    formLayout->setSpacing(6);

    m_modeLabel = new QLabel(m_optionsGroup);
    m_algorithmComboBox = new QComboBox(m_optionsGroup);
    m_algorithmComboBox->addItem(QString(),
                                 static_cast<int>(DitheringFilter::Algorithm::FloydSteinberg));
    m_algorithmComboBox->addItem(QString(),
                                 static_cast<int>(DitheringFilter::Algorithm::Atkinson));
    m_algorithmComboBox->addItem(QString(),
                                 static_cast<int>(DitheringFilter::Algorithm::GrayscaleOnly));
    formLayout->addRow(m_modeLabel, m_algorithmComboBox);

    auto addSliderRow = [&](QLabel*& label, int minValue, int maxValue, int initialValue,
                            const QString& suffix, QSlider*& slider, QSpinBox*& spinBox) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        label = new QLabel(m_optionsGroup);

        slider = new QSlider(Qt::Horizontal, m_optionsGroup);
        slider->setRange(minValue, maxValue);
        slider->setValue(initialValue);

        spinBox = new QSpinBox(m_optionsGroup);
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

    addSliderRow(m_levelsLabel, kMinLevels, kMaxLevels, defaults.levels, QString(), m_levelsSlider,
                 m_levelsSpinBox);
    addSliderRow(m_strengthLabel, kMinStrength, kMaxStrength, defaults.strength,
                 QStringLiteral(" %"), m_strengthSlider, m_strengthSpinBox);

    m_serpentineCheckBox = new QCheckBox(m_optionsGroup);
    m_serpentineCheckBox->setChecked(defaults.serpentine);
    formLayout->addRow(QString(), m_serpentineCheckBox);

    connect(m_algorithmComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() {
                updateDiffusionControlsState();
                notifyChanged();
            });
    connect(m_serpentineCheckBox, &QCheckBox::toggled, this, [this]() { notifyChanged(); });

    rootLayout->addWidget(m_optionsGroup);
    rootLayout->addStretch(1);

    retranslateUi();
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

void DitheringWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void DitheringWidget::retranslateUi() {
    m_optionsGroup->setTitle(tr("Grayscale & Dithering"));
    m_modeLabel->setText(tr("Mode:"));
    m_algorithmComboBox->setItemText(0, tr("Floyd-Steinberg (Error Diffusion)"));
    m_algorithmComboBox->setItemText(1, tr("Atkinson (Retro Mac)"));
    m_algorithmComboBox->setItemText(2, tr("Grayscale Only"));
    m_levelsLabel->setText(tr("Levels:"));
    m_strengthLabel->setText(tr("Strength:"));
    m_serpentineCheckBox->setText(tr("Serpentine Scan"));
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
