#include "ui/filters/ChromaticAberrationWidget.h"

#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

ChromaticAberrationWidget::ChromaticAberrationWidget(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    rootLayout->addWidget(createChannelGroup(QStringLiteral("Red Channel"), m_red));
    rootLayout->addWidget(createChannelGroup(QStringLiteral("Green Channel"), m_green));
    rootLayout->addWidget(createChannelGroup(QStringLiteral("Blue Channel"), m_blue));

    auto* edgeRow = new QFormLayout();
    edgeRow->setContentsMargins(2, 4, 2, 0);
    edgeRow->setSpacing(6);

    m_edgeModeCombo = new QComboBox(this);
    m_edgeModeCombo->addItem(QStringLiteral("Clamp (Repeat Edge)"),
                             static_cast<int>(ChromaticAberrationFilter::EdgeMode::Clamp));
    m_edgeModeCombo->addItem(QStringLiteral("Wrap (Tile)"),
                             static_cast<int>(ChromaticAberrationFilter::EdgeMode::Wrap));
    m_edgeModeCombo->addItem(QStringLiteral("Zero (Black)"),
                             static_cast<int>(ChromaticAberrationFilter::EdgeMode::Zero));
    connect(m_edgeModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() { notifyChanged(); });

    edgeRow->addRow(QStringLiteral("Edges:"), m_edgeModeCombo);
    rootLayout->addLayout(edgeRow);
    rootLayout->addStretch(1);
}

ChromaticAberrationFilter::Params ChromaticAberrationWidget::params() const {
    ChromaticAberrationFilter::Params p;
    p.redOffsetX = m_red.xSpin->value();
    p.redOffsetY = m_red.ySpin->value();
    p.greenOffsetX = m_green.xSpin->value();
    p.greenOffsetY = m_green.ySpin->value();
    p.blueOffsetX = m_blue.xSpin->value();
    p.blueOffsetY = m_blue.ySpin->value();
    p.edgeMode = static_cast<ChromaticAberrationFilter::EdgeMode>(
        m_edgeModeCombo->currentData().toInt());
    return p;
}

bool ChromaticAberrationWidget::isIdentity() const {
    return params().isIdentity();
}

void ChromaticAberrationWidget::reset() {
    resetSilently();
    emit parametersChanged();
}

void ChromaticAberrationWidget::resetSilently() {
    m_suppressSignals = true;

    auto resetChannel = [](ChannelControls& ch) {
        ch.xSlider->setValue(0);
        ch.xSpin->setValue(0);
        ch.ySlider->setValue(0);
        ch.ySpin->setValue(0);
    };

    resetChannel(m_red);
    resetChannel(m_green);
    resetChannel(m_blue);
    m_edgeModeCombo->setCurrentIndex(0);

    m_suppressSignals = false;
}

QGroupBox* ChromaticAberrationWidget::createChannelGroup(const QString& title,
                                                         ChannelControls& controls) {
    auto* group = new QGroupBox(title, this);
    auto* form = new QFormLayout(group);
    form->setContentsMargins(8, 6, 8, 6);
    form->setSpacing(4);

    auto addAxisRow = [&](const QString& label, QSlider*& slider, QSpinBox*& spin) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);

        slider = new QSlider(Qt::Horizontal, group);
        slider->setRange(kMinOffset, kMaxOffset);
        slider->setValue(0);

        spin = new QSpinBox(group);
        spin->setRange(kMinOffset, kMaxOffset);
        spin->setValue(0);
        spin->setSuffix(QStringLiteral(" px"));
        spin->setMinimumWidth(68);

        connect(slider, &QSlider::valueChanged, this, [this, spin](int val) {
            if (spin->value() != val) {
                const QSignalBlocker blocker(spin);
                spin->setValue(val);
            }
            notifyChanged();
        });

        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, slider](int val) {
            if (slider->value() != val) {
                const QSignalBlocker blocker(slider);
                slider->setValue(val);
            }
            notifyChanged();
        });

        row->addWidget(slider, 1);
        row->addWidget(spin);
        form->addRow(label, row);
    };

    addAxisRow(QStringLiteral("X:"), controls.xSlider, controls.xSpin);
    addAxisRow(QStringLiteral("Y:"), controls.ySlider, controls.ySpin);

    return group;
}

void ChromaticAberrationWidget::notifyChanged() {
    if (!m_suppressSignals) {
        emit parametersChanged();
    }
}
