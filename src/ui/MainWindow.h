#pragma once

#include "core/AppSettings.h"
#include "core/ImageDocument.h"
#include "core/ImageProcessor.h"
#include "core/RegionMask.h"
#include "core/curves/CurvesProcessor.h"
#include "ui/panels/EffectsPanel.h"

#include <QByteArray>
#include <QFutureWatcher>
#include <QImage>
#include <QMainWindow>
#include <QPoint>
#include <QRect>
#include <QTranslator>

#include <cstdint>

class CurvesPanel;
class ImageCanvas;
class ImageInfoPanel;
class QAction;
class QActionGroup;
class QCloseEvent;
class QComboBox;
class QDockWidget;
class QDragEnterEvent;
class QDropEvent;
class QEvent;
class QLabel;
class QMenu;
class QToolBar;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    /// @brief Constructs the main application window.
    explicit MainWindow(QWidget* parent = nullptr);

    /// @brief Waits for any background processing tasks before destroying the window.
    ~MainWindow() override;

protected:
    /// @brief Handles window close requests, prompting for unsaved changes and saving layout.
    void closeEvent(QCloseEvent* event) override;

    /// @brief Accepts drag events containing local image file URLs.
    void dragEnterEvent(QDragEnterEvent* event) override;

    /// @brief Loads the first dropped local image file.
    void dropEvent(QDropEvent* event) override;

    /// @brief Retranslates UI on language change and re-tints tool icons on palette change.
    void changeEvent(QEvent* event) override;

private slots:
    /// @brief Prompts the user to select and open an image file.
    void openImage();

    /// @brief Saves the current image to its existing file path, or prompts for a new path.
    bool saveImage();

    /// @brief Prompts the user for a destination path and saves the current image.
    bool saveImageAs();

    /// @brief Closes the currently loaded image after checking for unsaved changes.
    void closeImage();

    /// @brief Reverts the last document edit using the undo history.
    void undoEdit();

    /// @brief Reapplies a previously undone document edit.
    void redoEdit();

    /// @brief Opens the Resize Image dialog and applies the selected size.
    void resizeImage();

    /// @brief Rotates the current image 90 degrees counter-clockwise.
    void rotateImageCCW();

    /// @brief Rotates the current image 90 degrees clockwise.
    void rotateImageCW();

    /// @brief Flips the current image horizontally.
    void flipImageHorizontal();

    /// @brief Flips the current image vertically.
    void flipImageVertical();

    /// @brief Applies a confirmed crop rectangle from the canvas.
    void applyCrop(const QRect& cropRect);

    /// @brief Updates canvas interaction mode when switching between Pan and Crop tools.
    void onToolModeChanged();

    /// @brief Updates the canvas crop aspect ratio preset when the combo box changes.
    void onCropAspectPresetChanged(int index);

    /// @brief Updates zoom indicators whenever the canvas zoom factor changes.
    void onCanvasZoomChanged(double zoomFactor);

    /// @brief Updates crop toolbar controls and status readout when crop selection changes.
    void onCropSelectionChanged(const QRect& cropRect);

    /// @brief Updates selection toolbar controls and refreshes live preview when ROI changes.
    void onFilterSelectionChanged(const QRect& selectionRect, bool inverted);

    /// @brief Updates cursor pixel coordinates in the status bar.
    void onCursorImagePositionChanged(const QPoint& imagePos, bool insideImage);

    /// @brief Enables or disables Original vs Result comparison on the canvas.
    void onCompareToggled(bool enabled);

    /// @brief Switches comparison display mode (Split View vs Original Only).
    void onCompareModeChanged(int index);

    /// @brief Schedules an asynchronous live preview when Color Curves parameters change.
    void onCurvesPreviewChanged();

    /// @brief Commits the current Color Curves adjustment to the document undo history.
    void onCurvesApplyRequested(const CurvesProcessor::CurvesLuts& luts);

    /// @brief Schedules an asynchronous live preview when Effects panel parameters change.
    void onEffectsPreviewChanged();

    /// @brief Commits the currently selected effect to the document undo history.
    void onEffectsApplyRequested();

    /// @brief Displays the finished background preview image if still up to date.
    void onPreviewFinished();

    /// @brief Updates the Color Curves panel with freshly computed background histograms.
    void onHistogramsFinished();

    /// @brief Opens the application Settings dialog and applies any saved changes.
    void showSettingsDialog();

    /// @brief Displays the About ImageEditor dialog.
    void showAboutDialog();

    /// @brief Restores toolbars and dock widgets to their default arrangement.
    void resetWindowLayout();

    /// @brief Shows and focuses the Effects dock panel with the given effect selected.
    void openEffectPanel(EffectsPanel::EffectType effect);

    /// @brief Shows and focuses the Color Curves dock panel.
    void openCurvesPanel();

