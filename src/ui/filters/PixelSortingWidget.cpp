#include "ui/filters/PixelSortingWidget.h"

#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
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
    auto* thresholdGroup = new QGroupBox(QStringLiteral("Brightness Thresholds"), this);
    auto* thresholdForm = new QFormLayout(thresholdGroup);
    thresholdForm->setContentsMargins(8, 6, 8, 6);
    thresholdForm->setSpacing(6);

    auto addThresholdRow = [&](const QString& label, int initialValue, QSlider*& slider,
                               QSpinBox*& spinBox, auto onChangeSlot) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        slider = new QSlider(Qt::Horizontal, thresholdGroup);
        slider->setRange(kMinThreshold, kMaxThreshold);
        slider->setValue(initialValue);

        spinBox = new QSpinBox(thresholdGroup);
        spinBox->setRange(kMinThreshold, kMaxThreshold);
        spinBox->setValue(initialValue);
        spinBox->setMinimumWidth(58);

        connect(slider, &QSlider::valueChanged, this, onChangeSlot);
        connect(spinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, onChangeSlot);

        row->addWidget(slider, 1);
        row->addWidget(spinBox);
        thresholdForm->addRow(label, row);
    };

    addThresholdRow(QStringLiteral("Low:"), defaults.lowThreshold, m_lowThresholdSlider,
                    m_lowThresholdSpinBox, [this](int value) { onLowThresholdChanged(value); });
    addThresholdRow(QStringLiteral("High:"), defaults.highThreshold, m_highThresholdSlider,
                    m_highThresholdSpinBox, [this](int value) { onHighThresholdChanged(value); });

    rootLayout->addWidget(thresholdGroup);

    // Sorting options group.
    auto* optionsGroup = new QGroupBox(QStringLiteral("Sorting Options"), this);
    auto* optionsForm = new QFormLayout(optionsGroup);
    optionsForm->setContentsMargins(8, 6, 8, 6);
    optionsForm->setSpacing(6);

    m_directionComboBox = new QComboBox(optionsGroup);
    m_directionComboBox->addItem(QStringLiteral("Horizontal"),
                                 static_cast<int>(PixelSortingFilter::Direction::Horizontal));
    m_directionComboBox->addItem(QStringLiteral("Vertical"),
                                 static_cast<int>(PixelSortingFilter::Direction::Vertical));

    m_sortOrderComboBox = new QComboBox(optionsGroup);
    m_sortOrderComboBox->addItem(QStringLiteral("Ascending"),
                                 static_cast<int>(PixelSortingFilter::SortOrder::Ascending));
    m_sortOrderComboBox->addItem(QStringLiteral("Descending"),
                                 static_cast<int>(PixelSortingFilter::SortOrder::Descending));

    m_sortMetricComboBox = new QComboBox(optionsGroup);
    m_sortMetricComboBox->addItem(QStringLiteral("Brightness"),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Brightness));
    m_sortMetricComboBox->addItem(QStringLiteral("Red Channel"),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Red));
    m_sortMetricComboBox->addItem(QStringLiteral("Green Channel"),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Green));
    m_sortMetricComboBox->addItem(QStringLiteral("Blue Channel"),
                                  static_cast<int>(PixelSortingFilter::SortMetric::Blue));

    connect(m_directionComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });
    connect(m_sortOrderComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });
    connect(m_sortMetricComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });

    optionsForm->addRow(QStringLiteral("Direction:"), m_directionComboBox);
    optionsForm->addRow(QStringLiteral("Order:"), m_sortOrderComboBox);
    optionsForm->addRow(QStringLiteral("Sort By:"), m_sortMetricComboBox);

    rootLayout->addWidget(optionsGroup);
    rootLayout->addStretch(1);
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
