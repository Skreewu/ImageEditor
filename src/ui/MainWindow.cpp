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
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLibraryInfo>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QSettings>
#include <QSignalBlocker>
#include <QSize>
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

QIcon loadTintedIcon(const QString& resourcePath, const QPalette& palette) {
    constexpr int kLogicalSize = 24;
    constexpr qreal kPixelRatio = 2.0;
    const QSize physicalSize(static_cast<int>(kLogicalSize * kPixelRatio),
                             static_cast<int>(kLogicalSize * kPixelRatio));

    const QIcon sourceIcon(resourcePath);
    const QPixmap basePixmap = sourceIcon.pixmap(physicalSize);
    if (basePixmap.isNull()) {
        return sourceIcon;
    }

    auto tintPixmap = [&](const QColor& color) -> QPixmap {
        QPixmap tinted(basePixmap.size());
        tinted.fill(Qt::transparent);
        QPainter painter(&tinted);
        painter.drawPixmap(0, 0, basePixmap);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(tinted.rect(), color);
        painter.end();
        tinted.setDevicePixelRatio(kPixelRatio);
        return tinted;
    };

    const QColor normalColor = palette.color(QPalette::Active, QPalette::ButtonText);
    const QColor disabledColor = palette.color(QPalette::Disabled, QPalette::ButtonText);

    QIcon result;
    result.addPixmap(tintPixmap(normalColor), QIcon::Normal, QIcon::Off);
    result.addPixmap(tintPixmap(normalColor), QIcon::Normal, QIcon::On);
    result.addPixmap(tintPixmap(normalColor), QIcon::Active, QIcon::Off);
    result.addPixmap(tintPixmap(normalColor), QIcon::Active, QIcon::On);
    result.addPixmap(tintPixmap(disabledColor), QIcon::Disabled, QIcon::Off);
    result.addPixmap(tintPixmap(disabledColor), QIcon::Disabled, QIcon::On);
    return result;
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    m_previewWatcher = new QFutureWatcher<QImage>(this);
    connect(m_previewWatcher, &QFutureWatcher<QImage>::finished, this,
            &MainWindow::onPreviewFinished);

    m_histogramWatcher = new QFutureWatcher<CurvesProcessor::ImageHistograms>(this);
    connect(m_histogramWatcher, &QFutureWatcher<CurvesProcessor::ImageHistograms>::finished, this,
            &MainWindow::onHistogramsFinished);

    m_settings = AppSettings::load();
    applyLanguage(m_settings.language);

    setupUi();
    createActions();
    setupToolBars();
    setupDockPanels();
    setupMenus();
    setupStatusBar();
    updateToolIcons();
    retranslateUi();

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
    statusBar()->showMessage(tr("Ready"));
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

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    } else if (event->type() == QEvent::PaletteChange ||
               event->type() == QEvent::ApplicationPaletteChange ||
               event->type() == QEvent::StyleChange) {
        updateToolIcons();
    }
    QMainWindow::changeEvent(event);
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
    m_openAction = new QAction(this);
    m_openAction->setShortcut(QKeySequence::Open);
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openImage);

    m_saveAction = new QAction(this);
    m_saveAction->setShortcut(QKeySequence::Save);
    connect(m_saveAction, &QAction::triggered, this, &MainWindow::saveImage);

    m_saveAsAction = new QAction(this);
    m_saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(m_saveAsAction, &QAction::triggered, this, &MainWindow::saveImageAs);

    m_closeAction = new QAction(this);
    m_closeAction->setShortcut(QKeySequence::Close);
    connect(m_closeAction, &QAction::triggered, this, &MainWindow::closeImage);

    m_settingsAction = new QAction(this);
    connect(m_settingsAction, &QAction::triggered, this, &MainWindow::showSettingsDialog);

    m_exitAction = new QAction(this);
    m_exitAction->setShortcut(QKeySequence::Quit);
    connect(m_exitAction, &QAction::triggered, this, &QWidget::close);

    // Edit & tool actions
    m_undoAction = new QAction(this);
    m_undoAction->setShortcut(QKeySequence::Undo);
    connect(m_undoAction, &QAction::triggered, this, &MainWindow::undoEdit);

    m_redoAction = new QAction(this);
    m_redoAction->setShortcut(QKeySequence::Redo);
    connect(m_redoAction, &QAction::triggered, this, &MainWindow::redoEdit);

    m_toolActionGroup = new QActionGroup(this);
    m_toolActionGroup->setExclusive(true);

    m_panToolAction = new QAction(this);
    m_panToolAction->setCheckable(true);
    m_panToolAction->setChecked(true);
    m_toolActionGroup->addAction(m_panToolAction);

    m_selectToolAction = new QAction(this);
    m_selectToolAction->setCheckable(true);
    m_toolActionGroup->addAction(m_selectToolAction);

    m_cropToolAction = new QAction(this);
    m_cropToolAction->setCheckable(true);
    m_toolActionGroup->addAction(m_cropToolAction);

    connect(m_toolActionGroup, &QActionGroup::triggered, this, &MainWindow::onToolModeChanged);

    m_invertSelectionAction = new QAction(this);
    m_invertSelectionAction->setCheckable(true);
    m_invertSelectionAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I));
    connect(m_invertSelectionAction, &QAction::toggled, m_canvas,
            &ImageCanvas::setFilterSelectionInverted);

    m_clearSelectionAction = new QAction(this);
    m_clearSelectionAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    connect(m_clearSelectionAction, &QAction::triggered, m_canvas,
            &ImageCanvas::clearFilterSelection);

    m_applyCropAction = new QAction(this);
    connect(m_applyCropAction, &QAction::triggered, m_canvas, &ImageCanvas::confirmCrop);

    m_cancelCropAction = new QAction(this);
    connect(m_cancelCropAction, &QAction::triggered, m_canvas, &ImageCanvas::cancelCrop);

    m_resizeAction = new QAction(this);
    connect(m_resizeAction, &QAction::triggered, this, &MainWindow::resizeImage);

    m_rotateCcwAction = new QAction(this);
    connect(m_rotateCcwAction, &QAction::triggered, this, &MainWindow::rotateImageCCW);

    m_rotateCwAction = new QAction(this);
    connect(m_rotateCwAction, &QAction::triggered, this, &MainWindow::rotateImageCW);

    m_flipHorizontalAction = new QAction(this);
    connect(m_flipHorizontalAction, &QAction::triggered, this, &MainWindow::flipImageHorizontal);

    m_flipVerticalAction = new QAction(this);
    connect(m_flipVerticalAction, &QAction::triggered, this, &MainWindow::flipImageVertical);

    // View actions
    m_zoomInAction = new QAction(this);
    m_zoomInAction->setShortcut(QKeySequence::ZoomIn);
    connect(m_zoomInAction, &QAction::triggered, m_canvas, &ImageCanvas::zoomIn);

    m_zoomOutAction = new QAction(this);
    m_zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    connect(m_zoomOutAction, &QAction::triggered, m_canvas, &ImageCanvas::zoomOut);

    m_actualSizeAction = new QAction(this);
    m_actualSizeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    connect(m_actualSizeAction, &QAction::triggered, m_canvas, &ImageCanvas::resetZoom);

    m_fitToWindowAction = new QAction(this);
    m_fitToWindowAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_1));
    connect(m_fitToWindowAction, &QAction::triggered, m_canvas, &ImageCanvas::fitToWindow);

    m_compareAction = new QAction(this);
    m_compareAction->setCheckable(true);
    m_compareAction->setShortcut(QKeySequence(Qt::Key_Backslash));
    connect(m_compareAction, &QAction::toggled, this, &MainWindow::onCompareToggled);

    m_centerCompareSplitAction = new QAction(this);
    connect(m_centerCompareSplitAction, &QAction::triggered, this,
            [this]() { m_canvas->setCompareSplitPosition(0.5); });

    m_resetLayoutAction = new QAction(this);
    connect(m_resetLayoutAction, &QAction::triggered, this, &MainWindow::resetWindowLayout);

    // Filter navigation actions
    m_curvesFilterAction = new QAction(this);
    connect(m_curvesFilterAction, &QAction::triggered, this, &MainWindow::openCurvesPanel);

    m_chromaticAberrationAction = new QAction(this);
    connect(m_chromaticAberrationAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::ChromaticAberration); });

    m_pixelSortingAction = new QAction(this);
    connect(m_pixelSortingAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::PixelSorting); });

    m_grayscaleDitheringAction = new QAction(this);
    connect(m_grayscaleDitheringAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::GrayscaleDithering); });

    m_vhsEffectAction = new QAction(this);
    connect(m_vhsEffectAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::Vhs); });

    m_jpegDegradationAction = new QAction(this);
    connect(m_jpegDegradationAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::JpegDegradation); });

    m_pixelateAction = new QAction(this);
    connect(m_pixelateAction, &QAction::triggered, this,
            [this]() { openEffectPanel(EffectsPanel::EffectType::Pixelate); });

    // Help actions
    m_aboutAction = new QAction(this);
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAboutDialog);
}

