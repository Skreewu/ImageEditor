#include "ui/MainWindow.h"

#include "core/ImageTransform.h"
#include "ui/ImageCanvas.h"
#include "ui/curves/CurvesPanel.h"
#include "ui/curves/CurvesWidget.h"
#include "ui/dialogs/ResizeDialog.h"
#include "ui/dialogs/SettingsDialog.h"
#include "ui/panels/ImageInfoPanel.h"

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>

#include <cmath>
#include <utility>

namespace {

enum CropAspectPreset {
    PresetFree = 0,
    PresetOriginal = 1,
    PresetSquare = 2,
    Preset4x3 = 3,
    Preset3x2 = 4,
    Preset16x9 = 5,
    Preset9x16 = 6
};

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    m_previewWatcher = new QFutureWatcher<QImage>(this);
    connect(m_previewWatcher, &QFutureWatcher<QImage>::finished, this,
            &MainWindow::onPreviewFinished);

    m_histogramWatcher = new QFutureWatcher<CurvesProcessor::ImageHistograms>(this);
    connect(m_histogramWatcher, &QFutureWatcher<CurvesProcessor::ImageHistograms>::finished, this,
            &MainWindow::onHistogramsFinished);

    m_settings = AppSettings::load();

    setupUi();
    createActions();
    setupToolBars();
    setupDockPanels();
    setupMenus();
    setupStatusBar();

    m_defaultWindowState = saveState();
    if (m_settings.rememberWindowLayout) {
        restoreWindowLayout();
    }
    m_cropToolBar->setVisible(false);
    m_selectionToolBar->setVisible(false);
    m_compareToolBar->setVisible(false);

    applySettings(true);
    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
}

MainWindow::~MainWindow() {
    if (m_previewWatcher && m_previewWatcher->isRunning()) {
        m_previewWatcher->waitForFinished();
    }
    if (m_histogramWatcher && m_histogramWatcher->isRunning()) {
        m_histogramWatcher->waitForFinished();
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!maybeSave()) {
        event->ignore();
        return;
    }

    if (m_settings.rememberWindowLayout) {
        saveWindowLayout();
    }
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (!event->mimeData()->hasUrls()) {
        event->ignore();
        return;
    }

    const QList<QUrl> urls = event->mimeData()->urls();
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) {
            event->acceptProposedAction();
            return;
        }
    }

    event->ignore();
}

void MainWindow::dropEvent(QDropEvent* event) {
    const QList<QUrl> urls = event->mimeData()->urls();
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) {
            if (maybeSave()) {
                openImageFile(url.toLocalFile());
            }
            event->acceptProposedAction();
            return;
        }
    }

    event->ignore();
}

void MainWindow::setupUi() {
    setMinimumSize(900, 600);
    resize(1280, 800);
    setAcceptDrops(true);
    setDockNestingEnabled(true);
    setTabPosition(Qt::RightDockWidgetArea, QTabWidget::North);

    m_canvas = new ImageCanvas(this);
    setCentralWidget(m_canvas);

    connect(m_canvas, &ImageCanvas::zoomChanged, this, &MainWindow::onCanvasZoomChanged);
    connect(m_canvas, &ImageCanvas::cropSelectionChanged, this,
            &MainWindow::onCropSelectionChanged);
    connect(m_canvas, &ImageCanvas::cropRequested, this, &MainWindow::applyCrop);
    connect(m_canvas, &ImageCanvas::filterSelectionChanged, this,
            &MainWindow::onFilterSelectionChanged);
    connect(m_canvas, &ImageCanvas::cursorImagePositionChanged, this,
            &MainWindow::onCursorImagePositionChanged);
}

