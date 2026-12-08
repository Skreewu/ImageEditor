#include "ui/curves/MovablePoint.h"

#include <QCursor>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QWidget>

#include <algorithm>
#include <cmath>

MovablePoint::MovablePoint(qreal x, qreal y, qreal diameter, QGraphicsItem* parent)
    : QGraphicsObject(parent), m_diameter(diameter) {
    setPos(x, y);
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setFlag(QGraphicsItem::ItemSendsScenePositionChanges, true);
    setCursor(Qt::PointingHandCursor);
}

QRectF MovablePoint::boundingRect() const {
    const qreal half = m_diameter * 0.5 + m_hitPadding;
    return QRectF(-half, -half, half * 2.0, half * 2.0);
}

QPainterPath MovablePoint::shape() const {
    QPainterPath path;
    const qreal radius = m_diameter * 0.5 + m_hitPadding;
    path.addEllipse(QPointF(0.0, 0.0), radius, radius);
    return path;
}

bool MovablePoint::contains(const QPointF& point) const {
    return shape().contains(point);
}

void MovablePoint::paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
                         QWidget* widget) {
    Q_UNUSED(option)

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(QPen(m_color, 1.5));
    const QColor fillColor = widget ? widget->palette().color(QPalette::Base) : Qt::white;
    painter->setBrush(fillColor);

    const qreal half = m_diameter * 0.5;
    painter->drawEllipse(QRectF(-half, -half, m_diameter, m_diameter));
}

void MovablePoint::setColor(const QColor& color) {
    m_color = color;
    update();
}

void MovablePoint::setHorizontalBounds(qreal minX, qreal maxX) {
    m_minX = minX;
    m_maxX = maxX;
}

void MovablePoint::setDeletable(bool deletable) {
    m_deletable = deletable;
}

void MovablePoint::setHitPadding(qreal padding) {
    prepareGeometryChange();
    m_hitPadding = padding;
    update();
}

QVariant MovablePoint::itemChange(GraphicsItemChange change, const QVariant& value) {
    if (change == QGraphicsItem::ItemPositionChange) {
        QPointF newPos = value.toPointF();
        const qreal clampedX = std::clamp(std::round(newPos.x()), m_minX, m_maxX);
        const qreal clampedY = std::clamp(std::round(newPos.y()), 0.0, 255.0);
        newPos.setX(clampedX);
        newPos.setY(clampedY);
        return newPos;
    }

    if (change == QGraphicsItem::ItemPositionHasChanged) {
        emit positionChanged(pos());
    }

    return QGraphicsObject::itemChange(change, value);
}

void MovablePoint::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    if (event->button() == Qt::RightButton) {
        if (m_deletable) {
            emit deleteRequested(this);
        }
        event->accept();
        return;
    }

    QGraphicsObject::mousePressEvent(event);
}
