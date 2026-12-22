#include "ui/panels/EffectsPanel.h"

#include "core/filters/ChromaticAberrationFilter.h"
#include "core/filters/DitheringFilter.h"
#include "core/filters/JpegDegradationFilter.h"
#include "core/filters/PixelSortingFilter.h"
#include "core/filters/PixelateFilter.h"
#include "core/filters/VhsFilter.h"
#include "ui/filters/ChromaticAberrationWidget.h"
#include "ui/filters/DitheringWidget.h"
#include "ui/filters/JpegDegradationWidget.h"
#include "ui/filters/PixelSortingWidget.h"
#include "ui/filters/PixelateWidget.h"
#include "ui/filters/VhsWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

EffectsPanel::EffectsPanel(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(8);

    m_selectorLabel = new QLabel(this);
    rootLayout->addWidget(m_selectorLabel);

    m_effectSelector = new QComboBox(this);
    m_effectSelector->addItem(QString());
    m_effectSelector->addItem(QString());
    m_effectSelector->addItem(QString());
    m_effectSelector->addItem(QString());
    m_effectSelector->addItem(QString());
    m_effectSelector->addItem(QString());
    rootLayout->addWidget(m_effectSelector);

    m_pagesStack = new QStackedWidget(this);

    m_chromaticWidget = new ChromaticAberrationWidget(m_pagesStack);
    connect(m_chromaticWidget, &ChromaticAberrationWidget::parametersChanged, this, [this]() {
        updateButtonStates();
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });

    m_pixelSortingWidget = new PixelSortingWidget(m_pagesStack);
    connect(m_pixelSortingWidget, &PixelSortingWidget::parametersChanged, this, [this]() {
        updateButtonStates();
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });

    m_ditheringWidget = new DitheringWidget(m_pagesStack);
    connect(m_ditheringWidget, &DitheringWidget::parametersChanged, this, [this]() {
        updateButtonStates();
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });

    m_vhsWidget = new VhsWidget(m_pagesStack);
    connect(m_vhsWidget, &VhsWidget::parametersChanged, this, [this]() {
        updateButtonStates();
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });

    m_jpegDegradationWidget = new JpegDegradationWidget(m_pagesStack);
    connect(m_jpegDegradationWidget, &JpegDegradationWidget::parametersChanged, this, [this]() {
        updateButtonStates();
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });

    m_pixelateWidget = new PixelateWidget(m_pagesStack);
    connect(m_pixelateWidget, &PixelateWidget::parametersChanged, this, [this]() {
        updateButtonStates();
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });

    m_pagesStack->addWidget(m_chromaticWidget);
    m_pagesStack->addWidget(m_pixelSortingWidget);
    m_pagesStack->addWidget(m_ditheringWidget);
    m_pagesStack->addWidget(m_vhsWidget);
    m_pagesStack->addWidget(m_jpegDegradationWidget);
    m_pagesStack->addWidget(m_pixelateWidget);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(m_pagesStack);
    rootLayout->addWidget(scrollArea, 1);

    m_livePreviewCheckBox = new QCheckBox(this);
    m_livePreviewCheckBox->setChecked(true);
    rootLayout->addWidget(m_livePreviewCheckBox);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(6);

    m_resetButton = new QPushButton(this);
    m_applyButton = new QPushButton(this);

    buttonLayout->addWidget(m_resetButton);
    buttonLayout->addWidget(m_applyButton);
    rootLayout->addLayout(buttonLayout);

    retranslateUi();

    connect(m_effectSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (index < 0) {
                    return;
                }
                m_pagesStack->setCurrentIndex(index);
                updateButtonStates();
                emit effectSelected(static_cast<EffectType>(index));
                if (!m_suppressSignals) {
                    emit previewChanged();
                }
            });

    connect(m_livePreviewCheckBox, &QCheckBox::toggled, this, [this]() {
        if (!m_suppressSignals) {
            emit previewChanged();
        }
    });

    connect(m_resetButton, &QPushButton::clicked, this, &EffectsPanel::resetCurrentEffect);
    connect(m_applyButton, &QPushButton::clicked, this, [this]() {
        if (m_documentLoaded && hasPendingChanges()) {
            emit applyRequested();
        }
    });

    setControlsEnabled(false);
}

void EffectsPanel::selectEffect(EffectType effect) {
    const int index = static_cast<int>(effect);
    if (index >= 0 && index < m_effectSelector->count()) {
        m_effectSelector->setCurrentIndex(index);
    }
}

EffectsPanel::EffectType EffectsPanel::currentEffect() const {
    return static_cast<EffectType>(m_effectSelector->currentIndex());
}

QString EffectsPanel::currentEffectName() const {
    return m_effectSelector->currentText();
}

bool EffectsPanel::isLivePreviewEnabled() const {
    return m_livePreviewCheckBox->isChecked();
}

void EffectsPanel::setLivePreviewEnabled(bool enabled) {
    m_livePreviewCheckBox->setChecked(enabled);
}

bool EffectsPanel::hasPendingChanges() const {
    switch (currentEffect()) {
        case EffectType::ChromaticAberration:
            return !m_chromaticWidget->isIdentity();
        case EffectType::PixelSorting:
            return !m_pixelSortingWidget->parameters().isIdentity();
        case EffectType::GrayscaleDithering:
            return true;
        case EffectType::Vhs:
            return !m_vhsWidget->parameters().isIdentity();
        case EffectType::JpegDegradation:
            return !m_jpegDegradationWidget->parameters().isIdentity();
        case EffectType::Pixelate:
            return !m_pixelateWidget->parameters().isIdentity();
    }
    return false;
}

