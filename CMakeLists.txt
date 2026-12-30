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
set(DEFAULT_QT_PACKAGE_PREFIX Qt6)
set(DEFAULT_KF_PACKAGE_PREFIX KF6)

project(${META_PROJECT_NAME})
enable_testing()

# allow using non-default configuration-suffix/package-namespace
set(CONFIGURATION_PACKAGE_SUFFIX "" CACHE STRING "sets the suffix for find_package() calls to packages configured via c++utilities")
set(CONFIGURATION_PACKAGE_SUFFIX_QTUTILITIES "${CONFIGURATION_PACKAGE_SUFFIX}" CACHE STRING "sets the suffix for qtutilities")
set(PACKAGE_NAMESPACE "" CACHE STRING "sets the prefix for find_package() calls to packages configured via c++utilities")
if (PACKAGE_NAMESPACE)
    set(PACKAGE_NAMESPACE_PREFIX "${PACKAGE_NAMESPACE}-")
endif ()

# determine Qt version based on the package prefix
set(QT_UTILITIES_REQUIRED_VERSION 6.25.0)
find_package(${PACKAGE_NAMESPACE_PREFIX}qtutilities${CONFIGURATION_PACKAGE_SUFFIX_QTUTILITIES}
    ${QT_UTILITIES_REQUIRED_VERSION} REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${QT_UTILITIES_MODULE_DIRS}")
include(QtPackagePrefix)

# build MuseScore with Qt 5 if configured via package prefix (no actually supported)
if (QT_MAJOR_VERSION EQUAL 5)
    option(MUE_COMPILE_QT5_COMPAT "Build with Qt5" ON)
endif ()

# do not use unity build by default (currently leads to compilation errors)
option(MUSE_COMPILE_USE_UNITY "Use unity build" OFF)

# prefer using system libraries, avoid caching within the home directory
set(EXTDEPS_OVERRIDE_ALL "SYSTEM" CACHE STRING "Use system packages for external dependencies")
set(EXTDEPS_CACHE "${CMAKE_CURRENT_BINARY_DIR}/extdeps-cache" CACHE PATH "Cache for external dependencies")

# set other options in-line with Arch Linux PKGBUILD
if (LINUX)
    option(CMAKE_POSITION_INDEPENDENT_CODE "" ON)
endif ()
option(MUE_INSTALL_SOUNDFONT "" ON)

# disable features of MuseScore not needed by pianobooster by default
option(MUSE_MODULE_AUDIO_EXPORT "Build audio export module" OFF)
option(MUSE_MODULE_NETWORK "Build network module" OFF)
option(MUSE_MODULE_NETWORK_API "Build network API module" OFF)
option(MUSE_MODULE_NETWORK_QML "Build network QML module" OFF)
option(MUSE_MODULE_NETWORK_TESTS "Build network tests module" OFF)
option(MUSE_MODULE_CLOUD "Build cloud module" OFF)
option(MUSE_MODULE_CLOUD_API "Build cloud API module" OFF)
option(MUSE_MODULE_CLOUD_MUSESCORECOM "Build cloud MuseScore.com module" OFF)
option(MUSE_MODULE_CLOUD_QML "Build cloud QML module" OFF)
option(MUSE_MODULE_CLOUD_TESTS "Build cloud tests module" OFF)
option(MUE_BUILD_PROJECT_QML "Build project QML module" OFF)
option(MUE_BUILD_PROJECT_TESTS "Build project tests module" OFF)
option(MUE_BUILD_APPSHELL_MODULE "Build appshell module" OFF)
option(MUE_BUILD_APPSHELL_QML "Build appshell QML module" OFF)
option(MUE_BUILD_APP "Build the main application" OFF)
option(MUE_BUILD_IMPEXP_MNX_MODULE "Build importexport mnx module" OFF)
option(MUE_BUILD_IMPEXP_AUDIOEXPORT_MODULE "Build importexport audio module" OFF)
option(MUE_DEPENDENCY_MANIFEST "MuseScore dependency manifest" OFF)

# add subdirectories
add_subdirectory(MuseScore)
add_subdirectory(app)
