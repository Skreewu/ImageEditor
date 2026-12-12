#include "ui/curves/CurvesWidget.h"

#include "ui/curves/MovablePoint.h"

#include <QBrush>
#include <QEvent>
#include <QFrame>
#include <QGraphicsLineItem>
#include <QGraphicsPathItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr qreal kMaxCoordinate = static_cast<qreal>(CurveModel::kMaxLevel);
constexpr qreal kSceneMargin = 8.0;
constexpr int kMinGraphSize = 200;
constexpr int kPreferredGraphSize = 248;
constexpr int kMaxGraphSize = 264;

class SquareGraphicsView : public QGraphicsView {
public:
    explicit SquareGraphicsView(QGraphicsScene* scene, QWidget* parent = nullptr)
        : QGraphicsView(scene, parent) {
        QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        setMinimumSize(kMinGraphSize, kMinGraphSize);
        setMaximumSize(kMaxGraphSize, kMaxGraphSize);
    }

    QSize sizeHint() const override {
        return QSize(kPreferredGraphSize, kPreferredGraphSize);
    }

    bool hasHeightForWidth() const override {
        return true;
    }

    int heightForWidth(int width) const override {
        return std::clamp(width, kMinGraphSize, kMaxGraphSize);
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        QGraphicsView::resizeEvent(event);
        if (scene()) {
            fitInView(scene()->sceneRect(), Qt::KeepAspectRatio);
        }
    }
};

} // namespace

CurvesWidget::CurvesWidget(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);

    m_scene = new QGraphicsScene(-kSceneMargin, -kSceneMargin, kMaxCoordinate + kSceneMargin * 2.0,
                                 kMaxCoordinate + kSceneMargin * 2.0, this);
    m_scene->setBackgroundBrush(Qt::NoBrush);

    m_graphicsView = new SquareGraphicsView(m_scene, this);
    m_graphicsView->setRenderHint(QPainter::Antialiasing, true);
    m_graphicsView->setDragMode(QGraphicsView::NoDrag);
    m_graphicsView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_graphicsView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_graphicsView->setFrameShape(QFrame::StyledPanel);
    m_graphicsView->setFrameShadow(QFrame::Sunken);
    m_graphicsView->setMouseTracking(true);
    m_graphicsView->viewport()->setMouseTracking(true);

    rebuildGrid();

    // Subtle identity diagonal reference line from (0, 255) to (255, 0).
    m_identityLineItem = m_scene->addLine(0.0, kMaxCoordinate, kMaxCoordinate, 0.0);
    m_identityLineItem->setZValue(-1.5);

    m_borderItem = m_scene->addRect(0.0, 0.0, kMaxCoordinate, kMaxCoordinate);
    m_borderItem->setZValue(-0.5);

    m_coordinateLabel = new QLabel(tr("In: -, Out: -"), this);
    m_coordinateLabel->setAlignment(Qt::AlignCenter);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(m_graphicsView, 0, Qt::AlignHCenter);
    layout->addWidget(m_coordinateLabel);

    m_scene->installEventFilter(this);
    applyApplicationPalette();
}

CurvesWidget::~CurvesWidget() = default;

void CurvesWidget::addChannel(const QString& name, const QColor& curveColor,
                              const QColor& histogramColor) {
    auto channel = std::make_unique<ChannelData>();
    channel->name = name;
    channel->curveColor = curveColor;
    channel->histogramColor = histogramColor;

    channel->histogramItem = new QGraphicsPathItem();
    channel->histogramItem->setPen(Qt::NoPen);
    channel->histogramItem->setBrush(QBrush(histogramColor));
    channel->histogramItem->setZValue(-2.0);
    channel->histogramItem->hide();
    m_scene->addItem(channel->histogramItem);

    channel->curveItem = new QGraphicsPathItem();
    channel->curveItem->setPen(QPen(curveColor, m_activeCurveWidth));
    channel->curveItem->setZValue(1.0);
    m_scene->addItem(channel->curveItem);

    initializeDefaultPoints(*channel);
    recomputeChannelCurve(*channel);

    const bool isFirst = m_channels.empty();
    m_channels.push_back(std::move(channel));

    if (isFirst) {
        m_activeChannelIndex = 0;
    }

    updateVisualAppearance();
}

