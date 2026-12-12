#include "ui/ImageCanvas.h"

#include <QColor>
#include <QCursor>
#include <QEvent>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kNearestNeighborZoomThreshold = 3.0;
constexpr double kFitPaddingPixels = 16.0;
constexpr double kHandleHitRadius = 8.0;
constexpr double kHandleDrawSize = 8.0;

QPointF clampToImageBounds(const QPointF& position, const QSize& imageSize) {
    return QPointF(std::clamp(position.x(), 0.0, static_cast<double>(imageSize.width())),
                   std::clamp(position.y(), 0.0, static_cast<double>(imageSize.height())));
}

} // namespace

ImageCanvas::ImageCanvas(QWidget* parent)
    : QWidget(parent), m_checkerBrush(createCheckerboardBrush()) {
    setMinimumSize(320, 240);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void ImageCanvas::setImage(const QImage& image) {
    const QSize previousSize = m_image.size();
    m_image = image;

    if (m_image.isNull() || m_image.size() != previousSize) {
        cancelCrop();
        clearFilterSelection();
    }

    if (m_image.isNull()) {
        m_panOffset = QPointF();
        m_isDraggingCompareDivider = false;
        unsetCursor();
    }

    update();
}

void ImageCanvas::setZoomFactor(double zoomFactor) {
    zoomAt(zoomFactor, QPointF(width() * 0.5, height() * 0.5));
}

double ImageCanvas::zoomFactor() const {
    return m_zoomFactor;
}

void ImageCanvas::zoomIn() {
    setZoomFactor(m_zoomFactor * kZoomStep);
}

void ImageCanvas::zoomOut() {
    setZoomFactor(m_zoomFactor / kZoomStep);
}

void ImageCanvas::resetZoom() {
    m_panOffset = QPointF();
    const double clamped = std::clamp(1.0, kMinZoom, kMaxZoom);
    const bool changed = std::abs(clamped - m_zoomFactor) > 1e-6;
    m_zoomFactor = clamped;
    update();
    if (changed) {
        emit zoomChanged(m_zoomFactor);
    }
}

void ImageCanvas::fitToWindow() {
    if (m_image.isNull()) {
        return;
    }

    const double availableWidth =
        std::max(1.0, static_cast<double>(width()) - kFitPaddingPixels * 2.0);
    const double availableHeight =
        std::max(1.0, static_cast<double>(height()) - kFitPaddingPixels * 2.0);
    const double scaleX = availableWidth / static_cast<double>(m_image.width());
    const double scaleY = availableHeight / static_cast<double>(m_image.height());
    const double fittedZoom = std::clamp(std::min(scaleX, scaleY), kMinZoom, kMaxZoom);

    m_panOffset = QPointF();
    const bool changed = std::abs(fittedZoom - m_zoomFactor) > 1e-6;
    m_zoomFactor = fittedZoom;
    update();
    if (changed) {
        emit zoomChanged(m_zoomFactor);
    }
}

void ImageCanvas::setToolMode(ToolMode mode) {
    if (m_toolMode == mode) {
        return;
    }

    m_toolMode = mode;
    m_rectDragMode = RectDragMode::None;
    if (m_toolMode != ToolMode::Crop) {
        cancelCrop();
    }

    updateHoverCursor(mapFromGlobal(QCursor::pos()));
    update();
}

ImageCanvas::ToolMode ImageCanvas::toolMode() const {
    return m_toolMode;
}

void ImageCanvas::setCropAspectRatio(double aspectRatio) {
    m_cropAspectRatio = aspectRatio > 0.0 ? aspectRatio : 0.0;
    if (m_toolMode == ToolMode::Crop && !m_image.isNull() && m_cropAspectRatio > 0.0) {
        applyAspectRatioToSelection();
    }
}

double ImageCanvas::cropAspectRatio() const {
    return m_cropAspectRatio;
}

bool ImageCanvas::hasCropSelection() const {
    return m_cropRect.isValid() && !m_cropRect.isEmpty();
}

QRect ImageCanvas::cropRect() const {
    return m_cropRect;
}

void ImageCanvas::confirmCrop() {
    if (!hasCropSelection() || m_image.isNull()) {
        return;
    }

    const QRect confirmedRect = m_cropRect.intersected(m_image.rect());
    cancelCrop();
    if (confirmedRect.isValid() && !confirmedRect.isEmpty()) {
        emit cropRequested(confirmedRect);
    }
}

void ImageCanvas::cancelCrop() {
    if (m_toolMode == ToolMode::Crop) {
        m_rectDragMode = RectDragMode::None;
    }
    setCropRectInternal(QRect());
}

bool ImageCanvas::hasFilterSelection() const {
    return m_filterSelectionRect.isValid() && !m_filterSelectionRect.isEmpty();
}

QRect ImageCanvas::filterSelectionRect() const {
    return m_filterSelectionRect;
}

void ImageCanvas::setFilterSelectionInverted(bool inverted) {
    if (m_filterSelectionInverted == inverted) {
        return;
    }

    m_filterSelectionInverted = inverted;
    update();
    if (hasFilterSelection()) {
        emit filterSelectionChanged(m_filterSelectionRect, m_filterSelectionInverted);
    }
}

bool ImageCanvas::isFilterSelectionInverted() const {
    return m_filterSelectionInverted;
}

void ImageCanvas::clearFilterSelection() {
    if (m_toolMode == ToolMode::Select) {
        m_rectDragMode = RectDragMode::None;
    }

    const bool hadSelection = hasFilterSelection() || m_filterSelectionInverted;
    m_filterSelectionRect = QRect();
    m_filterSelectionInverted = false;
    if (hadSelection) {
        update();
        emit filterSelectionChanged(QRect(), false);
    }
}

void ImageCanvas::setCompareImage(const QImage& originalImage) {
    m_compareImage = originalImage;
    if (m_compareEnabled) {
        update();
    }
}

void ImageCanvas::setCompareEnabled(bool enabled) {
    if (m_compareEnabled == enabled) {
        return;
    }

    m_compareEnabled = enabled;
    m_isDraggingCompareDivider = false;
    updateHoverCursor(mapFromGlobal(QCursor::pos()));
    update();
}

bool ImageCanvas::isCompareEnabled() const {
    return m_compareEnabled;
}

void ImageCanvas::setCompareMode(CompareMode mode) {
    if (m_compareMode == mode) {
        return;
    }

    m_compareMode = mode;
    m_isDraggingCompareDivider = false;
    updateHoverCursor(mapFromGlobal(QCursor::pos()));
    update();
}

ImageCanvas::CompareMode ImageCanvas::compareMode() const {
    return m_compareMode;
}

void ImageCanvas::setCompareSplitPosition(double ratio) {
    const double clamped = std::clamp(ratio, 0.0, 1.0);
    if (std::abs(clamped - m_compareSplitPosition) <= 1e-6) {
        return;
    }

    m_compareSplitPosition = clamped;
    if (m_compareEnabled) {
        update();
    }
}

bool ImageCanvas::canUseSplitCompare() const {
    return !m_image.isNull() && !m_compareImage.isNull() &&
           m_compareImage.size() == m_image.size();
}

void ImageCanvas::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)

    QPainter painter(this);
    painter.fillRect(rect(), palette().window());

    if (m_image.isNull()) {
        painter.drawText(rect(), Qt::AlignCenter,
                         tr("No image loaded\nUse File -> Open or drop an image here"));
        return;
    }

    const QRectF imageWidgetRect = imageRectInWidget();
    const bool useSmoothTransform = m_zoomFactor < kNearestNeighborZoomThreshold;
    const bool compareActive =
        m_compareEnabled && !m_compareImage.isNull() && m_toolMode != ToolMode::Crop;
    const bool splitActive =
        compareActive && m_compareMode == CompareMode::SplitView && canUseSplitCompare();

    if (compareActive && !splitActive) {
        const QRectF compareWidgetRect =
            m_compareImage.size() == m_image.size() ? imageWidgetRect
                                                    : fittedRectInWidget(m_compareImage.size());

        painter.save();
        painter.setClipRect(compareWidgetRect);
        painter.fillRect(compareWidgetRect, m_checkerBrush);
        painter.restore();

        painter.setRenderHint(QPainter::SmoothPixmapTransform, useSmoothTransform);
        painter.drawImage(compareWidgetRect, m_compareImage);

        painter.setPen(QPen(QColor(80, 80, 80), 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(compareWidgetRect);

        paintCompareOverlay(painter, compareWidgetRect, false);
        return;
    }

    painter.save();
    painter.setClipRect(imageWidgetRect);
    painter.fillRect(imageWidgetRect, m_checkerBrush);
    painter.restore();

    painter.setRenderHint(QPainter::SmoothPixmapTransform, useSmoothTransform);
    if (splitActive) {
        const double splitX = imageWidgetRect.left() +
                              m_compareSplitPosition * imageWidgetRect.width();

        const QRectF leftClip(imageWidgetRect.left(), imageWidgetRect.top(),
                              std::max(0.0, splitX - imageWidgetRect.left()),
                              imageWidgetRect.height());
        const QRectF rightClip(splitX, imageWidgetRect.top(),
                               std::max(0.0, imageWidgetRect.right() - splitX),
                               imageWidgetRect.height());

        painter.save();
        painter.setClipRect(leftClip);
        painter.drawImage(imageWidgetRect, m_compareImage);
        painter.restore();

        painter.save();
        painter.setClipRect(rightClip);
        painter.drawImage(imageWidgetRect, m_image);
        painter.restore();
    } else {
        painter.drawImage(imageWidgetRect, m_image);
    }

    painter.setPen(QPen(QColor(80, 80, 80), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(imageWidgetRect);

    if (m_toolMode == ToolMode::Crop && hasCropSelection()) {
        paintCropOverlay(painter, imageWidgetRect);
    } else if (m_toolMode != ToolMode::Crop && hasFilterSelection()) {
        paintFilterSelectionOverlay(painter, imageWidgetRect);
    }

    if (splitActive) {
        paintCompareOverlay(painter, imageWidgetRect, true);
    }
}

void ImageCanvas::wheelEvent(QWheelEvent* event) {
    if (m_image.isNull()) {
        event->ignore();
        return;
    }

    const QPoint angleDelta = event->angleDelta();
    if (angleDelta.y() == 0) {
        event->ignore();
        return;
    }

    const double steps = static_cast<double>(angleDelta.y()) / 120.0;
    const double factor = std::pow(kZoomStep, steps);
    zoomAt(m_zoomFactor * factor, event->position());
    event->accept();
}

void ImageCanvas::mousePressEvent(QMouseEvent* event) {
    if (m_image.isNull()) {
        QWidget::mousePressEvent(event);
        return;
    }

    setFocus();
    const QPointF widgetPos = event->position();

    if (event->button() == Qt::LeftButton && !m_spacePressed && isOverCompareDivider(widgetPos)) {
        m_isDraggingCompareDivider = true;
        setCursor(Qt::SplitHCursor);
        event->accept();
        return;
    }

    const bool startPan = event->button() == Qt::MiddleButton ||
                          (event->button() == Qt::LeftButton &&
                           (m_toolMode == ToolMode::Pan || m_spacePressed));

    if (startPan) {
        m_isPanning = true;
        m_lastMousePos = widgetPos;
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (event->button() == Qt::LeftButton && m_toolMode == ToolMode::Crop) {
        const QPointF imagePos = clampToImageBounds(widgetToImage(widgetPos), m_image.size());
        beginRectDrag(m_cropRect, widgetPos, imagePos, true);
        event->accept();
        return;
    }

    if (event->button() == Qt::LeftButton && m_toolMode == ToolMode::Select) {
        const QPointF imagePos = clampToImageBounds(widgetToImage(widgetPos), m_image.size());
        beginRectDrag(m_filterSelectionRect, widgetPos, imagePos, true);
        event->accept();
        return;
    }

    QWidget::mousePressEvent(event);
}

void ImageCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_image.isNull()) {
        QWidget::mouseMoveEvent(event);
        return;
    }

    const QPointF widgetPos = event->position();
    const QPointF imagePos = widgetToImage(widgetPos);
    const QPoint pixelPos(static_cast<int>(std::floor(imagePos.x())),
                          static_cast<int>(std::floor(imagePos.y())));
    const bool insideImage = m_image.rect().contains(pixelPos);
    emit cursorImagePositionChanged(pixelPos, insideImage);

    if (m_isDraggingCompareDivider) {
        const QRectF imageWidgetRect = imageRectInWidget();
        if (imageWidgetRect.width() > 1.0) {
            const double ratio =
                (widgetPos.x() - imageWidgetRect.left()) / imageWidgetRect.width();
            setCompareSplitPosition(ratio);
        }
        event->accept();
        return;
    }

    if (m_isPanning) {
        const QPointF delta = widgetPos - m_lastMousePos;
        m_panOffset += delta;
        m_lastMousePos = widgetPos;
        update();
        event->accept();
        return;
    }

    if (m_rectDragMode != RectDragMode::None) {
        const QPointF clampedPos = clampToImageBounds(imagePos, m_image.size());
        if (m_toolMode == ToolMode::Crop) {
            const QRect updatedRect =
                computeDraggedRect(m_rectDragMode, m_rectDragStartRect, m_rectAnchor,
                                   m_rectDragStartImagePos, clampedPos, m_cropAspectRatio);
            setCropRectInternal(updatedRect);
        } else if (m_toolMode == ToolMode::Select) {
            const QRect updatedRect = computeDraggedRect(m_rectDragMode, m_rectDragStartRect,
                                                         m_rectAnchor, m_rectDragStartImagePos,
                                                         clampedPos, 0.0);
            setFilterSelectionRectInternal(updatedRect);
        }
        event->accept();
        return;
    }

    updateHoverCursor(widgetPos);
    QWidget::mouseMoveEvent(event);
}

void ImageCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (m_isDraggingCompareDivider && event->button() == Qt::LeftButton) {
        m_isDraggingCompareDivider = false;
        updateHoverCursor(event->position());
        event->accept();
        return;
    }

    if (m_isPanning &&
        (event->button() == Qt::LeftButton || event->button() == Qt::MiddleButton)) {
        m_isPanning = false;
        updateHoverCursor(event->position());
        event->accept();
        return;
    }

    if (m_rectDragMode != RectDragMode::None && event->button() == Qt::LeftButton) {
        m_rectDragMode = RectDragMode::None;
        updateHoverCursor(event->position());
        event->accept();
        return;
    }

    QWidget::mouseReleaseEvent(event);
}

void ImageCanvas::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_toolMode == ToolMode::Crop && hasCropSelection()) {
        const QPointF topLeft = imageToWidget(QPointF(m_cropRect.left(), m_cropRect.top()));
        const QPointF bottomRight =
            imageToWidget(QPointF(m_cropRect.right() + 1, m_cropRect.bottom() + 1));
        const QRectF cropWidgetRect(topLeft, bottomRight);
        if (cropWidgetRect.contains(event->position())) {
            confirmCrop();
            event->accept();
            return;
        }
    }

    QWidget::mouseDoubleClickEvent(event);
}