void MainWindow::setupToolBars() {
    m_mainToolBar = addToolBar(QString());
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
    m_cropToolBar = addToolBar(QString());
    m_cropToolBar->setObjectName(QStringLiteral("CropToolBar"));
    m_cropToolBar->setMovable(true);

    m_cropAspectLabel = new QLabel(m_cropToolBar);
    m_cropToolBar->addWidget(m_cropAspectLabel);

    m_cropAspectComboBox = new QComboBox(m_cropToolBar);
    m_cropAspectComboBox->addItem(QString(), PresetFree);
    m_cropAspectComboBox->addItem(QString(), PresetOriginal);
    m_cropAspectComboBox->addItem(QString(), PresetSquare);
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
    m_selectionToolBar = addToolBar(QString());
    m_selectionToolBar->setObjectName(QStringLiteral("SelectionToolBar"));
    m_selectionToolBar->setMovable(true);

    m_selectionInfoLabel = new QLabel(m_selectionToolBar);
    m_selectionToolBar->addWidget(m_selectionInfoLabel);
    m_selectionToolBar->addSeparator();
    m_selectionToolBar->addAction(m_invertSelectionAction);
    m_selectionToolBar->addAction(m_clearSelectionAction);
    m_selectionToolBar->setVisible(false);

    // Contextual Compare toolbar (shown while comparing with the original image).
    m_compareToolBar = addToolBar(QString());
    m_compareToolBar->setObjectName(QStringLiteral("CompareToolBar"));
    m_compareToolBar->setMovable(true);

    m_compareModeLabel = new QLabel(m_compareToolBar);
    m_compareToolBar->addWidget(m_compareModeLabel);

    m_compareModeComboBox = new QComboBox(m_compareToolBar);
    m_compareModeComboBox->addItem(QString(),
                                   static_cast<int>(ImageCanvas::CompareMode::SplitView));
    m_compareModeComboBox->addItem(QString(),
                                   static_cast<int>(ImageCanvas::CompareMode::OriginalOnly));
    connect(m_compareModeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &MainWindow::onCompareModeChanged);
    m_compareToolBar->addWidget(m_compareModeComboBox);

    m_compareToolBar->addSeparator();
    m_compareToolBar->addAction(m_centerCompareSplitAction);
    m_compareToolBar->setVisible(false);

    // Left Tools toolbar.
    m_toolsToolBar = new QToolBar(this);
    m_toolsToolBar->setObjectName(QStringLiteral("ToolsToolBar"));
    m_toolsToolBar->setMovable(true);
    m_toolsToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolsToolBar->setIconSize(QSize(20, 20));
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
    m_effectsDock = new QDockWidget(this);
    m_effectsDock->setObjectName(QStringLiteral("EffectsDockWidget"));
    m_effectsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_effectsDock->setWidget(m_effectsPanel);

    connect(m_effectsPanel, &EffectsPanel::previewChanged, this,
            &MainWindow::onEffectsPreviewChanged);
    connect(m_effectsPanel, &EffectsPanel::applyRequested, this,
            &MainWindow::onEffectsApplyRequested);

    m_curvesPanel = new CurvesPanel(this);
    m_curvesDock = new QDockWidget(this);
    m_curvesDock->setObjectName(QStringLiteral("CurvesDockWidget"));
    m_curvesDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_curvesDock->setWidget(m_curvesPanel);

    connect(m_curvesPanel, &CurvesPanel::previewChanged, this,
            &MainWindow::onCurvesPreviewChanged);
    connect(m_curvesPanel, &CurvesPanel::applyRequested, this,
            &MainWindow::onCurvesApplyRequested);

    m_infoPanel = new ImageInfoPanel(this);
    m_infoDock = new QDockWidget(this);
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
    m_fileMenu = menuBar()->addMenu(QString());
    m_fileMenu->addAction(m_openAction);
    m_fileMenu->addAction(m_saveAction);
    m_fileMenu->addAction(m_saveAsAction);
    m_fileMenu->addAction(m_closeAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_settingsAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_exitAction);

    m_editMenu = menuBar()->addMenu(QString());
    m_editMenu->addAction(m_undoAction);
    m_editMenu->addAction(m_redoAction);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_selectToolAction);
    m_editMenu->addAction(m_invertSelectionAction);
    m_editMenu->addAction(m_clearSelectionAction);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_cropToolAction);
    m_editMenu->addAction(m_applyCropAction);
    m_editMenu->addAction(m_cancelCropAction);
    m_editMenu->addAction(m_resizeAction);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_rotateCcwAction);
    m_editMenu->addAction(m_rotateCwAction);
    m_editMenu->addAction(m_flipHorizontalAction);
    m_editMenu->addAction(m_flipVerticalAction);

    m_viewMenu = menuBar()->addMenu(QString());
    m_viewMenu->addAction(m_zoomInAction);
    m_viewMenu->addAction(m_zoomOutAction);
    m_viewMenu->addAction(m_actualSizeAction);
    m_viewMenu->addAction(m_fitToWindowAction);
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_compareAction);
    m_viewMenu->addSeparator();

    m_panelsMenu = m_viewMenu->addMenu(QString());
    m_panelsMenu->addAction(m_mainToolBar->toggleViewAction());
    m_panelsMenu->addAction(m_toolsToolBar->toggleViewAction());
    m_panelsMenu->addSeparator();
    m_panelsMenu->addAction(m_effectsDock->toggleViewAction());
    m_panelsMenu->addAction(m_curvesDock->toggleViewAction());
    m_panelsMenu->addAction(m_infoDock->toggleViewAction());

    m_viewMenu->addAction(m_resetLayoutAction);

    m_filtersMenu = menuBar()->addMenu(QString());
    m_filtersMenu->addAction(m_curvesFilterAction);
    m_filtersMenu->addSeparator();
    m_filtersMenu->addAction(m_chromaticAberrationAction);
    m_filtersMenu->addAction(m_pixelSortingAction);
    m_filtersMenu->addAction(m_grayscaleDitheringAction);
    m_filtersMenu->addAction(m_vhsEffectAction);
    m_filtersMenu->addAction(m_jpegDegradationAction);
    m_filtersMenu->addAction(m_pixelateAction);

    m_helpMenu = menuBar()->addMenu(QString());
    m_helpMenu->addAction(m_aboutAction);
}