void CurvesWidget::setChannelColors(int index, const QColor& curveColor,
                                    const QColor& histogramColor) {
    if (index < 0 || index >= static_cast<int>(m_channels.size())) {
        return;
    }

    ChannelData& channel = *m_channels[static_cast<size_t>(index)];
    channel.curveColor = curveColor;
    channel.histogramColor = histogramColor;

    if (channel.histogramItem) {
        channel.histogramItem->setBrush(QBrush(histogramColor));
    }

    for (MovablePoint* point : channel.points) {
        point->setColor(curveColor);
    }

    updateVisualAppearance();
}

int CurvesWidget::channelCount() const {
    return static_cast<int>(m_channels.size());
}

void CurvesWidget::setActiveChannel(int index) {
    if (index < 0 || index >= static_cast<int>(m_channels.size()) || index == m_activeChannelIndex) {
        return;
    }

    m_activeChannelIndex = index;
    updateVisualAppearance();
}

int CurvesWidget::activeChannel() const {
    return m_activeChannelIndex;
}

void CurvesWidget::setChannelHistogram(int index, const CurvesProcessor::Histogram& histogram) {
    if (index < 0 || index >= static_cast<int>(m_channels.size())) {
        return;
    }

    ChannelData& channel = *m_channels[static_cast<size_t>(index)];

    // Prefer interior bin max [1..254] so extreme clipped black/white spikes do not crush midtones.
    int maxCount = 0;
    for (size_t i = 1; i + 1 < histogram.size(); ++i) {
        maxCount = std::max(maxCount, histogram[i]);
    }
    if (maxCount == 0) {
        for (int count : histogram) {
            maxCount = std::max(maxCount, count);
        }
    }

    if (maxCount <= 0) {
        channel.histogramItem->setPath(QPainterPath());
        return;
    }

    constexpr double kMaxBarHeight = 244.0;
    QPainterPath histogramPath;
    histogramPath.moveTo(0.0, kMaxCoordinate);
    for (int i = 0; i < CurveModel::kLutSize; ++i) {
        const double scaledHeight =
            std::min(kMaxCoordinate, (static_cast<double>(histogram[static_cast<size_t>(i)]) *
                                      kMaxBarHeight) /
                                         static_cast<double>(maxCount));
        histogramPath.lineTo(static_cast<qreal>(i), kMaxCoordinate - scaledHeight);
    }
    histogramPath.lineTo(kMaxCoordinate, kMaxCoordinate);
    histogramPath.closeSubpath();

    channel.histogramItem->setPath(histogramPath);
    updateVisualAppearance();
}

void CurvesWidget::setHistograms(const CurvesProcessor::ImageHistograms& histograms) {
    if (m_channels.size() >= 1) {
        setChannelHistogram(0, histograms.luminance);
    }
    if (m_channels.size() >= 2) {
        setChannelHistogram(1, histograms.red);
    }
    if (m_channels.size() >= 3) {
        setChannelHistogram(2, histograms.green);
    }
    if (m_channels.size() >= 4) {
        setChannelHistogram(3, histograms.blue);
    }
}

void CurvesWidget::clearHistograms() {
    for (auto& channel : m_channels) {
        if (channel->histogramItem) {
            channel->histogramItem->setPath(QPainterPath());
        }
    }
}

CurveModel::Lut CurvesWidget::channelLut(int index) const {
    if (index < 0 || index >= static_cast<int>(m_channels.size())) {
        return CurveModel::identityLut();
    }
    return m_channels[static_cast<size_t>(index)]->lut;
}

CurvesProcessor::CurvesLuts CurvesWidget::allLuts() const {
    CurvesProcessor::CurvesLuts luts;
    if (m_channels.size() >= 1) {
        luts.master = m_channels[0]->lut;
    }
    if (m_channels.size() >= 2) {
        luts.red = m_channels[1]->lut;
    }
    if (m_channels.size() >= 3) {
        luts.green = m_channels[2]->lut;
    }
    if (m_channels.size() >= 4) {
        luts.blue = m_channels[3]->lut;
    }
    return luts;
}

