cmake_minimum_required(VERSION 3.16 FATAL_ERROR) # Policies <= CMP0097 default to NEW

project(qBittorrent
    DESCRIPTION "The qBittorrent BitTorrent client"
    HOMEPAGE_URL "https://www.qbittorrent.org/"
    LANGUAGES CXX
)

# version requirements - older versions may work, but you are on your own
set(minBoostVersion 1.76)
set(minQt6Version 6.10.0)
set(minOpenSSLVersion 3.0.2)
set(minLibtorrent1Version 1.2.19)
set(minLibtorrentVersion 2.0.10)
set(minZlibVersion 1.2.11)

include(GNUInstallDirs)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules)
include(FeatureSummary)
include(FeatureOptionsSetup)

# features, list is loosely sorted by user's interests
feature_option(GUI "Build GUI application" ON)
feature_option(WEBUI "Enable built-in HTTP server for remote control" ON)
feature_option(PLUGINS "Enable built-in Lua plugins engine" ON)
feature_option(STACKTRACE "Enable stacktrace support" ON)
feature_option(TESTING "Build internal testing suite" OFF)
feature_option(VERBOSE_CONFIGURE "Show information about PACKAGES_FOUND and PACKAGES_NOT_FOUND in the configure output (only useful for debugging the CMake build scripts)" OFF)

if (CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
    feature_option_dependent(DBUS
        "Enable support for notifications and power-management features via D-Bus"
        ON "GUI" OFF
    )
endif()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    feature_option_dependent(SYSTEMD
        "Install systemd service file. Target directory is overridable with `SYSTEMD_SERVICES_INSTALL_DIR` variable"
        OFF "NOT GUI" OFF
    )
endif()

if (MSVC)
    feature_option(MSVC_RUNTIME_DYNAMIC "Use MSVC dynamic runtime library (-MD) instead of static (-MT)" ON)
endif()

if (VERBOSE_CONFIGURE)
    feature_summary(WHAT ALL)
else()
    feature_summary(WHAT ENABLED_FEATURES DISABLED_FEATURES)
endif()

# go check the packages
include(CheckPackages)
# configure for specific platform
include(CommonConfig)

# Resolve build version from:
# 1. Explicit -DQBT_BUILD_VERSION=<tag or version> (used by CI/release builds)
# 2. Exact git tag matching "v*" on HEAD
# 3. Default version defined in src/base/version.h.in
set(QBT_BUILD_VERSION "" CACHE STRING "Override application build version or release tag (e.g. v.1.0.1)")
set(_qbtVersionSource "${QBT_BUILD_VERSION}")
set(_qbtVersionExplicit FALSE)
if (NOT _qbtVersionSource STREQUAL "")
    set(_qbtVersionExplicit TRUE)
else()
    find_package(Git QUIET)
    if (Git_FOUND)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" describe --tags --exact-match --match "v*" HEAD
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE _qbtGitTag
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
            RESULT_VARIABLE _qbtGitTagResult
        )
        if (_qbtGitTagResult EQUAL 0 AND NOT _qbtGitTag STREQUAL "")
            set(_qbtVersionSource "${_qbtGitTag}")
        endif()
    endif()
endif()

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/base/version.h.in" _qbtVersionHeader)