void MainWindow::setupStatusBar() {
    m_cursorStatusLabel = new QLabel(this);
    m_cursorStatusLabel->setMinimumWidth(145);

    m_resolutionStatusLabel = new QLabel(this);
    m_resolutionStatusLabel->setMinimumWidth(140);

    m_zoomStatusLabel = new QLabel(this);
    m_zoomStatusLabel->setMinimumWidth(85);

    statusBar()->addPermanentWidget(m_cursorStatusLabel);
    statusBar()->addPermanentWidget(m_resolutionStatusLabel);
    statusBar()->addPermanentWidget(m_zoomStatusLabel);
}

void MainWindow::retranslateUi() {
    // Menus
    m_fileMenu->setTitle(tr("&File"));
    m_editMenu->setTitle(tr("&Edit"));
    m_viewMenu->setTitle(tr("&View"));
    m_panelsMenu->setTitle(tr("&Panels"));
    m_filtersMenu->setTitle(tr("Fi&lters"));
    m_helpMenu->setTitle(tr("&Help"));

    // Toolbars & docks
    m_mainToolBar->setWindowTitle(tr("Main Toolbar"));
    m_cropToolBar->setWindowTitle(tr("Crop Options"));
    m_selectionToolBar->setWindowTitle(tr("Selection Options"));
    m_compareToolBar->setWindowTitle(tr("Compare Options"));
    m_toolsToolBar->setWindowTitle(tr("Tools"));

    m_effectsDock->setWindowTitle(tr("Effects"));
    m_curvesDock->setWindowTitle(tr("Color Curves"));
    m_infoDock->setWindowTitle(tr("Image Info"));

    // File actions
    m_openAction->setText(tr("&Open..."));
    m_openAction->setIconText(tr("Open"));
    m_openAction->setStatusTip(tr("Open an image file from disk"));

    m_saveAction->setText(tr("&Save"));
    m_saveAction->setIconText(tr("Save"));
    m_saveAction->setStatusTip(tr("Save changes to the current image file"));

    m_saveAsAction->setText(tr("Save &As..."));
    m_saveAsAction->setStatusTip(tr("Save the current image to a new file"));

    m_closeAction->setText(tr("&Close Image"));
    m_closeAction->setStatusTip(tr("Close the currently loaded image"));

    m_settingsAction->setText(tr("Se&ttings..."));
    m_settingsAction->setStatusTip(tr("Configure application preferences"));

    m_exitAction->setText(tr("E&xit"));
    m_exitAction->setStatusTip(tr("Exit the application"));

    // Edit & tool actions
    m_undoAction->setIconText(tr("Undo"));
    m_undoAction->setStatusTip(tr("Undo the last operation"));

    m_redoAction->setIconText(tr("Redo"));
    m_redoAction->setStatusTip(tr("Redo the previously undone operation"));

    m_panToolAction->setText(tr("&Pan"));
    m_panToolAction->setIconText(tr("Pan"));
    m_panToolAction->setStatusTip(tr("Drag to pan the canvas (or hold Space / Middle Mouse)"));

    m_selectToolAction->setText(tr("&Select Region"));
    m_selectToolAction->setIconText(tr("Select"));
    m_selectToolAction->setStatusTip(
        tr("Drag on the canvas to restrict filters and curves to a rectangular area (Esc or "
           "Ctrl+D to clear)"));

    m_invertSelectionAction->setText(tr("&Invert Selection"));
    m_invertSelectionAction->setIconText(tr("Invert"));
    m_invertSelectionAction->setStatusTip(
        tr("Apply filters outside the selected region instead of inside"));

    m_clearSelectionAction->setText(tr("C&lear Selection"));
    m_clearSelectionAction->setIconText(tr("Clear"));
    m_clearSelectionAction->setStatusTip(tr("Remove the active filter region selection"));

    m_cropToolAction->setText(tr("&Crop"));
    m_cropToolAction->setIconText(tr("Crop"));
    m_cropToolAction->setStatusTip(
        tr("Drag on the canvas to select a crop region (Enter to apply, Esc to cancel)"));

    m_applyCropAction->setText(tr("Apply Crop"));
    m_applyCropAction->setStatusTip(tr("Crop the image to the current selection"));

    m_cancelCropAction->setText(tr("Cancel Crop"));
    m_cancelCropAction->setStatusTip(tr("Clear the current crop selection"));

    m_resizeAction->setText(tr("&Resize..."));
    m_resizeAction->setIconText(tr("Resize"));
    m_resizeAction->setStatusTip(tr("Resize image dimensions"));

    m_rotateCcwAction->setText(tr("Rotate 90 deg &CCW"));
    m_rotateCcwAction->setIconText(tr("Rot CCW"));
    m_rotateCcwAction->setStatusTip(tr("Rotate image 90 degrees counter-clockwise"));

    m_rotateCwAction->setText(tr("Rotate 90 deg C&W"));
    m_rotateCwAction->setIconText(tr("Rot CW"));
    m_rotateCwAction->setStatusTip(tr("Rotate image 90 degrees clockwise"));

    m_flipHorizontalAction->setText(tr("Flip &Horizontal"));
    m_flipHorizontalAction->setIconText(tr("Flip H"));
    m_flipHorizontalAction->setStatusTip(tr("Flip image horizontally"));

    m_flipVerticalAction->setText(tr("Flip &Vertical"));
    m_flipVerticalAction->setIconText(tr("Flip V"));
    m_flipVerticalAction->setStatusTip(tr("Flip image vertically"));

    // View actions
    m_zoomInAction->setText(tr("Zoom &In"));
    m_zoomInAction->setIconText(tr("Zoom +"));
    m_zoomInAction->setStatusTip(tr("Zoom in on the canvas"));

    m_zoomOutAction->setText(tr("Zoom &Out"));
    m_zoomOutAction->setIconText(tr("Zoom -"));
    m_zoomOutAction->setStatusTip(tr("Zoom out of the canvas"));

    m_actualSizeAction->setText(tr("&Actual Size (100%)"));
    m_actualSizeAction->setStatusTip(tr("Display image at 100% scale"));

    m_fitToWindowAction->setText(tr("&Fit to Window"));
    m_fitToWindowAction->setIconText(tr("Fit"));
    m_fitToWindowAction->setStatusTip(tr("Scale image to fit the viewport"));

    m_compareAction->setText(tr("&Compare with Original"));
    m_compareAction->setIconText(tr("Compare"));
    m_compareAction->setStatusTip(
        tr("Compare current image with the unmodified original (\\ to toggle)"));

    m_centerCompareSplitAction->setText(tr("Center Split (50%)"));
    m_centerCompareSplitAction->setStatusTip(
        tr("Reset the split comparison divider to the center"));

    m_resetLayoutAction->setText(tr("&Reset Layout"));
    m_resetLayoutAction->setStatusTip(tr("Restore default toolbar and dock positions"));

    // Filter navigation actions
    m_curvesFilterAction->setText(tr("Color &Curves"));
    m_curvesFilterAction->setStatusTip(tr("Open the Color Curves dock panel"));

    m_chromaticAberrationAction->setText(tr("Chromatic &Aberration"));
    m_chromaticAberrationAction->setStatusTip(tr("Open Chromatic Aberration settings"));

    m_pixelSortingAction->setText(tr("&Pixel Sorting"));
    m_pixelSortingAction->setStatusTip(tr("Open Pixel Sorting settings"));

    m_grayscaleDitheringAction->setText(tr("&Grayscale && Dithering"));
    m_grayscaleDitheringAction->setStatusTip(tr("Open Grayscale & Dithering settings"));

    m_vhsEffectAction->setText(tr("&VHS Effect"));
    m_vhsEffectAction->setStatusTip(tr("Open VHS Effect settings"));

    m_jpegDegradationAction->setText(tr("&JPEG Degradation"));
    m_jpegDegradationAction->setStatusTip(tr("Open JPEG Degradation settings"));

    m_pixelateAction->setText(tr("Pi&xelate && Quantize"));
    m_pixelateAction->setStatusTip(tr("Open Pixelate & Quantize settings"));

    // Help actions
    m_aboutAction->setText(tr("&About ImageEditor"));
    m_aboutAction->setStatusTip(tr("Show information about ImageEditor"));

    // Contextual toolbar labels & combo boxes
    m_cropAspectLabel->setText(tr(" Aspect: "));
    m_cropAspectComboBox->setItemText(0, tr("Free"));
    m_cropAspectComboBox->setItemText(1, tr("Original"));
    m_cropAspectComboBox->setItemText(2, tr("1:1 (Square)"));

    m_compareModeLabel->setText(tr(" Compare: "));
    m_compareModeComboBox->setItemText(0, tr("Split View"));
    m_compareModeComboBox->setItemText(1, tr("Original Only"));

    updateSelectionInfoLabel();
    if (m_canvas->hasCropSelection()) {
        const QRect cropRect = m_canvas->cropRect();
        m_cursorStatusLabel->setText(
            tr("Crop: %1 x %2").arg(cropRect.width()).arg(cropRect.height()));
    } else {
        m_cursorStatusLabel->setText(tr("Pos: -"));
    }

    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
}

