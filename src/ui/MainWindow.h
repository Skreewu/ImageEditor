#pragma once

#include "core/ImageDocument.h"

#include <QMainWindow>

class ImageCanvas;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    /// @brief Constructs the main application window.
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    /// @brief Opens an image file selected by the user.
    void openImage();

    /// @brief Saves the current image to a file selected by the user.
    void saveImageAs();

private:
    /// @brief Creates the main menu bar and connects actions.
    void setupMenus();

    /// @brief Initializes central widgets and window layout.
    void setupUi();

    ImageDocument m_document;
    ImageCanvas* m_canvas = nullptr;
};
