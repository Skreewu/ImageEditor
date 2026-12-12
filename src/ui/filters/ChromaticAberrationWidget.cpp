#include "ui/filters/ChromaticAberrationWidget.h"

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

ChromaticAberrationWidget::ChromaticAberrationWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    rootLayout->addWidget(createChannelGroup(m_redChannel));
    rootLayout->addWidget(createChannelGroup(m_greenChannel));
    rootLayout->addWidget(createChannelGroup(m_blueChannel));

    auto* edgeRow = new QFormLayout();
    edgeRow->setContentsMargins(2, 4, 2, 0);
    edgeRow->setSpacing(6);

    m_edgeModeLabel = new QLabel(this);
    m_edgeModeComboBox = new QComboBox(this);
    m_edgeModeComboBox->addItem(QString(),
                                static_cast<int>(ChromaticAberrationFilter::EdgeMode::Clamp));
    m_edgeModeComboBox->addItem(QString(),
                                static_cast<int>(ChromaticAberrationFilter::EdgeMode::Wrap));
    m_edgeModeComboBox->addItem(QString(),
                                static_cast<int>(ChromaticAberrationFilter::EdgeMode::Zero));
    connect(m_edgeModeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });

    edgeRow->addRow(m_edgeModeLabel, m_edgeModeComboBox);
    rootLayout->addLayout(edgeRow);
    rootLayout->addStretch(1);

    retranslateUi();
}

ChromaticAberrationFilter::Parameters ChromaticAberrationWidget::parameters() const {
    ChromaticAberrationFilter::Parameters result;
    result.redOffsetX = m_redChannel.xSpinBox->value();
    result.redOffsetY = m_redChannel.ySpinBox->value();
    result.greenOffsetX = m_greenChannel.xSpinBox->value();
    result.greenOffsetY = m_greenChannel.ySpinBox->value();
    result.blueOffsetX = m_blueChannel.xSpinBox->value();
    result.blueOffsetY = m_blueChannel.ySpinBox->value();
    result.edgeMode = static_cast<ChromaticAberrationFilter::EdgeMode>(
        m_edgeModeComboBox->currentData().toInt());
    return result;
}

bool ChromaticAberrationWidget::isIdentity() const {
    return parameters().isIdentity();
}

void ChromaticAberrationWidget::reset() {
    resetSilently();
    emit parametersChanged();
}

void ChromaticAberrationWidget::resetSilently() {
    m_suppressSignals = true;

    auto resetChannel = [](ChannelControls& channel) {
        channel.xSlider->setValue(0);
        channel.xSpinBox->setValue(0);
        channel.ySlider->setValue(0);
        channel.ySpinBox->setValue(0);
    };

    resetChannel(m_redChannel);
    resetChannel(m_greenChannel);
    resetChannel(m_blueChannel);
    m_edgeModeComboBox->setCurrentIndex(0);

    m_suppressSignals = false;
}

void ChromaticAberrationWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void ChromaticAberrationWidget::retranslateUi() {
    m_redChannel.groupBox->setTitle(tr("Red Channel"));
    m_greenChannel.groupBox->setTitle(tr("Green Channel"));
    m_blueChannel.groupBox->setTitle(tr("Blue Channel"));

    const QString pixelSuffix = tr(" px");
    m_redChannel.xSpinBox->setSuffix(pixelSuffix);
    m_redChannel.ySpinBox->setSuffix(pixelSuffix);
    m_greenChannel.xSpinBox->setSuffix(pixelSuffix);
    m_greenChannel.ySpinBox->setSuffix(pixelSuffix);
    m_blueChannel.xSpinBox->setSuffix(pixelSuffix);
    m_blueChannel.ySpinBox->setSuffix(pixelSuffix);

    m_edgeModeLabel->setText(tr("Edges:"));
    m_edgeModeComboBox->setItemText(0, tr("Clamp (Repeat Edge)"));
    m_edgeModeComboBox->setItemText(1, tr("Wrap (Tile)"));
    m_edgeModeComboBox->setItemText(2, tr("Zero (Black)"));
}

QGroupBox* ChromaticAberrationWidget::createChannelGroup(ChannelControls& controls) {
    auto* group = new QGroupBox(this);
    controls.groupBox = group;
    auto* formLayout = new QFormLayout(group);
    formLayout->setContentsMargins(8, 6, 8, 6);
    formLayout->setSpacing(4);

    auto addAxisRow = [&](const QString& label, QSlider*& slider, QSpinBox*& spinBox) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        slider = new QSlider(Qt::Horizontal, group);
        slider->setRange(kMinOffset, kMaxOffset);
        slider->setValue(0);

        spinBox = new QSpinBox(group);
        spinBox->setRange(kMinOffset, kMaxOffset);
        spinBox->setValue(0);
        spinBox->setSuffix(QStringLiteral(" px"));
        spinBox->setMinimumWidth(68);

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

    addAxisRow(QStringLiteral("X:"), controls.xSlider, controls.xSpinBox);
    addAxisRow(QStringLiteral("Y:"), controls.ySlider, controls.ySpinBox);

    return group;
}

void ChromaticAberrationWidget::notifyChanged() {
    if (!m_suppressSignals) {
        emit parametersChanged();
    }
}