void ImageCanvas::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spacePressed = true;
        if (!m_isPanning && !m_image.isNull()) {
            setCursor(Qt::OpenHandCursor);
        }
        event->accept();
        return;
    }

    if (m_toolMode == ToolMode::Crop && hasCropSelection()) {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            confirmCrop();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Escape) {
            cancelCrop();
            event->accept();
            return;
        }
    }

    if (m_toolMode == ToolMode::Select && hasFilterSelection() && event->key() == Qt::Key_Escape) {
        clearFilterSelection();
        event->accept();
        return;
    }

    QWidget::keyPressEvent(event);
}

void ImageCanvas::keyReleaseEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spacePressed = false;
        if (!m_isPanning) {
            updateHoverCursor(mapFromGlobal(QCursor::pos()));
        }
        event->accept();
        return;
    }

    QWidget::keyReleaseEvent(event);
}

void ImageCanvas::leaveEvent(QEvent* event) {
    emit cursorImagePositionChanged(QPoint(), false);
    QWidget::leaveEvent(event);
}

void ImageCanvas::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        update();
    }
    QWidget::changeEvent(event);
}

QBrush ImageCanvas::createCheckerboardBrush() {
    constexpr int kTileSize = 16;
    constexpr int kHalfTile = kTileSize / 2;

    QPixmap tile(kTileSize, kTileSize);
    tile.fill(QColor(210, 210, 210));

    QPainter painter(&tile);
    const QColor darkSquare(165, 165, 165);
    painter.fillRect(0, 0, kHalfTile, kHalfTile, darkSquare);
    painter.fillRect(kHalfTile, kHalfTile, kHalfTile, kHalfTile, darkSquare);
    return QBrush(tile);
}