void MainWindow::createActions() {
    // File actions
    m_openAction = new QAction(QStringLiteral("&Open..."), this);
    m_openAction->setIconText(QStringLiteral("Open"));
    m_openAction->setShortcut(QKeySequence::Open);
    m_openAction->setStatusTip(QStringLiteral("Open an image file from disk"));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openImage);

    m_saveAction = new QAction(QStringLiteral("&Save"), this);
    m_saveAction->setIconText(QStringLiteral("Save"));
    m_saveAction->setShortcut(QKeySequence::Save);
    m_saveAction->setStatusTip(QStringLiteral("Save changes to the current image file"));
    connect(m_saveAction, &QAction::triggered, this, &MainWindow::saveImage);

    m_saveAsAction = new QAction(QStringLiteral("Save &As..."), this);
    m_saveAsAction->setShortcut(QKeySequence::SaveAs);
    m_saveAsAction->setStatusTip(QStringLiteral("Save the current image to a new file"));
    connect(m_saveAsAction, &QAction::triggered, this, &MainWindow::saveImageAs);

    m_closeAction = new QAction(QStringLiteral("&Close Image"), this);
    m_closeAction->setShortcut(QKeySequence::Close);
    m_closeAction->setStatusTip(QStringLiteral("Close the currently loaded image"));
    connect(m_closeAction, &QAction::triggered, this, &MainWindow::closeImage);

    m_settingsAction = new QAction(QStringLiteral("Se&ttings..."), this);
    m_settingsAction->setStatusTip(QStringLiteral("Configure application preferences"));
    connect(m_settingsAction, &QAction::triggered, this, &MainWindow::showSettingsDialog);

    m_exitAction = new QAction(QStringLiteral("E&xit"), this);
    m_exitAction->setShortcut(QKeySequence::Quit);
    m_exitAction->setStatusTip(QStringLiteral("Exit the application"));
    connect(m_exitAction, &QAction::triggered, this, &QWidget::close);

    // Edit & tool actions
    m_undoAction = new QAction(QStringLiteral("&Undo"), this);
    m_undoAction->setIconText(QStringLiteral("Undo"));
    m_undoAction->setShortcut(QKeySequence::Undo);
    m_undoAction->setStatusTip(QStringLiteral("Undo the last operation"));
    connect(m_undoAction, &QAction::triggered, this, &MainWindow::undoEdit);

    m_redoAction = new QAction(QStringLiteral("&Redo"), this);
    m_redoAction->setIconText(QStringLiteral("Redo"));
    m_redoAction->setShortcut(QKeySequence::Redo);
    m_redoAction->setStatusTip(QStringLiteral("Redo the previously undone operation"));
    connect(m_redoAction, &QAction::triggered, this, &MainWindow::redoEdit);

    m_toolActionGroup = new QActionGroup(this);
    m_toolActionGroup->setExclusive(true);

    m_panToolAction = new QAction(QStringLiteral("&Pan"), this);
    m_panToolAction->setIconText(QStringLiteral("Pan"));
    m_panToolAction->setCheckable(true);
    m_panToolAction->setChecked(true);
    m_panToolAction->setStatusTip(QStringLiteral("Drag to pan the canvas (or hold Space / Middle "
                                                 "Mouse)"));
    m_toolActionGroup->addAction(m_panToolAction);

    m_selectToolAction = new QAction(QStringLiteral("&Select Region"), this);
    m_selectToolAction->setIconText(QStringLiteral("Select"));
    m_selectToolAction->setCheckable(true);
    m_selectToolAction->setStatusTip(
        QStringLiteral("Drag on the canvas to restrict filters and curves to a rectangular area "
                       "(Esc or Ctrl+D to clear)"));
    m_toolActionGroup->addAction(m_selectToolAction);

    m_cropToolAction = new QAction(QStringLiteral("&Crop"), this);
    m_cropToolAction->setIconText(QStringLiteral("Crop"));
    m_cropToolAction->setCheckable(true);
    m_cropToolAction->setStatusTip(QStringLiteral("Drag on the canvas to select a crop region "
                                                  "(Enter to apply, Esc to cancel)"));
    m_toolActionGroup->addAction(m_cropToolAction);

    connect(m_toolActionGroup, &QActionGroup::triggered, this, &MainWindow::onToolModeChanged);

    m_invertSelectionAction = new QAction(QStringLiteral("&Invert Selection"), this);
    m_invertSelectionAction->setIconText(QStringLiteral("Invert"));
    m_invertSelectionAction->setCheckable(true);
    m_invertSelectionAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I));
    m_invertSelectionAction->setStatusTip(
        QStringLiteral("Apply filters outside the selected region instead of inside"));
    connect(m_invertSelectionAction, &QAction::toggled, m_canvas,
            &ImageCanvas::setFilterSelectionInverted);

    m_clearSelectionAction = new QAction(QStringLiteral("C&lear Selection"), this);
    m_clearSelectionAction->setIconText(QStringLiteral("Clear"));
    m_clearSelectionAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    m_clearSelectionAction->setStatusTip(
        QStringLiteral("Remove the active filter region selection"));
    connect(m_clearSelectionAction, &QAction::triggered, m_canvas,
            &ImageCanvas::clearFilterSelection);

    m_applyCropAction = new QAction(QStringLiteral("Apply Crop"), this);
    m_applyCropAction->setStatusTip(QStringLiteral("Crop the image to the current selection"));
    connect(m_applyCropAction, &QAction::triggered, m_canvas, &ImageCanvas::confirmCrop);

    m_cancelCropAction = new QAction(QStringLiteral("Cancel Crop"), this);
    m_cancelCropAction->setStatusTip(QStringLiteral("Clear the current crop selection"));
    connect(m_cancelCropAction, &QAction::triggered, m_canvas, &ImageCanvas::cancelCrop);

    m_resizeAction = new QAction(QStringLiteral("&Resize..."), this);
    m_resizeAction->setIconText(QStringLiteral("Resize"));
    m_resizeAction->setStatusTip(QStringLiteral("Resize image dimensions"));
    connect(m_resizeAction, &QAction::triggered, this, &MainWindow::resizeImage);

    m_rotateCcwAction = new QAction(QStringLiteral("Rotate 90 deg &CCW"), this);
    m_rotateCcwAction->setIconText(QStringLiteral("Rot CCW"));
    m_rotateCcwAction->setStatusTip(QStringLiteral("Rotate image 90 degrees counter-clockwise"));
    connect(m_rotateCcwAction, &QAction::triggered, this, &MainWindow::rotateImageCCW);

    m_rotateCwAction = new QAction(QStringLiteral("Rotate 90 deg C&W"), this);
    m_rotateCwAction->setIconText(QStringLiteral("Rot CW"));
    m_rotateCwAction->setStatusTip(QStringLiteral("Rotate image 90 degrees clockwise"));
    connect(m_rotateCwAction, &QAction::triggered, this, &MainWindow::rotateImageCW);

    m_flipHorizontalAction = new QAction(QStringLiteral("Flip &Horizontal"), this);
    m_flipHorizontalAction->setIconText(QStringLiteral("Flip H"));
    m_flipHorizontalAction->setStatusTip(QStringLiteral("Flip image horizontally"));
    connect(m_flipHorizontalAction, &QAction::triggered, this, &MainWindow::flipImageHorizontal);

    m_flipVerticalAction = new QAction(QStringLiteral("Flip &Vertical"), this);
    m_flipVerticalAction->setIconText(QStringLiteral("Flip V"));
    m_flipVerticalAction->setStatusTip(QStringLiteral("Flip image vertically"));
    connect(m_flipVerticalAction, &QAction::triggered, this, &MainWindow::flipImageVertical);

    // View actions
    m_zoomInAction = new QAction(QStringLiteral("Zoom &In"), this);
    m_zoomInAction->setIconText(QStringLiteral("Zoom +"));
    m_zoomInAction->setShortcut(QKeySequence::ZoomIn);
    m_zoomInAction->setStatusTip(QStringLiteral("Zoom in on the canvas"));
    connect(m_zoomInAction, &QAction::triggered, m_canvas, &ImageCanvas::zoomIn);

    m_zoomOutAction = new QAction(QStringLiteral("Zoom &Out"), this);
    m_zoomOutAction->setIconText(QStringLiteral("Zoom -"));
    m_zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    m_zoomOutAction->setStatusTip(QStringLiteral("Zoom out of the canvas"));
    connect(m_zoomOutAction, &QAction::triggered, m_canvas, &ImageCanvas::zoomOut);

    m_actualSizeAction = new QAction(QStringLiteral("&Actual Size (100%)"), this);
    m_actualSizeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    m_actualSizeAction->setStatusTip(QStringLiteral("Display image at 100% scale"));
    connect(m_actualSizeAction, &QAction::triggered, m_canvas, &ImageCanvas::resetZoom);

    m_fitToWindowAction = new QAction(QStringLiteral("&Fit to Window"), this);
    m_fitToWindowAction->setIconText(QStringLiteral("Fit"));
    m_fitToWindowAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_1));
    m_fitToWindowAction->setStatusTip(QStringLiteral("Scale image to fit the viewport"));
    connect(m_fitToWindowAction, &QAction::triggered, m_canvas, &ImageCanvas::fitToWindow);

    m_compareAction = new QAction(QStringLiteral("&Compare with Original"), this);
    m_compareAction->setIconText(QStringLiteral("Compare"));
    m_compareAction->setCheckable(true);
    m_compareAction->setShortcut(QKeySequence(Qt::Key_Backslash));
    m_compareAction->setStatusTip(
        QStringLiteral("Compare current image with the unmodified original (\\ to toggle)"));
    connect(m_compareAction, &QAction::toggled, this, &MainWindow::onCompareToggled);

    m_centerCompareSplitAction = new QAction(QStringLiteral("Center Split (50%)"), this);
    m_centerCompareSplitAction->setStatusTip(
        QStringLiteral("Reset the split comparison divider to the center"));
    connect(m_centerCompareSplitAction, &QAction::triggered, this,
            [this]() { m_canvas->setCompareSplitPosition(0.5); });

    m_resetLayoutAction = new QAction(QStringLiteral("&Reset Layout"), this);
    m_resetLayoutAction->setStatusTip(QStringLiteral("Restore default toolbar and dock positions"));
    connect(m_resetLayoutAction, &QAction::triggered, this, &MainWindow::resetWindowLayout);

    // Filter navigation actions
    m_curvesFilterAction = new QAction(QStringLiteral("Color &Curves"), this);
    m_curvesFilterAction->setStatusTip(QStringLiteral("Open the Color Curves dock panel"));
    connect(m_curvesFilterAction, &QAction::triggered, this, &MainWindow::openCurvesPanel);

    m_chromaticAberrationAction = new QAction(QStringLiteral("Chromatic &Aberration"), this);
    m_chromaticAberrationAction->setStatusTip(QStringLiteral("Open Chromatic Aberration settings"));
    connect(m_chromaticAberrationAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::ChromaticAberration); });

    m_pixelSortingAction = new QAction(QStringLiteral("&Pixel Sorting"), this);
    m_pixelSortingAction->setStatusTip(QStringLiteral("Open Pixel Sorting settings"));
    connect(m_pixelSortingAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::PixelSorting); });

    m_grayscaleDitheringAction = new QAction(QStringLiteral("&Grayscale && Dithering"), this);
    m_grayscaleDitheringAction->setStatusTip(QStringLiteral("Open Grayscale & Dithering settings"));
    connect(m_grayscaleDitheringAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::GrayscaleDithering); });

    m_vhsEffectAction = new QAction(QStringLiteral("&VHS Effect"), this);
    m_vhsEffectAction->setStatusTip(QStringLiteral("Open VHS Effect settings"));
    connect(m_vhsEffectAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::Vhs); });

    // Help actions
    m_aboutAction = new QAction(QStringLiteral("&About ImageEditor"), this);
    m_aboutAction->setStatusTip(QStringLiteral("Show information about ImageEditor"));
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAboutDialog);
}

