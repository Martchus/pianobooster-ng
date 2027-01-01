cmake_minimum_required(VERSION 3.17.0 FATAL_ERROR)

# metadata
set(META_PROJECT_TYPE application)
set(META_APP_NAME "PianoBooster NG")
set(META_GUI_OPTIONAL ON)
set(META_QT_VERSION 6.12.0)
set(META_HAS_QUICK_GUI ON)
set(META_HAS_WIDGETS_GUI ON)

# configure modes of the Qt Quick GUI
set(META_QUICK_GUI_MODES "desktop" "app")
if (ANDROID)
    set(DEFAULT_QUICK_GUI_MODES "app")
endif ()

set(HEADER_FILES
    pianoboosterapp.h
    appinfo.h
    conductor.h
    followyoutracker.h
    helpers.h
    midimanager.h
    rating.h
    alsaworkaround.h
    pianoboosterpaintview.h
    settings.h
    activitynotifier.h
    soundfonthelper.h
    androidhelper.h)
set(SRC_FILES
    main.cpp
    pianoboosterapp.cpp
    appinfo.cpp
    conductor.cpp
    followyoutracker.cpp
    midimanager.cpp
    rating.cpp
    alsaworkaround.cpp
    pianoboosterpaintview.cpp
    settings.cpp
    activitynotifier.cpp
    soundfonthelper.cpp
    androidhelper.cpp)

option(USE_RTMIDI_BACKEND "Use RtMidi backend for MIDI input/output" ${ANDROID})
if (USE_RTMIDI_BACKEND)
    list(APPEND HEADER_FILES rtmidiinport.h rtmidioutport.h rtmidimodule.h)
    list(APPEND SRC_FILES rtmidiinport.cpp rtmidioutport.cpp rtmidimodule.cpp)
endif ()

set(QML_MAIN_FILES
    quick/qml/AboutDialog.qml
    quick/qml/CustomDialog.qml
    quick/qml/CustomListView.qml
    quick/qml/CustomFlickable.qml
    quick/qml/CustomMenu.qml
    quick/qml/PianoKeyboard.qml
    quick/qml/ScoreView.qml
    quick/qml/SettingsErrorDialog.qml)
set(QML_MAIN_FILES_DESKTOP quick/qml/HeaderToolBarContent.qml quick/qml/MainWindow.qml)
set(QML_MAIN_FILES_APP quick/qml/AppDrawer.qml quick/qml/AppToolBar.qml quick/qml/AppWindow.qml quick/qml/MidiConfigPage.qml
                       quick/qml/ScorePage.qml)
list(APPEND EXCLUDED_FILES ${QML_MAIN_FILES} ${QML_MAIN_FILES_DESKTOP} ${QML_MAIN_FILES_APP} ${QML_MAIN_SOURCE_FILES})

set(QML_MAIN_SOURCE_FILES pianoboosterpaintview.h pianoboosterpaintview.cpp)

set(ICON_FILES resources/pianobooster-ng.svg)

# declare required icons; used when bundling icon themes
set(REQUIRED_ICONS
    document-open-symbolic
    document-open-recent-symbolic
    edit-clear-symbolic
    media-playback-start-symbolic
    media-playback-pause-symbolic
    media-playback-stop-symbolic
    list-remove-symbolic
    list-add-symbolic
    edit-reset-symbolic
    view-media-playlist-symbolic
    view-continuous-symbolic
    view-zoom-fit-width-symbolic
    zoom-in-symbolic
    zoom-out-symbolic
    help-about-symbolic
    hamburger-menu-symbolic
    go-previous-symbolic
    view-more-symbolic
    view-refresh-symbolic
    music-note-16th-symbolic
    audio-card-symbolic
    audio-speakers-symbolic
    preferences-desktop-symbolic
    preferences-system-symbolic)

# find c++utilities
set(CPP_UTILITIES_REQUIRED_VERSION 5.36.0)
find_package(${PACKAGE_NAMESPACE_PREFIX}c++utilities${CONFIGURATION_PACKAGE_SUFFIX} ${CPP_UTILITIES_REQUIRED_VERSION}
             REQUIRED)
use_cpp_utilities()

# find qtutilities
set(QT_UTILITIES_REQUIRED_VERSION 6.23.0)
find_package(${PACKAGE_NAMESPACE_PREFIX}qtutilities${CONFIGURATION_PACKAGE_SUFFIX_QTUTILITIES}
             ${QT_UTILITIES_REQUIRED_VERSION} REQUIRED)
use_qt_utilities()
find_package(${PACKAGE_NAMESPACE_PREFIX}qtquickutilities${CONFIGURATION_PACKAGE_SUFFIX_QTUTILITIES}
             ${QT_UTILITIES_REQUIRED_VERSION} REQUIRED)
use_qt_quick_utilities()