if (NOT _qbtVersionSource STREQUAL "")
    if (_qbtVersionSource MATCHES "^[vV.]*([0-9]+)\\.([0-9]+)(\\.([0-9]+))?(\\.([0-9]+))?[-~]?([A-Za-z0-9]*)$")
        set(_qbtMajor "${CMAKE_MATCH_1}")
        set(_qbtMinor "${CMAKE_MATCH_2}")
        set(_qbtBugfix "${CMAKE_MATCH_4}")
        set(_qbtBuild "${CMAKE_MATCH_6}")
        set(_qbtStatus "${CMAKE_MATCH_7}")
        if ("${_qbtBugfix}" STREQUAL "")
            set(_qbtBugfix "0")
        endif()
        if ("${_qbtBuild}" STREQUAL "")
            set(_qbtBuild "0")
        endif()

        string(REGEX REPLACE "#define QBT_VERSION_MAJOR [0-9]+" "#define QBT_VERSION_MAJOR ${_qbtMajor}" _qbtVersionHeader "${_qbtVersionHeader}")
        string(REGEX REPLACE "#define QBT_VERSION_MINOR [0-9]+" "#define QBT_VERSION_MINOR ${_qbtMinor}" _qbtVersionHeader "${_qbtVersionHeader}")
        string(REGEX REPLACE "#define QBT_VERSION_BUGFIX [0-9]+" "#define QBT_VERSION_BUGFIX ${_qbtBugfix}" _qbtVersionHeader "${_qbtVersionHeader}")
        string(REGEX REPLACE "#define QBT_VERSION_BUILD [0-9]+" "#define QBT_VERSION_BUILD ${_qbtBuild}" _qbtVersionHeader "${_qbtVersionHeader}")
        string(REGEX REPLACE "#define QBT_VERSION_STATUS \"[^\"]*\"" "#define QBT_VERSION_STATUS \"${_qbtStatus}\"" _qbtVersionHeader "${_qbtVersionHeader}")
    elseif (_qbtVersionExplicit)
        message(FATAL_ERROR "Invalid QBT_BUILD_VERSION: '${_qbtVersionSource}'. Expected format like 'v.1.0.1' or '1.0.1'.")
    else()
        message(WARNING "Ignoring non-version git tag '${_qbtVersionSource}'; using defaults from src/base/version.h.in.")
    endif()
endif()

# Extract final resolved version for packaging metadata (e.g. macOS Info.plist)
string(REGEX MATCH "#define QBT_VERSION_MAJOR ([0-9]+)" _ "${_qbtVersionHeader}")
set(QBT_RESOLVED_VERSION_MAJOR "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define QBT_VERSION_MINOR ([0-9]+)" _ "${_qbtVersionHeader}")
set(QBT_RESOLVED_VERSION_MINOR "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define QBT_VERSION_BUGFIX ([0-9]+)" _ "${_qbtVersionHeader}")
set(QBT_RESOLVED_VERSION_BUGFIX "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define QBT_VERSION_BUILD ([0-9]+)" _ "${_qbtVersionHeader}")
set(QBT_RESOLVED_VERSION_BUILD "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define QBT_VERSION_STATUS \"([^\"]*)\"" _ "${_qbtVersionHeader}")
set(QBT_RESOLVED_VERSION_STATUS "${CMAKE_MATCH_1}")

if (QBT_RESOLVED_VERSION_BUILD STREQUAL "0")
    set(QBT_APP_VERSION "${QBT_RESOLVED_VERSION_MAJOR}.${QBT_RESOLVED_VERSION_MINOR}.${QBT_RESOLVED_VERSION_BUGFIX}")
else()
    set(QBT_APP_VERSION "${QBT_RESOLVED_VERSION_MAJOR}.${QBT_RESOLVED_VERSION_MINOR}.${QBT_RESOLVED_VERSION_BUGFIX}.${QBT_RESOLVED_VERSION_BUILD}")
endif()
message(STATUS "qBittorrent Evolution version: ${QBT_APP_VERSION}${QBT_RESOLVED_VERSION_STATUS}")

# Write src/base/version.h only when content changes to avoid unnecessary rebuilds
set(_qbtVersionHeaderPath "${CMAKE_CURRENT_SOURCE_DIR}/src/base/version.h")
set(_qbtWriteHeader TRUE)
if (EXISTS "${_qbtVersionHeaderPath}")
    file(READ "${_qbtVersionHeaderPath}" _qbtExistingVersionHeader)
    if (_qbtExistingVersionHeader STREQUAL _qbtVersionHeader)
        set(_qbtWriteHeader FALSE)
    endif()
endif()
if (_qbtWriteHeader)
    file(WRITE "${_qbtVersionHeaderPath}" "${_qbtVersionHeader}")
endif()

add_subdirectory(src)
add_subdirectory(dist)

if (TESTING)
    add_subdirectory(test)
endif()