void MainWindow::setupToolBars() {
    m_mainToolBar = addToolBar(QStringLiteral("Main Toolbar"));
    m_mainToolBar->setObjectName(QStringLiteral("MainToolBar"));
    m_mainToolBar->setMovable(true);

    m_mainToolBar->addAction(m_openAction);
    m_mainToolBar->addAction(m_saveAction);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_undoAction);
    m_mainToolBar->addAction(m_redoAction);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_zoomOutAction);

    m_zoomToolBarLabel = new QLabel(QStringLiteral(" 100% "), m_mainToolBar);
    m_zoomToolBarLabel->setAlignment(Qt::AlignCenter);
    m_zoomToolBarLabel->setMinimumWidth(52);
    m_mainToolBar->addWidget(m_zoomToolBarLabel);

    m_mainToolBar->addAction(m_zoomInAction);
    m_mainToolBar->addAction(m_fitToWindowAction);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_compareAction);

    // Contextual Crop toolbar (shown when Crop tool is active).
    m_cropToolBar = addToolBar(QStringLiteral("Crop Options"));
    m_cropToolBar->setObjectName(QStringLiteral("CropToolBar"));
    m_cropToolBar->setMovable(true);

    m_cropToolBar->addWidget(new QLabel(QStringLiteral(" Aspect: "), m_cropToolBar));

    m_cropAspectComboBox = new QComboBox(m_cropToolBar);
    m_cropAspectComboBox->addItem(QStringLiteral("Free"), PresetFree);
    m_cropAspectComboBox->addItem(QStringLiteral("Original"), PresetOriginal);
    m_cropAspectComboBox->addItem(QStringLiteral("1:1 (Square)"), PresetSquare);
    m_cropAspectComboBox->addItem(QStringLiteral("4:3"), Preset4x3);
    m_cropAspectComboBox->addItem(QStringLiteral("3:2"), Preset3x2);
    m_cropAspectComboBox->addItem(QStringLiteral("16:9"), Preset16x9);
    m_cropAspectComboBox->addItem(QStringLiteral("9:16"), Preset9x16);
    connect(m_cropAspectComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &MainWindow::onCropAspectPresetChanged);
    m_cropToolBar->addWidget(m_cropAspectComboBox);

    m_cropToolBar->addSeparator();
    m_cropToolBar->addAction(m_applyCropAction);
    m_cropToolBar->addAction(m_cancelCropAction);
    m_cropToolBar->setVisible(false);

    // Contextual Filter Selection toolbar (shown when Select tool or a filter selection is active).
    m_selectionToolBar = addToolBar(QStringLiteral("Selection Options"));
    m_selectionToolBar->setObjectName(QStringLiteral("SelectionToolBar"));
    m_selectionToolBar->setMovable(true);

    m_selectionInfoLabel = new QLabel(QStringLiteral(" Drag to select filter region "),
                                      m_selectionToolBar);
    m_selectionToolBar->addWidget(m_selectionInfoLabel);
    m_selectionToolBar->addSeparator();
    m_selectionToolBar->addAction(m_invertSelectionAction);
    m_selectionToolBar->addAction(m_clearSelectionAction);
    m_selectionToolBar->setVisible(false);

    // Contextual Compare toolbar (shown while comparing with the original image).
    m_compareToolBar = addToolBar(QStringLiteral("Compare Options"));
    m_compareToolBar->setObjectName(QStringLiteral("CompareToolBar"));
    m_compareToolBar->setMovable(true);

    m_compareToolBar->addWidget(new QLabel(QStringLiteral(" Compare: "), m_compareToolBar));

    m_compareModeComboBox = new QComboBox(m_compareToolBar);
    m_compareModeComboBox->addItem(QStringLiteral("Split View"),
                                   static_cast<int>(ImageCanvas::CompareMode::SplitView));
    m_compareModeComboBox->addItem(QStringLiteral("Original Only"),
                                   static_cast<int>(ImageCanvas::CompareMode::OriginalOnly));
    connect(m_compareModeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &MainWindow::onCompareModeChanged);
    m_compareToolBar->addWidget(m_compareModeComboBox);

    m_compareToolBar->addSeparator();
    m_compareToolBar->addAction(m_centerCompareSplitAction);
    m_compareToolBar->setVisible(false);

    // Left Tools toolbar.
    m_toolsToolBar = new QToolBar(QStringLiteral("Tools"), this);
    m_toolsToolBar->setObjectName(QStringLiteral("ToolsToolBar"));
    m_toolsToolBar->setMovable(true);
    addToolBar(Qt::LeftToolBarArea, m_toolsToolBar);

    m_toolsToolBar->addAction(m_panToolAction);
    m_toolsToolBar->addAction(m_selectToolAction);
    m_toolsToolBar->addAction(m_cropToolAction);
    m_toolsToolBar->addSeparator();
    m_toolsToolBar->addAction(m_rotateCcwAction);
    m_toolsToolBar->addAction(m_rotateCwAction);
    m_toolsToolBar->addAction(m_flipHorizontalAction);
    m_toolsToolBar->addAction(m_flipVerticalAction);
    m_toolsToolBar->addSeparator();
    m_toolsToolBar->addAction(m_resizeAction);
}

