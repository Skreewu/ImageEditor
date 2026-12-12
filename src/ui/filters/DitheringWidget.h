#pragma once

#include "core/filters/DitheringFilter.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QEvent;
class QGroupBox;
class QLabel;
class QSlider;
class QSpinBox;

class DitheringWidget : public QWidget {
    Q_OBJECT

public:
    static constexpr int kMinLevels = 2;
    static constexpr int kMaxLevels = 16;
    static constexpr int kMinStrength = 0;
    static constexpr int kMaxStrength = 100;

    /// @brief Constructs the parameter editor widget for Grayscale & Dithering.
    explicit DitheringWidget(QWidget* parent = nullptr);

    /// @brief Returns the currently configured dithering parameters.
    DitheringFilter::Parameters parameters() const;

    /// @brief Returns whether current parameters match the default configuration.
    bool isDefault() const;

    /// @brief Resets all controls to defaults and emits parametersChanged.
    void reset();

    /// @brief Resets all controls silently without emitting parametersChanged.
    void resetSilently();

signals:
    /// @brief Emitted whenever any dithering parameter changes.
    void parametersChanged();

protected:
    /// @brief Retranslates labels and combo items when the application language changes.
    void changeEvent(QEvent* event) override;

private:
    /// @brief Updates all translatable labels, group title, and combo items.
    void retranslateUi();

    /// @brief Updates enabled states of error-diffusion controls based on selected algorithm.
    void updateDiffusionControlsState();

    /// @brief Emits parametersChanged unless signal emission is suppressed.
    void notifyChanged();

    bool m_suppressSignals = false;
    QGroupBox* m_optionsGroup = nullptr;
    QLabel* m_modeLabel = nullptr;
    QLabel* m_levelsLabel = nullptr;
    QLabel* m_strengthLabel = nullptr;
    QComboBox* m_algorithmComboBox = nullptr;
    QSlider* m_levelsSlider = nullptr;
    QSpinBox* m_levelsSpinBox = nullptr;
    QSlider* m_strengthSlider = nullptr;
    QSpinBox* m_strengthSpinBox = nullptr;
    QCheckBox* m_serpentineCheckBox = nullptr;
};
