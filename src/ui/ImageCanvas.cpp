#include "ui/ImageCanvas.h"

#include <QColor>
#include <QCursor>
#include <QEvent>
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

QPointF clampToImageBounds(const QPointF& pos, const QSize& imageSize) {
    return QPointF(std::clamp(pos.x(), 0.0, static_cast<double>(imageSize.width())),
                   std::clamp(pos.y(), 0.0, static_cast<double>(imageSize.height())));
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
    }

    if (m_image.isNull()) {
        m_panOffset = QPointF();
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
    m_cropDragMode = CropDragMode::None;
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
    m_cropDragMode = CropDragMode::None;
    setCropRectInternal(QRect());
}

void ImageCanvas::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)

    QPainter painter(this);
    painter.fillRect(rect(), palette().window());

    if (m_image.isNull()) {
        painter.drawText(rect(), Qt::AlignCenter,
                         QStringLiteral("No image loaded\nUse File -> Open or drop an image here"));
        return;
    }

    const QRectF imageWidgetRect = imageRectInWidget();

    painter.save();
    painter.setClipRect(imageWidgetRect);
    painter.fillRect(imageWidgetRect, m_checkerBrush);
    painter.restore();

    const bool useSmoothTransform = m_zoomFactor < kNearestNeighborZoomThreshold;
    painter.setRenderHint(QPainter::SmoothPixmapTransform, useSmoothTransform);
    painter.drawImage(imageWidgetRect, m_image);

    painter.setPen(QPen(QColor(80, 80, 80), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(imageWidgetRect);

    if (m_toolMode == ToolMode::Crop && hasCropSelection()) {
        paintCropOverlay(painter, imageWidgetRect);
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
        const CropDragMode hit = hitTestCropHandle(widgetPos);
        const QPointF imagePos = clampToImageBounds(widgetToImage(widgetPos), m_image.size());

        m_cropDragStartImagePos = imagePos;
        m_cropStartRect = m_cropRect;

        if (hit != CropDragMode::None) {
            m_cropDragMode = hit;
            if (hit == CropDragMode::TopLeft) {
                m_cropAnchor = QPointF(m_cropStartRect.right() + 1, m_cropStartRect.bottom() + 1);
            } else if (hit == CropDragMode::TopRight) {
                m_cropAnchor = QPointF(m_cropStartRect.left(), m_cropStartRect.bottom() + 1);
            } else if (hit == CropDragMode::BottomLeft) {
                m_cropAnchor = QPointF(m_cropStartRect.right() + 1, m_cropStartRect.top());
            } else if (hit == CropDragMode::BottomRight) {
                m_cropAnchor = QPointF(m_cropStartRect.left(), m_cropStartRect.top());
            }
        } else {
            m_cropDragMode = CropDragMode::Creating;
            m_cropAnchor = imagePos;
            setCropRectInternal(QRect());
        }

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

    if (m_isPanning) {
        const QPointF delta = widgetPos - m_lastMousePos;
        m_panOffset += delta;
        m_lastMousePos = widgetPos;
        update();
        event->accept();
        return;
    }

    if (m_cropDragMode != CropDragMode::None) {
        updateCropDrag(clampToImageBounds(imagePos, m_image.size()));
        event->accept();
        return;
    }

    updateHoverCursor(widgetPos);
    QWidget::mouseMoveEvent(event);
}

void ImageCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (m_isPanning &&
        (event->button() == Qt::LeftButton || event->button() == Qt::MiddleButton)) {
        m_isPanning = false;
        updateHoverCursor(event->position());
        event->accept();
        return;
    }

    if (m_cropDragMode != CropDragMode::None && event->button() == Qt::LeftButton) {
        m_cropDragMode = CropDragMode::None;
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

    // 8 resize handles.
    const double midX = cropWidgetRect.center().x();
    const double midY = cropWidgetRect.center().y();
    const QPointF handles[8] = {
        cropWidgetRect.topLeft(),         QPointF(midX, cropWidgetRect.top()),
        cropWidgetRect.topRight(),        QPointF(cropWidgetRect.right(), midY),
        cropWidgetRect.bottomRight(),     QPointF(midX, cropWidgetRect.bottom()),
        cropWidgetRect.bottomLeft(),      QPointF(cropWidgetRect.left(), midY),
    };

    painter.setPen(QPen(Qt::black, 1.0));
    painter.setBrush(Qt::white);
    const double halfHandle = kHandleDrawSize * 0.5;
    for (const QPointF& handleCenter : handles) {
        painter.drawRect(QRectF(handleCenter.x() - halfHandle, handleCenter.y() - halfHandle,
                                kHandleDrawSize, kHandleDrawSize));
    }
}

ImageCanvas::CropDragMode ImageCanvas::hitTestCropHandle(const QPointF& widgetPos) const {
    if (!hasCropSelection()) {
        return CropDragMode::None;
    }

    const QPointF topLeft = imageToWidget(QPointF(m_cropRect.left(), m_cropRect.top()));
    const QPointF bottomRight =
        imageToWidget(QPointF(m_cropRect.right() + 1, m_cropRect.bottom() + 1));
    const QRectF cropWidgetRect(topLeft, bottomRight);

    auto nearPoint = [&](const QPointF& p) -> bool {
        return std::abs(widgetPos.x() - p.x()) <= kHandleHitRadius &&
               std::abs(widgetPos.y() - p.y()) <= kHandleHitRadius;
    };

    const double midX = cropWidgetRect.center().x();
    const double midY = cropWidgetRect.center().y();

    if (nearPoint(cropWidgetRect.topLeft())) {
        return CropDragMode::TopLeft;
    }
    if (nearPoint(cropWidgetRect.topRight())) {
        return CropDragMode::TopRight;
    }
    if (nearPoint(cropWidgetRect.bottomLeft())) {
        return CropDragMode::BottomLeft;
    }
    if (nearPoint(cropWidgetRect.bottomRight())) {
        return CropDragMode::BottomRight;
    }
    if (nearPoint(QPointF(midX, cropWidgetRect.top()))) {
        return CropDragMode::Top;
    }
    if (nearPoint(QPointF(midX, cropWidgetRect.bottom()))) {
        return CropDragMode::Bottom;
    }
    if (nearPoint(QPointF(cropWidgetRect.left(), midY))) {
        return CropDragMode::Left;
    }
    if (nearPoint(QPointF(cropWidgetRect.right(), midY))) {
        return CropDragMode::Right;
    }
    if (cropWidgetRect.contains(widgetPos)) {
        return CropDragMode::Moving;
    }

    return CropDragMode::None;
}

void ImageCanvas::updateHoverCursor(const QPointF& widgetPos) {
    if (m_image.isNull()) {
        unsetCursor();
        return;
    }

    if (m_spacePressed || m_toolMode == ToolMode::Pan) {
        setCursor(Qt::OpenHandCursor);
        return;
    }

    switch (hitTestCropHandle(widgetPos)) {
        case CropDragMode::TopLeft:
        case CropDragMode::BottomRight:
            setCursor(Qt::SizeFDiagCursor);
            break;
        case CropDragMode::TopRight:
        case CropDragMode::BottomLeft:
            setCursor(Qt::SizeBDiagCursor);
            break;
        case CropDragMode::Top:
        case CropDragMode::Bottom:
            setCursor(Qt::SizeVerCursor);
            break;
        case CropDragMode::Left:
        case CropDragMode::Right:
            setCursor(Qt::SizeHorCursor);
            break;
        case CropDragMode::Moving:
            setCursor(Qt::SizeAllCursor);
            break;
        case CropDragMode::Creating:
        case CropDragMode::None:
            setCursor(Qt::CrossCursor);
            break;
    }
}

QRect ImageCanvas::computeCornerCropRect(const QPointF& anchor, const QPointF& current) const {
    const double imageWidth = static_cast<double>(m_image.width());
    const double imageHeight = static_cast<double>(m_image.height());

    if (m_cropAspectRatio <= 0.0) {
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
    if (widthValue / m_cropAspectRatio >= heightValue) {
        heightValue = widthValue / m_cropAspectRatio;
    } else {
        widthValue = heightValue * m_cropAspectRatio;
    }

    if (widthValue > maxWidth) {
        widthValue = maxWidth;
        heightValue = widthValue / m_cropAspectRatio;
    }
    if (heightValue > maxHeight) {
        heightValue = maxHeight;
        widthValue = heightValue * m_cropAspectRatio;
    }

    const int cropWidth = std::clamp(static_cast<int>(std::lround(widthValue)), 0, m_image.width());
    const int cropHeight =
        std::clamp(static_cast<int>(std::lround(heightValue)), 0, m_image.height());
    if (cropWidth < 1 || cropHeight < 1) {
        return QRect();
    }

    const double endX = anchor.x() + signX * static_cast<double>(cropWidth);
    const double endY = anchor.y() + signY * static_cast<double>(cropHeight);
    const int left = std::clamp(static_cast<int>(std::lround(std::min(anchor.x(), endX))), 0,
                                m_image.width() - cropWidth);
    const int top = std::clamp(static_cast<int>(std::lround(std::min(anchor.y(), endY))), 0,
                               m_image.height() - cropHeight);

    return QRect(left, top, cropWidth, cropHeight);
}

void ImageCanvas::updateCropDrag(const QPointF& imagePos) {
    const int imageWidth = m_image.width();
    const int imageHeight = m_image.height();

    if (m_cropDragMode == CropDragMode::Creating || m_cropDragMode == CropDragMode::TopLeft ||
        m_cropDragMode == CropDragMode::TopRight || m_cropDragMode == CropDragMode::BottomLeft ||
        m_cropDragMode == CropDragMode::BottomRight) {
        setCropRectInternal(computeCornerCropRect(m_cropAnchor, imagePos));
        return;
    }

    if (m_cropDragMode == CropDragMode::Moving) {
        const QPointF delta = imagePos - m_cropDragStartImagePos;
        const int newLeft = std::clamp(
            m_cropStartRect.left() + static_cast<int>(std::lround(delta.x())), 0,
            imageWidth - m_cropStartRect.width());
        const int newTop = std::clamp(
            m_cropStartRect.top() + static_cast<int>(std::lround(delta.y())), 0,
            imageHeight - m_cropStartRect.height());
        setCropRectInternal(
            QRect(newLeft, newTop, m_cropStartRect.width(), m_cropStartRect.height()));
        return;
    }

    // Side handles (Left, Right, Top, Bottom).
    if (m_cropAspectRatio <= 0.0) {
        int left = m_cropStartRect.left();
        int top = m_cropStartRect.top();
        int right = m_cropStartRect.right();
        int bottom = m_cropStartRect.bottom();

        if (m_cropDragMode == CropDragMode::Left) {
            left = std::clamp(static_cast<int>(std::lround(imagePos.x())), 0, right);
        } else if (m_cropDragMode == CropDragMode::Right) {
            right = std::clamp(static_cast<int>(std::lround(imagePos.x())) - 1, left,
                               imageWidth - 1);
        } else if (m_cropDragMode == CropDragMode::Top) {
            top = std::clamp(static_cast<int>(std::lround(imagePos.y())), 0, bottom);
        } else if (m_cropDragMode == CropDragMode::Bottom) {
            bottom = std::clamp(static_cast<int>(std::lround(imagePos.y())) - 1, top,
                                imageHeight - 1);
        }

        setCropRectInternal(QRect(QPoint(left, top), QPoint(right, bottom)));
        return;
    }

    // Side handles with locked aspect ratio.
    const double imageWidthF = static_cast<double>(imageWidth);
    const double imageHeightF = static_cast<double>(imageHeight);

    if (m_cropDragMode == CropDragMode::Left || m_cropDragMode == CropDragMode::Right) {
        const double centerY =
            static_cast<double>(m_cropStartRect.top()) + m_cropStartRect.height() * 0.5;
        const double fixedX = m_cropDragMode == CropDragMode::Right
                                  ? static_cast<double>(m_cropStartRect.left())
                                  : static_cast<double>(m_cropStartRect.right() + 1);
        const double maxWidth =
            m_cropDragMode == CropDragMode::Right ? (imageWidthF - fixedX) : fixedX;

        double widthValue = m_cropDragMode == CropDragMode::Right ? (imagePos.x() - fixedX)
                                                                  : (fixedX - imagePos.x());
        widthValue = std::clamp(widthValue, 1.0, maxWidth);
        double heightValue = widthValue / m_cropAspectRatio;
        if (heightValue > imageHeightF) {
            heightValue = imageHeightF;
            widthValue = heightValue * m_cropAspectRatio;
        }

        const int cropWidth = std::clamp(static_cast<int>(std::lround(widthValue)), 1, imageWidth);
        const int cropHeight =
            std::clamp(static_cast<int>(std::lround(heightValue)), 1, imageHeight);
        const int left = m_cropDragMode == CropDragMode::Right
                             ? std::clamp(m_cropStartRect.left(), 0, imageWidth - cropWidth)
                             : std::clamp(m_cropStartRect.right() + 1 - cropWidth, 0,
                                          imageWidth - cropWidth);
        const int top = std::clamp(static_cast<int>(std::lround(centerY - cropHeight * 0.5)), 0,
                                   imageHeight - cropHeight);
        setCropRectInternal(QRect(left, top, cropWidth, cropHeight));
    } else if (m_cropDragMode == CropDragMode::Top || m_cropDragMode == CropDragMode::Bottom) {
        const double centerX =
            static_cast<double>(m_cropStartRect.left()) + m_cropStartRect.width() * 0.5;
        const double fixedY = m_cropDragMode == CropDragMode::Bottom
                                  ? static_cast<double>(m_cropStartRect.top())
                                  : static_cast<double>(m_cropStartRect.bottom() + 1);
        const double maxHeight =
            m_cropDragMode == CropDragMode::Bottom ? (imageHeightF - fixedY) : fixedY;

        double heightValue = m_cropDragMode == CropDragMode::Bottom ? (imagePos.y() - fixedY)
                                                                    : (fixedY - imagePos.y());
        heightValue = std::clamp(heightValue, 1.0, maxHeight);
        double widthValue = heightValue * m_cropAspectRatio;
        if (widthValue > imageWidthF) {
            widthValue = imageWidthF;
            heightValue = widthValue / m_cropAspectRatio;
        }

        const int cropWidth = std::clamp(static_cast<int>(std::lround(widthValue)), 1, imageWidth);
        const int cropHeight =
            std::clamp(static_cast<int>(std::lround(heightValue)), 1, imageHeight);
        const int left = std::clamp(static_cast<int>(std::lround(centerX - cropWidth * 0.5)), 0,
                                    imageWidth - cropWidth);
        const int top = m_cropDragMode == CropDragMode::Bottom
                            ? std::clamp(m_cropStartRect.top(), 0, imageHeight - cropHeight)
                            : std::clamp(m_cropStartRect.bottom() + 1 - cropHeight, 0,
                                         imageHeight - cropHeight);
        setCropRectInternal(QRect(left, top, cropWidth, cropHeight));
    }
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