void MainWindow::setupDockPanels() {
    m_effectsPanel = new EffectsPanel(this);
    m_effectsDock = new QDockWidget(QStringLiteral("Effects"), this);
    m_effectsDock->setObjectName(QStringLiteral("EffectsDockWidget"));
    m_effectsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_effectsDock->setWidget(m_effectsPanel);

    connect(m_effectsPanel, &EffectsPanel::previewChanged, this,
            &MainWindow::onEffectsPreviewChanged);
    connect(m_effectsPanel, &EffectsPanel::applyRequested, this,
            &MainWindow::onEffectsApplyRequested);

    m_curvesPanel = new CurvesPanel(this);
    m_curvesDock = new QDockWidget(QStringLiteral("Color Curves"), this);
    m_curvesDock->setObjectName(QStringLiteral("CurvesDockWidget"));
    m_curvesDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_curvesDock->setWidget(m_curvesPanel);

    connect(m_curvesPanel, &CurvesPanel::previewChanged, this,
            &MainWindow::onCurvesPreviewChanged);
    connect(m_curvesPanel, &CurvesPanel::applyRequested, this,
            &MainWindow::onCurvesApplyRequested);

    m_infoPanel = new ImageInfoPanel(this);
    m_infoDock = new QDockWidget(QStringLiteral("Image Info"), this);
    m_infoDock->setObjectName(QStringLiteral("ImageInfoDockWidget"));
    m_infoDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_infoDock->setWidget(m_infoPanel);

    addDockWidget(Qt::RightDockWidgetArea, m_effectsDock);
    addDockWidget(Qt::RightDockWidgetArea, m_curvesDock);
    tabifyDockWidget(m_effectsDock, m_curvesDock);
    m_curvesDock->raise();

    addDockWidget(Qt::RightDockWidgetArea, m_infoDock);
    splitDockWidget(m_effectsDock, m_infoDock, Qt::Vertical);

    resizeDocks({m_effectsDock, m_infoDock}, {460, 170}, Qt::Vertical);
    resizeDocks({m_effectsDock}, {300}, Qt::Horizontal);
}

void MainWindow::setupMenus() {
    QMenu* fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    fileMenu->addAction(m_openAction);
    fileMenu->addAction(m_saveAction);
    fileMenu->addAction(m_saveAsAction);
    fileMenu->addAction(m_closeAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_settingsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_exitAction);

    QMenu* editMenu = menuBar()->addMenu(QStringLiteral("&Edit"));
    editMenu->addAction(m_undoAction);
    editMenu->addAction(m_redoAction);
    editMenu->addSeparator();
    editMenu->addAction(m_selectToolAction);
    editMenu->addAction(m_invertSelectionAction);
    editMenu->addAction(m_clearSelectionAction);
    editMenu->addSeparator();
    editMenu->addAction(m_cropToolAction);
    editMenu->addAction(m_applyCropAction);
    editMenu->addAction(m_cancelCropAction);
    editMenu->addAction(m_resizeAction);
    editMenu->addSeparator();
    editMenu->addAction(m_rotateCcwAction);
    editMenu->addAction(m_rotateCwAction);
    editMenu->addAction(m_flipHorizontalAction);
    editMenu->addAction(m_flipVerticalAction);

    QMenu* viewMenu = menuBar()->addMenu(QStringLiteral("&View"));
    viewMenu->addAction(m_zoomInAction);
    viewMenu->addAction(m_zoomOutAction);
    viewMenu->addAction(m_actualSizeAction);
    viewMenu->addAction(m_fitToWindowAction);
    viewMenu->addSeparator();
    viewMenu->addAction(m_compareAction);
    viewMenu->addSeparator();

    QMenu* panelsMenu = viewMenu->addMenu(QStringLiteral("&Panels"));
    panelsMenu->addAction(m_mainToolBar->toggleViewAction());
    panelsMenu->addAction(m_toolsToolBar->toggleViewAction());
    panelsMenu->addSeparator();
    panelsMenu->addAction(m_effectsDock->toggleViewAction());
    panelsMenu->addAction(m_curvesDock->toggleViewAction());
    panelsMenu->addAction(m_infoDock->toggleViewAction());

    viewMenu->addAction(m_resetLayoutAction);

    QMenu* filtersMenu = menuBar()->addMenu(QStringLiteral("Fi&lters"));
    filtersMenu->addAction(m_curvesFilterAction);
    filtersMenu->addSeparator();
    filtersMenu->addAction(m_chromaticAberrationAction);
    filtersMenu->addAction(m_pixelSortingAction);
    filtersMenu->addAction(m_grayscaleDitheringAction);
    filtersMenu->addAction(m_vhsEffectAction);

    QMenu* helpMenu = menuBar()->addMenu(QStringLiteral("&Help"));
    helpMenu->addAction(m_aboutAction);
}

void MainWindow::setupStatusBar() {
    m_cursorStatusLabel = new QLabel(QStringLiteral("Pos: -"), this);
    m_cursorStatusLabel->setMinimumWidth(145);

    m_resolutionStatusLabel = new QLabel(QStringLiteral("Resolution: -"), this);
    m_resolutionStatusLabel->setMinimumWidth(140);

    m_zoomStatusLabel = new QLabel(QStringLiteral("Zoom: -"), this);
    m_zoomStatusLabel->setMinimumWidth(85);

    statusBar()->addPermanentWidget(m_cursorStatusLabel);
    statusBar()->addPermanentWidget(m_resolutionStatusLabel);
    statusBar()->addPermanentWidget(m_zoomStatusLabel);
    statusBar()->showMessage(QStringLiteral("Ready"));
}

