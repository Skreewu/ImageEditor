#include "ui/panels/EffectsPanel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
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
    m_pagesStack->addWidget(createEffectPlaceholderPage(
        QStringLiteral("Chromatic Aberration"),
        QStringLiteral("Per-channel R/G/B shift controls along X and Y axes will be added here.")));
    m_pagesStack->addWidget(createEffectPlaceholderPage(
        QStringLiteral("Pixel Sorting"),
        QStringLiteral("Brightness threshold and sorting direction controls will be added here.")));
    m_pagesStack->addWidget(createEffectPlaceholderPage(
        QStringLiteral("Grayscale & Dithering"),
        QStringLiteral("Grayscale conversion and error-diffusion dithering options will be added "
                       "here.")));
    m_pagesStack->addWidget(createEffectPlaceholderPage(
        QStringLiteral("VHS Effect"),
        QStringLiteral("Scanline offset and digital noise controls will be added here.")));
    rootLayout->addWidget(m_pagesStack, 1);

    m_livePreviewCheckBox = new QCheckBox(QStringLiteral("Live Preview"), this);
    m_livePreviewCheckBox->setChecked(true);
    m_livePreviewCheckBox->setEnabled(false);
    rootLayout->addWidget(m_livePreviewCheckBox);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(6);

    m_resetButton = new QPushButton(QStringLiteral("Reset"), this);
    m_applyButton = new QPushButton(QStringLiteral("Apply"), this);
    m_resetButton->setEnabled(false);
    m_applyButton->setEnabled(false);

    buttonLayout->addWidget(m_resetButton);
    buttonLayout->addWidget(m_applyButton);
    rootLayout->addLayout(buttonLayout);

    connect(m_effectSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (index < 0) {
                    return;
                }
                m_pagesStack->setCurrentIndex(index);
                emit effectSelected(static_cast<EffectType>(index));
            });

    connect(m_applyButton, &QPushButton::clicked, this,
            [this]() { emit applyRequested(currentEffect()); });
    connect(m_resetButton, &QPushButton::clicked, this, &EffectsPanel::resetRequested);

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

void EffectsPanel::setControlsEnabled(bool enabled) {
    m_effectSelector->setEnabled(enabled);
    m_pagesStack->setEnabled(enabled);
    // Live Preview, Apply and Reset stay disabled until filter algorithms are wired in Step 4.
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
