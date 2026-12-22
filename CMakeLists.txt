cmake_minimum_required(VERSION 3.20)

project(ImageEditor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Concurrent LinguistTools)

add_library(ImageEditorCore STATIC
    src/core/AppSettings.cpp
    src/core/AppSettings.h
    src/core/ImageDocument.cpp
    src/core/ImageDocument.h
    src/core/ImageHistory.cpp
    src/core/ImageHistory.h
    src/core/ImageProcessor.cpp
    src/core/ImageProcessor.h
    src/core/ImageTransform.cpp
    src/core/ImageTransform.h
    src/core/RegionMask.cpp
    src/core/RegionMask.h
    src/core/curves/CurveModel.cpp
    src/core/curves/CurveModel.h
    src/core/curves/CurvesProcessor.cpp
    src/core/curves/CurvesProcessor.h
    src/core/filters/ChromaticAberrationFilter.cpp
    src/core/filters/ChromaticAberrationFilter.h
    src/core/filters/DitheringFilter.cpp
    src/core/filters/DitheringFilter.h
    src/core/filters/JpegDegradationFilter.cpp
    src/core/filters/JpegDegradationFilter.h
    src/core/filters/PixelSortingFilter.cpp
    src/core/filters/PixelSortingFilter.h
    src/core/filters/PixelateFilter.cpp
    src/core/filters/PixelateFilter.h
    src/core/filters/VhsFilter.cpp
    src/core/filters/VhsFilter.h
)

target_include_directories(ImageEditorCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(ImageEditorCore
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Concurrent
)

add_executable(ImageEditor WIN32 MACOSX_BUNDLE
    src/app/main.cpp
    src/ui/ImageCanvas.cpp
    src/ui/ImageCanvas.h
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/ui/curves/CurvesPanel.cpp
    src/ui/curves/CurvesPanel.h
    src/ui/curves/CurvesWidget.cpp
    src/ui/curves/CurvesWidget.h
    src/ui/curves/MovablePoint.cpp
    src/ui/curves/MovablePoint.h
    src/ui/dialogs/ResizeDialog.cpp
    src/ui/dialogs/ResizeDialog.h
    src/ui/dialogs/SettingsDialog.cpp
    src/ui/dialogs/SettingsDialog.h
    src/ui/filters/ChromaticAberrationWidget.cpp
    src/ui/filters/ChromaticAberrationWidget.h
    src/ui/filters/DitheringWidget.cpp
    src/ui/filters/DitheringWidget.h
    src/ui/filters/JpegDegradationWidget.cpp
    src/ui/filters/JpegDegradationWidget.h
    src/ui/filters/PixelSortingWidget.cpp
    src/ui/filters/PixelSortingWidget.h
    src/ui/filters/PixelateWidget.cpp
    src/ui/filters/PixelateWidget.h
    src/ui/filters/VhsWidget.cpp
    src/ui/filters/VhsWidget.h
    src/ui/panels/EffectsPanel.cpp
    src/ui/panels/EffectsPanel.h
    src/ui/panels/ImageInfoPanel.cpp
    src/ui/panels/ImageInfoPanel.h
)

target_link_libraries(ImageEditor
    PRIVATE
        ImageEditorCore
        Qt6::Widgets
)

qt_add_translations(ImageEditor
    TS_FILES
        translations/ImageEditor_ru.ts
    RESOURCE_PREFIX "/i18n"
)

qt_add_resources(ImageEditor "icons"
    PREFIX "/icons"
    BASE "resources/icons"
    FILES
        resources/icons/crop.svg
        resources/icons/flip-horizontal.svg
        resources/icons/flip-vertical.svg
        resources/icons/pan.svg
        resources/icons/resize.svg
        resources/icons/rotate-ccw.svg
        resources/icons/rotate-cw.svg
        resources/icons/select.svg
)

if(MSVC)
    target_compile_options(ImageEditorCore PRIVATE /W4 /permissive- /Zc:__cplusplus)
    target_compile_options(ImageEditor PRIVATE /W4 /permissive- /Zc:__cplusplus)
else()
    target_compile_options(ImageEditorCore PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ImageEditor PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(cmake/DeployQt.cmake)
deploy_qt_runtime(ImageEditor)

option(IMAGEEDITOR_BUILD_TESTS "Build unit tests for ImageEditorCore" ON)
if(IMAGEEDITOR_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
