#include "ui/filters/PixelSortingWidget.h"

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

PixelSortingWidget::PixelSortingWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    const PixelSortingFilter::Parameters defaults;

    // Brightness threshold range group.
    m_thresholdGroup = new QGroupBox(this);
    auto* thresholdForm = new QFormLayout(m_thresholdGroup);
    thresholdForm->setContentsMargins(8, 6, 8, 6);
    thresholdForm->setSpacing(6);

    auto addThresholdRow = [&](QLabel*& label, int initialValue, QSlider*& slider,
                               QSpinBox*& spinBox, auto onChangeSlot) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        label = new QLabel(m_thresholdGroup);

        slider = new QSlider(Qt::Horizontal, m_thresholdGroup);
        slider->setRange(kMinThreshold, kMaxThreshold);
        slider->setValue(initialValue);

        spinBox = new QSpinBox(m_thresholdGroup);
        spinBox->setRange(kMinThreshold, kMaxThreshold);
        spinBox->setValue(initialValue);
        spinBox->setMinimumWidth(58);

        connect(slider, &QSlider::valueChanged, this, onChangeSlot);
        connect(spinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, onChangeSlot);

        row->addWidget(slider, 1);
        row->addWidget(spinBox);
        thresholdForm->addRow(label, row);
    };

    addThresholdRow(m_lowThresholdLabel, defaults.lowThreshold, m_lowThresholdSlider,
                    m_lowThresholdSpinBox, [this](int value) { onLowThresholdChanged(value); });
    addThresholdRow(m_highThresholdLabel, defaults.highThreshold, m_highThresholdSlider,
                    m_highThresholdSpinBox, [this](int value) { onHighThresholdChanged(value); });

    rootLayout->addWidget(m_thresholdGroup);

    // Sorting options group.
    m_optionsGroup = new QGroupBox(this);
    auto* optionsForm = new QFormLayout(m_optionsGroup);
    optionsForm->setContentsMargins(8, 6, 8, 6);
    optionsForm->setSpacing(6);

    m_directionLabel = new QLabel(m_optionsGroup);
    m_directionComboBox = new QComboBox(m_optionsGroup);
    m_directionComboBox->addItem(QString(),
                                 static_cast<int>(PixelSortingFilter::Direction::Horizontal));
    m_directionComboBox->addItem(QString(),
                                 static_cast<int>(PixelSortingFilter::Direction::Vertical));

    m_sortOrderLabel = new QLabel(m_optionsGroup);
    m_sortOrderComboBox = new QComboBox(m_optionsGroup);
    m_sortOrderComboBox->addItem(QString(),
                                 static_cast<int>(PixelSortingFilter::SortOrder::Ascending));
    m_sortOrderComboBox->addItem(QString(),
                                 static_cast<int>(PixelSortingFilter::SortOrder::Descending));

    m_sortMetricLabel = new QLabel(m_optionsGroup);
    m_sortMetricComboBox = new QComboBox(m_optionsGroup);
    m_sortMetricComboBox->addItem(QString(),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Brightness));
    m_sortMetricComboBox->addItem(QString(),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Red));
    m_sortMetricComboBox->addItem(QString(),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Green));
    m_sortMetricComboBox->addItem(QString(),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Blue));

    connect(m_directionComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });
    connect(m_sortOrderComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });
    connect(m_sortMetricComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });

    optionsForm->addRow(m_directionLabel, m_directionComboBox);
    optionsForm->addRow(m_sortOrderLabel, m_sortOrderComboBox);
    optionsForm->addRow(m_sortMetricLabel, m_sortMetricComboBox);

    rootLayout->addWidget(m_optionsGroup);
    rootLayout->addStretch(1);

    retranslateUi();
}