bool CurvesWidget::isChannelIdentity(int index) const {
    const int target = index < 0 ? m_activeChannelIndex : index;
    if (target < 0 || target >= static_cast<int>(m_channels.size())) {
        return true;
    }
    return CurveModel::isIdentityLut(m_channels[static_cast<size_t>(target)]->lut);
}

bool CurvesWidget::isAllIdentity() const {
    for (const auto& channel : m_channels) {
        if (!CurveModel::isIdentityLut(channel->lut)) {
            return false;
        }
    }
    return true;
}

void CurvesWidget::resetChannel(int index) {
    const int target = index < 0 ? m_activeChannelIndex : index;
    if (target < 0 || target >= static_cast<int>(m_channels.size())) {
        return;
    }

    ChannelData& channel = *m_channels[static_cast<size_t>(target)];
    clearChannelPoints(channel);
    initializeDefaultPoints(channel);
    recomputeChannelCurve(channel);
    updateVisualAppearance();

    emit lutChanged(target, channel.lut);
    emit curvesChanged();
}

void CurvesWidget::resetAllCurves() {
    if (m_channels.empty()) {
        return;
    }

    for (size_t i = 0; i < m_channels.size(); ++i) {
        ChannelData& channel = *m_channels[i];
        clearChannelPoints(channel);
        initializeDefaultPoints(channel);
        recomputeChannelCurve(channel);
        emit lutChanged(static_cast<int>(i), channel.lut);
    }

    updateVisualAppearance();
    emit curvesChanged();
}

void CurvesWidget::setGridStep(int step) {
    const int clamped = std::clamp(step, 8, 128);
    if (m_gridStep == clamped) {
        return;
    }

    m_gridStep = clamped;
    rebuildGrid();
}

QVector<QVector<QPointF>> CurvesWidget::savePoints() const {
    QVector<QVector<QPointF>> result;
    result.reserve(static_cast<qsizetype>(m_channels.size()));

    for (const auto& channel : m_channels) {
        QVector<QPointF> channelPoints;
        channelPoints.reserve(static_cast<qsizetype>(channel->points.size()));
        for (const MovablePoint* point : channel->points) {
            const QPointF pointPosition = point->pos();
            channelPoints.append(QPointF(pointPosition.x(), sceneToBrightnessY(pointPosition.y())));
        }
        result.append(channelPoints);
    }

    return result;
}

void CurvesWidget::loadPoints(const QVector<QVector<QPointF>>& points) {
    if (static_cast<size_t>(points.size()) != m_channels.size()) {
        return;
    }

    for (size_t i = 0; i < m_channels.size(); ++i) {
        ChannelData& channel = *m_channels[i];
        const QVector<QPointF>& sourcePoints = points[static_cast<qsizetype>(i)];

        clearChannelPoints(channel);

        if (sourcePoints.size() < 2) {
            initializeDefaultPoints(channel);
        } else {
            for (const QPointF& brightnessPoint : sourcePoints) {
                const qreal x = std::clamp(std::round(brightnessPoint.x()), 0.0, kMaxCoordinate);
                const qreal y = brightnessToSceneY(
                    std::clamp(std::round(brightnessPoint.y()), 0.0, kMaxCoordinate));
                MovablePoint* point = createPoint(x, y, channel.curveColor, true);
                channel.points.push_back(point);
            }

            sortChannelPoints(channel);
            channel.points.front()->setDeletable(false);
            channel.points.back()->setDeletable(false);
            updatePointBounds(channel);
        }

        recomputeChannelCurve(channel);
        emit lutChanged(static_cast<int>(i), channel.lut);
    }

    updateVisualAppearance();
    emit curvesChanged();
}

void CurvesWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    fitGraphInView();
}

void CurvesWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    fitGraphInView();
}

