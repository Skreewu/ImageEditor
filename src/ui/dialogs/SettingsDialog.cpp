#include "ui/dialogs/SettingsDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(const AppSettings& currentSettings, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(tr("Settings"));
    setModal(true);
    setMinimumWidth(400);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setSpacing(10);

    // History & memory group.
    auto* historyGroup = new QGroupBox(tr("History & Performance"), this);
    auto* historyForm = new QFormLayout(historyGroup);
    historyForm->setSpacing(8);

    m_undoHistoryLimitSpinBox = new QSpinBox(historyGroup);
    m_undoHistoryLimitSpinBox->setRange(AppSettings::kMinUndoHistoryLimit,
                                        AppSettings::kMaxUndoHistoryLimit);
    m_undoHistoryLimitSpinBox->setSuffix(tr(" steps"));
    m_undoHistoryLimitSpinBox->setToolTip(tr("Maximum number of undo steps retained in memory"));
    historyForm->addRow(tr("Undo history limit:"), m_undoHistoryLimitSpinBox);

    m_livePreviewByDefaultCheckBox =
        new QCheckBox(tr("Enable Live Preview by default"), historyGroup);
    historyForm->addRow(QString(), m_livePreviewByDefaultCheckBox);

    rootLayout->addWidget(historyGroup);

    // Workspace & canvas group.
    auto* workspaceGroup = new QGroupBox(tr("Workspace & Canvas"), this);
    auto* workspaceForm = new QFormLayout(workspaceGroup);
    workspaceForm->setSpacing(8);

    m_languageComboBox = new QComboBox(workspaceGroup);
    m_languageComboBox->addItem(QStringLiteral("English"),
                                static_cast<int>(AppSettings::Language::English));
    m_languageComboBox->addItem(QStringLiteral("Русский"),
                                static_cast<int>(AppSettings::Language::Russian));
    workspaceForm->addRow(tr("Language:"), m_languageComboBox);

    m_curvesGridStepComboBox = new QComboBox(workspaceGroup);
    m_curvesGridStepComboBox->addItem(tr("Coarse (4x4)"), 64);
    m_curvesGridStepComboBox->addItem(tr("Normal (8x8)"), 32);
    m_curvesGridStepComboBox->addItem(tr("Fine (16x16)"), 16);
    workspaceForm->addRow(tr("Curves grid density:"), m_curvesGridStepComboBox);

    m_fitImageOnOpenCheckBox = new QCheckBox(tr("Fit image to window on open"), workspaceGroup);
    workspaceForm->addRow(QString(), m_fitImageOnOpenCheckBox);

    m_rememberWindowLayoutCheckBox =
        new QCheckBox(tr("Remember window geometry and panels on exit"), workspaceGroup);
    workspaceForm->addRow(QString(), m_rememberWindowLayoutCheckBox);

    rootLayout->addWidget(workspaceGroup);

    // Export group.
    auto* exportGroup = new QGroupBox(tr("Export"), this);
    auto* exportForm = new QFormLayout(exportGroup);
    exportForm->setSpacing(8);

    auto* qualityRow = new QHBoxLayout();
    qualityRow->setContentsMargins(0, 0, 0, 0);
    qualityRow->setSpacing(6);

    m_exportQualitySlider = new QSlider(Qt::Horizontal, exportGroup);
    m_exportQualitySlider->setRange(AppSettings::kMinExportQuality, AppSettings::kMaxExportQuality);

    m_exportQualitySpinBox = new QSpinBox(exportGroup);
    m_exportQualitySpinBox->setRange(AppSettings::kMinExportQuality,
                                     AppSettings::kMaxExportQuality);
    m_exportQualitySpinBox->setSuffix(QStringLiteral(" %"));
    m_exportQualitySpinBox->setMinimumWidth(68);

    connect(m_exportQualitySlider, &QSlider::valueChanged, this, [this](int value) {
        if (m_exportQualitySpinBox->value() != value) {
            const QSignalBlocker blocker(m_exportQualitySpinBox);
            m_exportQualitySpinBox->setValue(value);
        }
    });
    connect(m_exportQualitySpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int value) {
                if (m_exportQualitySlider->value() != value) {
                    const QSignalBlocker blocker(m_exportQualitySlider);
                    m_exportQualitySlider->setValue(value);
                }
            });

    qualityRow->addWidget(m_exportQualitySlider, 1);
    qualityRow->addWidget(m_exportQualitySpinBox);
    exportForm->addRow(tr("JPEG / WebP quality:"), qualityRow);

    rootLayout->addWidget(exportGroup);

    // Dialog buttons.
    auto* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttonBox->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this,
            &SettingsDialog::restoreDefaults);
    rootLayout->addWidget(buttonBox);

    applyToControls(currentSettings);
}

AppSettings SettingsDialog::settings() const {
    AppSettings result;
    result.undoHistoryLimit = m_undoHistoryLimitSpinBox->value();
    result.exportQuality = m_exportQualitySpinBox->value();
    result.curvesGridStep = m_curvesGridStepComboBox->currentData().toInt();
    result.fitImageOnOpen = m_fitImageOnOpenCheckBox->isChecked();
    result.livePreviewByDefault = m_livePreviewByDefaultCheckBox->isChecked();
    result.rememberWindowLayout = m_rememberWindowLayoutCheckBox->isChecked();
    result.language = static_cast<AppSettings::Language>(m_languageComboBox->currentData().toInt());
    return result;
}

void SettingsDialog::applyToControls(const AppSettings& settings) {
    m_undoHistoryLimitSpinBox->setValue(settings.undoHistoryLimit);

    {
        const QSignalBlocker sliderBlocker(m_exportQualitySlider);
        const QSignalBlocker spinBlocker(m_exportQualitySpinBox);
        m_exportQualitySlider->setValue(settings.exportQuality);
        m_exportQualitySpinBox->setValue(settings.exportQuality);
    }

    const int gridIndex = m_curvesGridStepComboBox->findData(settings.curvesGridStep);
    m_curvesGridStepComboBox->setCurrentIndex(gridIndex >= 0 ? gridIndex : 1);

    const int languageIndex = m_languageComboBox->findData(static_cast<int>(settings.language));
    m_languageComboBox->setCurrentIndex(languageIndex >= 0 ? languageIndex : 0);

    m_fitImageOnOpenCheckBox->setChecked(settings.fitImageOnOpen);
    m_livePreviewByDefaultCheckBox->setChecked(settings.livePreviewByDefault);
    m_rememberWindowLayoutCheckBox->setChecked(settings.rememberWindowLayout);
}

void SettingsDialog::restoreDefaults() {
    applyToControls(AppSettings{});
}