private:
    /// @brief Initializes the central widget, window properties, and drag-and-drop.
    void setupUi();

    /// @brief Creates and configures all QAction instances and shortcuts.
    void createActions();

    /// @brief Builds the top menu bar structure.
    void setupMenus();

    /// @brief Creates the main toolbar, contextual crop toolbar, and left tools toolbar.
    void setupToolBars();

    /// @brief Creates and arranges the right-side dockable panels.
    void setupDockPanels();

    /// @brief Configures permanent status bar indicators.
    void setupStatusBar();

    /// @brief Updates all translatable UI texts for the currently installed language.
    void retranslateUi();

    /// @brief Installs or removes application and Qt translators for the selected language.
    void applyLanguage(AppSettings::Language language);

    /// @brief Applies palette-tinted SVG icons to the left tools toolbar actions.
    void updateToolIcons();

    /// @brief Loads an image from the specified path into the document and updates the UI.
    bool openImageFile(const QString& filePath);

    /// @brief Commits an edited image to the document and refreshes canvas, title, and metadata.
    void commitImageEdit(const QImage& editedImage, const QString& description);

    /// @brief Wraps an operation with active filter region masking if a selection is present.
    ImageProcessor::FilterOperation wrapOperationWithSelection(
        ImageProcessor::FilterOperation operation, RegionMask::ApplicationMode mode) const;

    /// @brief Invalidates any in-flight preview and resets curve and effect controls.
    void invalidatePreviewAndResetAdjustments();

    /// @brief Evaluates the active preview source and schedules or clears live preview.
    void schedulePreview();

    /// @brief Starts the latest coalesced asynchronous preview task if pending.
    void startPendingPreview();

    /// @brief Returns whether the active preview source currently wants a live preview rendered.
    bool isActivePreviewWanted() const;

    /// @brief Triggers asynchronous histogram recomputation for the active document image.
    void refreshCurvesHistograms();

    /// @brief Starts the latest coalesced asynchronous histogram task if pending.
    void startPendingHistogramComputation();

    /// @brief Prompts the user to save unsaved changes before a destructive action.
    bool maybeSave();

    /// @brief Updates enabled states of actions, toolbars, and dock panels.
    void updateUiState();

    /// @brief Updates the window title to reflect the active file and modified state.
    void updateWindowTitle();

    /// @brief Synchronizes status bar and Image Info panel with the current document.
    void updateDocumentInfo();

    /// @brief Updates the zoom percentage displays across toolbar, status bar, and info panel.
    void updateZoomIndicators(double zoomFactor);

    /// @brief Updates the selection toolbar info label for the active language and selection.
    void updateSelectionInfoLabel();

    /// @brief Computes the numeric aspect ratio for the currently selected crop preset.
    double resolveCropAspectRatio(int presetIndex) const;

    /// @brief Applies m_settings across document history, canvas behavior, and panels.
    void applySettings(bool isStartup);

    /// @brief Restores window geometry and dock layout from QSettings.
    void restoreWindowLayout();

    /// @brief Persists window geometry and dock layout to QSettings.
    void saveWindowLayout() const;

    AppSettings m_settings;
    QTranslator m_appTranslator;
    QTranslator m_qtTranslator;
    bool m_translatorsInstalled = false;
    ImageDocument m_document;
    ImageProcessor m_processor;
    ImageCanvas* m_canvas = nullptr;

    enum class PreviewSource { None, Curves, Effects };

    // Async preview & histogram state
    QFutureWatcher<QImage>* m_previewWatcher = nullptr;
    PreviewSource m_activePreviewSource = PreviewSource::None;
    PreviewSource m_inFlightPreviewSource = PreviewSource::None;
    PreviewSource m_cachedPreviewSource = PreviewSource::None;
    uint64_t m_previewGeneration = 0;
    uint64_t m_inFlightPreviewGeneration = 0;
    bool m_previewInFlight = false;
    bool m_previewDirty = false;
    QImage m_cachedPreviewImage;
    uint64_t m_cachedPreviewGeneration = 0;

    QFutureWatcher<CurvesProcessor::ImageHistograms>* m_histogramWatcher = nullptr;
    uint64_t m_histogramGeneration = 0;
    uint64_t m_inFlightHistogramGeneration = 0;
    bool m_histogramInFlight = false;
    bool m_histogramDirty = false;

    // Dock panels
    QDockWidget* m_effectsDock = nullptr;
    QDockWidget* m_curvesDock = nullptr;
    QDockWidget* m_infoDock = nullptr;
    EffectsPanel* m_effectsPanel = nullptr;
    CurvesPanel* m_curvesPanel = nullptr;
    ImageInfoPanel* m_infoPanel = nullptr;

    // Menus
    QMenu* m_fileMenu = nullptr;
    QMenu* m_editMenu = nullptr;
    QMenu* m_viewMenu = nullptr;
    QMenu* m_panelsMenu = nullptr;
    QMenu* m_filtersMenu = nullptr;
    QMenu* m_helpMenu = nullptr;

    // Toolbars
    QToolBar* m_mainToolBar = nullptr;
    QToolBar* m_cropToolBar = nullptr;
    QToolBar* m_selectionToolBar = nullptr;
    QToolBar* m_compareToolBar = nullptr;
    QToolBar* m_toolsToolBar = nullptr;
    QLabel* m_cropAspectLabel = nullptr;
    QComboBox* m_cropAspectComboBox = nullptr;
    QLabel* m_compareModeLabel = nullptr;
    QComboBox* m_compareModeComboBox = nullptr;
    QLabel* m_selectionInfoLabel = nullptr;

    // Status & toolbar indicators
    QLabel* m_zoomToolBarLabel = nullptr;
    QLabel* m_cursorStatusLabel = nullptr;
    QLabel* m_resolutionStatusLabel = nullptr;
    QLabel* m_zoomStatusLabel = nullptr;

    // File actions
    QAction* m_openAction = nullptr;
    QAction* m_saveAction = nullptr;
    QAction* m_saveAsAction = nullptr;
    QAction* m_closeAction = nullptr;
    QAction* m_settingsAction = nullptr;
    QAction* m_exitAction = nullptr;

    // Edit & tool actions
    QAction* m_undoAction = nullptr;
    QAction* m_redoAction = nullptr;
    QActionGroup* m_toolActionGroup = nullptr;
    QAction* m_panToolAction = nullptr;
    QAction* m_selectToolAction = nullptr;
    QAction* m_invertSelectionAction = nullptr;
    QAction* m_clearSelectionAction = nullptr;
    QAction* m_cropToolAction = nullptr;
    QAction* m_applyCropAction = nullptr;
    QAction* m_cancelCropAction = nullptr;
    QAction* m_resizeAction = nullptr;
    QAction* m_rotateCcwAction = nullptr;
    QAction* m_rotateCwAction = nullptr;
    QAction* m_flipHorizontalAction = nullptr;
    QAction* m_flipVerticalAction = nullptr;

    // View actions
    QAction* m_zoomInAction = nullptr;
    QAction* m_zoomOutAction = nullptr;
    QAction* m_actualSizeAction = nullptr;
    QAction* m_fitToWindowAction = nullptr;
    QAction* m_compareAction = nullptr;
    QAction* m_centerCompareSplitAction = nullptr;
    QAction* m_resetLayoutAction = nullptr;

    // Filter navigation actions
    QAction* m_curvesFilterAction = nullptr;
    QAction* m_chromaticAberrationAction = nullptr;
    QAction* m_pixelSortingAction = nullptr;
    QAction* m_grayscaleDitheringAction = nullptr;
    QAction* m_vhsEffectAction = nullptr;
    QAction* m_jpegDegradationAction = nullptr;
    QAction* m_pixelateAction = nullptr;

    // Help actions
    QAction* m_aboutAction = nullptr;

    QByteArray m_defaultWindowState;
};