void CurvesWidget::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange ||
        event->type() == QEvent::ApplicationPaletteChange ||
        event->type() == QEvent::StyleChange) {
        applyApplicationPalette();
    } else if (event->type() == QEvent::LanguageChange) {
        m_coordinateLabel->setText(tr("In: -, Out: -"));
    }
}

bool CurvesWidget::eventFilter(QObject* watched, QEvent* event) {
    if (watched != m_scene) {
        return QWidget::eventFilter(watched, event);
    }

    if (event->type() == QEvent::GraphicsSceneMouseMove) {
        auto* mouseEvent = static_cast<QGraphicsSceneMouseEvent*>(event);
        const QPointF scenePosition = mouseEvent->scenePos();
        if (scenePosition.x() >= 0.0 && scenePosition.x() <= kMaxCoordinate &&
            scenePosition.y() >= 0.0 && scenePosition.y() <= kMaxCoordinate) {
            const int inputLevel = static_cast<int>(std::lround(scenePosition.x()));
            const int outputLevel =
                static_cast<int>(std::lround(sceneToBrightnessY(scenePosition.y())));
            m_coordinateLabel->setText(tr("In: %1, Out: %2").arg(inputLevel).arg(outputLevel));
        } else {
            m_coordinateLabel->setText(tr("In: -, Out: -"));
        }
        return false;
    }

    if (event->type() == QEvent::GraphicsSceneMousePress) {
        if (!isEnabled()) {
            return false;
        }
        auto* mouseEvent = static_cast<QGraphicsSceneMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton || m_activeChannelIndex < 0 ||
            m_activeChannelIndex >= static_cast<int>(m_channels.size())) {
            return false;
        }

        const QPointF scenePosition = mouseEvent->scenePos();
        if (scenePosition.x() < 0.0 || scenePosition.x() > kMaxCoordinate ||
            scenePosition.y() < 0.0 || scenePosition.y() > kMaxCoordinate) {
            return false;
        }

        // Let QGraphicsScene drag an existing point if one is already under the cursor.
        const QList<QGraphicsItem*> itemsUnder = m_scene->items(scenePosition);
        for (QGraphicsItem* item : itemsUnder) {
            if (dynamic_cast<MovablePoint*>(item) != nullptr) {
                return false;
            }
        }

        ChannelData& channel = *m_channels[static_cast<size_t>(m_activeChannelIndex)];
        const qreal newX = std::clamp(std::round(scenePosition.x()), 1.0, kMaxCoordinate - 1.0);
        const qreal newY = std::clamp(std::round(scenePosition.y()), 0.0, kMaxCoordinate);

        // Avoid placing two points on the same integer X column.
        for (const MovablePoint* existing : channel.points) {
            if (std::abs(existing->pos().x() - newX) < 1.0) {
                return false;
            }
        }

        MovablePoint* newPoint = createPoint(newX, newY, channel.curveColor, true);
        channel.points.push_back(newPoint);
        sortChannelPoints(channel);
        updatePointBounds(channel);
        recomputeChannelCurve(channel);

        emit lutChanged(m_activeChannelIndex, channel.lut);
        emit curvesChanged();

        // Return false so QGraphicsScene immediately grabs the new point for fluid dragging.
        return false;
    }

    return QWidget::eventFilter(watched, event);
}

void CurvesWidget::onPointMoved() {
    if (m_activeChannelIndex < 0 || m_activeChannelIndex >= static_cast<int>(m_channels.size())) {
        return;
    }

    ChannelData& channel = *m_channels[static_cast<size_t>(m_activeChannelIndex)];
    updatePointBounds(channel);
    recomputeChannelCurve(channel);

    emit lutChanged(m_activeChannelIndex, channel.lut);
    emit curvesChanged();
}

