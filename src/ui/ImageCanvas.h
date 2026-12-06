#pragma once

#include <QImage>
#include <QWidget>

class QPaintEvent;

class ImageCanvas : public QWidget {
    Q_OBJECT

public:
    /// @brief Constructs the image canvas widget.
    explicit ImageCanvas(QWidget* parent = nullptr);

    /// @brief Sets the image displayed on the canvas.
    void setImage(const QImage& image);

    /// @brief Sets the zoom scale factor for the displayed image.
    void setZoomFactor(double zoomFactor);

    /// @brief Returns the current zoom scale factor.
    double zoomFactor() const;

protected:
    /// @brief Renders the image and empty-state background onto the widget.
    void paintEvent(QPaintEvent* event) override;

private:
    QImage m_image;
    double m_zoomFactor = 1.0;
};
