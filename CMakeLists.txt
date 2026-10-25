cmake_minimum_required(VERSION 3.17.0 FATAL_ERROR)

# define metadata
set(META_PROJECT_NAME pianobooster-ng)
set(META_PROJECT_VARNAME piano_booster_ng)
set(META_APP_AUTHOR "Martchus")
set(META_APP_AUTHOR_MAIL "martchus@gmx.net")
set(META_APP_URL "https://github.com/${META_APP_AUTHOR}/${META_PROJECT_NAME}")
set(META_APP_URL_RAW "https://raw.githubusercontent.com/${META_APP_AUTHOR}/${META_PROJECT_NAME}/master")
set(META_APP_DESCRIPTION "A rewrite of PianoBooster based on MuseScore")
set(META_APP_CATEGORIES "")
set(META_VERSION_MAJOR 0)
set(META_VERSION_MINOR 0)
set(META_VERSION_PATCH 1)
set(META_RELEASE_DATE "2026-10-25")
set(META_SOVERSION 1)
set(META_ADD_DEFAULT_CPP_UNIT_TEST_APPLICATION OFF)
set(NETWORK_INFORMATION_SUPPORT OFF)

project(${META_PROJECT_NAME})
enable_testing()

# determine Qt version based on the package prefix
set(QT_PACKAGE_PREFIX
    "Qt6"
    CACHE STRING "specifies the prefix for Qt packages")
set(QT_MAJOR_VERSION 5)
if (QT_PACKAGE_PREFIX MATCHES ".*Qt([0-9]+).*")
    set(QT_MAJOR_VERSION "${CMAKE_MATCH_1}")
endif ()
if (QT_MAJOR_VERSION EQUAL 5)
    option(MUE_COMPILE_QT5_COMPAT "Build with Qt5" ON)
endif ()

# add subdirectories
add_subdirectory(MuseScore)
add_subdirectory(app)