void MainWindow::applyLanguage(AppSettings::Language language) {
    if (m_translatorsInstalled) {
        QCoreApplication::removeTranslator(&m_appTranslator);
        QCoreApplication::removeTranslator(&m_qtTranslator);
        m_translatorsInstalled = false;
    }

    if (language == AppSettings::Language::Russian) {
        if (m_appTranslator.load(QStringLiteral(":/i18n/ImageEditor_ru.qm"))) {
            QCoreApplication::installTranslator(&m_appTranslator);
        }

        const QString deployedTranslationsDir =
            QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("translations"));
        const QString systemTranslationsDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);

        if (m_qtTranslator.load(QStringLiteral("qt_ru"), deployedTranslationsDir) ||
            m_qtTranslator.load(QStringLiteral("qtbase_ru"), deployedTranslationsDir) ||
            m_qtTranslator.load(QStringLiteral("qtbase_ru"), systemTranslationsDir)) {
            QCoreApplication::installTranslator(&m_qtTranslator);
        }

        m_translatorsInstalled = true;
    }
}

void MainWindow::updateToolIcons() {
    if (!m_panToolAction) {
        return;
    }

    const QPalette currentPalette = palette();
    m_panToolAction->setIcon(loadTintedIcon(QStringLiteral(":/icons/pan.svg"), currentPalette));
    m_selectToolAction->setIcon(
        loadTintedIcon(QStringLiteral(":/icons/select.svg"), currentPalette));
    m_cropToolAction->setIcon(loadTintedIcon(QStringLiteral(":/icons/crop.svg"), currentPalette));
    m_rotateCcwAction->setIcon(
        loadTintedIcon(QStringLiteral(":/icons/rotate-ccw.svg"), currentPalette));
    m_rotateCwAction->setIcon(
        loadTintedIcon(QStringLiteral(":/icons/rotate-cw.svg"), currentPalette));
    m_flipHorizontalAction->setIcon(
        loadTintedIcon(QStringLiteral(":/icons/flip-horizontal.svg"), currentPalette));
    m_flipVerticalAction->setIcon(
        loadTintedIcon(QStringLiteral(":/icons/flip-vertical.svg"), currentPalette));
    m_resizeAction->setIcon(loadTintedIcon(QStringLiteral(":/icons/resize.svg"), currentPalette));

    if (m_toolsToolBar) {
        const QColor textColor = currentPalette.color(QPalette::Active, QPalette::ButtonText);
        const QColor accentColor = currentPalette.color(QPalette::Active, QPalette::Highlight);

        auto rgba = [](const QColor& color, int alpha) {
            return QStringLiteral("rgba(%1, %2, %3, %4)")
                .arg(color.red())
                .arg(color.green())
                .arg(color.blue())
                .arg(alpha);
        };

        m_toolsToolBar->setStyleSheet(
            QStringLiteral("QToolButton {"
                           "  border: 1px solid transparent;"
                           "  border-radius: 5px;"
                           "  padding: 4px;"
                           "}"
                           "QToolButton:hover {"
                           "  background-color: %1;"
                           "}"
                           "QToolButton:checked {"
                           "  background-color: %2;"
                           "  border: 1px solid %3;"
                           "}"
                           "QToolButton:checked:disabled {"
                           "  background-color: %4;"
                           "  border: 1px solid %5;"
                           "}")
                .arg(rgba(textColor, 26), rgba(accentColor, 64), rgba(accentColor, 180),
                     rgba(textColor, 22), rgba(textColor, 65)));
    }
}

