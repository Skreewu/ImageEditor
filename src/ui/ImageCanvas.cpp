#include "ui/ImageCanvas.h"

#include <QPaintEvent>
#include <QPainter>
#include <QRectF>

ImageCanvas::ImageCanvas(QWidget* parent) : QWidget(parent) {
    setMinimumSize(320, 240);
}

void ImageCanvas::setImage(const QImage& image) {
    m_image = image;
    update();
}

void ImageCanvas::setZoomFactor(double zoomFactor) {
    m_zoomFactor = zoomFactor > 0.05 ? zoomFactor : 0.05;
    update();
}

double ImageCanvas::zoomFactor() const {
    return m_zoomFactor;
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

    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const QSizeF scaledSize = QSizeF(m_image.size()) * m_zoomFactor;
    const QPointF topLeft((width() - scaledSize.width()) * 0.5,
                          (height() - scaledSize.height()) * 0.5);
    painter.drawImage(QRectF(topLeft, scaledSize), m_image);
}
