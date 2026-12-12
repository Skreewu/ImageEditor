#pragma once

#include "core/AppSettings.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QSlider;
class QSpinBox;

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    /// @brief Constructs the application settings dialog populated with currentSettings.
    explicit SettingsDialog(const AppSettings& currentSettings, QWidget* parent = nullptr);

    /// @brief Returns the settings configured in the dialog.
    AppSettings settings() const;

private:
    /// @brief Populates all dialog controls from the given settings structure.
    void applyToControls(const AppSettings& settings);

    /// @brief Resets all dialog controls to default application settings.
    void restoreDefaults();

    QSpinBox* m_undoHistoryLimitSpinBox = nullptr;
    QSlider* m_exportQualitySlider = nullptr;
    QSpinBox* m_exportQualitySpinBox = nullptr;
    QComboBox* m_curvesGridStepComboBox = nullptr;
    QComboBox* m_languageComboBox = nullptr;
    QCheckBox* m_fitImageOnOpenCheckBox = nullptr;
    QCheckBox* m_livePreviewByDefaultCheckBox = nullptr;
    QCheckBox* m_rememberWindowLayoutCheckBox = nullptr;
};
