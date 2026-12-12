#include "core/AppSettings.h"

#include <QSettings>
#include <QString>

#include <algorithm>

namespace {

int normalizeCurvesGridStep(int step) {
    if (step == 16 || step == 32 || step == 64) {
        return step;
    }
    return 32;
}

AppSettings::Language parseLanguage(const QString& code) {
    if (code.compare(QStringLiteral("ru"), Qt::CaseInsensitive) == 0) {
        return AppSettings::Language::Russian;
    }
    return AppSettings::Language::English;
}

QString languageToCode(AppSettings::Language language) {
    switch (language) {
        case AppSettings::Language::Russian:
            return QStringLiteral("ru");
        case AppSettings::Language::English:
        default:
            return QStringLiteral("en");
    }
}

} // namespace

AppSettings AppSettings::load() {
    QSettings storage;
    AppSettings settings;

    settings.undoHistoryLimit = std::clamp(
        storage.value(QStringLiteral("Settings/undoHistoryLimit"), settings.undoHistoryLimit)
            .toInt(),
        kMinUndoHistoryLimit, kMaxUndoHistoryLimit);

    settings.exportQuality = std::clamp(
        storage.value(QStringLiteral("Settings/exportQuality"), settings.exportQuality).toInt(),
        kMinExportQuality, kMaxExportQuality);

    settings.curvesGridStep = normalizeCurvesGridStep(
        storage.value(QStringLiteral("Settings/curvesGridStep"), settings.curvesGridStep).toInt());

    settings.fitImageOnOpen =
        storage.value(QStringLiteral("Settings/fitImageOnOpen"), settings.fitImageOnOpen).toBool();

    settings.livePreviewByDefault =
        storage
            .value(QStringLiteral("Settings/livePreviewByDefault"), settings.livePreviewByDefault)
            .toBool();

    settings.rememberWindowLayout =
        storage
            .value(QStringLiteral("Settings/rememberWindowLayout"), settings.rememberWindowLayout)
            .toBool();

    settings.language = parseLanguage(
        storage.value(QStringLiteral("Settings/language"), QStringLiteral("en")).toString());

    return settings;
}

void AppSettings::save(const AppSettings& settings) {
    QSettings storage;
    storage.setValue(QStringLiteral("Settings/undoHistoryLimit"),
                     std::clamp(settings.undoHistoryLimit, kMinUndoHistoryLimit,
                                kMaxUndoHistoryLimit));
    storage.setValue(QStringLiteral("Settings/exportQuality"),
                     std::clamp(settings.exportQuality, kMinExportQuality, kMaxExportQuality));
    storage.setValue(QStringLiteral("Settings/curvesGridStep"),
                     normalizeCurvesGridStep(settings.curvesGridStep));
    storage.setValue(QStringLiteral("Settings/fitImageOnOpen"), settings.fitImageOnOpen);
    storage.setValue(QStringLiteral("Settings/livePreviewByDefault"),
                     settings.livePreviewByDefault);
    storage.setValue(QStringLiteral("Settings/rememberWindowLayout"),
                     settings.rememberWindowLayout);
    storage.setValue(QStringLiteral("Settings/language"), languageToCode(settings.language));
}