void MainWindow::openImage() {
    if (!maybeSave()) {
        return;
    }

    const QString initialDirectory =
        m_document.filePath().isEmpty() ? QString() : QFileInfo(m_document.filePath()).absolutePath();

    const QString filePath = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open Image"), initialDirectory,
        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.webp);;All Files (*)"));

    if (filePath.isEmpty()) {
        return;
    }

    openImageFile(filePath);
}

bool MainWindow::openImageFile(const QString& filePath) {
    if (filePath.isEmpty()) {
        return false;
    }

    if (!m_document.loadFromFile(filePath)) {
        QMessageBox::warning(this, QStringLiteral("Open Failed"),
                             QStringLiteral("Could not load the selected image:\n%1").arg(filePath));
        return false;
    }

    invalidatePreviewAndResetAdjustments();

    m_compareAction->setChecked(false);
    m_panToolAction->setChecked(true);
    m_canvas->clearFilterSelection();
    m_canvas->setToolMode(ImageCanvas::ToolMode::Pan);
    m_canvas->setCompareImage(m_document.originalImage());
    m_canvas->setCompareSplitPosition(0.5);
    m_canvas->setImage(m_document.image());
    if (m_settings.fitImageOnOpen) {
        m_canvas->fitToWindow();
    } else {
        m_canvas->resetZoom();
    }

    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    refreshCurvesHistograms();

    statusBar()->showMessage(QStringLiteral("Loaded: %1").arg(filePath), 5000);
    return true;
}

bool MainWindow::saveImage() {
    if (m_document.isEmpty()) {
        return false;
    }

    if (m_document.filePath().isEmpty()) {
        return saveImageAs();
    }

    if (!m_document.save(m_settings.exportQuality)) {
        QMessageBox::warning(this, QStringLiteral("Save Failed"),
                             QStringLiteral("Could not save the image to:\n%1")
                                 .arg(m_document.filePath()));
        return false;
    }

    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    statusBar()->showMessage(QStringLiteral("Saved: %1").arg(m_document.filePath()), 5000);
    return true;
}

bool MainWindow::saveImageAs() {
    if (m_document.isEmpty()) {
        return false;
    }

    const QString filePath = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save Image As"), m_document.filePath(),
        QStringLiteral("PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp);;WebP (*.webp);;All Files "
                       "(*)"));

    if (filePath.isEmpty()) {
        return false;
    }

    if (!m_document.saveToFile(filePath, m_settings.exportQuality)) {
        QMessageBox::warning(this, QStringLiteral("Save Failed"),
                             QStringLiteral("Could not save the image to:\n%1").arg(filePath));
        return false;
    }

    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    statusBar()->showMessage(QStringLiteral("Saved: %1").arg(filePath), 5000);
    return true;
}

void MainWindow::closeImage() {
    if (m_document.isEmpty()) {
        return;
    }

    if (!maybeSave()) {
        return;
    }

    invalidatePreviewAndResetAdjustments();

    m_compareAction->setChecked(false);
    m_panToolAction->setChecked(true);
    m_canvas->setToolMode(ImageCanvas::ToolMode::Pan);
    m_document.clear();
    m_canvas->setCompareImage(QImage());
    m_canvas->resetZoom();
    m_canvas->setImage(QImage());

    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    refreshCurvesHistograms();
    m_cursorStatusLabel->setText(QStringLiteral("Pos: -"));
    statusBar()->showMessage(QStringLiteral("Image closed"), 3000);
}

void MainWindow::undoEdit() {
    if (!m_document.canUndo()) {
        return;
    }

    const QString actionName = m_document.undoText();
    if (!m_document.undo()) {
        return;
    }

    invalidatePreviewAndResetAdjustments();
    m_canvas->setImage(m_document.image());
    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    refreshCurvesHistograms();
    statusBar()->showMessage(QStringLiteral("Undid: %1").arg(actionName), 3000);
}

void MainWindow::redoEdit() {
    if (!m_document.canRedo()) {
        return;
    }

    const QString actionName = m_document.redoText();
    if (!m_document.redo()) {
        return;
    }

    invalidatePreviewAndResetAdjustments();
    m_canvas->setImage(m_document.image());
    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    refreshCurvesHistograms();
    statusBar()->showMessage(QStringLiteral("Redid: %1").arg(actionName), 3000);
}

void MainWindow::resizeImage() {
    if (m_document.isEmpty()) {
        return;
    }

    ResizeDialog dialog(m_document.image().size(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QSize targetSize = dialog.targetSize();
    if (targetSize == m_document.image().size()) {
        return;
    }

    const QImage resized =
        ImageTransform::resize(m_document.image(), targetSize, dialog.transformationMode());
    commitImageEdit(resized, QStringLiteral("Resize"));
}

void MainWindow::rotateImageCCW() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::rotate90CCW(m_document.image()),
                    QStringLiteral("Rotate 90 deg CCW"));
}

void MainWindow::rotateImageCW() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::rotate90CW(m_document.image()),
                    QStringLiteral("Rotate 90 deg CW"));
}

void MainWindow::flipImageHorizontal() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::flipHorizontal(m_document.image()),
                    QStringLiteral("Flip Horizontal"));
}

void MainWindow::flipImageVertical() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::flipVertical(m_document.image()),
                    QStringLiteral("Flip Vertical"));
}

void MainWindow::applyCrop(const QRect& cropRect) {
    if (m_document.isEmpty() || !cropRect.isValid() || cropRect.isEmpty()) {
        return;
    }

    const QImage cropped = ImageTransform::crop(m_document.image(), cropRect);
    if (cropped.size() == m_document.image().size()) {
        return;
    }

    m_panToolAction->setChecked(true);
    m_canvas->setToolMode(ImageCanvas::ToolMode::Pan);
    commitImageEdit(cropped, QStringLiteral("Crop"));
    m_canvas->fitToWindow();
}

void MainWindow::onToolModeChanged() {
    const bool hasImage = !m_document.isEmpty();
    const bool cropActive = hasImage && m_cropToolAction->isChecked();
    const bool selectActive = hasImage && m_selectToolAction->isChecked();

    if (cropActive) {
        if (m_compareAction->isChecked()) {
            m_compareAction->setChecked(false);
        }
        m_canvas->setToolMode(ImageCanvas::ToolMode::Crop);
        m_canvas->setCropAspectRatio(resolveCropAspectRatio(m_cropAspectComboBox->currentIndex()));
        statusBar()->showMessage(
            QStringLiteral("Crop mode: drag to select area, Enter or double-click to apply, Esc to "
                           "cancel"),
            5000);
    } else if (selectActive) {
        m_canvas->setToolMode(ImageCanvas::ToolMode::Select);
        statusBar()->showMessage(
            QStringLiteral("Select mode: drag to limit filters and curves to a region (Esc or "
                           "Ctrl+D to clear)"),
            5000);
    } else {
        m_canvas->setToolMode(ImageCanvas::ToolMode::Pan);
    }

    updateUiState();
}

