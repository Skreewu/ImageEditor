#pragma once

#include "core/ImageDocument.h"
#include "ui/panels/EffectsPanel.h"

#include <QByteArray>
#include <QMainWindow>

class CurvesPanel;
class ImageCanvas;
class ImageInfoPanel;
class QAction;
class QActionGroup;
class QCloseEvent;
class QDockWidget;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QToolBar;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    /// @brief Constructs the main application window.
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    /// @brief Handles window close requests, prompting for unsaved changes and saving layout.
    void closeEvent(QCloseEvent* event) override;

    /// @brief Accepts drag events containing local image file URLs.
    void dragEnterEvent(QDragEnterEvent* event) override;

    /// @brief Loads the first dropped local image file.
    void dropEvent(QDropEvent* event) override;

private slots:
    /// @brief Prompts the user to select and open an image file.
    void openImage();

    /// @brief Saves the current image to its existing file path, or prompts for a new path.
    bool saveImage();

    /// @brief Prompts the user for a destination path and saves the current image.
    bool saveImageAs();

    /// @brief Closes the currently loaded image after checking for unsaved changes.
    void closeImage();

    /// @brief Displays a placeholder dialog for application settings (Step 5).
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

    /// @brief Creates the top main toolbar and left tools toolbar.
    void setupToolBars();

    /// @brief Creates and arranges the right-side dockable panels.
    void setupDockPanels();

    /// @brief Configures permanent status bar indicators.
    void setupStatusBar();

    /// @brief Loads an image from the specified path into the document and updates the UI.
    bool openImageFile(const QString& filePath);

    /// @brief Prompts the user to save unsaved changes before a destructive action.
    bool maybeSave();

    /// @brief Updates enabled states of actions, toolbars, and dock panels.
    void updateUiState();

    /// @brief Updates the window title to reflect the active file and modified state.
    void updateWindowTitle();

    /// @brief Synchronizes status bar and Image Info panel with the current document.
    void updateDocumentInfo();

    /// @brief Restores window geometry and dock layout from QSettings.
    void restoreWindowLayout();

    /// @brief Persists window geometry and dock layout to QSettings.
    void saveWindowLayout() const;

    ImageDocument m_document;
    ImageCanvas* m_canvas = nullptr;

    // Dock panels
    QDockWidget* m_effectsDock = nullptr;
    QDockWidget* m_curvesDock = nullptr;
    QDockWidget* m_infoDock = nullptr;
    EffectsPanel* m_effectsPanel = nullptr;
    CurvesPanel* m_curvesPanel = nullptr;
    ImageInfoPanel* m_infoPanel = nullptr;

    // Toolbars
    QToolBar* m_mainToolBar = nullptr;
    QToolBar* m_toolsToolBar = nullptr;

    // Status & toolbar indicators
    QLabel* m_zoomToolBarLabel = nullptr;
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
    QAction* m_cropToolAction = nullptr;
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
    QAction* m_resetLayoutAction = nullptr;

    // Filter navigation actions
    QAction* m_curvesFilterAction = nullptr;
    QAction* m_chromaticAberrationAction = nullptr;
    QAction* m_pixelSortingAction = nullptr;
    QAction* m_grayscaleDitheringAction = nullptr;
    QAction* m_vhsEffectAction = nullptr;

    // Help actions
    QAction* m_aboutAction = nullptr;

    QByteArray m_defaultWindowState;
};
