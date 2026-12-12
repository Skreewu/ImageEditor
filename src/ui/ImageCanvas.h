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
    enum class ToolMode { Pan, Select, Crop };
    enum class CompareMode { SplitView = 0, OriginalOnly = 1 };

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

    /// @brief Switches the active canvas interaction mode (Pan, Select, or Crop).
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

    /// @brief Returns whether a filter region selection is currently active.
    bool hasFilterSelection() const;

    /// @brief Returns the active filter region rectangle in image pixel coordinates.
    QRect filterSelectionRect() const;

    /// @brief Sets whether the active filter region selection is inverted.
    void setFilterSelectionInverted(bool inverted);

    /// @brief Returns whether the active filter region selection is inverted.
    bool isFilterSelectionInverted() const;

    /// @brief Clears the active filter region selection and resets inversion.
    void clearFilterSelection();

    /// @brief Sets the unmodified original image used for before/after comparison.
    void setCompareImage(const QImage& originalImage);

    /// @brief Enables or disables comparison overlay rendering.
    void setCompareEnabled(bool enabled);

    /// @brief Returns whether comparison mode is currently enabled.
    bool isCompareEnabled() const;

    /// @brief Switches between Split View and Original Only comparison modes.
    void setCompareMode(CompareMode mode);

    /// @brief Returns the active comparison mode.
    CompareMode compareMode() const;

    /// @brief Sets the horizontal split divider position in [0.0, 1.0].
    void setCompareSplitPosition(double ratio);

    /// @brief Returns whether split comparison is active for the current image sizes.
    bool canUseSplitCompare() const;

signals:
    /// @brief Emitted whenever the canvas zoom factor changes.
    void zoomChanged(double zoomFactor);

    /// @brief Emitted whenever the interactive crop rectangle changes or is cleared.
    void cropSelectionChanged(const QRect& cropRect);

    /// @brief Emitted when the user confirms cropping to the specified image rectangle.
    void cropRequested(const QRect& cropRect);

    /// @brief Emitted whenever the filter region selection changes, is inverted, or is cleared.
    void filterSelectionChanged(const QRect& selectionRect, bool inverted);

    /// @brief Emitted as the cursor moves over the canvas to report image pixel coordinates.
    void cursorImagePositionChanged(const QPoint& imagePos, bool insideImage);

protected:
    /// @brief Renders the background, checkerboard, image, and optional selection/crop overlays.
    void paintEvent(QPaintEvent* event) override;

    /// @brief Handles mouse wheel zooming toward the cursor position.
    void wheelEvent(QWheelEvent* event) override;

    /// @brief Initiates panning, filter region selection, or crop dragging.
    void mousePressEvent(QMouseEvent* event) override;

    /// @brief Updates pan offset, selection/crop geometry, cursor shape, and pixel readout.
    void mouseMoveEvent(QMouseEvent* event) override;

    /// @brief Finalizes panning or interactive rectangle dragging.
    void mouseReleaseEvent(QMouseEvent* event) override;

    /// @brief Confirms an active crop when double-clicking inside the crop selection.
    void mouseDoubleClickEvent(QMouseEvent* event) override;

    /// @brief Handles Space for temporary pan, Enter to confirm crop, and Escape to clear.
    void keyPressEvent(QKeyEvent* event) override;

    /// @brief Releases temporary Space-pan mode.
    void keyReleaseEvent(QKeyEvent* event) override;

    /// @brief Clears cursor coordinate readout when leaving the widget.
    void leaveEvent(QEvent* event) override;

    /// @brief Repaints translated canvas badges and placeholders on language change.
    void changeEvent(QEvent* event) override;

private:
    enum class RectDragMode {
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

    /// @brief Paints the filter region selection dashed outline and optional resize handles.
    void paintFilterSelectionOverlay(QPainter& painter, const QRectF& imageWidgetRect) const;

    /// @brief Paints the split-view divider, handle, and corner comparison badges.
    void paintCompareOverlay(QPainter& painter, const QRectF& imageWidgetRect,
                             bool splitActive) const;

    /// @brief Paints a compact semi-transparent corner badge label.
    static void paintBadge(QPainter& painter, const QPointF& topLeft, const QString& text);

    /// @brief Returns whether widgetPos lies on the interactive split comparison divider.
    bool isOverCompareDivider(const QPointF& widgetPos) const;

    /// @brief Computes an aspect-preserving fitted rectangle inside the widget for an image size.
    QRectF fittedRectInWidget(const QSize& imageSize) const;

    /// @brief Paints the 8 square resize handles around a widget-space rectangle.
    void paintResizeHandles(QPainter& painter, const QRectF& targetWidgetRect,
                            const QColor& borderColor) const;

    /// @brief Determines which handle or interior region of targetRect lies under widgetPos.
    RectDragMode hitTestRectHandle(const QRect& targetRect, const QPointF& widgetPos) const;

    /// @brief Updates the cursor shape matching an active handle or current tool mode.
    void updateHoverCursor(const QPointF& widgetPos);

    /// @brief Computes a clamped rectangle from an anchor corner, dragged point, and aspect ratio.
    QRect computeCornerRect(const QPointF& anchor, const QPointF& current,
                            double aspectRatio) const;

    /// @brief Computes the updated rectangle for an interactive drag gesture.
    QRect computeDraggedRect(RectDragMode dragMode, const QRect& startRect, const QPointF& anchor,
                             const QPointF& dragStartImagePos, const QPointF& currentImagePos,
                             double aspectRatio) const;

    /// @brief Starts dragging or creating a rectangle for Crop or Select mode.
    void beginRectDrag(const QRect& currentRect, const QPointF& widgetPos,
                       const QPointF& imagePos, bool clearOnCreate);

    /// @brief Reshapes or initializes m_cropRect to match a fixed aspect ratio.
    void applyAspectRatioToSelection();

    /// @brief Updates m_cropRect and emits cropSelectionChanged if it changed.
    void setCropRectInternal(const QRect& rect);

    /// @brief Updates m_filterSelectionRect and emits filterSelectionChanged if it changed.
    void setFilterSelectionRectInternal(const QRect& rect);

    QImage m_image;
    QBrush m_checkerBrush;
    double m_zoomFactor = 1.0;
    QPointF m_panOffset;

    ToolMode m_toolMode = ToolMode::Pan;
    bool m_isPanning = false;
    bool m_spacePressed = false;
    QPointF m_lastMousePos;

    // Shared drag gesture state (used by active Crop or Select interaction)
    RectDragMode m_rectDragMode = RectDragMode::None;
    QPointF m_rectAnchor;
    QPointF m_rectDragStartImagePos;
    QRect m_rectDragStartRect;

    // Crop state
    double m_cropAspectRatio = 0.0;
    QRect m_cropRect;

    // Persistent filter region selection state
    QRect m_filterSelectionRect;
    bool m_filterSelectionInverted = false;

    // Before/after comparison state
    QImage m_compareImage;
    bool m_compareEnabled = false;
    CompareMode m_compareMode = CompareMode::SplitView;
    double m_compareSplitPosition = 0.5;
    bool m_isDraggingCompareDivider = false;
};
