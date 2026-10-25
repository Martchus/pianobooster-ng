cmake_minimum_required(VERSION 3.17.0 FATAL_ERROR)

# metadata
set(META_PROJECT_TYPE application)
set(META_APP_NAME "PianoBooster NG")
set(META_GUI_OPTIONAL OFF)
set(META_QT_VERSION 6.12.0)
set(META_HAS_QUICK_GUI ON)

set(HEADER_FILES)
set(SRC_FILES main.cpp)

set(QML_MAIN_FILES quick/qml/MainWindow.qml)

set(QML_MAIN_SOURCE_FILES)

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

# include further modules to apply configuration
include(BasicConfig)
include(QtGuiConfig)
include(QtConfig)
include(WindowsResources)
include(AppTarget)
include(ShellCompletion)
include(ConfigHeader)

qt_policy(SET QTP0004 NEW)
qt_add_qml_module(
    ${META_TARGET_NAME}
    URI
    "PianoBooster"
    VERSION
    1.0
    QML_FILES
    ${QML_MAIN_FILES}
    SOURCES
    ${QML_MAIN_SOURCE_FILES}
    RESOURCE_PREFIX
    "/qt/qml/"
    NO_PLUGIN)
