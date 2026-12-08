#include "ui/panels/CurvesPanel.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

CurvesPanel::CurvesPanel(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(8);

    auto* channelRow = new QHBoxLayout();
    channelRow->addWidget(new QLabel(QStringLiteral("Channel:"), this));

    m_channelSelector = new QComboBox(this);
    m_channelSelector->addItem(QStringLiteral("RGB (Luminance)"));
    m_channelSelector->addItem(QStringLiteral("Red"));
    m_channelSelector->addItem(QStringLiteral("Green"));
    m_channelSelector->addItem(QStringLiteral("Blue"));
    channelRow->addWidget(m_channelSelector, 1);
    rootLayout->addLayout(channelRow);

    m_curveContainer = new QFrame(this);
    m_curveContainer->setFrameShape(QFrame::StyledPanel);
    m_curveContainer->setFrameShadow(QFrame::Sunken);
    m_curveContainer->setMinimumHeight(220);

    m_curveContainerLayout = new QVBoxLayout(m_curveContainer);
    m_curveContainerLayout->setContentsMargins(8, 8, 8, 8);

    auto* placeholderLabel = new QLabel(
        QStringLiteral("Color Curves Graph\n(widget will be integrated in Step 3)"),
        m_curveContainer);
    placeholderLabel->setAlignment(Qt::AlignCenter);
    placeholderLabel->setWordWrap(true);
    m_curveWidget = placeholderLabel;
    m_curveContainerLayout->addWidget(m_curveWidget);

    rootLayout->addWidget(m_curveContainer, 1);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(6);

    m_resetButton = new QPushButton(QStringLiteral("Reset"), this);
    m_applyButton = new QPushButton(QStringLiteral("Apply"), this);
    m_resetButton->setEnabled(false);
    m_applyButton->setEnabled(false);

    buttonLayout->addWidget(m_resetButton);
    buttonLayout->addWidget(m_applyButton);
    rootLayout->addLayout(buttonLayout);

    connect(m_channelSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &CurvesPanel::channelChanged);
    connect(m_applyButton, &QPushButton::clicked, this, &CurvesPanel::applyRequested);
    connect(m_resetButton, &QPushButton::clicked, this, &CurvesPanel::resetRequested);

    setControlsEnabled(false);
}

void CurvesPanel::setCurveWidget(QWidget* widget) {
    if (!widget || widget == m_curveWidget) {
        return;
    }

    if (m_curveWidget) {
        m_curveContainerLayout->removeWidget(m_curveWidget);
        m_curveWidget->deleteLater();
    }

    m_curveWidget = widget;
    m_curveWidget->setParent(m_curveContainer);
    m_curveContainerLayout->addWidget(m_curveWidget);
}

void CurvesPanel::setControlsEnabled(bool enabled) {
    m_channelSelector->setEnabled(enabled);
    m_curveContainer->setEnabled(enabled);
    // Apply and Reset remain disabled until the curves widget is integrated in Step 3.
}