PixelSortingFilter::Parameters PixelSortingWidget::parameters() const {
    PixelSortingFilter::Parameters result;
    result.lowThreshold = m_lowThresholdSpinBox->value();
    result.highThreshold = m_highThresholdSpinBox->value();
    result.direction =
        static_cast<PixelSortingFilter::Direction>(m_directionComboBox->currentData().toInt());
    result.sortOrder =
        static_cast<PixelSortingFilter::SortOrder>(m_sortOrderComboBox->currentData().toInt());
    result.sortMetric =
        static_cast<PixelSortingFilter::SortMetric>(m_sortMetricComboBox->currentData().toInt());
    return result;
}

bool PixelSortingWidget::isDefault() const {
    return parameters() == PixelSortingFilter::Parameters{};
}

void PixelSortingWidget::reset() {
    resetSilently();
    emit parametersChanged();
}

void PixelSortingWidget::resetSilently() {
    m_suppressSignals = true;

    const PixelSortingFilter::Parameters defaults;
    m_lowThresholdSlider->setValue(defaults.lowThreshold);
    m_lowThresholdSpinBox->setValue(defaults.lowThreshold);
    m_highThresholdSlider->setValue(defaults.highThreshold);
    m_highThresholdSpinBox->setValue(defaults.highThreshold);
    m_directionComboBox->setCurrentIndex(0);
    m_sortOrderComboBox->setCurrentIndex(0);
    m_sortMetricComboBox->setCurrentIndex(0);

    m_suppressSignals = false;
}

void PixelSortingWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void PixelSortingWidget::retranslateUi() {
    m_thresholdGroup->setTitle(tr("Brightness Thresholds"));
    m_lowThresholdLabel->setText(tr("Low:"));
    m_highThresholdLabel->setText(tr("High:"));

    m_optionsGroup->setTitle(tr("Sorting Options"));
    m_directionLabel->setText(tr("Direction:"));
    m_directionComboBox->setItemText(0, tr("Horizontal"));
    m_directionComboBox->setItemText(1, tr("Vertical"));

    m_sortOrderLabel->setText(tr("Order:"));
    m_sortOrderComboBox->setItemText(0, tr("Ascending"));
    m_sortOrderComboBox->setItemText(1, tr("Descending"));

    m_sortMetricLabel->setText(tr("Sort By:"));
    m_sortMetricComboBox->setItemText(0, tr("Brightness"));
    m_sortMetricComboBox->setItemText(1, tr("Red Channel"));
    m_sortMetricComboBox->setItemText(2, tr("Green Channel"));
    m_sortMetricComboBox->setItemText(3, tr("Blue Channel"));
}

void PixelSortingWidget::onLowThresholdChanged(int value) {
    {
        const QSignalBlocker sliderBlocker(m_lowThresholdSlider);
        const QSignalBlocker spinBlocker(m_lowThresholdSpinBox);
        m_lowThresholdSlider->setValue(value);
        m_lowThresholdSpinBox->setValue(value);
    }

    if (m_highThresholdSpinBox->value() < value) {
        const QSignalBlocker highSliderBlocker(m_highThresholdSlider);
        const QSignalBlocker highSpinBlocker(m_highThresholdSpinBox);
        m_highThresholdSlider->setValue(value);
        m_highThresholdSpinBox->setValue(value);
    }

    notifyChanged();
}

void PixelSortingWidget::onHighThresholdChanged(int value) {
    {
        const QSignalBlocker sliderBlocker(m_highThresholdSlider);
        const QSignalBlocker spinBlocker(m_highThresholdSpinBox);
        m_highThresholdSlider->setValue(value);
        m_highThresholdSpinBox->setValue(value);
    }

    if (m_lowThresholdSpinBox->value() > value) {
        const QSignalBlocker lowSliderBlocker(m_lowThresholdSlider);
        const QSignalBlocker lowSpinBlocker(m_lowThresholdSpinBox);
        m_lowThresholdSlider->setValue(value);
        m_lowThresholdSpinBox->setValue(value);
    }

    notifyChanged();
}

void PixelSortingWidget::notifyChanged() {
    if (!m_suppressSignals) {
        emit parametersChanged();
    }
}
