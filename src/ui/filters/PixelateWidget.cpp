#include "ui/filters/PixelateWidget.h"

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

PixelateWidget::PixelateWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    const PixelateFilter::Parameters defaults;

    m_groupBox = new QGroupBox(this);
    auto* formLayout = new QFormLayout(m_groupBox);
    formLayout->setContentsMargins(8, 6, 8, 6);
    formLayout->setSpacing(6);

    auto addSliderRow = [&](QLabel*& label, int minValue, int maxValue, int initialValue,
                            QSlider*& slider, QSpinBox*& spinBox) {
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

    addSliderRow(m_blockSizeLabel, PixelateFilter::Parameters::kMinBlockSize,
                 PixelateFilter::Parameters::kMaxBlockSize, defaults.blockSize, m_blockSizeSlider,
                 m_blockSizeSpinBox);

    m_samplingLabel = new QLabel(m_groupBox);
    m_samplingComboBox = new QComboBox(m_groupBox);
    m_samplingComboBox->addItem(QString(), static_cast<int>(PixelateFilter::SamplingMode::Average));
    m_samplingComboBox->addItem(QString(), static_cast<int>(PixelateFilter::SamplingMode::Nearest));
    connect(m_samplingComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });
    formLayout->addRow(m_samplingLabel, m_samplingComboBox);

    m_paletteLabel = new QLabel(m_groupBox);
    m_paletteComboBox = new QComboBox(m_groupBox);
    m_paletteComboBox->addItem(QString(), static_cast<int>(PixelateFilter::PaletteMode::FullColor));
    m_paletteComboBox->addItem(QString(), static_cast<int>(PixelateFilter::PaletteMode::Posterize));
    m_paletteComboBox->addItem(QString(), static_cast<int>(PixelateFilter::PaletteMode::GameBoy));
    m_paletteComboBox->addItem(QString(), static_cast<int>(PixelateFilter::PaletteMode::Cga));
    m_paletteComboBox->addItem(QString(), static_cast<int>(PixelateFilter::PaletteMode::Pico8));
    connect(m_paletteComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() {
                updatePaletteControlsState();
                notifyChanged();
            });
    formLayout->addRow(m_paletteLabel, m_paletteComboBox);

    addSliderRow(m_colorLevelsLabel, PixelateFilter::Parameters::kMinColorLevels,
                 PixelateFilter::Parameters::kMaxColorLevels, defaults.colorLevels,
                 m_colorLevelsSlider, m_colorLevelsSpinBox);

    rootLayout->addWidget(m_groupBox);
    rootLayout->addStretch(1);

    retranslateUi();
    updatePaletteControlsState();
}

PixelateFilter::Parameters PixelateWidget::parameters() const {
    PixelateFilter::Parameters result;
    result.blockSize = m_blockSizeSpinBox->value();
    result.samplingMode =
        static_cast<PixelateFilter::SamplingMode>(m_samplingComboBox->currentData().toInt());
    result.paletteMode =
        static_cast<PixelateFilter::PaletteMode>(m_paletteComboBox->currentData().toInt());
    result.colorLevels = m_colorLevelsSpinBox->value();
    return result;
}

bool PixelateWidget::isDefault() const {
    return parameters() == PixelateFilter::Parameters{};
}

void PixelateWidget::reset() {
    resetSilently();
    emit parametersChanged();
}

void PixelateWidget::resetSilently() {
    m_suppressSignals = true;

    const PixelateFilter::Parameters defaults;
    m_blockSizeSlider->setValue(defaults.blockSize);
    m_blockSizeSpinBox->setValue(defaults.blockSize);
    m_samplingComboBox->setCurrentIndex(0);
    m_paletteComboBox->setCurrentIndex(0);
    m_colorLevelsSlider->setValue(defaults.colorLevels);
    m_colorLevelsSpinBox->setValue(defaults.colorLevels);
    updatePaletteControlsState();

    m_suppressSignals = false;
}

void PixelateWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void PixelateWidget::retranslateUi() {
    m_groupBox->setTitle(tr("Pixelate & Quantize"));
    m_blockSizeLabel->setText(tr("Block Size:"));
    m_blockSizeSpinBox->setSuffix(tr(" px"));

    m_samplingLabel->setText(tr("Sampling:"));
    m_samplingComboBox->setItemText(0, tr("Average Color"));
    m_samplingComboBox->setItemText(1, tr("Nearest Pixel"));

    m_paletteLabel->setText(tr("Palette:"));
    m_paletteComboBox->setItemText(0, tr("Full Color"));
    m_paletteComboBox->setItemText(1, tr("Posterize"));
    m_paletteComboBox->setItemText(2, tr("Game Boy (4 colors)"));
    m_paletteComboBox->setItemText(3, tr("CGA (4 colors)"));
    m_paletteComboBox->setItemText(4, tr("PICO-8 (16 colors)"));

    m_colorLevelsLabel->setText(tr("Color Levels:"));
}

void PixelateWidget::updatePaletteControlsState() {
    const auto mode =
        static_cast<PixelateFilter::PaletteMode>(m_paletteComboBox->currentData().toInt());
    const bool posterizeActive = mode == PixelateFilter::PaletteMode::Posterize;
    m_colorLevelsSlider->setEnabled(posterizeActive);
    m_colorLevelsSpinBox->setEnabled(posterizeActive);
}

void PixelateWidget::notifyChanged() {
    if (!m_suppressSignals) {
        emit parametersChanged();
    }
}
