#pragma once

#include "core/ImageProcessor.h"
#include "core/RegionMask.h"

#include <QString>
#include <QWidget>

class ChromaticAberrationWidget;
class DitheringWidget;
class JpegDegradationWidget;
class PixelSortingWidget;
class PixelateWidget;
class VhsWidget;
class QCheckBox;
class QComboBox;
class QEvent;
class QLabel;
class QPushButton;
class QStackedWidget;

class EffectsPanel : public QWidget {
    Q_OBJECT

public:
    enum class EffectType {
        ChromaticAberration = 0,
        PixelSorting = 1,
        GrayscaleDithering = 2,
        Vhs = 3,
        JpegDegradation = 4,
        Pixelate = 5
    };

    /// @brief Constructs the algorithmic effects dock panel.
    explicit EffectsPanel(QWidget* parent = nullptr);

    /// @brief Selects the active effect page in the panel.
    void selectEffect(EffectType effect);

    /// @brief Returns the currently selected effect type.
    EffectType currentEffect() const;

    /// @brief Returns the display name of the currently selected effect (for undo history).
    QString currentEffectName() const;

    /// @brief Returns whether real-time preview is enabled for effects.
    bool isLivePreviewEnabled() const;

    /// @brief Updates the Live Preview checkbox state.
    void setLivePreviewEnabled(bool enabled);

    /// @brief Returns whether the selected effect has non-identity parameters ready to apply.
    bool hasPendingChanges() const;

    /// @brief Builds a filter operation capturing the currently selected effect parameters.
    ImageProcessor::FilterOperation createCurrentOperation() const;

    /// @brief Returns the region masking strategy best suited for the selected effect.
    RegionMask::ApplicationMode currentRegionMode() const;

    /// @brief Resets the currently selected effect parameters and notifies listeners.
    void resetCurrentEffect();

    /// @brief Resets all filter widgets silently without emitting preview signals.
    void resetAllEffectsSilently();

    /// @brief Enables or disables effect controls based on document availability.
    void setControlsEnabled(bool enabled);

signals:
    /// @brief Emitted when the user switches the selected effect.
    void effectSelected(EffectType effect);

    /// @brief Emitted when active filter parameters, selection, or Live Preview change.
    void previewChanged();

    /// @brief Emitted when the user clicks Apply to commit the active filter.
    void applyRequested();

protected:
    /// @brief Retranslates labels and buttons when the application language changes.
    void changeEvent(QEvent* event) override;

private:
    /// @brief Updates all translatable labels, combo items, and buttons for the active language.
    void retranslateUi();

    /// @brief Returns whether the active effect parameters differ from their default values.
    bool canResetCurrentEffect() const;

    /// @brief Updates Live Preview, Reset, and Apply control states.
    void updateButtonStates();

    bool m_documentLoaded = false;
    bool m_suppressSignals = false;

    QLabel* m_selectorLabel = nullptr;
    QComboBox* m_effectSelector = nullptr;
    QStackedWidget* m_pagesStack = nullptr;
    ChromaticAberrationWidget* m_chromaticWidget = nullptr;
    PixelSortingWidget* m_pixelSortingWidget = nullptr;
    DitheringWidget* m_ditheringWidget = nullptr;
    VhsWidget* m_vhsWidget = nullptr;
    JpegDegradationWidget* m_jpegDegradationWidget = nullptr;
    PixelateWidget* m_pixelateWidget = nullptr;
    QCheckBox* m_livePreviewCheckBox = nullptr;
    QPushButton* m_applyButton = nullptr;
    QPushButton* m_resetButton = nullptr;
};
