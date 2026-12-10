#include "ui/panels/EffectsPanel.h"

#include "core/filters/ChromaticAberrationFilter.h"
#include "core/filters/DitheringFilter.h"
#include "core/filters/PixelSortingFilter.h"
#include "ui/filters/ChromaticAberrationWidget.h"
#include "ui/filters/DitheringWidget.h"
#include "ui/filters/PixelSortingWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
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

    auto* selectorLabel = new QLabel(QStringLiteral("Effect:"), this);
    rootLayout->addWidget(selectorLabel);

    m_effectSelector = new QComboBox(this);
    m_effectSelector->addItem(QStringLiteral("Chromatic Aberration"));
    m_effectSelector->addItem(QStringLiteral("Pixel Sorting"));
    m_effectSelector->addItem(QStringLiteral("Grayscale & Dithering"));
    m_effectSelector->addItem(QStringLiteral("VHS Effect"));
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

    m_pagesStack->addWidget(m_chromaticWidget);
    m_pagesStack->addWidget(m_pixelSortingWidget);
    m_pagesStack->addWidget(m_ditheringWidget);
    m_pagesStack->addWidget(createEffectPlaceholderPage(
        QStringLiteral("VHS Effect"),
        QStringLiteral("Scanline offset and digital noise controls will be added in Step 4.4.")));

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(m_pagesStack);
    rootLayout->addWidget(scrollArea, 1);

    m_livePreviewCheckBox = new QCheckBox(QStringLiteral("Live Preview"), this);
    m_livePreviewCheckBox->setChecked(true);
    rootLayout->addWidget(m_livePreviewCheckBox);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(6);

    m_resetButton = new QPushButton(QStringLiteral("Reset"), this);
    m_applyButton = new QPushButton(QStringLiteral("Apply"), this);

    buttonLayout->addWidget(m_resetButton);
    buttonLayout->addWidget(m_applyButton);
    rootLayout->addLayout(buttonLayout);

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

bool EffectsPanel::hasPendingChanges() const {
    switch (currentEffect()) {
        case EffectType::ChromaticAberration:
            return !m_chromaticWidget->isIdentity();
        case EffectType::PixelSorting:
            return !m_pixelSortingWidget->parameters().isIdentity();
        case EffectType::GrayscaleDithering:
            return true;
        case EffectType::Vhs:
            return false;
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
        case EffectType::Vhs:
            return {};
    }
    return {};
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
            break;
    }
    updateButtonStates();
}

void EffectsPanel::resetAllEffectsSilently() {
    m_suppressSignals = true;
    m_chromaticWidget->resetSilently();
    m_pixelSortingWidget->resetSilently();
    m_ditheringWidget->resetSilently();
    m_suppressSignals = false;
    updateButtonStates();
}

void EffectsPanel::setControlsEnabled(bool enabled) {
    m_documentLoaded = enabled;
    m_effectSelector->setEnabled(enabled);
    m_pagesStack->setEnabled(enabled);
    updateButtonStates();
}

QWidget* EffectsPanel::createEffectPlaceholderPage(const QString& title,
                                                   const QString& description) {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    auto* groupBox = new QGroupBox(title + QStringLiteral(" Parameters"), page);
    auto* groupLayout = new QVBoxLayout(groupBox);

    auto* infoLabel = new QLabel(description, groupBox);
    infoLabel->setWordWrap(true);
    infoLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    groupLayout->addWidget(infoLabel);
    groupLayout->addStretch();

    layout->addWidget(groupBox);
    return page;
}

bool EffectsPanel::isCurrentEffectImplemented() const {
    const EffectType effect = currentEffect();
    return effect == EffectType::ChromaticAberration || effect == EffectType::PixelSorting ||
           effect == EffectType::GrayscaleDithering;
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
            return false;
    }
    return false;
}

void EffectsPanel::updateButtonStates() {
    const bool implemented = m_documentLoaded && isCurrentEffectImplemented();
    const bool pending = implemented && hasPendingChanges();

    m_livePreviewCheckBox->setEnabled(implemented);
    m_resetButton->setEnabled(implemented && canResetCurrentEffect());
    m_applyButton->setEnabled(pending);
}
