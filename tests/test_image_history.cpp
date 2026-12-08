#include "core/ImageDocument.h"
#include "core/ImageHistory.h"

#include <QColor>
#include <QImage>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

QImage makeSolidImage(int width, int height, const QColor& color) {
    QImage image(width, height, QImage::Format_ARGB32);
    image.fill(color);
    return image;
}

} // namespace

class TestImageHistory : public QObject {
    Q_OBJECT

private slots:
    void initialEmptyState() {
        ImageHistory history;
        QVERIFY(history.isEmpty());
        QVERIFY(!history.canUndo());
        QVERIFY(!history.canRedo());
        QVERIFY(!history.isModified());
        QVERIFY(history.currentImage().isNull());
        QVERIFY(history.undoText().isEmpty());
        QVERIFY(history.redoText().isEmpty());
    }

    void undoRedoAndBranchTruncation() {
        ImageHistory history(10);
        const QImage base = makeSolidImage(4, 4, Qt::red);
        const QImage step1 = makeSolidImage(4, 4, Qt::green);
        const QImage step2 = makeSolidImage(4, 4, Qt::blue);
        const QImage branch = makeSolidImage(4, 4, Qt::yellow);

        history.reset(base);
        QVERIFY(!history.isModified());
        QVERIFY(!history.canUndo());

        history.push(step1, QStringLiteral("Step 1"));
        history.push(step2, QStringLiteral("Step 2"));
        QVERIFY(history.canUndo());
        QVERIFY(!history.canRedo());
        QCOMPARE(history.undoText(), QStringLiteral("Step 2"));
        QCOMPARE(history.currentImage().pixel(0, 0), QColor(Qt::blue).rgba());

        QVERIFY(history.undo());
        QCOMPARE(history.currentImage().pixel(0, 0), QColor(Qt::green).rgba());
        QCOMPARE(history.undoText(), QStringLiteral("Step 1"));
        QCOMPARE(history.redoText(), QStringLiteral("Step 2"));
        QVERIFY(history.canRedo());

        // Pushing a new edit after undo must discard the redo branch.
        history.push(branch, QStringLiteral("Branch"));
        QVERIFY(!history.canRedo());
        QCOMPARE(history.undoText(), QStringLiteral("Branch"));
        QCOMPARE(history.currentImage().pixel(0, 0), QColor(Qt::yellow).rgba());
    }

    void maxStepsLimitEnforced() {
        ImageHistory history(3);
        history.reset(makeSolidImage(2, 2, QColor(0, 0, 0)));

        for (int i = 1; i <= 5; ++i) {
            history.push(makeSolidImage(2, 2, QColor(i * 40, 0, 0)),
                         QStringLiteral("Edit %1").arg(i));
        }

        int undoCount = 0;
        while (history.undo()) {
            ++undoCount;
        }
        QCOMPARE(undoCount, 3);
        QCOMPARE(history.currentImage().pixelColor(0, 0).red(), 80);

        // Lowering limit dynamically trims excess entries.
        while (history.redo()) {
        }
        history.setMaxSteps(1);
        QCOMPARE(history.maxSteps(), 1);
        QVERIFY(history.undo());
        QVERIFY(!history.undo());
    }

    void modifiedFlagTracksSavedState() {
        ImageHistory history(2);
        history.reset(makeSolidImage(2, 2, Qt::black));
        QVERIFY(!history.isModified());

        history.push(makeSolidImage(2, 2, Qt::red), QStringLiteral("Red"));
        QVERIFY(history.isModified());

        // Undoing back to saved state clears modified flag.
        QVERIFY(history.undo());
        QVERIFY(!history.isModified());

        // Redoing marks modified again; saving clears it.
        QVERIFY(history.redo());
        QVERIFY(history.isModified());
        history.markSaved();
        QVERIFY(!history.isModified());

        // Evicting the saved state via maxSteps keeps modified == true.
        history.push(makeSolidImage(2, 2, Qt::green), QStringLiteral("Green"));
        history.push(makeSolidImage(2, 2, Qt::blue), QStringLiteral("Blue"));
        history.push(makeSolidImage(2, 2, Qt::white), QStringLiteral("White"));
        QVERIFY(history.isModified());
        while (history.undo()) {
            QVERIFY(history.isModified());
        }
    }

    void documentLoadAndSaveRoundTrip() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString filePath = tempDir.filePath(QStringLiteral("sample.png"));
        const QImage original = makeSolidImage(6, 4, QColor(12, 34, 56, 200));
        QVERIFY(original.save(filePath));

        ImageDocument document;
        QVERIFY(document.isEmpty());
        QVERIFY(document.loadFromFile(filePath));
        QVERIFY(!document.isEmpty());
        QVERIFY(!document.isModified());
        QCOMPARE(document.filePath(), filePath);
        QCOMPARE(document.image().size(), QSize(6, 4));
        QCOMPARE(document.image().format(), QImage::Format_ARGB32);

        const QImage edited = makeSolidImage(6, 4, QColor(200, 100, 50, 255));
        document.applyEdit(edited, QStringLiteral("Fill"));
        QVERIFY(document.isModified());
        QCOMPARE(document.originalImage().pixelColor(0, 0), QColor(12, 34, 56, 200));
        QCOMPARE(document.image().pixelColor(0, 0), QColor(200, 100, 50, 255));

        const QString savedFilePath = tempDir.filePath(QStringLiteral("saved.png"));
        QVERIFY(document.saveToFile(savedFilePath));
        QVERIFY(!document.isModified());
        QCOMPARE(document.filePath(), savedFilePath);

        QImage reloaded(savedFilePath);
        QCOMPARE(reloaded.size(), QSize(6, 4));
        QCOMPARE(reloaded.pixelColor(0, 0), QColor(200, 100, 50, 255));

        document.clear();
        QVERIFY(document.isEmpty());
        QVERIFY(document.originalImage().isNull());
        QVERIFY(document.filePath().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestImageHistory)
#include "test_image_history.moc"
