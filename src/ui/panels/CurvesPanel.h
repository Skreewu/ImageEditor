#pragma once

#include <QWidget>

class QComboBox;
class QFrame;
class QPushButton;
class QVBoxLayout;

class CurvesPanel : public QWidget {
    Q_OBJECT

public:
    /// @brief Constructs the color curves dock panel container.
    explicit CurvesPanel(QWidget* parent = nullptr);

    /// @brief Replaces the placeholder area with the actual curves graph widget.
    void setCurveWidget(QWidget* widget);

    /// @brief Enables or disables panel controls based on document availability.
    void setControlsEnabled(bool enabled);

signals:
    /// @brief Emitted when the selected curve channel changes.
    void channelChanged(int channelIndex);

    /// @brief Emitted when the user requests applying the curves adjustment.
    void applyRequested();

    /// @brief Emitted when the user requests resetting the curves adjustment.
    void resetRequested();

private:
    QComboBox* m_channelSelector = nullptr;
    QFrame* m_curveContainer = nullptr;
    QVBoxLayout* m_curveContainerLayout = nullptr;
    QWidget* m_curveWidget = nullptr;
    QPushButton* m_applyButton = nullptr;
    QPushButton* m_resetButton = nullptr;
};
