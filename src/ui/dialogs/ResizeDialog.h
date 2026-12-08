#pragma once

#include <QDialog>
#include <QSize>
#include <Qt>

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;

class ResizeDialog : public QDialog {
    Q_OBJECT

public:
    static constexpr int kMinDimension = 1;
    static constexpr int kMaxDimension = 16384;

    /// @brief Constructs the resize dialog initialized with the current image size.
    explicit ResizeDialog(const QSize& currentSize, QWidget* parent = nullptr);

    /// @brief Returns the target image size chosen by the user.
    QSize targetSize() const;

    /// @brief Returns the selected interpolation mode for scaling.
    Qt::TransformationMode transformationMode() const;

private slots:
    /// @brief Synchronizes height when width changes and aspect ratio lock is enabled.
    void onWidthChanged(int newWidth);

    /// @brief Synchronizes width when height changes and aspect ratio lock is enabled.
    void onHeightChanged(int newHeight);

    /// @brief Re-applies the original aspect ratio when the lock checkbox is enabled.
    void onKeepAspectToggled(bool checked);

private:
    /// @brief Refreshes the scale percentage summary label.
    void updateScaleSummary();

    QSize m_originalSize;
    double m_aspectRatio = 1.0;

    QSpinBox* m_widthSpinBox = nullptr;
    QSpinBox* m_heightSpinBox = nullptr;
    QCheckBox* m_keepAspectCheckBox = nullptr;
    QComboBox* m_interpolationComboBox = nullptr;
    QLabel* m_scaleSummaryLabel = nullptr;
};