void MainWindow::onCropAspectPresetChanged(int index) {
    m_canvas->setCropAspectRatio(resolveCropAspectRatio(index));
}

void MainWindow::onCanvasZoomChanged(double zoomFactor) {
    updateZoomIndicators(zoomFactor);
}

void MainWindow::onCropSelectionChanged(const QRect& cropRect) {
    const bool hasSelection = cropRect.isValid() && !cropRect.isEmpty();
    m_applyCropAction->setEnabled(hasSelection);
    m_cancelCropAction->setEnabled(hasSelection);

    if (hasSelection) {
        m_cursorStatusLabel->setText(
            QStringLiteral("Crop: %1 x %2").arg(cropRect.width()).arg(cropRect.height()));
    } else {
        m_cursorStatusLabel->setText(QStringLiteral("Pos: -"));
    }
}

void MainWindow::onFilterSelectionChanged(const QRect& selectionRect, bool inverted) {
    const bool hasSelection = selectionRect.isValid() && !selectionRect.isEmpty();

    {
        const QSignalBlocker blocker(m_invertSelectionAction);
        m_invertSelectionAction->setChecked(hasSelection && inverted);
    }

    if (hasSelection) {
        const QString suffix = inverted ? QStringLiteral(" (Inverted)") : QString();
        m_selectionInfoLabel->setText(QStringLiteral(" Region: %1 x %2%3 ")
                                          .arg(selectionRect.width())
                                          .arg(selectionRect.height())
                                          .arg(suffix));
    } else {
        m_selectionInfoLabel->setText(QStringLiteral(" Drag to select filter region "));
    }

    updateUiState();

    if (m_activePreviewSource != PreviewSource::None) {
        schedulePreview();
    }
}

void MainWindow::onCursorImagePositionChanged(const QPoint& imagePos, bool insideImage) {
    if (m_canvas->hasCropSelection()) {
        const QRect cropRect = m_canvas->cropRect();
        m_cursorStatusLabel->setText(
            QStringLiteral("Crop: %1 x %2").arg(cropRect.width()).arg(cropRect.height()));
        return;
    }

    if (insideImage) {
        m_cursorStatusLabel->setText(
            QStringLiteral("Pos: %1, %2").arg(imagePos.x()).arg(imagePos.y()));
    } else {
        m_cursorStatusLabel->setText(QStringLiteral("Pos: -"));
    }
}

void MainWindow::onCompareToggled(bool enabled) {
    const bool active = enabled && !m_document.isEmpty();
    if (active && m_cropToolAction->isChecked()) {
        m_panToolAction->setChecked(true);
        m_canvas->setToolMode(ImageCanvas::ToolMode::Pan);
    }

    m_canvas->setCompareEnabled(active);
    updateUiState();

    if (active) {
        if (m_canvas->compareMode() == ImageCanvas::CompareMode::SplitView &&
            m_canvas->canUseSplitCompare()) {
            statusBar()->showMessage(
                QStringLiteral("Compare mode: drag the divider to compare Original and Result "
                               "(\\ to toggle)"),
                5000);
        } else {
            statusBar()->showMessage(
                QStringLiteral("Showing unmodified original image (\\ to return to result)"), 5000);
        }
    }
}

void MainWindow::onCompareModeChanged(int index) {
    const auto mode =
        static_cast<ImageCanvas::CompareMode>(m_compareModeComboBox->itemData(index).toInt());
    m_canvas->setCompareMode(mode);
    updateUiState();
}

void MainWindow::onCurvesPreviewChanged() {
    m_activePreviewSource = PreviewSource::Curves;
    schedulePreview();
}

void MainWindow::onCurvesApplyRequested(const CurvesProcessor::CurvesLuts& luts) {
    if (m_document.isEmpty() || luts.isIdentity()) {
        return;
    }

    QImage result;
    if (!m_cachedPreviewImage.isNull() && m_cachedPreviewGeneration == m_previewGeneration &&
        m_cachedPreviewSource == PreviewSource::Curves) {
        result = m_cachedPreviewImage;
    } else {
        const ImageProcessor::FilterOperation operation = wrapOperationWithSelection(
            [luts](const QImage& sourceImage) {
                return CurvesProcessor::applyCurves(sourceImage, luts);
            },
            RegionMask::ApplicationMode::CropAndPaste);
        result = operation(m_document.image());
    }

    commitImageEdit(result, QStringLiteral("Color Curves"));
}

void MainWindow::onEffectsPreviewChanged() {
    m_activePreviewSource = PreviewSource::Effects;
    schedulePreview();
}

void MainWindow::onEffectsApplyRequested() {
    if (m_document.isEmpty() || !m_effectsPanel->hasPendingChanges()) {
        return;
    }

    QImage result;
    if (!m_cachedPreviewImage.isNull() && m_cachedPreviewGeneration == m_previewGeneration &&
        m_cachedPreviewSource == PreviewSource::Effects) {
        result = m_cachedPreviewImage;
    } else {
        const ImageProcessor::FilterOperation baseOperation =
            m_effectsPanel->createCurrentOperation();
        if (!baseOperation) {
            return;
        }
        const ImageProcessor::FilterOperation operation =
            wrapOperationWithSelection(baseOperation, m_effectsPanel->currentRegionMode());
        result = operation(m_document.image());
    }

    commitImageEdit(result, m_effectsPanel->currentEffectName());
}

void MainWindow::onPreviewFinished() {
    m_previewInFlight = false;
    const QImage result = m_previewWatcher->result();

    if (m_inFlightPreviewGeneration == m_previewGeneration &&
        m_inFlightPreviewSource == m_activePreviewSource && isActivePreviewWanted() &&
        !result.isNull()) {
        m_cachedPreviewImage = result;
        m_cachedPreviewGeneration = m_inFlightPreviewGeneration;
        m_cachedPreviewSource = m_inFlightPreviewSource;
        m_canvas->setImage(result);
    }

    if (m_previewDirty) {
        startPendingPreview();
    }
}

void MainWindow::onHistogramsFinished() {
    m_histogramInFlight = false;
    const CurvesProcessor::ImageHistograms histograms = m_histogramWatcher->result();

    if (m_inFlightHistogramGeneration == m_histogramGeneration && !m_document.isEmpty()) {
        m_curvesPanel->setHistograms(histograms);
    }

    if (m_histogramDirty) {
        startPendingHistogramComputation();
    }
}

