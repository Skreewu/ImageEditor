#pragma once

#include "core/filters/VhsFilter.h"

#include <QWidget>

class QEvent;
class QGroupBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

class VhsWidget : public QWidget {
    Q_OBJECT

public:
    static constexpr int kMinLineShift = 0;
    static constexpr int kMaxLineShift = 60;
    static constexpr int kMinPercent = 0;
    static constexpr int kMaxPercent = 100;
    static constexpr int kMinColorBleed = 0;
    static constexpr int kMaxColorBleed = 20;
    static constexpr int kMinSeed = 0;
    static constexpr int kMaxSeed = 9999;

    /// @brief Constructs the parameter editor widget for the VHS Effect.
    explicit VhsWidget(QWidget* parent = nullptr);

    /// @brief Returns the currently configured VHS effect parameters.
    VhsFilter::Parameters parameters() const;

    /// @brief Returns whether current parameters match the default configuration.
    bool isDefault() const;

    /// @brief Resets all controls to defaults and emits parametersChanged.
    void reset();

    /// @brief Resets all controls silently without emitting parametersChanged.
    void resetSilently();

signals:
    /// @brief Emitted whenever any VHS parameter or seed changes.
    void parametersChanged();

protected:
    /// @brief Retranslates labels, group title, and buttons when the application language changes.
    void changeEvent(QEvent* event) override;

private:
    /// @brief Updates all translatable labels, suffixes, and button texts.
    void retranslateUi();

    /// @brief Picks a new random seed and notifies listeners.
    void randomizeSeed();

    /// @brief Emits parametersChanged unless signal emission is suppressed.
    void notifyChanged();

    bool m_suppressSignals = false;
    QGroupBox* m_groupBox = nullptr;
    QLabel* m_lineShiftLabel = nullptr;
    QLabel* m_noiseLabel = nullptr;
    QLabel* m_scanlineLabel = nullptr;
    QLabel* m_colorBleedLabel = nullptr;
    QLabel* m_seedLabel = nullptr;
    QSlider* m_lineShiftSlider = nullptr;
    QSpinBox* m_lineShiftSpinBox = nullptr;
    QSlider* m_noiseSlider = nullptr;
    QSpinBox* m_noiseSpinBox = nullptr;
    QSlider* m_scanlineSlider = nullptr;
    QSpinBox* m_scanlineSpinBox = nullptr;
    QSlider* m_colorBleedSlider = nullptr;
    QSpinBox* m_colorBleedSpinBox = nullptr;
    QSpinBox* m_seedSpinBox = nullptr;
    QPushButton* m_randomizeSeedButton = nullptr;
};