QRectF ImageCanvas::imageRectInWidget() const {
    const QSizeF scaledSize = QSizeF(m_image.size()) * m_zoomFactor;
    const QPointF topLeft((static_cast<double>(width()) - scaledSize.width()) * 0.5 +
                              m_panOffset.x(),
                          (static_cast<double>(height()) - scaledSize.height()) * 0.5 +
                              m_panOffset.y());
    return QRectF(topLeft, scaledSize);
}

QPointF ImageCanvas::widgetToImage(const QPointF& widgetPos) const {
    const QRectF imageRect = imageRectInWidget();
    return QPointF((widgetPos.x() - imageRect.left()) / m_zoomFactor,
                   (widgetPos.y() - imageRect.top()) / m_zoomFactor);
}

QPointF ImageCanvas::imageToWidget(const QPointF& imagePos) const {
    const QRectF imageRect = imageRectInWidget();
    return QPointF(imageRect.left() + imagePos.x() * m_zoomFactor,
                   imageRect.top() + imagePos.y() * m_zoomFactor);
}

void ImageCanvas::zoomAt(double newZoom, const QPointF& anchorWidgetPos) {
    const double clampedZoom = std::clamp(newZoom, kMinZoom, kMaxZoom);
    if (std::abs(clampedZoom - m_zoomFactor) <= 1e-6) {
        return;
    }

    if (!m_image.isNull()) {
        const QPointF imageAnchor = widgetToImage(anchorWidgetPos);
        m_zoomFactor = clampedZoom;

        const QSizeF scaledSize = QSizeF(m_image.size()) * m_zoomFactor;
        const QPointF baseTopLeft((static_cast<double>(width()) - scaledSize.width()) * 0.5,
                                  (static_cast<double>(height()) - scaledSize.height()) * 0.5);
        const QPointF newAnchorBasePos = baseTopLeft + imageAnchor * m_zoomFactor;
        m_panOffset = anchorWidgetPos - newAnchorBasePos;
    } else {
        m_zoomFactor = clampedZoom;
    }

    update();
    emit zoomChanged(m_zoomFactor);
}

