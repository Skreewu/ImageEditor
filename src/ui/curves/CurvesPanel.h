#pragma once

#include "core/curves/CurvesProcessor.h"

#include <QWidget>

class CurvesWidget;
class QCheckBox;
class QComboBox;
class QEvent;
class QLabel;
class QPushButton;

class CurvesPanel : public QWidget {
    Q_OBJECT

public:
    /// @brief Constructs the Color Curves dock panel with channel controls and graph widget.
    explicit CurvesPanel(QWidget* parent = nullptr);

    /// @brief Returns the embedded interactive CurvesWidget instance.
    CurvesWidget* curvesWidget() const;

    /// @brief Returns the current Master/R/G/B LUTs configured in the panel.
    CurvesProcessor::CurvesLuts currentLuts() const;

    /// @brief Returns whether real-time preview is enabled.
    bool isLivePreviewEnabled() const;

    /// @brief Updates the Live Preview checkbox state.
    void setLivePreviewEnabled(bool enabled);

    /// @brief Returns whether any curve currently differs from linear identity.
    bool hasPendingChanges() const;

    /// @brief Updates the real image histograms displayed behind the curves.
    void setHistograms(const CurvesProcessor::ImageHistograms& histograms);

    /// @brief Clears all channel histograms.
    void clearHistograms();

    /// @brief Resets all channels silently without emitting preview/apply signals.
    void resetAllCurvesSilently();

    /// @brief Enables or disables panel controls based on document availability.
    void setControlsEnabled(bool enabled);

signals:
    /// @brief Emitted when curve LUTs or Live Preview toggle change.
    void previewChanged();

    /// @brief Emitted when the user clicks Apply to commit curves to the document.
    void applyRequested(const CurvesProcessor::CurvesLuts& luts);

protected:
    /// @brief Updates curve channel colors when the application palette changes.
    void changeEvent(QEvent* event) override;

private slots:
    /// @brief Updates button enabled states and notifies listeners on curve edits.
    void onCurvesChanged();

    /// @brief Switches the active editable channel in CurvesWidget.
    void onChannelSelectorChanged(int index);

private:
    /// @brief Updates all translatable labels, combo items, and buttons for the active language.
    void retranslateUi();

    /// @brief Applies application palette-aware colors to Master and RGB curve channels.
    void applyChannelPalette();

    /// @brief Refreshes Apply, Reset Channel, and Reset All button enabled states.
    void updateButtonStates();

    bool m_documentLoaded = false;
    bool m_suppressSignals = false;

    QLabel* m_channelLabel = nullptr;
    QComboBox* m_channelSelector = nullptr;
    CurvesWidget* m_curvesWidget = nullptr;
    QCheckBox* m_livePreviewCheckBox = nullptr;
    QPushButton* m_resetChannelButton = nullptr;
    QPushButton* m_resetAllButton = nullptr;
    QPushButton* m_applyButton = nullptr;
};
