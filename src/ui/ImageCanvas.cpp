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

    const double availableW = std::max(1.0, static_cast<double>(width()) - kFitPaddingPixels * 2.0);
    const double availableH =
        std::max(1.0, static_cast<double>(height()) - kFitPaddingPixels * 2.0);
    const double scaleX = availableW / static_cast<double>(m_image.width());
    const double scaleY = availableH / static_cast<double>(m_image.height());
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

    const QRectF imgWidgetRect = imageRectInWidget();

    painter.save();
    painter.setClipRect(imgWidgetRect);
    painter.fillRect(imgWidgetRect, m_checkerBrush);
    painter.restore();

    const bool useSmoothTransform = m_zoomFactor < kNearestNeighborZoomThreshold;
    painter.setRenderHint(QPainter::SmoothPixmapTransform, useSmoothTransform);
    painter.drawImage(imgWidgetRect, m_image);

    painter.setPen(QPen(QColor(80, 80, 80), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(imgWidgetRect);

    if (m_toolMode == ToolMode::Crop && hasCropSelection()) {
        paintCropOverlay(painter, imgWidgetRect);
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
        const QPointF imgPos = clampToImageBounds(widgetToImage(widgetPos), m_image.size());

        m_cropDragStartImagePos = imgPos;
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
            m_cropAnchor = imgPos;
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
    const QPointF imgPos = widgetToImage(widgetPos);
    const QPoint pixelPos(static_cast<int>(std::floor(imgPos.x())),
                          static_cast<int>(std::floor(imgPos.y())));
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
        updateCropDrag(clampToImageBounds(imgPos, m_image.size()));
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
    const QRectF imgRect = imageRectInWidget();
    return QPointF((widgetPos.x() - imgRect.left()) / m_zoomFactor,
                   (widgetPos.y() - imgRect.top()) / m_zoomFactor);
}

QPointF ImageCanvas::imageToWidget(const QPointF& imagePos) const {
    const QRectF imgRect = imageRectInWidget();
    return QPointF(imgRect.left() + imagePos.x() * m_zoomFactor,
                   imgRect.top() + imagePos.y() * m_zoomFactor);
}

void ImageCanvas::zoomAt(double newZoom, const QPointF& anchorWidgetPos) {
    const double clampedZoom = std::clamp(newZoom, kMinZoom, kMaxZoom);
    if (std::abs(clampedZoom - m_zoomFactor) <= 1e-6) {
        return;
    }

    if (!m_image.isNull()) {
        const QPointF imgAnchor = widgetToImage(anchorWidgetPos);
        m_zoomFactor = clampedZoom;

        const QSizeF scaledSize = QSizeF(m_image.size()) * m_zoomFactor;
        const QPointF baseTopLeft((static_cast<double>(width()) - scaledSize.width()) * 0.5,
                                  (static_cast<double>(height()) - scaledSize.height()) * 0.5);
        const QPointF newAnchorBasePos = baseTopLeft + imgAnchor * m_zoomFactor;
        m_panOffset = anchorWidgetPos - newAnchorBasePos;
    } else {
        m_zoomFactor = clampedZoom;
    }

    update();
    emit zoomChanged(m_zoomFactor);
}

void ImageCanvas::paintCropOverlay(QPainter& painter, const QRectF& imgWidgetRect) const {
    const QPointF topLeft = imageToWidget(QPointF(m_cropRect.left(), m_cropRect.top()));
    const QPointF bottomRight =
        imageToWidget(QPointF(m_cropRect.right() + 1, m_cropRect.bottom() + 1));
    const QRectF cropWidgetRect(topLeft, bottomRight);

    // Darken image areas outside the crop selection.
    const QColor maskColor(0, 0, 0, 125);
    painter.save();
    painter.setClipRect(imgWidgetRect);
    painter.fillRect(QRectF(imgWidgetRect.left(), imgWidgetRect.top(), imgWidgetRect.width(),
                            cropWidgetRect.top() - imgWidgetRect.top()),
                     maskColor);
    painter.fillRect(QRectF(imgWidgetRect.left(), cropWidgetRect.bottom(), imgWidgetRect.width(),
                            imgWidgetRect.bottom() - cropWidgetRect.bottom()),
                     maskColor);
    painter.fillRect(QRectF(imgWidgetRect.left(), cropWidgetRect.top(),
                            cropWidgetRect.left() - imgWidgetRect.left(), cropWidgetRect.height()),
                     maskColor);
    painter.fillRect(QRectF(cropWidgetRect.right(), cropWidgetRect.top(),
                            imgWidgetRect.right() - cropWidgetRect.right(),
                            cropWidgetRect.height()),
                     maskColor);
    painter.restore();

    // Rule-of-thirds guides.
    if (cropWidgetRect.width() > 24.0 && cropWidgetRect.height() > 24.0) {
        painter.setPen(QPen(QColor(255, 255, 255, 110), 1.0, Qt::DashLine));
        const double thirdW = cropWidgetRect.width() / 3.0;
        const double thirdH = cropWidgetRect.height() / 3.0;
        painter.drawLine(QPointF(cropWidgetRect.left() + thirdW, cropWidgetRect.top()),
                         QPointF(cropWidgetRect.left() + thirdW, cropWidgetRect.bottom()));
        painter.drawLine(QPointF(cropWidgetRect.left() + 2.0 * thirdW, cropWidgetRect.top()),
                         QPointF(cropWidgetRect.left() + 2.0 * thirdW, cropWidgetRect.bottom()));
        painter.drawLine(QPointF(cropWidgetRect.left(), cropWidgetRect.top() + thirdH),
                         QPointF(cropWidgetRect.right(), cropWidgetRect.top() + thirdH));
        painter.drawLine(QPointF(cropWidgetRect.left(), cropWidgetRect.top() + 2.0 * thirdH),
                         QPointF(cropWidgetRect.right(), cropWidgetRect.top() + 2.0 * thirdH));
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
    const double imgW = static_cast<double>(m_image.width());
    const double imgH = static_cast<double>(m_image.height());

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
    const double maxW = signX > 0.0 ? (imgW - anchor.x()) : anchor.x();
    const double maxH = signY > 0.0 ? (imgH - anchor.y()) : anchor.y();

    double w = std::abs(dx);
    double h = std::abs(dy);
    if (w / m_cropAspectRatio >= h) {
        h = w / m_cropAspectRatio;
    } else {
        w = h * m_cropAspectRatio;
    }

    if (w > maxW) {
        w = maxW;
        h = w / m_cropAspectRatio;
    }
    if (h > maxH) {
        h = maxH;
        w = h * m_cropAspectRatio;
    }

    const int iw = std::clamp(static_cast<int>(std::lround(w)), 0, m_image.width());
    const int ih = std::clamp(static_cast<int>(std::lround(h)), 0, m_image.height());
    if (iw < 1 || ih < 1) {
        return QRect();
    }

    const double endX = anchor.x() + signX * static_cast<double>(iw);
    const double endY = anchor.y() + signY * static_cast<double>(ih);
    const int left =
        std::clamp(static_cast<int>(std::lround(std::min(anchor.x(), endX))), 0, m_image.width() - iw);
    const int top = std::clamp(static_cast<int>(std::lround(std::min(anchor.y(), endY))), 0,
                               m_image.height() - ih);

    return QRect(left, top, iw, ih);
}

void ImageCanvas::updateCropDrag(const QPointF& imagePos) {
    const int imgW = m_image.width();
    const int imgH = m_image.height();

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
            imgW - m_cropStartRect.width());
        const int newTop = std::clamp(
            m_cropStartRect.top() + static_cast<int>(std::lround(delta.y())), 0,
            imgH - m_cropStartRect.height());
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
            right = std::clamp(static_cast<int>(std::lround(imagePos.x())) - 1, left, imgW - 1);
        } else if (m_cropDragMode == CropDragMode::Top) {
            top = std::clamp(static_cast<int>(std::lround(imagePos.y())), 0, bottom);
        } else if (m_cropDragMode == CropDragMode::Bottom) {
            bottom = std::clamp(static_cast<int>(std::lround(imagePos.y())) - 1, top, imgH - 1);
        }

        setCropRectInternal(QRect(QPoint(left, top), QPoint(right, bottom)));
        return;
    }

    // Side handles with locked aspect ratio.
    const double dImgW = static_cast<double>(imgW);
    const double dImgH = static_cast<double>(imgH);

    if (m_cropDragMode == CropDragMode::Left || m_cropDragMode == CropDragMode::Right) {
        const double centerY =
            static_cast<double>(m_cropStartRect.top()) + m_cropStartRect.height() * 0.5;
        const double fixedX = m_cropDragMode == CropDragMode::Right
                                  ? static_cast<double>(m_cropStartRect.left())
                                  : static_cast<double>(m_cropStartRect.right() + 1);
        const double maxW = m_cropDragMode == CropDragMode::Right ? (dImgW - fixedX) : fixedX;

        double w = m_cropDragMode == CropDragMode::Right ? (imagePos.x() - fixedX)
                                                         : (fixedX - imagePos.x());
        w = std::clamp(w, 1.0, maxW);
        double h = w / m_cropAspectRatio;
        if (h > dImgH) {
            h = dImgH;
            w = h * m_cropAspectRatio;
        }

        const int iw = std::clamp(static_cast<int>(std::lround(w)), 1, imgW);
        const int ih = std::clamp(static_cast<int>(std::lround(h)), 1, imgH);
        const int left = m_cropDragMode == CropDragMode::Right
                             ? std::clamp(m_cropStartRect.left(), 0, imgW - iw)
                             : std::clamp(m_cropStartRect.right() + 1 - iw, 0, imgW - iw);
        const int top =
            std::clamp(static_cast<int>(std::lround(centerY - ih * 0.5)), 0, imgH - ih);
        setCropRectInternal(QRect(left, top, iw, ih));
    } else if (m_cropDragMode == CropDragMode::Top || m_cropDragMode == CropDragMode::Bottom) {
        const double centerX =
            static_cast<double>(m_cropStartRect.left()) + m_cropStartRect.width() * 0.5;
        const double fixedY = m_cropDragMode == CropDragMode::Bottom
                                  ? static_cast<double>(m_cropStartRect.top())
                                  : static_cast<double>(m_cropStartRect.bottom() + 1);
        const double maxH = m_cropDragMode == CropDragMode::Bottom ? (dImgH - fixedY) : fixedY;

        double h = m_cropDragMode == CropDragMode::Bottom ? (imagePos.y() - fixedY)
                                                          : (fixedY - imagePos.y());
        h = std::clamp(h, 1.0, maxH);
        double w = h * m_cropAspectRatio;
        if (w > dImgW) {
            w = dImgW;
            h = w / m_cropAspectRatio;
        }

        const int iw = std::clamp(static_cast<int>(std::lround(w)), 1, imgW);
        const int ih = std::clamp(static_cast<int>(std::lround(h)), 1, imgH);
        const int left =
            std::clamp(static_cast<int>(std::lround(centerX - iw * 0.5)), 0, imgW - iw);
        const int top = m_cropDragMode == CropDragMode::Bottom
                            ? std::clamp(m_cropStartRect.top(), 0, imgH - ih)
                            : std::clamp(m_cropStartRect.bottom() + 1 - ih, 0, imgH - ih);
        setCropRectInternal(QRect(left, top, iw, ih));
    }
}