void MainWindow::openImage() {
    if (!maybeSave()) {
        return;
    }

    const QString initialDirectory =
        m_document.filePath().isEmpty() ? QString() : QFileInfo(m_document.filePath()).absolutePath();

    const QString filePath = QFileDialog::getOpenFileName(
        this, tr("Open Image"), initialDirectory,
        tr("Images (*.png *.jpg *.jpeg *.bmp *.webp);;All Files (*)"));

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
        QMessageBox::warning(this, tr("Open Failed"),
                             tr("Could not load the selected image:\n%1").arg(filePath));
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

    statusBar()->showMessage(tr("Loaded: %1").arg(filePath), 5000);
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
        QMessageBox::warning(this, tr("Save Failed"),
                             tr("Could not save the image to:\n%1").arg(m_document.filePath()));
        return false;
    }

    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    statusBar()->showMessage(tr("Saved: %1").arg(m_document.filePath()), 5000);
    return true;
}

bool MainWindow::saveImageAs() {
    if (m_document.isEmpty()) {
        return false;
    }

    const QString filePath = QFileDialog::getSaveFileName(
        this, tr("Save Image As"), m_document.filePath(),
        tr("PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp);;WebP (*.webp);;All Files (*)"));

    if (filePath.isEmpty()) {
        return false;
    }

    if (!m_document.saveToFile(filePath, m_settings.exportQuality)) {
        QMessageBox::warning(this, tr("Save Failed"),
                             tr("Could not save the image to:\n%1").arg(filePath));
        return false;
    }

    updateUiState();
    updateWindowTitle();
    updateDocumentInfo();
    statusBar()->showMessage(tr("Saved: %1").arg(filePath), 5000);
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
    m_cursorStatusLabel->setText(tr("Pos: -"));
    statusBar()->showMessage(tr("Image closed"), 3000);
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
    statusBar()->showMessage(tr("Undid: %1").arg(actionName), 3000);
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
    statusBar()->showMessage(tr("Redid: %1").arg(actionName), 3000);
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
    commitImageEdit(resized, tr("Resize"));
}

