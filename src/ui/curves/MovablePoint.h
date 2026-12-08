#pragma once

#include <QColor>
#include <QGraphicsObject>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>

class QGraphicsSceneMouseEvent;
class QPainter;
class QStyleOptionGraphicsItem;
class QWidget;

class MovablePoint : public QGraphicsObject {
    Q_OBJECT

public:
    /// @brief Constructs a draggable curve control point at scene coordinates (x, y).
    MovablePoint(qreal x, qreal y, qreal diameter, QGraphicsItem* parent = nullptr);

    /// @brief Returns the bounding rectangle including interactive hit padding.
    QRectF boundingRect() const override;

    /// @brief Paints the circular control point marker.
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget = nullptr) override;

    /// @brief Sets the outline color of the control point.
    void setColor(const QColor& color);

    /// @brief Restricts horizontal movement to [minX, maxX] in scene coordinates.
    void setHorizontalBounds(qreal minX, qreal maxX);

    /// @brief Sets whether this point can be removed via right-click.
    void setDeletable(bool deletable);

    /// @brief Sets extra hit-test padding around the visible circle for easier grabbing.
    void setHitPadding(qreal padding);

signals:
    /// @brief Emitted after the point has moved to a new scene position.
    void positionChanged(const QPointF& pos);

    /// @brief Emitted when the user right-clicks a deletable point.
    void deleteRequested(MovablePoint* point);

protected:
    /// @brief Snaps and clamps point coordinates during interactive dragging.
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

    /// @brief Handles right-click deletion requests and delegates left-click dragging.
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;

    /// @brief Returns the expanded circular hit-testing shape.
    QPainterPath shape() const override;

    /// @brief Checks whether point lies within the circular hit-testing shape.
    bool contains(const QPointF& point) const override;

private:
    qreal m_diameter = 7.0;
    qreal m_minX = 0.0;
    qreal m_maxX = 255.0;
    qreal m_hitPadding = 7.0;
    bool m_deletable = true;
    QColor m_color = Qt::black;
};
