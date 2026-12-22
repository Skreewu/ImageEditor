#pragma once

#include "core/filters/PixelateFilter.h"

#include <QWidget>

class QComboBox;
class QEvent;
class QGroupBox;
class QLabel;
class QSlider;
class QSpinBox;

class PixelateWidget : public QWidget {
    Q_OBJECT

public:
    /// @brief Constructs the parameter editor widget for Pixelate & Quantize.
    explicit PixelateWidget(QWidget* parent = nullptr);

    /// @brief Returns the currently configured pixelate and quantization parameters.
    PixelateFilter::Parameters parameters() const;

    /// @brief Returns whether current parameters match the default configuration.
    bool isDefault() const;

    /// @brief Resets all controls to defaults and emits parametersChanged.
    void reset();

    /// @brief Resets all controls silently without emitting parametersChanged.
    void resetSilently();

signals:
    /// @brief Emitted whenever any pixelation or palette parameter changes.
    void parametersChanged();

protected:
    /// @brief Retranslates labels, group title, and combo items on language change.
    void changeEvent(QEvent* event) override;

private:
    /// @brief Updates all translatable texts for the active language.
    void retranslateUi();

    /// @brief Enables or disables the color levels control based on the selected palette mode.
    void updatePaletteControlsState();

    /// @brief Emits parametersChanged unless signal emission is suppressed.
    void notifyChanged();

    bool m_suppressSignals = false;
    QGroupBox* m_groupBox = nullptr;
    QLabel* m_blockSizeLabel = nullptr;
    QLabel* m_samplingLabel = nullptr;
    QLabel* m_paletteLabel = nullptr;
    QLabel* m_colorLevelsLabel = nullptr;
    QSlider* m_blockSizeSlider = nullptr;
    QSpinBox* m_blockSizeSpinBox = nullptr;
    QComboBox* m_samplingComboBox = nullptr;
    QComboBox* m_paletteComboBox = nullptr;
    QSlider* m_colorLevelsSlider = nullptr;
    QSpinBox* m_colorLevelsSpinBox = nullptr;
};