void ImageCanvas::paintCropOverlay(QPainter& painter, const QRectF& imageWidgetRect) const {
    const QPointF topLeft = imageToWidget(QPointF(m_cropRect.left(), m_cropRect.top()));
    const QPointF bottomRight =
        imageToWidget(QPointF(m_cropRect.right() + 1, m_cropRect.bottom() + 1));
    const QRectF cropWidgetRect(topLeft, bottomRight);

    // Darken image areas outside the crop selection.
    const QColor maskColor(0, 0, 0, 125);
    painter.save();
    painter.setClipRect(imageWidgetRect);
    painter.fillRect(QRectF(imageWidgetRect.left(), imageWidgetRect.top(), imageWidgetRect.width(),
                            cropWidgetRect.top() - imageWidgetRect.top()),
                     maskColor);
    painter.fillRect(QRectF(imageWidgetRect.left(), cropWidgetRect.bottom(),
                            imageWidgetRect.width(),
                            imageWidgetRect.bottom() - cropWidgetRect.bottom()),
                     maskColor);
    painter.fillRect(QRectF(imageWidgetRect.left(), cropWidgetRect.top(),
                            cropWidgetRect.left() - imageWidgetRect.left(),
                            cropWidgetRect.height()),
                     maskColor);
    painter.fillRect(QRectF(cropWidgetRect.right(), cropWidgetRect.top(),
                            imageWidgetRect.right() - cropWidgetRect.right(),
                            cropWidgetRect.height()),
                     maskColor);
    painter.restore();

    // Rule-of-thirds guides.
    if (cropWidgetRect.width() > 24.0 && cropWidgetRect.height() > 24.0) {
        painter.setPen(QPen(QColor(255, 255, 255, 110), 1.0, Qt::DashLine));
        const double thirdWidth = cropWidgetRect.width() / 3.0;
        const double thirdHeight = cropWidgetRect.height() / 3.0;
        painter.drawLine(QPointF(cropWidgetRect.left() + thirdWidth, cropWidgetRect.top()),
                         QPointF(cropWidgetRect.left() + thirdWidth, cropWidgetRect.bottom()));
        painter.drawLine(QPointF(cropWidgetRect.left() + 2.0 * thirdWidth, cropWidgetRect.top()),
                         QPointF(cropWidgetRect.left() + 2.0 * thirdWidth, cropWidgetRect.bottom()));
        painter.drawLine(QPointF(cropWidgetRect.left(), cropWidgetRect.top() + thirdHeight),
                         QPointF(cropWidgetRect.right(), cropWidgetRect.top() + thirdHeight));
        painter.drawLine(QPointF(cropWidgetRect.left(), cropWidgetRect.top() + 2.0 * thirdHeight),
                         QPointF(cropWidgetRect.right(), cropWidgetRect.top() + 2.0 * thirdHeight));
    }

    // High-contrast double border.
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(0, 0, 0, 180), 3.0));
    painter.drawRect(cropWidgetRect);
    painter.setPen(QPen(Qt::white, 1.5));
    painter.drawRect(cropWidgetRect);

    paintResizeHandles(painter, cropWidgetRect, Qt::black);
}

