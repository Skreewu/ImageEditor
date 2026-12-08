#pragma once

#include <QWidget>

class QCheckBox;
class QComboBox;
class QPushButton;
class QStackedWidget;

class EffectsPanel : public QWidget {
    Q_OBJECT

public:
    enum class EffectType {
        ChromaticAberration = 0,
        PixelSorting = 1,
        GrayscaleDithering = 2,
        Vhs = 3
    };

    /// @brief Constructs the algorithmic effects dock panel.
    explicit EffectsPanel(QWidget* parent = nullptr);

    /// @brief Selects the active effect page in the panel.
    void selectEffect(EffectType effect);

    /// @brief Returns the currently selected effect type.
    EffectType currentEffect() const;

    /// @brief Enables or disables effect controls based on document availability.
    void setControlsEnabled(bool enabled);

signals:
    /// @brief Emitted when the user switches the selected effect.
    void effectSelected(EffectType effect);

    /// @brief Emitted when the user requests applying the current effect.
    void applyRequested(EffectType effect);

    /// @brief Emitted when the user requests resetting current effect parameters.
    void resetRequested();

private:
    /// @brief Creates a placeholder page for an effect to be implemented in Step 4.
    QWidget* createEffectPlaceholderPage(const QString& title, const QString& description);

    QComboBox* m_effectSelector = nullptr;
    QStackedWidget* m_pagesStack = nullptr;
    QCheckBox* m_livePreviewCheckBox = nullptr;
    QPushButton* m_applyButton = nullptr;
    QPushButton* m_resetButton = nullptr;
};