void MainWindow::rotateImageCCW() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::rotate90CCW(m_document.image()), tr("Rotate 90 deg CCW"));
}

void MainWindow::rotateImageCW() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::rotate90CW(m_document.image()), tr("Rotate 90 deg CW"));
}

void MainWindow::flipImageHorizontal() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::flipHorizontal(m_document.image()), tr("Flip Horizontal"));
}

void MainWindow::flipImageVertical() {
    if (m_document.isEmpty()) {
        return;
    }

    commitImageEdit(ImageTransform::flipVertical(m_document.image()), tr("Flip Vertical"));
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
    commitImageEdit(cropped, tr("Crop"));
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
            tr("Crop mode: drag to select area, Enter or double-click to apply, Esc to cancel"),
            5000);
    } else if (selectActive) {
        m_canvas->setToolMode(ImageCanvas::ToolMode::Select);
        statusBar()->showMessage(
            tr("Select mode: drag to limit filters and curves to a region (Esc or Ctrl+D to "
               "clear)"),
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
            tr("Crop: %1 x %2").arg(cropRect.width()).arg(cropRect.height()));
    } else {
        m_cursorStatusLabel->setText(tr("Pos: -"));
    }
}

void MainWindow::onFilterSelectionChanged(const QRect& selectionRect, bool inverted) {
    const bool hasSelection = selectionRect.isValid() && !selectionRect.isEmpty();

    {
        const QSignalBlocker blocker(m_invertSelectionAction);
        m_invertSelectionAction->setChecked(hasSelection && inverted);
    }

    updateSelectionInfoLabel();
    updateUiState();

    if (m_activePreviewSource != PreviewSource::None) {
        schedulePreview();
    }
}