ImageProcessor::FilterOperation EffectsPanel::createCurrentOperation() const {
    switch (currentEffect()) {
        case EffectType::ChromaticAberration: {
            const ChromaticAberrationFilter::Parameters parameters =
                m_chromaticWidget->parameters();
            return [parameters](const QImage& sourceImage) {
                return ChromaticAberrationFilter::apply(sourceImage, parameters);
            };
        }
        case EffectType::PixelSorting: {
            const PixelSortingFilter::Parameters parameters = m_pixelSortingWidget->parameters();
            return [parameters](const QImage& sourceImage) {
                return PixelSortingFilter::apply(sourceImage, parameters);
            };
        }
        case EffectType::GrayscaleDithering: {
            const DitheringFilter::Parameters parameters = m_ditheringWidget->parameters();
            return [parameters](const QImage& sourceImage) {
                return DitheringFilter::apply(sourceImage, parameters);
            };
        }
        case EffectType::Vhs: {
            const VhsFilter::Parameters parameters = m_vhsWidget->parameters();
            return [parameters](const QImage& sourceImage) {
                return VhsFilter::apply(sourceImage, parameters);
            };
        }
        case EffectType::JpegDegradation: {
            const JpegDegradationFilter::Parameters parameters =
                m_jpegDegradationWidget->parameters();
            return [parameters](const QImage& sourceImage) {
                return JpegDegradationFilter::apply(sourceImage, parameters);
            };
        }
        case EffectType::Pixelate: {
            const PixelateFilter::Parameters parameters = m_pixelateWidget->parameters();
            return [parameters](const QImage& sourceImage) {
                return PixelateFilter::apply(sourceImage, parameters);
            };
        }
    }
    return {};
}

RegionMask::ApplicationMode EffectsPanel::currentRegionMode() const {
    switch (currentEffect()) {
        case EffectType::ChromaticAberration:
        case EffectType::Vhs:
            return RegionMask::ApplicationMode::FullImageMask;
        case EffectType::PixelSorting:
        case EffectType::GrayscaleDithering:
        case EffectType::JpegDegradation:
        case EffectType::Pixelate:
            return RegionMask::ApplicationMode::CropAndPaste;
    }
    return RegionMask::ApplicationMode::CropAndPaste;
}

void EffectsPanel::resetCurrentEffect() {
    switch (currentEffect()) {
        case EffectType::ChromaticAberration:
            m_chromaticWidget->reset();
            break;
        case EffectType::PixelSorting:
            m_pixelSortingWidget->reset();
            break;
        case EffectType::GrayscaleDithering:
            m_ditheringWidget->reset();
            break;
        case EffectType::Vhs:
            m_vhsWidget->reset();
            break;
        case EffectType::JpegDegradation:
            m_jpegDegradationWidget->reset();
            break;
        case EffectType::Pixelate:
            m_pixelateWidget->reset();
            break;
    }
    updateButtonStates();
}

void EffectsPanel::resetAllEffectsSilently() {
    m_suppressSignals = true;
    m_chromaticWidget->resetSilently();
    m_pixelSortingWidget->resetSilently();
    m_ditheringWidget->resetSilently();
    m_vhsWidget->resetSilently();
    m_jpegDegradationWidget->resetSilently();
    m_pixelateWidget->resetSilently();
    m_suppressSignals = false;
    updateButtonStates();
}

void EffectsPanel::setControlsEnabled(bool enabled) {
    m_documentLoaded = enabled;
    m_effectSelector->setEnabled(enabled);
    m_pagesStack->setEnabled(enabled);
    updateButtonStates();
}

void EffectsPanel::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void EffectsPanel::retranslateUi() {
    m_selectorLabel->setText(tr("Effect:"));
    m_effectSelector->setItemText(0, tr("Chromatic Aberration"));
    m_effectSelector->setItemText(1, tr("Pixel Sorting"));
    m_effectSelector->setItemText(2, tr("Grayscale & Dithering"));
    m_effectSelector->setItemText(3, tr("VHS Effect"));
    m_effectSelector->setItemText(4, tr("JPEG Degradation"));
    m_effectSelector->setItemText(5, tr("Pixelate & Quantize"));
    m_livePreviewCheckBox->setText(tr("Live Preview"));
    m_resetButton->setText(tr("Reset"));
    m_applyButton->setText(tr("Apply"));
}

bool EffectsPanel::canResetCurrentEffect() const {
    switch (currentEffect()) {
        case EffectType::ChromaticAberration:
            return !m_chromaticWidget->isIdentity();
        case EffectType::PixelSorting:
            return !m_pixelSortingWidget->isDefault();
        case EffectType::GrayscaleDithering:
            return !m_ditheringWidget->isDefault();
        case EffectType::Vhs:
            return !m_vhsWidget->isDefault();
        case EffectType::JpegDegradation:
            return !m_jpegDegradationWidget->isDefault();
        case EffectType::Pixelate:
            return !m_pixelateWidget->isDefault();
    }
    return false;
}

void EffectsPanel::updateButtonStates() {
    const bool pending = m_documentLoaded && hasPendingChanges();

    m_livePreviewCheckBox->setEnabled(m_documentLoaded);
    m_resetButton->setEnabled(m_documentLoaded && canResetCurrentEffect());
    m_applyButton->setEnabled(pending);
}
