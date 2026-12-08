#pragma once

#include "core/curves/CurveModel.h"
#include "core/curves/CurvesProcessor.h"

#include <QColor>
#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>

#include <memory>
#include <vector>

class MovablePoint;
class QEvent;
class QGraphicsLineItem;
class QGraphicsPathItem;
class QGraphicsRectItem;
class QGraphicsScene;
class QGraphicsView;
class QLabel;
class QResizeEvent;
class QShowEvent;

class CurvesWidget : public QWidget {
    Q_OBJECT

public:
    /// @brief Constructs the interactive color curves graph widget.
    explicit CurvesWidget(QWidget* parent = nullptr);

    /// @brief Destroys the widget and releases channel metadata.
    ~CurvesWidget() override;

    /// @brief Registers a new editable curve channel with its stroke and histogram colors.
    void addChannel(const QString& name, const QColor& curveColor, const QColor& histogramColor);

    /// @brief Updates the curve stroke and histogram colors of an existing channel.
    void setChannelColors(int index, const QColor& curveColor, const QColor& histogramColor);

    /// @brief Returns the number of registered curve channels.
    int channelCount() const;

    /// @brief Switches the currently active editable channel.
    void setActiveChannel(int index);

    /// @brief Returns the index of the active channel, or -1 if none exists.
    int activeChannel() const;

    /// @brief Updates the background histogram for a single channel.
    void setChannelHistogram(int index, const CurvesProcessor::Histogram& histogram);

    /// @brief Updates all four standard RGB/Luminance channel histograms at once.
    void setHistograms(const CurvesProcessor::ImageHistograms& histograms);

    /// @brief Clears histogram overlays for all channels.
    void clearHistograms();

    /// @brief Returns the current 256-entry LUT for the given channel index.
    CurveModel::Lut channelLut(int index) const;

    /// @brief Returns the combined Master/R/G/B LUTs for image processing.
    CurvesProcessor::CurvesLuts allLuts() const;

    /// @brief Returns whether the specified channel (or active channel if -1) equals identity.
    bool isChannelIdentity(int index = -1) const;

    /// @brief Returns whether all channels equal linear identity curves.
    bool isAllIdentity() const;

    /// @brief Resets the specified channel (or active channel if index == -1) to a linear curve.
    void resetChannel(int index = -1);

    /// @brief Resets all channels to linear identity curves.
    void resetAllCurves();

    /// @brief Sets the spacing between background grid lines in brightness levels.
    void setGridStep(int step);

    /// @brief Exports control points of all channels in brightness coordinates (0..255, 0..255).
    QVector<QVector<QPointF>> savePoints() const;

    /// @brief Restores control points of all channels from brightness coordinates (0..255, 0..255).
    void loadPoints(const QVector<QVector<QPointF>>& points);

signals:
    /// @brief Emitted whenever a channel LUT is recomputed after user edits or reset.
    void lutChanged(int channelIndex, const CurveModel::Lut& lut);

    /// @brief Emitted whenever any channel curve changes.
    void curvesChanged();

protected:
    /// @brief Refits the curve scene into the view when resized.
    void resizeEvent(QResizeEvent* event) override;

    /// @brief Refits the curve scene into the view when first shown.
    void showEvent(QShowEvent* event) override;

    /// @brief Re-applies application palette colors when the theme or palette changes.
    void changeEvent(QEvent* event) override;

    /// @brief Handles scene mouse hover readout and click-to-add control points.
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    /// @brief Recomputes constraints, path, and LUT when a point is dragged.
    void onPointMoved();

    /// @brief Removes a right-clicked control point and refreshes the curve.
    void onPointDelete(MovablePoint* point);

private:
    struct ChannelData {
        QString name;
        QColor curveColor;
        QColor histogramColor;
        QGraphicsPathItem* curveItem = nullptr;
        QGraphicsPathItem* histogramItem = nullptr;
        std::vector<MovablePoint*> points;
        CurveModel::Lut lut = CurveModel::identityLut();
    };

    /// @brief Converts scene Y (0 at top, 255 at bottom) to brightness level (0..255).
    static double sceneToBrightnessY(double sceneY);

    /// @brief Converts brightness level (0..255) to scene Y (0 at top, 255 at bottom).
    static double brightnessToSceneY(double brightnessY);

    /// @brief Creates and attaches a MovablePoint item to the scene.
    MovablePoint* createPoint(qreal sceneX, qreal sceneY, const QColor& color, bool deletable);

    /// @brief Rebuilds the background grid lines with the current step.
    void rebuildGrid();

    /// @brief Removes all control points belonging to a channel.
    void clearChannelPoints(ChannelData& channel);

    /// @brief Sorts channel points by ascending X coordinate.
    void sortChannelPoints(ChannelData& channel);

    /// @brief Initializes a channel with default endpoint control points.
    void initializeDefaultPoints(ChannelData& channel);

    /// @brief Updates horizontal movement bounds for all control points in a channel.
    void updatePointBounds(ChannelData& channel);

    /// @brief Evaluates the Fritsch-Carlson curve model and updates the scene QPainterPath.
    void recomputeChannelCurve(ChannelData& channel);

    /// @brief Updates visibility, z-order, and opacity of curves, points, and histograms.
    void updateVisualAppearance();

    /// @brief Synchronizes background, grid, diagonal, and border colors with QPalette.
    void applyApplicationPalette();

    /// @brief Fits the graphics view tightly around the graph area.
    void fitGraphInView();

    int m_gridStep = 32;
    qreal m_pointDiameter = 7.0;
    qreal m_activeCurveWidth = 2.0;
    qreal m_inactiveCurveWidth = 1.25;
    int m_inactiveCurveAlpha = 85;

    QGraphicsScene* m_scene = nullptr;
    QGraphicsView* m_graphicsView = nullptr;
    QGraphicsRectItem* m_borderItem = nullptr;
    QGraphicsLineItem* m_identityLineItem = nullptr;
    QLabel* m_coordinateLabel = nullptr;

    std::vector<QGraphicsLineItem*> m_gridLines;
    std::vector<std::unique_ptr<ChannelData>> m_channels;
    int m_activeChannelIndex = -1;
};