void MainWindow::showSettingsDialog() {
    SettingsDialog dialog(m_settings, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    m_settings = dialog.settings();
    AppSettings::save(m_settings);
    applySettings(false);
    statusBar()->showMessage(QStringLiteral("Settings saved"), 3000);
}

void MainWindow::showAboutDialog() {
    const QString aboutText = QStringLiteral(
                                  "<h3>ImageEditor %1</h3>"
                                  "<p>Desktop application for procedural and algorithmic image "
                                  "processing (Color Curves, Chromatic Aberration, Pixel Sorting, "
                                  "Grayscale &amp; Dithering, VHS Effect).</p>"
                                  "<p>Built with C++17 and Qt %2.</p>")
                                  .arg(QCoreApplication::applicationVersion(),
                                       QStringLiteral(QT_VERSION_STR));

    QMessageBox::about(this, QStringLiteral("About ImageEditor"), aboutText);
}

void MainWindow::resetWindowLayout() {
    if (!m_defaultWindowState.isEmpty()) {
        restoreState(m_defaultWindowState);
    }
    updateUiState();
    statusBar()->showMessage(QStringLiteral("Layout restored to default"), 3000);
}

void MainWindow::openEffectPanel(EffectsPanel::EffectType effect) {
    m_effectsDock->show();
    m_effectsDock->raise();
    m_effectsPanel->selectEffect(effect);
    onEffectsPreviewChanged();
}

void MainWindow::openCurvesPanel() {
    m_curvesDock->show();
    m_curvesDock->raise();
    onCurvesPreviewChanged();
}

void MainWindow::commitImageEdit(const QImage& editedImage, const QString& description) {
    if (editedImage.isNull()) {
        return;
    }

    invalidatePreviewAndResetAdjustments();
    m_document.applyEdit(editedImage, description);
    m_canvas->setImage(m_document.image());
    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    refreshCurvesHistograms();
    statusBar()->showMessage(QStringLiteral("Applied: %1").arg(description), 3000);
}

ImageProcessor::FilterOperation MainWindow::wrapOperationWithSelection(
    ImageProcessor::FilterOperation operation, RegionMask::ApplicationMode mode) const {
    if (!operation || !m_canvas || !m_canvas->hasFilterSelection()) {
        return operation;
    }

    const QRect selectionRect = m_canvas->filterSelectionRect();
    const bool inverted = m_canvas->isFilterSelectionInverted();
    return [operation = std::move(operation), selectionRect, inverted,
            mode](const QImage& sourceImage) {
        return RegionMask::applyToRegion(sourceImage, selectionRect, inverted, mode, operation);
    };
}

void MainWindow::invalidatePreviewAndResetAdjustments() {
    ++m_previewGeneration;
    m_activePreviewSource = PreviewSource::None;
    m_cachedPreviewSource = PreviewSource::None;
    m_previewDirty = false;
    m_cachedPreviewImage = QImage();
    m_cachedPreviewGeneration = 0;

    if (m_curvesPanel) {
        m_curvesPanel->resetAllCurvesSilently();
    }
    if (m_effectsPanel) {
        m_effectsPanel->resetAllEffectsSilently();
    }
}

void MainWindow::schedulePreview() {
    ++m_previewGeneration;

    if (!isActivePreviewWanted()) {
        m_previewDirty = false;
        m_cachedPreviewImage = QImage();
        m_cachedPreviewSource = PreviewSource::None;
        if (!m_document.isEmpty()) {
            m_canvas->setImage(m_document.image());
        }
        return;
    }

    m_previewDirty = true;
    if (!m_previewInFlight) {
        startPendingPreview();
    }
}

void MainWindow::startPendingPreview() {
    if (!m_previewDirty || !isActivePreviewWanted()) {
        m_previewDirty = false;
        return;
    }

    ImageProcessor::FilterOperation operation;
    if (m_activePreviewSource == PreviewSource::Curves) {
        const CurvesProcessor::CurvesLuts luts = m_curvesPanel->currentLuts();
        operation = wrapOperationWithSelection(
            [luts](const QImage& sourceImage) {
                return CurvesProcessor::applyCurves(sourceImage, luts);
            },
            RegionMask::ApplicationMode::CropAndPaste);
    } else if (m_activePreviewSource == PreviewSource::Effects) {
        operation = wrapOperationWithSelection(m_effectsPanel->createCurrentOperation(),
                                               m_effectsPanel->currentRegionMode());
    }

    if (!operation) {
        m_previewDirty = false;
        return;
    }

    m_previewDirty = false;
    m_previewInFlight = true;
    m_inFlightPreviewGeneration = m_previewGeneration;
    m_inFlightPreviewSource = m_activePreviewSource;

    const QImage source = m_document.image();
    m_previewWatcher->setFuture(m_processor.processAsync(source, operation));
}

bool MainWindow::isActivePreviewWanted() const {
    if (m_document.isEmpty()) {
        return false;
    }

    if (m_activePreviewSource == PreviewSource::Curves) {
        return m_curvesPanel && m_curvesPanel->isLivePreviewEnabled() &&
               m_curvesPanel->hasPendingChanges();
    }

    if (m_activePreviewSource == PreviewSource::Effects) {
        return m_effectsPanel && m_effectsPanel->isLivePreviewEnabled() &&
               m_effectsPanel->hasPendingChanges();
    }

    return false;
}

void MainWindow::refreshCurvesHistograms() {
    ++m_histogramGeneration;

    if (m_document.isEmpty()) {
        m_histogramDirty = false;
        if (m_curvesPanel) {
            m_curvesPanel->clearHistograms();
        }
        return;
    }

    m_histogramDirty = true;
    if (!m_histogramInFlight) {
        startPendingHistogramComputation();
    }
}

void MainWindow::startPendingHistogramComputation() {
    if (!m_histogramDirty || m_document.isEmpty()) {
        m_histogramDirty = false;
        return;
    }

    m_histogramDirty = false;
    m_histogramInFlight = true;
    m_inFlightHistogramGeneration = m_histogramGeneration;

    const QImage source = m_document.image();
    m_histogramWatcher->setFuture(
        QtConcurrent::run([source]() { return CurvesProcessor::computeHistograms(source); }));
}

bool MainWindow::maybeSave() {
    if (!m_document.isModified()) {
        return true;
    }

    const QMessageBox::StandardButton choice = QMessageBox::warning(
        this, QStringLiteral("Unsaved Changes"),
        QStringLiteral("The current image has unsaved changes.\nDo you want to save them?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);

    if (choice == QMessageBox::Save) {
        return saveImage();
    }

    return choice == QMessageBox::Discard;
}

void MainWindow::updateUiState() {
    const bool hasImage = !m_document.isEmpty();

    m_saveAction->setEnabled(hasImage);
    m_saveAsAction->setEnabled(hasImage);
    m_closeAction->setEnabled(hasImage);

    m_effectsPanel->setControlsEnabled(hasImage);
    m_curvesPanel->setControlsEnabled(hasImage);

    // Undo / Redo with dynamic action descriptions.
    const bool canUndo = m_document.canUndo();
    const bool canRedo = m_document.canRedo();
    m_undoAction->setEnabled(canUndo);
    m_redoAction->setEnabled(canRedo);
    m_undoAction->setText(canUndo ? QStringLiteral("&Undo %1").arg(m_document.undoText())
                                  : QStringLiteral("&Undo"));
    m_redoAction->setText(canRedo ? QStringLiteral("&Redo %1").arg(m_document.redoText())
                                  : QStringLiteral("&Redo"));

    // Basic tools & navigation (Step 2) + Filter region selection.
    m_panToolAction->setEnabled(hasImage);
    m_selectToolAction->setEnabled(hasImage);
    m_cropToolAction->setEnabled(hasImage);
    m_resizeAction->setEnabled(hasImage);
    m_rotateCcwAction->setEnabled(hasImage);
    m_rotateCwAction->setEnabled(hasImage);
    m_flipHorizontalAction->setEnabled(hasImage);
    m_flipVerticalAction->setEnabled(hasImage);

    m_zoomInAction->setEnabled(hasImage);
    m_zoomOutAction->setEnabled(hasImage);
    m_actualSizeAction->setEnabled(hasImage);
    m_fitToWindowAction->setEnabled(hasImage);

    const bool cropActive = hasImage && m_cropToolAction->isChecked();
    m_cropToolBar->setVisible(cropActive);
    const bool hasCrop = cropActive && m_canvas->hasCropSelection();
    m_applyCropAction->setEnabled(hasCrop);
    m_cancelCropAction->setEnabled(hasCrop);

    const bool hasFilterSelection = hasImage && m_canvas->hasFilterSelection();
    const bool selectActive = hasImage && m_selectToolAction->isChecked();
    m_selectionToolBar->setVisible(!cropActive && (selectActive || hasFilterSelection));
    m_invertSelectionAction->setEnabled(hasFilterSelection);
    m_clearSelectionAction->setEnabled(hasFilterSelection);

    // Before/after comparison (Step 6).
    m_compareAction->setEnabled(hasImage);
    const bool compareActive = hasImage && !cropActive && m_compareAction->isChecked();
    m_compareToolBar->setVisible(compareActive);
    const bool splitAvailable = compareActive && m_canvas->canUseSplitCompare();
    m_compareModeComboBox->setEnabled(splitAvailable);
    m_centerCompareSplitAction->setEnabled(
        splitAvailable && m_canvas->compareMode() == ImageCanvas::CompareMode::SplitView);
}

void MainWindow::updateWindowTitle() {
    const QString appName = QStringLiteral("ImageEditor");
    if (m_document.isEmpty()) {
        setWindowTitle(appName);
        return;
    }

    const QString fileName = m_document.filePath().isEmpty()
                                 ? QStringLiteral("Untitled")
                                 : QFileInfo(m_document.filePath()).fileName();
    const QString modifiedMarker = m_document.isModified() ? QStringLiteral("*") : QString();
    setWindowTitle(QStringLiteral("%1%2 - %3").arg(fileName, modifiedMarker, appName));
}

void MainWindow::updateDocumentInfo() {
    if (m_document.isEmpty()) {
        m_infoPanel->clearInfo();
        m_resolutionStatusLabel->setText(QStringLiteral("Resolution: -"));
        m_zoomStatusLabel->setText(QStringLiteral("Zoom: -"));
        m_zoomToolBarLabel->setText(QStringLiteral(" - "));
        return;
    }

    const QImage& image = m_document.image();
    const double zoomFactor = m_canvas->zoomFactor();

    m_infoPanel->updateInfo(image, m_document.filePath(), zoomFactor);
    m_resolutionStatusLabel->setText(
        QStringLiteral("Resolution: %1 x %2").arg(image.width()).arg(image.height()));
    updateZoomIndicators(zoomFactor);
}

void MainWindow::updateZoomIndicators(double zoomFactor) {
    if (m_document.isEmpty()) {
        m_zoomStatusLabel->setText(QStringLiteral("Zoom: -"));
        m_zoomToolBarLabel->setText(QStringLiteral(" - "));
        return;
    }

    const int zoomPercent = static_cast<int>(std::lround(zoomFactor * 100.0));
    m_infoPanel->setZoomFactor(zoomFactor);
    m_zoomStatusLabel->setText(QStringLiteral("Zoom: %1%").arg(zoomPercent));
    m_zoomToolBarLabel->setText(QStringLiteral(" %1% ").arg(zoomPercent));
}

double MainWindow::resolveCropAspectRatio(int presetIndex) const {
    const int preset = m_cropAspectComboBox->itemData(presetIndex).toInt();
    switch (preset) {
        case PresetOriginal:
            if (!m_document.isEmpty() && m_document.image().height() > 0) {
                return static_cast<double>(m_document.image().width()) /
                       static_cast<double>(m_document.image().height());
            }
            return 0.0;
        case PresetSquare:
            return 1.0;
        case Preset4x3:
            return 4.0 / 3.0;
        case Preset3x2:
            return 3.0 / 2.0;
        case Preset16x9:
            return 16.0 / 9.0;
        case Preset9x16:
            return 9.0 / 16.0;
        case PresetFree:
        default:
            return 0.0;
    }
}

void MainWindow::applySettings(bool isStartup) {
    m_document.setHistoryLimit(m_settings.undoHistoryLimit);

    if (m_curvesPanel && m_curvesPanel->curvesWidget()) {
        m_curvesPanel->curvesWidget()->setGridStep(m_settings.curvesGridStep);
    }

    if (isStartup) {
        if (m_curvesPanel) {
            m_curvesPanel->setLivePreviewEnabled(m_settings.livePreviewByDefault);
        }
        if (m_effectsPanel) {
            m_effectsPanel->setLivePreviewEnabled(m_settings.livePreviewByDefault);
        }
    }

    updateUiState();
    updateWindowTitle();
}

void MainWindow::restoreWindowLayout() {
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("MainWindow/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }

    const QByteArray state = settings.value(QStringLiteral("MainWindow/state")).toByteArray();
    if (!state.isEmpty()) {
        restoreState(state);
    }
}

void MainWindow::saveWindowLayout() const {
    QSettings settings;
    settings.setValue(QStringLiteral("MainWindow/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("MainWindow/state"), saveState());
}
