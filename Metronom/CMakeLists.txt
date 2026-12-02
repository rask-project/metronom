qt_add_library(metronom_qml STATIC)

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(metronom_qml
    URI Metronom
    SOURCES
        Metronome.h
        Metronome.cpp
        Rhythm.h
        Rhythm.cpp
        PlaybackService.h
        PlaybackService.cpp
        LanguageManager.h
        LanguageManager.cpp
        AppInfo.h
        AppInfo.cpp
    IMPORT_PATH "${CMAKE_BINARY_DIR}/external/rask/qml"
    QML_FILES
        AudioDeviceSelector.qml
        AutoIncrementControl.qml
        BpmControl.qml
        LanguageSelector.qml
        Metronom.qml
        NoteValueSelector.qml
        Theme.qml
        Transport.qml
)

if(ANDROID)
    find_package(Qt6CorePrivate REQUIRED)
    target_link_libraries(metronom_qml PRIVATE Qt6::CorePrivate)
endif()

# main.cpp uses LanguageManager.
target_include_directories(metronom_qml PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(metronom_qml
    PUBLIC
        Qt6::Core
        Qt6::QmlIntegration
    PRIVATE
        Qt6::Gui
        Qt6::Multimedia
        Rask::Platform
)