void ImageCanvas::paintFilterSelectionOverlay(QPainter& painter,
                                              const QRectF& imageWidgetRect) const {
    const QPointF topLeft =
        imageToWidget(QPointF(m_filterSelectionRect.left(), m_filterSelectionRect.top()));
    const QPointF bottomRight = imageToWidget(
        QPointF(m_filterSelectionRect.right() + 1, m_filterSelectionRect.bottom() + 1));
    const QRectF selectionWidgetRect(topLeft, bottomRight);

    painter.save();
    painter.setClipRect(imageWidgetRect.adjusted(-kHandleDrawSize, -kHandleDrawSize,
                                                 kHandleDrawSize, kHandleDrawSize));

    const QColor accentColor(0, 195, 255);

    if (m_filterSelectionInverted) {
        // Subtle tint inside the excluded hole plus dashed outer image border.
        painter.fillRect(selectionWidgetRect, QColor(0, 0, 0, 50));
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0, 180), 2.0));
        painter.drawRect(imageWidgetRect);
        painter.setPen(QPen(accentColor, 1.5, Qt::DashLine));
        painter.drawRect(imageWidgetRect);
    }

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(0, 0, 0, 200), 2.5));
    painter.drawRect(selectionWidgetRect);
    painter.setPen(QPen(accentColor, 1.5, Qt::DashLine));
    painter.drawRect(selectionWidgetRect);

    if (m_toolMode == ToolMode::Select) {
        paintResizeHandles(painter, selectionWidgetRect, accentColor.darker(140));
    }

    painter.restore();
}

void ImageCanvas::paintCompareOverlay(QPainter& painter, const QRectF& imageWidgetRect,
                                      bool splitActive) const {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (!splitActive) {
        const QString badgeText =
            m_compareImage.size() == m_image.size()
                ? tr("Original")
                : tr("Original (%1 x %2)")
                      .arg(m_compareImage.width())
                      .arg(m_compareImage.height());
        paintBadge(painter, QPointF(12.0, 12.0), badgeText);
        painter.restore();
        return;
    }

    const double splitX =
        imageWidgetRect.left() + m_compareSplitPosition * imageWidgetRect.width();

    // High-contrast vertical split line.
    painter.setPen(QPen(QColor(0, 0, 0, 180), 3.0));
    painter.drawLine(QPointF(splitX, imageWidgetRect.top()),
                     QPointF(splitX, imageWidgetRect.bottom()));
    painter.setPen(QPen(Qt::white, 1.5));
    painter.drawLine(QPointF(splitX, imageWidgetRect.top()),
                     QPointF(splitX, imageWidgetRect.bottom()));

    // Centered circular drag handle.
    const double centerY = imageWidgetRect.center().y();
    constexpr double kHandleRadius = 11.0;
    painter.setPen(QPen(QColor(0, 0, 0, 200), 1.5));
    painter.setBrush(QColor(255, 255, 255, 235));
    painter.drawEllipse(QPointF(splitX, centerY), kHandleRadius, kHandleRadius);

    // Subtle left/right arrows inside the handle.
    painter.setPen(QPen(QColor(40, 40, 40), 1.5));
    painter.drawLine(QPointF(splitX - 6.0, centerY), QPointF(splitX - 3.0, centerY - 3.0));
    painter.drawLine(QPointF(splitX - 6.0, centerY), QPointF(splitX - 3.0, centerY + 3.0));
    painter.drawLine(QPointF(splitX + 6.0, centerY), QPointF(splitX + 3.0, centerY - 3.0));
    painter.drawLine(QPointF(splitX + 6.0, centerY), QPointF(splitX + 3.0, centerY + 3.0));

    // Corner badges anchored to the viewport so they remain readable at any zoom level.
    paintBadge(painter, QPointF(12.0, 12.0), tr("Original"));

    const QFontMetrics metrics(painter.font());
    const QString resultLabel = tr("Result");
    const double resultBadgeWidth = static_cast<double>(metrics.horizontalAdvance(resultLabel)) + 16.0;
    paintBadge(painter, QPointF(static_cast<double>(width()) - resultBadgeWidth - 12.0, 12.0),
               resultLabel);

    painter.restore();
}

void ImageCanvas::paintBadge(QPainter& painter, const QPointF& topLeft, const QString& text) {
    const QFontMetrics metrics(painter.font());
    constexpr double kPadX = 8.0;
    constexpr double kPadY = 4.0;
    const QRectF badgeRect(topLeft.x(), topLeft.y(),
                           static_cast<double>(metrics.horizontalAdvance(text)) + kPadX * 2.0,
                           static_cast<double>(metrics.height()) + kPadY * 2.0);

    painter.setPen(QPen(QColor(255, 255, 255, 80), 1.0));
    painter.setBrush(QColor(20, 20, 20, 185));
    painter.drawRoundedRect(badgeRect, 4.0, 4.0);

    painter.setPen(Qt::white);
    painter.drawText(badgeRect, Qt::AlignCenter, text);
}

bool ImageCanvas::isOverCompareDivider(const QPointF& widgetPos) const {
    if (!m_compareEnabled || m_toolMode == ToolMode::Crop ||
        m_compareMode != CompareMode::SplitView || !canUseSplitCompare()) {
        return false;
    }

    const QRectF imageWidgetRect = imageRectInWidget();
    const double splitX =
        imageWidgetRect.left() + m_compareSplitPosition * imageWidgetRect.width();
    return std::abs(widgetPos.x() - splitX) <= 10.0 &&
           widgetPos.y() >= imageWidgetRect.top() - 12.0 &&
           widgetPos.y() <= imageWidgetRect.bottom() + 12.0;
}