void ImageCanvas::applyAspectRatioToSelection() {
    if (m_image.isNull() || m_cropAspectRatio <= 0.0) {
        return;
    }

    const QRect baseRect = hasCropSelection() ? m_cropRect : m_image.rect();
    const QPointF center = QRectF(baseRect).center();

    double w = static_cast<double>(baseRect.width());
    double h = w / m_cropAspectRatio;
    if (h > static_cast<double>(baseRect.height())) {
        h = static_cast<double>(baseRect.height());
        w = h * m_cropAspectRatio;
    }

    if (w > static_cast<double>(m_image.width())) {
        w = static_cast<double>(m_image.width());
        h = w / m_cropAspectRatio;
    }
    if (h > static_cast<double>(m_image.height())) {
        h = static_cast<double>(m_image.height());
        w = h * m_cropAspectRatio;
    }

    const int iw = std::clamp(static_cast<int>(std::lround(w)), 1, m_image.width());
    const int ih = std::clamp(static_cast<int>(std::lround(h)), 1, m_image.height());
    const int left =
        std::clamp(static_cast<int>(std::lround(center.x() - iw * 0.5)), 0, m_image.width() - iw);
    const int top =
        std::clamp(static_cast<int>(std::lround(center.y() - ih * 0.5)), 0, m_image.height() - ih);

    setCropRectInternal(QRect(left, top, iw, ih));
}

void ImageCanvas::setCropRectInternal(const QRect& rect) {
    if (m_cropRect == rect) {
        return;
    }

    m_cropRect = rect;
    update();
    emit cropSelectionChanged(m_cropRect);
}
