#pragma once

#include "core/filters/ChromaticAberrationFilter.h"

#include <QWidget>

class QComboBox;
class QEvent;
class QGroupBox;
class QLabel;
class QSlider;
class QSpinBox;

class ChromaticAberrationWidget : public QWidget {
    Q_OBJECT

public:
    static constexpr int kMinOffset = -100;
    static constexpr int kMaxOffset = 100;

    /// @brief Constructs the parameter editor widget for Chromatic Aberration.
    explicit ChromaticAberrationWidget(QWidget* parent = nullptr);

    /// @brief Returns the currently configured chromatic aberration parameters.
    ChromaticAberrationFilter::Parameters parameters() const;

    /// @brief Returns whether all channel offsets are zero.
    bool isIdentity() const;

    /// @brief Resets all offsets to zero and edge mode to Clamp, emitting parametersChanged.
    void reset();

    /// @brief Resets all controls silently without emitting parametersChanged.
    void resetSilently();

signals:
    /// @brief Emitted whenever any channel offset or edge mode changes.
    void parametersChanged();

protected:
    /// @brief Retranslates labels and group titles when the application language changes.
    void changeEvent(QEvent* event) override;

private:
    struct ChannelControls {
        QGroupBox* groupBox = nullptr;
        QSlider* xSlider = nullptr;
        QSpinBox* xSpinBox = nullptr;
        QSlider* ySlider = nullptr;
        QSpinBox* ySpinBox = nullptr;
    };

    /// @brief Updates all translatable labels, combo items, and suffixes for the active language.
    void retranslateUi();

    /// @brief Builds a compact group box with synchronized X and Y offset sliders/spinboxes.
    QGroupBox* createChannelGroup(ChannelControls& controls);

    /// @brief Notifies listeners unless signal emission is currently suppressed.
    void notifyChanged();

    bool m_suppressSignals = false;
    ChannelControls m_redChannel;
    ChannelControls m_greenChannel;
    ChannelControls m_blueChannel;
    QLabel* m_edgeModeLabel = nullptr;
    QComboBox* m_edgeModeComboBox = nullptr;
};
