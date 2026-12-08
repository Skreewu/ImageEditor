#pragma once

#include "core/filters/ChromaticAberrationFilter.h"

#include <QWidget>

class QComboBox;
class QGroupBox;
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

private:
    struct ChannelControls {
        QSlider* xSlider = nullptr;
        QSpinBox* xSpinBox = nullptr;
        QSlider* ySlider = nullptr;
        QSpinBox* ySpinBox = nullptr;
    };

    /// @brief Builds a compact group box with synchronized X and Y offset sliders/spinboxes.
    QGroupBox* createChannelGroup(const QString& title, ChannelControls& controls);

    /// @brief Notifies listeners unless signal emission is currently suppressed.
    void notifyChanged();

    bool m_suppressSignals = false;
    ChannelControls m_redChannel;
    ChannelControls m_greenChannel;
    ChannelControls m_blueChannel;
    QComboBox* m_edgeModeComboBox = nullptr;
};