QRectF ImageCanvas::fittedRectInWidget(const QSize& imageSize) const {
    if (!imageSize.isValid() || imageSize.isEmpty()) {
        return QRectF();
    }

    const double availableWidth =
        std::max(1.0, static_cast<double>(width()) - kFitPaddingPixels * 2.0);
    const double availableHeight =
        std::max(1.0, static_cast<double>(height()) - kFitPaddingPixels * 2.0);
    const double scale =
        std::min(availableWidth / static_cast<double>(imageSize.width()),
                 availableHeight / static_cast<double>(imageSize.height()));
    const QSizeF scaledSize = QSizeF(imageSize) * scale;
    const QPointF topLeft((static_cast<double>(width()) - scaledSize.width()) * 0.5,
                          (static_cast<double>(height()) - scaledSize.height()) * 0.5);
    return QRectF(topLeft, scaledSize);
}

void ImageCanvas::paintResizeHandles(QPainter& painter, const QRectF& targetWidgetRect,
                                     const QColor& borderColor) const {
    const double midX = targetWidgetRect.center().x();
    const double midY = targetWidgetRect.center().y();
    const QPointF handles[8] = {
        targetWidgetRect.topLeft(),     QPointF(midX, targetWidgetRect.top()),
        targetWidgetRect.topRight(),    QPointF(targetWidgetRect.right(), midY),
        targetWidgetRect.bottomRight(), QPointF(midX, targetWidgetRect.bottom()),
        targetWidgetRect.bottomLeft(),  QPointF(targetWidgetRect.left(), midY),
    };

    painter.setPen(QPen(borderColor, 1.0));
    painter.setBrush(Qt::white);
    const double halfHandle = kHandleDrawSize * 0.5;
    for (const QPointF& handleCenter : handles) {
        painter.drawRect(QRectF(handleCenter.x() - halfHandle, handleCenter.y() - halfHandle,
                                kHandleDrawSize, kHandleDrawSize));
    }
}

ImageCanvas::RectDragMode ImageCanvas::hitTestRectHandle(const QRect& targetRect,
                                                         const QPointF& widgetPos) const {
    if (!targetRect.isValid() || targetRect.isEmpty()) {
        return RectDragMode::None;
    }

    const QPointF topLeft = imageToWidget(QPointF(targetRect.left(), targetRect.top()));
    const QPointF bottomRight =
        imageToWidget(QPointF(targetRect.right() + 1, targetRect.bottom() + 1));
    const QRectF targetWidgetRect(topLeft, bottomRight);

    auto nearPoint = [&](const QPointF& point) -> bool {
        return std::abs(widgetPos.x() - point.x()) <= kHandleHitRadius &&
               std::abs(widgetPos.y() - point.y()) <= kHandleHitRadius;
    };

    const double midX = targetWidgetRect.center().x();
    const double midY = targetWidgetRect.center().y();

    if (nearPoint(targetWidgetRect.topLeft())) {
        return RectDragMode::TopLeft;
    }
    if (nearPoint(targetWidgetRect.topRight())) {
        return RectDragMode::TopRight;
    }
    if (nearPoint(targetWidgetRect.bottomLeft())) {
        return RectDragMode::BottomLeft;
    }
    if (nearPoint(targetWidgetRect.bottomRight())) {
        return RectDragMode::BottomRight;
    }
    if (nearPoint(QPointF(midX, targetWidgetRect.top()))) {
        return RectDragMode::Top;
    }
    if (nearPoint(QPointF(midX, targetWidgetRect.bottom()))) {
        return RectDragMode::Bottom;
    }
    if (nearPoint(QPointF(targetWidgetRect.left(), midY))) {
        return RectDragMode::Left;
    }
    if (nearPoint(QPointF(targetWidgetRect.right(), midY))) {
        return RectDragMode::Right;
    }
    if (targetWidgetRect.contains(widgetPos)) {
        return RectDragMode::Moving;
    }

    return RectDragMode::None;
}

void ImageCanvas::updateHoverCursor(const QPointF& widgetPos) {
    if (m_image.isNull()) {
        unsetCursor();
        return;
    }

    if (!m_spacePressed && isOverCompareDivider(widgetPos)) {
        setCursor(Qt::SplitHCursor);
        return;
    }

    if (m_spacePressed || m_toolMode == ToolMode::Pan) {
        setCursor(Qt::OpenHandCursor);
        return;
    }

    const QRect activeRect = m_toolMode == ToolMode::Crop ? m_cropRect : m_filterSelectionRect;
    switch (hitTestRectHandle(activeRect, widgetPos)) {
        case RectDragMode::TopLeft:
        case RectDragMode::BottomRight:
            setCursor(Qt::SizeFDiagCursor);
            break;
        case RectDragMode::TopRight:
        case RectDragMode::BottomLeft:
            setCursor(Qt::SizeBDiagCursor);
            break;
        case RectDragMode::Top:
        case RectDragMode::Bottom:
            setCursor(Qt::SizeVerCursor);
            break;
        case RectDragMode::Left:
        case RectDragMode::Right:
            setCursor(Qt::SizeHorCursor);
            break;
        case RectDragMode::Moving:
            setCursor(Qt::SizeAllCursor);
            break;
        case RectDragMode::Creating:
        case RectDragMode::None:
            setCursor(Qt::CrossCursor);
            break;
    }
}

void ImageCanvas::beginRectDrag(const QRect& currentRect, const QPointF& widgetPos,
                                const QPointF& imagePos, bool clearOnCreate) {
    const RectDragMode hit = hitTestRectHandle(currentRect, widgetPos);

    m_rectDragStartImagePos = imagePos;
    m_rectDragStartRect = currentRect;

    if (hit != RectDragMode::None) {
        m_rectDragMode = hit;
        if (hit == RectDragMode::TopLeft) {
            m_rectAnchor = QPointF(m_rectDragStartRect.right() + 1,
                                   m_rectDragStartRect.bottom() + 1);
        } else if (hit == RectDragMode::TopRight) {
            m_rectAnchor = QPointF(m_rectDragStartRect.left(), m_rectDragStartRect.bottom() + 1);
        } else if (hit == RectDragMode::BottomLeft) {
            m_rectAnchor = QPointF(m_rectDragStartRect.right() + 1, m_rectDragStartRect.top());
        } else if (hit == RectDragMode::BottomRight) {
            m_rectAnchor = QPointF(m_rectDragStartRect.left(), m_rectDragStartRect.top());
        }
    } else {
        m_rectDragMode = RectDragMode::Creating;
        m_rectAnchor = imagePos;
        if (clearOnCreate) {
            if (m_toolMode == ToolMode::Crop) {
                setCropRectInternal(QRect());
            } else if (m_toolMode == ToolMode::Select) {
                setFilterSelectionRectInternal(QRect());
            }
        }
    }
}