void CurvesWidget::onPointDelete(MovablePoint* point) {
    if (!point || m_activeChannelIndex < 0 ||
        m_activeChannelIndex >= static_cast<int>(m_channels.size())) {
        return;
    }

    ChannelData& channel = *m_channels[static_cast<size_t>(m_activeChannelIndex)];
    auto it = std::find(channel.points.begin(), channel.points.end(), point);
    if (it == channel.points.end() || channel.points.size() <= 2) {
        return;
    }

    channel.points.erase(it);
    m_scene->removeItem(point);
    disconnect(point, nullptr, this, nullptr);
    point->deleteLater();

    updatePointBounds(channel);
    recomputeChannelCurve(channel);

    emit lutChanged(m_activeChannelIndex, channel.lut);
    emit curvesChanged();
}

double CurvesWidget::sceneToBrightnessY(double sceneY) {
    return kMaxCoordinate - sceneY;
}

double CurvesWidget::brightnessToSceneY(double brightnessY) {
    return kMaxCoordinate - brightnessY;
}

MovablePoint* CurvesWidget::createPoint(qreal sceneX, qreal sceneY, const QColor& color,
                                        bool deletable) {
    auto* point = new MovablePoint(sceneX, sceneY, m_pointDiameter);
    point->setColor(color);
    point->setDeletable(deletable);
    point->setZValue(3.0);
    m_scene->addItem(point);

    connect(point, &MovablePoint::positionChanged, this, &CurvesWidget::onPointMoved);
    connect(point, &MovablePoint::deleteRequested, this, &CurvesWidget::onPointDelete);
    return point;
}

void CurvesWidget::rebuildGrid() {
    for (QGraphicsLineItem* line : m_gridLines) {
        m_scene->removeItem(line);
        delete line;
    }
    m_gridLines.clear();

    const QPalette currentPalette = palette();
    const bool isDark = currentPalette.color(QPalette::Base).lightness() < 128;
    const QColor textColor = currentPalette.color(QPalette::Text);

    QColor minorColor = textColor;
    minorColor.setAlpha(isDark ? 55 : 45);
    const QPen minorPen(minorColor, 0.75);

    QColor majorColor = textColor;
    majorColor.setAlpha(isDark ? 95 : 80);
    const QPen majorPen(majorColor, 0.9);

    const int majorStep = m_gridStep * 2;
    for (int i = m_gridStep; i < CurveModel::kMaxLevel; i += m_gridStep) {
        const QPen& pen = (i % majorStep == 0) ? majorPen : minorPen;
        auto* verticalLine = m_scene->addLine(i, 0.0, i, kMaxCoordinate, pen);
        auto* horizontalLine = m_scene->addLine(0.0, i, kMaxCoordinate, i, pen);
        verticalLine->setZValue(-1.0);
        horizontalLine->setZValue(-1.0);
        m_gridLines.push_back(verticalLine);
        m_gridLines.push_back(horizontalLine);
    }
}

void CurvesWidget::clearChannelPoints(ChannelData& channel) {
    for (MovablePoint* point : channel.points) {
        m_scene->removeItem(point);
        disconnect(point, nullptr, this, nullptr);
        delete point;
    }
    channel.points.clear();
}

void CurvesWidget::sortChannelPoints(ChannelData& channel) {
    std::sort(channel.points.begin(), channel.points.end(),
              [](const MovablePoint* a, const MovablePoint* b) { return a->pos().x() < b->pos().x(); });
}

void CurvesWidget::initializeDefaultPoints(ChannelData& channel) {
    MovablePoint* startPoint = createPoint(0.0, kMaxCoordinate, channel.curveColor, false);
    MovablePoint* endPoint = createPoint(kMaxCoordinate, 0.0, channel.curveColor, false);
    channel.points.push_back(startPoint);
    channel.points.push_back(endPoint);
    updatePointBounds(channel);
}

void CurvesWidget::updatePointBounds(ChannelData& channel) {
    if (channel.points.size() < 2) {
        return;
    }

    channel.points.front()->setHorizontalBounds(0.0, 0.0);
    channel.points.back()->setHorizontalBounds(kMaxCoordinate, kMaxCoordinate);

    for (size_t i = 1; i + 1 < channel.points.size(); ++i) {
        const qreal minX = channel.points[i - 1]->pos().x() + 1.0;
        const qreal maxX = channel.points[i + 1]->pos().x() - 1.0;
        channel.points[i]->setHorizontalBounds(minX, maxX);
    }
}

