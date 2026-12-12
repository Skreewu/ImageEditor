#pragma once

struct AppSettings {
    enum class Language {
        English = 0,
        Russian = 1
    };

    static constexpr int kMinUndoHistoryLimit = 1;
    static constexpr int kMaxUndoHistoryLimit = 100;
    static constexpr int kMinExportQuality = 1;
    static constexpr int kMaxExportQuality = 100;

    int undoHistoryLimit = 20;
    int exportQuality = 90;
    int curvesGridStep = 32;
    bool fitImageOnOpen = true;
    bool livePreviewByDefault = true;
    bool rememberWindowLayout = true;
    Language language = Language::English;

    /// @brief Loads persisted application settings from QSettings with safe clamping.
    static AppSettings load();

    /// @brief Persists the given settings to QSettings.
    static void save(const AppSettings& settings);

    /// @brief Compares two settings structs for equality.
    bool operator==(const AppSettings& other) const {
        return undoHistoryLimit == other.undoHistoryLimit && exportQuality == other.exportQuality &&
               curvesGridStep == other.curvesGridStep && fitImageOnOpen == other.fitImageOnOpen &&
               livePreviewByDefault == other.livePreviewByDefault &&
               rememberWindowLayout == other.rememberWindowLayout && language == other.language;
    }

    /// @brief Compares two settings structs for inequality.
    bool operator!=(const AppSettings& other) const {
        return !(*this == other);
    }
};