QRect ImageCanvas::computeCornerRect(const QPointF& anchor, const QPointF& current,
                                     double aspectRatio) const {
    const double imageWidth = static_cast<double>(m_image.width());
    const double imageHeight = static_cast<double>(m_image.height());

    if (aspectRatio <= 0.0) {
        const double x1 = std::min(anchor.x(), current.x());
        const double y1 = std::min(anchor.y(), current.y());
        const double x2 = std::max(anchor.x(), current.x());
        const double y2 = std::max(anchor.y(), current.y());

        const int left = std::clamp(static_cast<int>(std::floor(x1)), 0, m_image.width() - 1);
        const int top = std::clamp(static_cast<int>(std::floor(y1)), 0, m_image.height() - 1);
        const int right = std::clamp(static_cast<int>(std::ceil(x2)) - 1, left, m_image.width() - 1);
        const int bottom =
            std::clamp(static_cast<int>(std::ceil(y2)) - 1, top, m_image.height() - 1);

        if (x2 - x1 < 1.0 || y2 - y1 < 1.0) {
            return QRect();
        }
        return QRect(QPoint(left, top), QPoint(right, bottom));
    }

    const double dx = current.x() - anchor.x();
    const double dy = current.y() - anchor.y();
    if (std::abs(dx) < 1.0 && std::abs(dy) < 1.0) {
        return QRect();
    }

    const double signX = dx >= 0.0 ? 1.0 : -1.0;
    const double signY = dy >= 0.0 ? 1.0 : -1.0;
    const double maxWidth = signX > 0.0 ? (imageWidth - anchor.x()) : anchor.x();
    const double maxHeight = signY > 0.0 ? (imageHeight - anchor.y()) : anchor.y();

    double widthValue = std::abs(dx);
    double heightValue = std::abs(dy);
    if (widthValue / aspectRatio >= heightValue) {
        heightValue = widthValue / aspectRatio;
    } else {
        widthValue = heightValue * aspectRatio;
    }

    if (widthValue > maxWidth) {
        widthValue = maxWidth;
        heightValue = widthValue / aspectRatio;
    }
    if (heightValue > maxHeight) {
        heightValue = maxHeight;
        widthValue = heightValue * aspectRatio;
    }

    const int rectWidth = std::clamp(static_cast<int>(std::lround(widthValue)), 0, m_image.width());
    const int rectHeight =
        std::clamp(static_cast<int>(std::lround(heightValue)), 0, m_image.height());
    if (rectWidth < 1 || rectHeight < 1) {
        return QRect();
    }

    const double endX = anchor.x() + signX * static_cast<double>(rectWidth);
    const double endY = anchor.y() + signY * static_cast<double>(rectHeight);
    const int left = std::clamp(static_cast<int>(std::lround(std::min(anchor.x(), endX))), 0,
                                m_image.width() - rectWidth);
    const int top = std::clamp(static_cast<int>(std::lround(std::min(anchor.y(), endY))), 0,
                               m_image.height() - rectHeight);

    return QRect(left, top, rectWidth, rectHeight);
}