void MainWindow::onCursorImagePositionChanged(const QPoint& imagePos, bool insideImage) {
    if (m_canvas->hasCropSelection()) {
        const QRect cropRect = m_canvas->cropRect();
        m_cursorStatusLabel->setText(
            tr("Crop: %1 x %2").arg(cropRect.width()).arg(cropRect.height()));
        return;
    }

    if (insideImage) {
        m_cursorStatusLabel->setText(tr("Pos: %1, %2").arg(imagePos.x()).arg(imagePos.y()));
    } else {
        m_cursorStatusLabel->setText(tr("Pos: -"));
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
                tr("Compare mode: drag the divider to compare Original and Result (\\ to toggle)"),
                5000);
        } else {
            statusBar()->showMessage(
                tr("Showing unmodified original image (\\ to return to result)"), 5000);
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

    commitImageEdit(result, tr("Color Curves"));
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

    const AppSettings::Language previousLanguage = m_settings.language;
    m_settings = dialog.settings();
    AppSettings::save(m_settings);

    if (m_settings.language != previousLanguage) {
        applyLanguage(m_settings.language);
    }

    applySettings(false);
    statusBar()->showMessage(tr("Settings saved"), 3000);
}

void MainWindow::showAboutDialog() {
    const QString aboutText =
        tr("<h3>ImageEditor %1</h3>"
           "<p>Desktop application for procedural and algorithmic image processing "
           "(Color Curves, Chromatic Aberration, Pixel Sorting, Grayscale &amp; Dithering, "
           "VHS Effect).</p>"
           "<p>Built with C++17 and Qt %2.</p>")
            .arg(QCoreApplication::applicationVersion(), QStringLiteral(QT_VERSION_STR));

    QMessageBox::about(this, tr("About ImageEditor"), aboutText);
}

