#include "ui/filters/JpegDegradationWidget.h"

#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

JpegDegradationWidget::JpegDegradationWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    const JpegDegradationFilter::Parameters defaults;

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
        if (!suffix.isEmpty()) {
            spinBox->setSuffix(suffix);
        }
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

    addSliderRow(m_qualityLabel, JpegDegradationFilter::Parameters::kMinQuality,
                 JpegDegradationFilter::Parameters::kMaxQuality, defaults.quality,
                 QStringLiteral(" %"), m_qualitySlider, m_qualitySpinBox);
    addSliderRow(m_passesLabel, JpegDegradationFilter::Parameters::kMinPasses,
                 JpegDegradationFilter::Parameters::kMaxPasses, defaults.passes, QString(),
                 m_passesSlider, m_passesSpinBox);
    addSliderRow(m_resolutionScaleLabel, JpegDegradationFilter::Parameters::kMinResolutionScale,
                 JpegDegradationFilter::Parameters::kMaxResolutionScale, defaults.resolutionScale,
                 QStringLiteral(" %"), m_resolutionScaleSlider, m_resolutionScaleSpinBox);
    addSliderRow(m_overcookLabel, JpegDegradationFilter::Parameters::kMinOvercook,
                 JpegDegradationFilter::Parameters::kMaxOvercook, defaults.overcook,
                 QStringLiteral(" %"), m_overcookSlider, m_overcookSpinBox);

    rootLayout->addWidget(m_groupBox);
    rootLayout->addStretch(1);

    retranslateUi();
}

JpegDegradationFilter::Parameters JpegDegradationWidget::parameters() const {
    JpegDegradationFilter::Parameters result;
    result.quality = m_qualitySpinBox->value();
    result.passes = m_passesSpinBox->value();
    result.resolutionScale = m_resolutionScaleSpinBox->value();
    result.overcook = m_overcookSpinBox->value();
    return result;
}

bool JpegDegradationWidget::isDefault() const {
    return parameters() == JpegDegradationFilter::Parameters{};
}

void JpegDegradationWidget::reset() {
    resetSilently();
    emit parametersChanged();
}

void JpegDegradationWidget::resetSilently() {
    m_suppressSignals = true;

    const JpegDegradationFilter::Parameters defaults;
    m_qualitySlider->setValue(defaults.quality);
    m_qualitySpinBox->setValue(defaults.quality);
    m_passesSlider->setValue(defaults.passes);
    m_passesSpinBox->setValue(defaults.passes);
    m_resolutionScaleSlider->setValue(defaults.resolutionScale);
    m_resolutionScaleSpinBox->setValue(defaults.resolutionScale);
    m_overcookSlider->setValue(defaults.overcook);
    m_overcookSpinBox->setValue(defaults.overcook);

    m_suppressSignals = false;
}

void JpegDegradationWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void JpegDegradationWidget::retranslateUi() {
    m_groupBox->setTitle(tr("JPEG Degradation"));
    m_qualityLabel->setText(tr("Quality:"));
    m_passesLabel->setText(tr("Passes:"));
    m_resolutionScaleLabel->setText(tr("Resolution:"));
    m_overcookLabel->setText(tr("Contrast Boost:"));
}

void JpegDegradationWidget::notifyChanged() {
    if (!m_suppressSignals) {
        emit parametersChanged();
    }
}