QRect ImageCanvas::computeDraggedRect(RectDragMode dragMode, const QRect& startRect,
                                      const QPointF& anchor, const QPointF& dragStartImagePos,
                                      const QPointF& currentImagePos, double aspectRatio) const {
    const int imageWidth = m_image.width();
    const int imageHeight = m_image.height();

    if (dragMode == RectDragMode::Creating || dragMode == RectDragMode::TopLeft ||
        dragMode == RectDragMode::TopRight || dragMode == RectDragMode::BottomLeft ||
        dragMode == RectDragMode::BottomRight) {
        return computeCornerRect(anchor, currentImagePos, aspectRatio);
    }

    if (dragMode == RectDragMode::Moving) {
        const QPointF delta = currentImagePos - dragStartImagePos;
        const int newLeft = std::clamp(
            startRect.left() + static_cast<int>(std::lround(delta.x())), 0,
            imageWidth - startRect.width());
        const int newTop = std::clamp(
            startRect.top() + static_cast<int>(std::lround(delta.y())), 0,
            imageHeight - startRect.height());
        return QRect(newLeft, newTop, startRect.width(), startRect.height());
    }

    // Side handles (Left, Right, Top, Bottom).
    if (aspectRatio <= 0.0) {
        int left = startRect.left();
        int top = startRect.top();
        int right = startRect.right();
        int bottom = startRect.bottom();

        if (dragMode == RectDragMode::Left) {
            left = std::clamp(static_cast<int>(std::lround(currentImagePos.x())), 0, right);
        } else if (dragMode == RectDragMode::Right) {
            right = std::clamp(static_cast<int>(std::lround(currentImagePos.x())) - 1, left,
                               imageWidth - 1);
        } else if (dragMode == RectDragMode::Top) {
            top = std::clamp(static_cast<int>(std::lround(currentImagePos.y())), 0, bottom);
        } else if (dragMode == RectDragMode::Bottom) {
            bottom = std::clamp(static_cast<int>(std::lround(currentImagePos.y())) - 1, top,
                                imageHeight - 1);
        }

        return QRect(QPoint(left, top), QPoint(right, bottom));
    }

    // Side handles with locked aspect ratio.
    const double imageWidthF = static_cast<double>(imageWidth);
    const double imageHeightF = static_cast<double>(imageHeight);

    if (dragMode == RectDragMode::Left || dragMode == RectDragMode::Right) {
        const double centerY = static_cast<double>(startRect.top()) + startRect.height() * 0.5;
        const double fixedX = dragMode == RectDragMode::Right
                                  ? static_cast<double>(startRect.left())
                                  : static_cast<double>(startRect.right() + 1);
        const double maxWidth = dragMode == RectDragMode::Right ? (imageWidthF - fixedX) : fixedX;

        double widthValue = dragMode == RectDragMode::Right ? (currentImagePos.x() - fixedX)
                                                            : (fixedX - currentImagePos.x());
        widthValue = std::clamp(widthValue, 1.0, maxWidth);
        double heightValue = widthValue / aspectRatio;
        if (heightValue > imageHeightF) {
            heightValue = imageHeightF;
            widthValue = heightValue * aspectRatio;
        }

        const int rectWidth = std::clamp(static_cast<int>(std::lround(widthValue)), 1, imageWidth);
        const int rectHeight =
            std::clamp(static_cast<int>(std::lround(heightValue)), 1, imageHeight);
        const int left = dragMode == RectDragMode::Right
                             ? std::clamp(startRect.left(), 0, imageWidth - rectWidth)
                             : std::clamp(startRect.right() + 1 - rectWidth, 0,
                                          imageWidth - rectWidth);
        const int top = std::clamp(static_cast<int>(std::lround(centerY - rectHeight * 0.5)), 0,
                                   imageHeight - rectHeight);
        return QRect(left, top, rectWidth, rectHeight);
    }

    if (dragMode == RectDragMode::Top || dragMode == RectDragMode::Bottom) {
        const double centerX = static_cast<double>(startRect.left()) + startRect.width() * 0.5;
        const double fixedY = dragMode == RectDragMode::Bottom
                                  ? static_cast<double>(startRect.top())
                                  : static_cast<double>(startRect.bottom() + 1);
        const double maxHeight =
            dragMode == RectDragMode::Bottom ? (imageHeightF - fixedY) : fixedY;

        double heightValue = dragMode == RectDragMode::Bottom ? (currentImagePos.y() - fixedY)
                                                              : (fixedY - currentImagePos.y());
        heightValue = std::clamp(heightValue, 1.0, maxHeight);
        double widthValue = heightValue * aspectRatio;
        if (widthValue > imageWidthF) {
            widthValue = imageWidthF;
            heightValue = widthValue / aspectRatio;
        }

        const int rectWidth = std::clamp(static_cast<int>(std::lround(widthValue)), 1, imageWidth);
        const int rectHeight =
            std::clamp(static_cast<int>(std::lround(heightValue)), 1, imageHeight);
        const int left = std::clamp(static_cast<int>(std::lround(centerX - rectWidth * 0.5)), 0,
                                    imageWidth - rectWidth);
        const int top = dragMode == RectDragMode::Bottom
                            ? std::clamp(startRect.top(), 0, imageHeight - rectHeight)
                            : std::clamp(startRect.bottom() + 1 - rectHeight, 0,
                                         imageHeight - rectHeight);
        return QRect(left, top, rectWidth, rectHeight);
    }

    return startRect;
}

void ImageCanvas::applyAspectRatioToSelection() {
    if (m_image.isNull() || m_cropAspectRatio <= 0.0) {
        return;
    }

    const QRect baseRect = hasCropSelection() ? m_cropRect : m_image.rect();
    const QPointF center = QRectF(baseRect).center();

    double widthValue = static_cast<double>(baseRect.width());
    double heightValue = widthValue / m_cropAspectRatio;
    if (heightValue > static_cast<double>(baseRect.height())) {
        heightValue = static_cast<double>(baseRect.height());
        widthValue = heightValue * m_cropAspectRatio;
    }

    if (widthValue > static_cast<double>(m_image.width())) {
        widthValue = static_cast<double>(m_image.width());
        heightValue = widthValue / m_cropAspectRatio;
    }
    if (heightValue > static_cast<double>(m_image.height())) {
        heightValue = static_cast<double>(m_image.height());
        widthValue = heightValue * m_cropAspectRatio;
    }

    const int cropWidth =
        std::clamp(static_cast<int>(std::lround(widthValue)), 1, m_image.width());
    const int cropHeight =
        std::clamp(static_cast<int>(std::lround(heightValue)), 1, m_image.height());
    const int left = std::clamp(static_cast<int>(std::lround(center.x() - cropWidth * 0.5)), 0,
                                m_image.width() - cropWidth);
    const int top = std::clamp(static_cast<int>(std::lround(center.y() - cropHeight * 0.5)), 0,
                               m_image.height() - cropHeight);

    setCropRectInternal(QRect(left, top, cropWidth, cropHeight));
}

void ImageCanvas::setCropRectInternal(const QRect& rect) {
    if (m_cropRect == rect) {
        return;
    }

    m_cropRect = rect;
    update();
    emit cropSelectionChanged(m_cropRect);
}

void ImageCanvas::setFilterSelectionRectInternal(const QRect& rect) {
    if (m_filterSelectionRect == rect) {
        return;
    }

    m_filterSelectionRect = rect;
    update();
    emit filterSelectionChanged(m_filterSelectionRect, m_filterSelectionInverted);
}