void MainWindow::resetWindowLayout() {
    if (!m_defaultWindowState.isEmpty()) {
        restoreState(m_defaultWindowState);
    }
    updateUiState();
    statusBar()->showMessage(tr("Layout restored to default"), 3000);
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
    statusBar()->showMessage(tr("Applied: %1").arg(description), 3000);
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
        this, tr("Unsaved Changes"),
        tr("The current image has unsaved changes.\nDo you want to save them?"),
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
    m_undoAction->setText(canUndo ? tr("&Undo %1").arg(m_document.undoText()) : tr("&Undo"));
    m_redoAction->setText(canRedo ? tr("&Redo %1").arg(m_document.redoText()) : tr("&Redo"));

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
                                 ? tr("Untitled")
                                 : QFileInfo(m_document.filePath()).fileName();
    const QString modifiedMarker = m_document.isModified() ? QStringLiteral("*") : QString();
    setWindowTitle(QStringLiteral("%1%2 - %3").arg(fileName, modifiedMarker, appName));
}

void MainWindow::updateDocumentInfo() {
    if (m_document.isEmpty()) {
        m_infoPanel->clearInfo();
        m_resolutionStatusLabel->setText(tr("Resolution: -"));
        m_zoomStatusLabel->setText(tr("Zoom: -"));
        m_zoomToolBarLabel->setText(QStringLiteral(" - "));
        return;
    }

    const QImage& image = m_document.image();
    const double zoomFactor = m_canvas->zoomFactor();

    m_infoPanel->updateInfo(image, m_document.filePath(), zoomFactor);
    m_resolutionStatusLabel->setText(
        tr("Resolution: %1 x %2").arg(image.width()).arg(image.height()));
    updateZoomIndicators(zoomFactor);
}

void MainWindow::updateZoomIndicators(double zoomFactor) {
    if (m_document.isEmpty()) {
        m_zoomStatusLabel->setText(tr("Zoom: -"));
        m_zoomToolBarLabel->setText(QStringLiteral(" - "));
        return;
    }

    const int zoomPercent = static_cast<int>(std::lround(zoomFactor * 100.0));
    m_infoPanel->setZoomFactor(zoomFactor);
    m_zoomStatusLabel->setText(tr("Zoom: %1%").arg(zoomPercent));
    m_zoomToolBarLabel->setText(QStringLiteral(" %1% ").arg(zoomPercent));
}

void MainWindow::updateSelectionInfoLabel() {
    if (m_canvas && m_canvas->hasFilterSelection()) {
        const QRect selectionRect = m_canvas->filterSelectionRect();
        const QString suffix = m_canvas->isFilterSelectionInverted() ? tr(" (Inverted)") : QString();
        m_selectionInfoLabel->setText(tr(" Region: %1 x %2%3 ")
                                          .arg(selectionRect.width())
                                          .arg(selectionRect.height())
                                          .arg(suffix));
    } else {
        m_selectionInfoLabel->setText(tr(" Drag to select filter region "));
    }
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
