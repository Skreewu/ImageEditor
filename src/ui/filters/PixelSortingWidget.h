#pragma once

#include "core/filters/PixelSortingFilter.h"

#include <QWidget>

class QComboBox;
class QEvent;
class QGroupBox;
class QLabel;
class QSlider;
class QSpinBox;

class PixelSortingWidget : public QWidget {
    Q_OBJECT

public:
    static constexpr int kMinThreshold = 0;
    static constexpr int kMaxThreshold = 255;

    /// @brief Constructs the parameter editor widget for Pixel Sorting.
    explicit PixelSortingWidget(QWidget* parent = nullptr);

    /// @brief Returns the currently configured pixel sorting parameters.
    PixelSortingFilter::Parameters parameters() const;

    /// @brief Returns whether current parameters match the default configuration.
    bool isDefault() const;

    /// @brief Resets all controls to defaults and emits parametersChanged.
    void reset();

    /// @brief Resets all controls silently without emitting parametersChanged.
    void resetSilently();

signals:
    /// @brief Emitted whenever any threshold or sorting option changes.
    void parametersChanged();

protected:
    /// @brief Retranslates labels and combo items when the application language changes.
    void changeEvent(QEvent* event) override;

private:
    /// @brief Updates all translatable labels, group titles, and combo items.
    void retranslateUi();

    /// @brief Keeps high threshold >= low threshold and notifies listeners.
    void onLowThresholdChanged(int value);

    /// @brief Keeps low threshold <= high threshold and notifies listeners.
    void onHighThresholdChanged(int value);

    /// @brief Emits parametersChanged unless signal emission is suppressed.
    void notifyChanged();

    bool m_suppressSignals = false;
    QGroupBox* m_thresholdGroup = nullptr;
    QLabel* m_lowThresholdLabel = nullptr;
    QLabel* m_highThresholdLabel = nullptr;
    QGroupBox* m_optionsGroup = nullptr;
    QLabel* m_directionLabel = nullptr;
    QLabel* m_sortOrderLabel = nullptr;
    QLabel* m_sortMetricLabel = nullptr;
    QSlider* m_lowThresholdSlider = nullptr;
    QSpinBox* m_lowThresholdSpinBox = nullptr;
    QSlider* m_highThresholdSlider = nullptr;
    QSpinBox* m_highThresholdSpinBox = nullptr;
    QComboBox* m_directionComboBox = nullptr;
    QComboBox* m_sortOrderComboBox = nullptr;
    QComboBox* m_sortMetricComboBox = nullptr;
};
