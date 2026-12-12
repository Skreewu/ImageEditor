#include "ui/curves/CurvesPanel.h"

#include "ui/curves/CurvesWidget.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QVBoxLayout>

CurvesPanel::CurvesPanel(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(8);

    auto* channelRow = new QHBoxLayout();
    m_channelLabel = new QLabel(this);
    channelRow->addWidget(m_channelLabel);

    m_channelSelector = new QComboBox(this);
    m_channelSelector->addItem(QString());
    m_channelSelector->addItem(QString());
    m_channelSelector->addItem(QString());
    m_channelSelector->addItem(QString());
    channelRow->addWidget(m_channelSelector, 1);
    rootLayout->addLayout(channelRow);

    m_curvesWidget = new CurvesWidget(this);
    m_curvesWidget->addChannel(QStringLiteral("RGB (Master)"), QColor(), QColor());
    m_curvesWidget->addChannel(QStringLiteral("Red"), QColor(), QColor());
    m_curvesWidget->addChannel(QStringLiteral("Green"), QColor(), QColor());
    m_curvesWidget->addChannel(QStringLiteral("Blue"), QColor(), QColor());
    applyChannelPalette();
    rootLayout->addWidget(m_curvesWidget);

    m_livePreviewCheckBox = new QCheckBox(this);
    m_livePreviewCheckBox->setChecked(true);
    rootLayout->addWidget(m_livePreviewCheckBox);

    auto* resetRow = new QHBoxLayout();
    resetRow->setSpacing(6);

    m_resetChannelButton = new QPushButton(this);
    m_resetAllButton = new QPushButton(this);
    resetRow->addWidget(m_resetChannelButton);
    resetRow->addWidget(m_resetAllButton);
    rootLayout->addLayout(resetRow);

    m_applyButton = new QPushButton(this);
    rootLayout->addWidget(m_applyButton);
    rootLayout->addStretch(1);

    retranslateUi();

    connect(m_channelSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &CurvesPanel::onChannelSelectorChanged);
    connect(m_curvesWidget, &CurvesWidget::curvesChanged, this, &CurvesPanel::onCurvesChanged);
    connect(m_livePreviewCheckBox, &QCheckBox::toggled, this, [this]() {
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });
    connect(m_resetChannelButton, &QPushButton::clicked, this,
            [this]() { m_curvesWidget->resetChannel(); });
    connect(m_resetAllButton, &QPushButton::clicked, this,
            [this]() { m_curvesWidget->resetAllCurves(); });
    connect(m_applyButton, &QPushButton::clicked, this, [this]() {
        if (m_documentLoaded && hasPendingChanges()) {
            emit applyRequested(currentLuts());
        }
    });

    setControlsEnabled(false);
}

CurvesWidget* CurvesPanel::curvesWidget() const {
    return m_curvesWidget;
}

CurvesProcessor::CurvesLuts CurvesPanel::currentLuts() const {
    return m_curvesWidget->allLuts();
}

bool CurvesPanel::isLivePreviewEnabled() const {
    return m_livePreviewCheckBox->isChecked();
}

void CurvesPanel::setLivePreviewEnabled(bool enabled) {
    m_livePreviewCheckBox->setChecked(enabled);
}

bool CurvesPanel::hasPendingChanges() const {
    return !m_curvesWidget->isAllIdentity();
}

void CurvesPanel::setHistograms(const CurvesProcessor::ImageHistograms& histograms) {
    m_curvesWidget->setHistograms(histograms);
}

void CurvesPanel::clearHistograms() {
    m_curvesWidget->clearHistograms();
}

void CurvesPanel::resetAllCurvesSilently() {
    m_suppressSignals = true;
    m_curvesWidget->resetAllCurves();
    m_suppressSignals = false;
    updateButtonStates();
}

void CurvesPanel::setControlsEnabled(bool enabled) {
    m_documentLoaded = enabled;
    m_channelSelector->setEnabled(enabled);
    m_curvesWidget->setEnabled(enabled);
    m_livePreviewCheckBox->setEnabled(enabled);
    updateButtonStates();
}

void CurvesPanel::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange ||
        event->type() == QEvent::ApplicationPaletteChange ||
        event->type() == QEvent::StyleChange) {
        applyChannelPalette();
    } else if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
}

void CurvesPanel::retranslateUi() {
    m_channelLabel->setText(tr("Channel:"));
    m_channelSelector->setItemText(0, tr("RGB (Master)"));
    m_channelSelector->setItemText(1, tr("Red"));
    m_channelSelector->setItemText(2, tr("Green"));
    m_channelSelector->setItemText(3, tr("Blue"));
    m_livePreviewCheckBox->setText(tr("Live Preview"));
    m_resetChannelButton->setText(tr("Reset Channel"));
    m_resetAllButton->setText(tr("Reset All"));
    m_applyButton->setText(tr("Apply Curves"));
}

void CurvesPanel::onCurvesChanged() {
    updateButtonStates();
    if (!m_suppressSignals) {
        emit previewChanged();
    }
}

void CurvesPanel::onChannelSelectorChanged(int index) {
    m_curvesWidget->setActiveChannel(index);
    updateButtonStates();
}

void CurvesPanel::applyChannelPalette() {
    if (!m_curvesWidget) {
        return;
    }

    const QPalette currentPalette = palette();
    const bool isDark = currentPalette.color(QPalette::Base).lightness() < 128;

    const QColor masterCurveColor = currentPalette.color(QPalette::Text);
    QColor masterHistogramColor = masterCurveColor;
    masterHistogramColor.setAlpha(isDark ? 65 : 55);

    const QColor redCurveColor = isDark ? QColor(239, 83, 80) : QColor(198, 40, 40);
    QColor redHistogramColor = redCurveColor;
    redHistogramColor.setAlpha(isDark ? 95 : 85);

    const QColor greenCurveColor = isDark ? QColor(102, 187, 106) : QColor(46, 125, 50);
    QColor greenHistogramColor = greenCurveColor;
    greenHistogramColor.setAlpha(isDark ? 95 : 85);

    const QColor blueCurveColor = isDark ? QColor(66, 165, 245) : QColor(21, 101, 192);
    QColor blueHistogramColor = blueCurveColor;
    blueHistogramColor.setAlpha(isDark ? 95 : 85);

    m_curvesWidget->setChannelColors(0, masterCurveColor, masterHistogramColor);
    m_curvesWidget->setChannelColors(1, redCurveColor, redHistogramColor);
    m_curvesWidget->setChannelColors(2, greenCurveColor, greenHistogramColor);
    m_curvesWidget->setChannelColors(3, blueCurveColor, blueHistogramColor);
}

void CurvesPanel::updateButtonStates() {
    const bool activeModified = m_documentLoaded && !m_curvesWidget->isChannelIdentity();
    const bool anyModified = m_documentLoaded && !m_curvesWidget->isAllIdentity();

    m_resetChannelButton->setEnabled(activeModified);
    m_resetAllButton->setEnabled(anyModified);
    m_applyButton->setEnabled(anyModified);
}
