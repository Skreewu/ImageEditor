#pragma once

#include <QBrush>
#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QWidget>

class QEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QWheelEvent;

class ImageCanvas : public QWidget {
    Q_OBJECT

public:
    enum class ToolMode { Pan, Crop };

    static constexpr double kMinZoom = 0.05;
    static constexpr double kMaxZoom = 16.0;
    static constexpr double kZoomStep = 1.25;

    /// @brief Constructs the interactive image canvas widget.
    explicit ImageCanvas(QWidget* parent = nullptr);

    /// @brief Sets the image displayed on the canvas.
    void setImage(const QImage& image);

    /// @brief Sets the zoom scale factor centered on the viewport.
    void setZoomFactor(double zoomFactor);

    /// @brief Returns the current zoom scale factor.
    double zoomFactor() const;

    /// @brief Increases the zoom level by one step.
    void zoomIn();

    /// @brief Decreases the zoom level by one step.
    void zoomOut();

    /// @brief Resets zoom to 100% and centers the image.
    void resetZoom();

    /// @brief Scales and centers the image to fit within the canvas viewport.
    void fitToWindow();

    /// @brief Switches the active canvas interaction mode (Pan or Crop).
    void setToolMode(ToolMode mode);

    /// @brief Returns the current active canvas interaction mode.
    ToolMode toolMode() const;

    /// @brief Sets the crop aspect ratio (width / height); values <= 0 allow free cropping.
    void setCropAspectRatio(double aspectRatio);

    /// @brief Returns the active crop aspect ratio (<= 0 means free aspect).
    double cropAspectRatio() const;

    /// @brief Returns whether a non-empty crop rectangle is currently selected.
    bool hasCropSelection() const;

    /// @brief Returns the active crop rectangle in image pixel coordinates.
    QRect cropRect() const;

    /// @brief Emits cropRequested for the current valid selection and clears the overlay.
    void confirmCrop();

    /// @brief Clears any active crop selection.
    void cancelCrop();

signals:
    /// @brief Emitted whenever the canvas zoom factor changes.
    void zoomChanged(double zoomFactor);

    /// @brief Emitted whenever the interactive crop rectangle changes or is cleared.
    void cropSelectionChanged(const QRect& cropRect);

    /// @brief Emitted when the user confirms cropping to the specified image rectangle.
    void cropRequested(const QRect& cropRect);

    /// @brief Emitted as the cursor moves over the canvas to report image pixel coordinates.
    void cursorImagePositionChanged(const QPoint& imagePos, bool insideImage);

protected:
    /// @brief Renders the background, checkerboard, image, and optional crop overlay.
    void paintEvent(QPaintEvent* event) override;

    /// @brief Handles mouse wheel zooming toward the cursor position.
    void wheelEvent(QWheelEvent* event) override;

    /// @brief Initiates panning or crop selection/handle dragging.
    void mousePressEvent(QMouseEvent* event) override;

    /// @brief Updates pan offset, crop geometry, cursor shape, and pixel readout.
    void mouseMoveEvent(QMouseEvent* event) override;

    /// @brief Finalizes panning or crop handle dragging.
    void mouseReleaseEvent(QMouseEvent* event) override;

    /// @brief Confirms an active crop when double-clicking inside the selection.
    void mouseDoubleClickEvent(QMouseEvent* event) override;

    /// @brief Handles Space for temporary pan, Enter to confirm crop, and Escape to cancel.
    void keyPressEvent(QKeyEvent* event) override;

    /// @brief Releases temporary Space-pan mode.
    void keyReleaseEvent(QKeyEvent* event) override;

    /// @brief Clears cursor coordinate readout when leaving the widget.
    void leaveEvent(QEvent* event) override;

private:
    enum class CropDragMode {
        None,
        Creating,
        Moving,
        TopLeft,
        Top,
        TopRight,
        Right,
        BottomRight,
        Bottom,
        BottomLeft,
        Left
    };

    /// @brief Builds the tiled checkerboard brush used behind transparent images.
    static QBrush createCheckerboardBrush();

    /// @brief Computes the bounding rectangle of the image in widget coordinates.
    QRectF imageRectInWidget() const;

    /// @brief Maps a widget position into continuous image pixel coordinates.
    QPointF widgetToImage(const QPointF& widgetPos) const;

    /// @brief Maps continuous image coordinates into widget coordinates.
    QPointF imageToWidget(const QPointF& imagePos) const;

    /// @brief Changes the zoom factor while keeping anchorWidgetPos stationary on screen.
    void zoomAt(double newZoom, const QPointF& anchorWidgetPos);

    /// @brief Paints the darkened crop mask, rule-of-thirds grid, border, and resize handles.
    void paintCropOverlay(QPainter& painter, const QRectF& imageWidgetRect) const;

    /// @brief Determines which crop handle or region lies under widgetPos.
    CropDragMode hitTestCropHandle(const QPointF& widgetPos) const;

    /// @brief Computes the cursor shape matching a crop handle or current tool mode.
    void updateHoverCursor(const QPointF& widgetPos);

    /// @brief Computes a clamped crop rectangle from an anchor corner and dragged point.
    QRect computeCornerCropRect(const QPointF& anchor, const QPointF& current) const;

    /// @brief Updates m_cropRect during an active crop drag operation.
    void updateCropDrag(const QPointF& imagePos);

    /// @brief Reshapes or initializes m_cropRect to match a fixed aspect ratio.
    void applyAspectRatioToSelection();

    /// @brief Updates m_cropRect and emits cropSelectionChanged if it changed.
    void setCropRectInternal(const QRect& rect);

    QImage m_image;
    QBrush m_checkerBrush;
    double m_zoomFactor = 1.0;
    QPointF m_panOffset;

    ToolMode m_toolMode = ToolMode::Pan;
    bool m_isPanning = false;
    bool m_spacePressed = false;
    QPointF m_lastMousePos;

    double m_cropAspectRatio = 0.0;
    QRect m_cropRect;
    CropDragMode m_cropDragMode = CropDragMode::None;
    QPointF m_cropAnchor;
    QPointF m_cropDragStartImagePos;
    QRect m_cropStartRect;
};