void CurvesWidget::recomputeChannelCurve(ChannelData& channel) {
    std::vector<QPointF> brightnessPoints;
    brightnessPoints.reserve(channel.points.size());
    for (const MovablePoint* point : channel.points) {
        const QPointF pointPosition = point->pos();
        brightnessPoints.emplace_back(pointPosition.x(), sceneToBrightnessY(pointPosition.y()));
    }

    const CurveModel::EvaluationResult evaluation = CurveModel::evaluate(brightnessPoints);
    channel.lut = evaluation.lut;

    QPainterPath path;
    const auto& sortedPoints = evaluation.sortedPoints;
    const auto& slopes = evaluation.slopes;
    const size_t pointCount = sortedPoints.size();

    if (pointCount == 1) {
        path.moveTo(sortedPoints[0].x(), brightnessToSceneY(sortedPoints[0].y()));
    } else if (pointCount >= 2) {
        path.moveTo(sortedPoints[0].x(), brightnessToSceneY(sortedPoints[0].y()));
        for (size_t i = 0; i + 1 < pointCount; ++i) {
            const double x0 = sortedPoints[i].x();
            const double x1 = sortedPoints[i + 1].x();
            const double y0 = sortedPoints[i].y();
            const double y1 = sortedPoints[i + 1].y();
            const double h = x1 - x0;

            if (h <= 0.0) {
                path.lineTo(x1, brightnessToSceneY(y1));
                continue;
            }

            const QPointF controlPoint1(x0 + h / 3.0,
                                        brightnessToSceneY(y0 + (h / 3.0) * slopes[i]));
            const QPointF controlPoint2(x1 - h / 3.0,
                                        brightnessToSceneY(y1 - (h / 3.0) * slopes[i + 1]));
            const QPointF endPoint(x1, brightnessToSceneY(y1));
            path.cubicTo(controlPoint1, controlPoint2, endPoint);
        }
    }

    channel.curveItem->setPath(path);
}

void CurvesWidget::updateVisualAppearance() {
    for (size_t i = 0; i < m_channels.size(); ++i) {
        ChannelData& channel = *m_channels[i];
        const bool isActive = static_cast<int>(i) == m_activeChannelIndex;

        for (MovablePoint* point : channel.points) {
            point->setVisible(isActive);
        }

        if (channel.histogramItem) {
            channel.histogramItem->setVisible(isActive);
        }

        QPen pen = channel.curveItem->pen();
        if (isActive) {
            pen.setColor(channel.curveColor);
            pen.setWidthF(m_activeCurveWidth);
            channel.curveItem->setZValue(2.0);
        } else {
            QColor faded = channel.curveColor;
            faded.setAlpha(m_inactiveCurveAlpha);
            pen.setColor(faded);
            pen.setWidthF(m_inactiveCurveWidth);
            channel.curveItem->setZValue(1.0);
        }
        channel.curveItem->setPen(pen);
    }

    m_scene->update();
}

void CurvesWidget::applyApplicationPalette() {
    const QPalette currentPalette = palette();
    const QColor baseColor = currentPalette.color(QPalette::Base);
    const QColor textColor = currentPalette.color(QPalette::Text);
    const bool isDark = baseColor.lightness() < 128;

    if (m_graphicsView) {
        m_graphicsView->setBackgroundBrush(baseColor);
    }

    rebuildGrid();

    if (m_identityLineItem) {
        QColor diagonalColor = textColor;
        diagonalColor.setAlpha(isDark ? 90 : 80);
        m_identityLineItem->setPen(QPen(diagonalColor, 1.0, Qt::DashLine));
    }

    if (m_borderItem) {
        QColor borderColor = textColor;
        borderColor.setAlpha(isDark ? 120 : 110);
        m_borderItem->setPen(QPen(borderColor, 1.0));
    }

    if (m_scene) {
        m_scene->update();
    }
}

void CurvesWidget::fitGraphInView() {
    if (m_graphicsView && m_scene) {
        m_graphicsView->fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    }
}
