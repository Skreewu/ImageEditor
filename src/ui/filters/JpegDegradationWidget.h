#pragma once

#include "core/filters/JpegDegradationFilter.h"

#include <QWidget>

class QEvent;
class QGroupBox;
class QLabel;
class QSlider;
class QSpinBox;

class JpegDegradationWidget : public QWidget {
    Q_OBJECT

public:
    /// @brief Constructs the parameter editor widget for JPEG Degradation.
    explicit JpegDegradationWidget(QWidget* parent = nullptr);

    /// @brief Returns the currently configured JPEG degradation parameters.
    JpegDegradationFilter::Parameters parameters() const;

    /// @brief Returns whether current parameters match the default configuration.
    bool isDefault() const;

    /// @brief Resets all controls to defaults and emits parametersChanged.
    void reset();

    /// @brief Resets all controls silently without emitting parametersChanged.
    void resetSilently();

signals:
    /// @brief Emitted whenever any JPEG degradation parameter changes.
    void parametersChanged();

protected:
    /// @brief Retranslates labels and group title when the application language changes.
    void changeEvent(QEvent* event) override;

private:
    /// @brief Updates all translatable labels and group title for the active language.
    void retranslateUi();

    /// @brief Emits parametersChanged unless signal emission is suppressed.
    void notifyChanged();

    bool m_suppressSignals = false;
    QGroupBox* m_groupBox = nullptr;
    QLabel* m_qualityLabel = nullptr;
    QLabel* m_passesLabel = nullptr;
    QLabel* m_resolutionScaleLabel = nullptr;
    QLabel* m_overcookLabel = nullptr;
    QSlider* m_qualitySlider = nullptr;
    QSpinBox* m_qualitySpinBox = nullptr;
    QSlider* m_passesSlider = nullptr;
    QSpinBox* m_passesSpinBox = nullptr;
    QSlider* m_resolutionScaleSlider = nullptr;
    QSpinBox* m_resolutionScaleSpinBox = nullptr;
    QSlider* m_overcookSlider = nullptr;
    QSpinBox* m_overcookSpinBox = nullptr;
};