# configure activity notifier
option(ENABLE_ACTIVITY_NOTIFIER "Notify OS about user activity to prevent screen dimming/idle timeout on MIDI input" ON)
if (ENABLE_ACTIVITY_NOTIFIER
    AND UNIX
    AND NOT APPLE
    AND NOT ANDROID)
    find_package(${QT_PACKAGE_PREFIX}DBus QUIET)
    if (TARGET ${QT_PACKAGE_PREFIX}::DBus)
        list(APPEND ADDITIONAL_QT_MODULES DBus)
    endif ()
endif ()

# include further modules to apply configuration
include(BasicConfig)
include(QtGuiConfig)
qt_utilities_configure_qt_quick_controls("Material" "pianoboosterapp.cpp")
include(QtConfig)
include(WindowsResources)
include(AppTarget)
add_desktop_file()
include(ShellCompletion)
include(ConfigHeader)

if ("desktop" IN_LIST QUICK_GUI_ENABLED_MODES)
    list(APPEND QML_MAIN_FILES ${QML_MAIN_FILES_DESKTOP})
endif ()
if ("app" IN_LIST QUICK_GUI_ENABLED_MODES)
    list(APPEND QML_MAIN_FILES ${QML_MAIN_FILES_APP})
endif ()

qt_utilities_change_qt_quick_controls_style(QML_MAIN_FILES)

qt_policy(SET QTP0004 NEW)
qt_add_qml_module(
    ${META_TARGET_NAME}
    URI
    "PianoBooster"
    VERSION
    1.0
    IMPORTS
    MuseScore.NotationScene
    Muse.Ui
    QtUtilities
    QML_FILES
    ${QML_MAIN_FILES}
    SOURCES
    ${QML_MAIN_SOURCE_FILES}
    RESOURCE_PREFIX
    "/qt/qml/"
    NO_PLUGIN)

