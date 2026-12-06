#include "ui/MainWindow.h"

#include "ui/ImageCanvas.h"

#include <QAction>
#include <QFileDialog>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setupUi();
    setupMenus();
}

void MainWindow::setupUi() {
    setWindowTitle(QStringLiteral("Image Editor"));
    resize(1024, 768);

    m_canvas = new ImageCanvas(this);
    setCentralWidget(m_canvas);
    statusBar()->showMessage(QStringLiteral("Ready"));
}

void MainWindow::setupMenus() {
    QMenu* fileMenu = menuBar()->addMenu(QStringLiteral("&File"));

    QAction* openAction = fileMenu->addAction(QStringLiteral("&Open..."));
    connect(openAction, &QAction::triggered, this, &MainWindow::openImage);

    QAction* saveAsAction = fileMenu->addAction(QStringLiteral("&Save As..."));
    connect(saveAsAction, &QAction::triggered, this, &MainWindow::saveImageAs);

    fileMenu->addSeparator();

    QAction* exitAction = fileMenu->addAction(QStringLiteral("E&xit"));
    connect(exitAction, &QAction::triggered, this, &QWidget::close);
}

void MainWindow::openImage() {
    const QString filePath = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open Image"), QString(),
        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.webp);;All Files (*)"));

    if (filePath.isEmpty()) {
        return;
    }

    if (!m_document.loadFromFile(filePath)) {
        QMessageBox::warning(this, QStringLiteral("Open Failed"),
                             QStringLiteral("Could not load the selected image."));
        return;
    }

    m_canvas->setImage(m_document.image());
    statusBar()->showMessage(filePath);
}

void MainWindow::saveImageAs() {
    if (m_document.isEmpty()) {
        return;
    }

    const QString filePath = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save Image"), m_document.filePath(),
        QStringLiteral("PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp);;All Files (*)"));

    if (filePath.isEmpty()) {
        return;
    }

    if (!m_document.saveToFile(filePath)) {
        QMessageBox::warning(this, QStringLiteral("Save Failed"),
                             QStringLiteral("Could not save the image."));
    }
}