set(MUSESCORE_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../MuseScore")
set(MUSESCORE_BIN_DIR "${CMAKE_CURRENT_BINARY_DIR}/../MuseScore")
set(MUSESCORE_APP_CONFIG_DIR "${MUSESCORE_SRC_DIR}/src/app/configs")

# MuseScore normally embeds these via its AppShell resources. Include them here so the theme palette and other configs are
# available.
qt_add_resources(${META_TARGET_NAME} "pianobooster_resources" PREFIX "/pianobooster" FILES "resources/pianobooster-ng.svg")

qt_add_resources(
    ${META_TARGET_NAME}
    "pianobooster_app_configs"
    PREFIX
    "/configs"
    BASE
    "${MUSESCORE_APP_CONFIG_DIR}"
    FILES
    "${MUSESCORE_APP_CONFIG_DIR}/dark.cfg"
    "${MUSESCORE_APP_CONFIG_DIR}/high_contrast_black.cfg"
    "${MUSESCORE_APP_CONFIG_DIR}/high_contrast_white.cfg"
    "${MUSESCORE_APP_CONFIG_DIR}/languages.cfg"
    "${MUSESCORE_APP_CONFIG_DIR}/light.cfg"
    "${MUSESCORE_APP_CONFIG_DIR}/shortcuts.cfg"
    "${MUSESCORE_APP_CONFIG_DIR}/ui.cfg"
    "${MUSESCORE_APP_CONFIG_DIR}/data/shortcuts.xml"
    "${MUSESCORE_APP_CONFIG_DIR}/data/shortcuts_mac.xml"
    "${MUSESCORE_APP_CONFIG_DIR}/data/shortcuts_azerty.xml"
    "${MUSESCORE_APP_CONFIG_DIR}/data/shortcuts.json"
    "${MUSESCORE_APP_CONFIG_DIR}/data/shortcuts_mac.json"
    "${MUSESCORE_APP_CONFIG_DIR}/data/shortcuts_azerty.json")

target_compile_definitions(${META_TARGET_NAME} PRIVATE PIANOBOOSTER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

target_include_directories(
    ${META_TARGET_NAME} SYSTEM
    PRIVATE ${MUSESCORE_SRC_DIR}
            ${MUSESCORE_SRC_DIR}/src
            ${MUSESCORE_SRC_DIR}/muse
            ${MUSESCORE_SRC_DIR}/muse/framework
            ${MUSESCORE_SRC_DIR}/muse/framework/midi
            ${MUSESCORE_SRC_DIR}/muse/framework/global
            ${MUSESCORE_BIN_DIR}
            ${MUSESCORE_BIN_DIR}/src
            ${MUSESCORE_BIN_DIR}/muse/framework
            ${MUSESCORE_BIN_DIR}/muse/framework/midi)

target_link_libraries(
    ${META_TARGET_NAME}
    PRIVATE muse::global
            muse::draw
            muse::actions
            muse::rcommand
            muse::rcontrol
            muse::audio
            muse::midi
            muse::midiremote
            muse::mpe
            muse::shortcuts
            muse::ui
            muse::ui_qml
            muse::uicomponents
            muse::uicomponents_qml
            muse::interactive
            muse::languages
            muse::multiwindows
            braille
            braille_qml
            engraving
            notation
            notationscene
            notationscene_qml
            playback
            project
            iex_midi
            iex_musicxml)

if (UNIX AND NOT APPLE)
    find_package(ALSA QUIET)
    if (TARGET ALSA::ALSA)
        target_link_libraries(${META_TARGET_NAME} PRIVATE ALSA::ALSA)
    endif ()
endif ()

if (USE_RTMIDI_BACKEND)
    target_compile_definitions(${META_TARGET_NAME} PRIVATE USE_RTMIDI_BACKEND)
    include(3rdPartyFunctions)
    use_pkg_config_module(PKG_CONFIG_MODULES "rtmidi" TARGET_NAME RtMidi::RtMidi VISIBILITY PRIVATE)
    target_link_libraries(${META_TARGET_NAME} PRIVATE RtMidi::RtMidi)

    # ensure we link against needed Android platform libraries (as those are not covered by pkg-config)
    if (ANDROID)
        find_library(AMIDI_LIBRARY amidi REQUIRED)
        find_library(LOG_LIBRARY log REQUIRED)
        find_library(DL_LIBRARY dl REQUIRED)
        find_library(RTMIDI_LIBRARY rtmidi REQUIRED)
        target_link_libraries(${META_TARGET_NAME} PRIVATE ${AMIDI_LIBRARY} ${LOG_LIBRARY} ${DL_LIBRARY})
        # note: Our Android packaging of RtMIDI includes the required Java code and makes sure that androiddeployqt bundles
        # it automatically.
        set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
        set_target_properties(${META_TARGET_NAME} PROPERTIES QT_ANDROID_PACKAGE_SOURCE_DIR "${ANDROID_PACKAGE_SOURCE_DIR}")
    endif ()
endif ()

if (ENABLE_ACTIVITY_NOTIFIER)
    if (WIN32)
        target_compile_definitions(${META_TARGET_NAME} PRIVATE ACTIVITY_NOTIFIER_WINDOWS)
        message(STATUS "Activity notifier backend: Windows")
    elseif (ANDROID)
        target_compile_definitions(${META_TARGET_NAME} PRIVATE ACTIVITY_NOTIFIER_ANDROID)
        message(STATUS "Activity notifier backend: Android")
    elseif (UNIX AND NOT APPLE)
        set(LINUX_BACKENDS "")
        if (TARGET ${QT_PACKAGE_PREFIX}::DBus)
            target_compile_definitions(${META_TARGET_NAME} PRIVATE ACTIVITY_NOTIFIER_DBUS)
            list(APPEND LINUX_BACKENDS "D-Bus")
        endif ()
        find_package(X11 QUIET)
        if (TARGET X11::X11)
            target_link_libraries(${META_TARGET_NAME} PRIVATE X11::X11)
            target_compile_definitions(${META_TARGET_NAME} PRIVATE ACTIVITY_NOTIFIER_X11)
            list(APPEND LINUX_BACKENDS "X11")
        endif ()
        if (LINUX_BACKENDS)
            list(JOIN LINUX_BACKENDS ", " LINUX_BACKENDS_STR)
            message(STATUS "Activity notifier backend: ${LINUX_BACKENDS_STR}")
        else ()
            message(STATUS "Activity notifier backend: none (fallback dummy)")
        endif ()
    else ()
        message(STATUS "Activity notifier backend: unsupported platform (fallback dummy)")
    endif ()
else ()
    target_compile_definitions(${META_TARGET_NAME} PRIVATE ACTIVITY_NOTIFIER_DISABLED)
    message(STATUS "Activity notifier: disabled")
endif ()

if (BUILD_TESTING)
    use_qt_module(MODULE Test PREFIX "${QT_PACKAGE_PREFIX}" LIBRARIES_VARIABLE TEST_LIBS)
    qt_add_executable(ratingtests tests/ratingtests.cpp rating.cpp rating.h)
    target_link_libraries(ratingtests PRIVATE ${META_ADDITIONAL_LINK_FLAGS} ${TEST_LIBS} ${PUBLIC_LIBRARIES}
                                              ${PRIVATE_LIBRARIES})
    add_test(NAME ratingtests COMMAND ratingtests)

    qt_add_executable(followyoutrackertests tests/followyoutrackertests.cpp followyoutracker.cpp followyoutracker.h)
    target_link_libraries(followyoutrackertests PRIVATE ${META_ADDITIONAL_LINK_FLAGS} ${TEST_LIBS} ${PUBLIC_LIBRARIES}
                                                        ${PRIVATE_LIBRARIES})
    add_test(NAME followyoutrackertests COMMAND followyoutrackertests)
endif ()
