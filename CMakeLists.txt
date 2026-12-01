cmake_minimum_required(VERSION 3.21)

project(BacusExplorer
    VERSION 1.0.0
    DESCRIPTION "Bacus Explorer - Guafguaf Company"
    LANGUAGES C CXX
)

# --------------------------------------------------
# C++ STANDARD
# --------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
include(GNUInstallDirs)

message(STATUS "Bacus Explorer ${PROJECT_VERSION}")
message(STATUS "Platform: ${CMAKE_SYSTEM_NAME}")
message(STATUS "Architecture: ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID}")

# --------------------------------------------------
# COMMON DIRECTORIES
# --------------------------------------------------

set(BACUS_PC_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/pc"
)

set(BACUS_COMMON_CORE_DIR
    "${BACUS_PC_DIR}/common/core"
)

# --------------------------------------------------
# COMPILER WARNINGS
# --------------------------------------------------

function(bacus_set_warnings target)

    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4
            /permissive-
        )
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

endfunction()

# ==================================================
# WINDOWS
# Native WebKit port
# ==================================================

if(WIN32)

    message(STATUS "Configuring Bacus Explorer for Windows")

    # --------------------------------------------------
    # ARCHITECTURE
    # --------------------------------------------------

    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR
            "Bacus Explorer Windows requires 64-bit architecture."
        )
    endif()

    if(NOT MSVC)
        message(FATAL_ERROR
            "The Windows WebKit port currently requires MSVC."
        )
    endif()

    # --------------------------------------------------
    # WEBKIT CONFIGURATION
    # --------------------------------------------------

    set(BACUS_WEBKIT_INCLUDE_DIR "" CACHE PATH
        "WebKit Windows headers directory"
    )

    set(BACUS_WEBKIT_LIBRARY "" CACHE FILEPATH
        "WebKit2 import library"
    )

    set(BACUS_WEBKIT_RUNTIME_DIR "" CACHE PATH
        "WebKit Windows runtime directory"
    )

    if(NOT EXISTS "${BACUS_WEBKIT_INCLUDE_DIR}/WebKit/WKView.h")
        message(FATAL_ERROR
            "WebKit headers not found. "
            "Set BACUS_WEBKIT_INCLUDE_DIR."
        )
    endif()

    if(NOT EXISTS "${BACUS_WEBKIT_LIBRARY}")
        message(FATAL_ERROR
            "WebKit2 library not found. "
            "Set BACUS_WEBKIT_LIBRARY."
        )
    endif()

    # --------------------------------------------------
    # WINDOWS SOURCES
    # --------------------------------------------------

    set(BACUS_WINDOWS_DIR
        "${BACUS_PC_DIR}/windows"
    )

    set(BACUS_WINDOWS_APP_DIR
        "${BACUS_WINDOWS_DIR}/app"
    )

    set(BACUS_WINDOWS_SOURCES
        "${BACUS_WINDOWS_APP_DIR}/main.cpp"
    )

    foreach(source IN LISTS BACUS_WINDOWS_SOURCES)
        if(NOT EXISTS "${source}")
            message(FATAL_ERROR
                "Missing Windows source file: ${source}"
            )
        endif()
    endforeach()

    # --------------------------------------------------
    # EXECUTABLE
    # --------------------------------------------------

    add_executable(bacus-explorer WIN32
        ${BACUS_WINDOWS_SOURCES}
    )

    target_include_directories(bacus-explorer PRIVATE
        "${BACUS_WEBKIT_INCLUDE_DIR}"
        "${BACUS_COMMON_CORE_DIR}"
    )

    target_compile_definitions(bacus-explorer PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        BACUS_EXPLORER_VERSION="${PROJECT_VERSION}"
        BACUS_PLATFORM_WINDOWS
        BACUS_BROWSER_WEBKIT
    )

    target_link_libraries(bacus-explorer PRIVATE
        "${BACUS_WEBKIT_LIBRARY}"
        user32
        gdi32
        comctl32
        shell32
        ole32
    )

    bacus_set_warnings(bacus-explorer)

    # --------------------------------------------------
    # WINDOWS INSTALLATION
    # --------------------------------------------------

    install(TARGETS bacus-explorer
        RUNTIME DESTINATION .
    )

    if(BACUS_WEBKIT_RUNTIME_DIR)

        if(NOT IS_DIRECTORY "${BACUS_WEBKIT_RUNTIME_DIR}")
            message(FATAL_ERROR
                "WebKit runtime directory does not exist."
            )
        endif()

        install(DIRECTORY
            "${BACUS_WEBKIT_RUNTIME_DIR}/"
            DESTINATION .
        )

    endif()

    # --------------------------------------------------
    # WINDOWS INFORMATION
    # --------------------------------------------------

    set(BACUS_BROWSER_BACKEND "WebKit Windows")

    message(STATUS "Bacus Explorer Windows configuration:")
    message(STATUS "  Version: ${PROJECT_VERSION}")
    message(STATUS "  Architecture: x64")
    message(STATUS "  Compiler: MSVC")
    message(STATUS "  Browser backend: ${BACUS_BROWSER_BACKEND}")
    message(STATUS "  WebKit: enabled")
    message(STATUS "  GTK: disabled")
    message(STATUS "  Tests: disabled for this backend")

    return()

endif()

# ==================================================
# LINUX
# WebKitGTK 4.1
# ==================================================

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR
        "Unsupported platform: ${CMAKE_SYSTEM_NAME}"
    )
endif()

message(STATUS "Configuring Bacus Explorer for Linux")

# --------------------------------------------------
# LINUX DIRECTORIES
# --------------------------------------------------

set(BACUS_LINUX_DIR
    "${BACUS_PC_DIR}/linux"
)

set(BACUS_APP_DIR
    "${BACUS_LINUX_DIR}/app"
)

# --------------------------------------------------
# DEPENDENCIES
# --------------------------------------------------

find_package(PkgConfig REQUIRED)

pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET
    gtk+-3.0
)

pkg_check_modules(WEBKITGTK REQUIRED IMPORTED_TARGET
    webkit2gtk-4.1
)

pkg_check_modules(LIBSOUP REQUIRED IMPORTED_TARGET
    libsoup-3.0
)

pkg_check_modules(JSONGLIB REQUIRED IMPORTED_TARGET
    json-glib-1.0
)

set(BACUS_BROWSER_BACKEND "WebKitGTK 4.1")

# --------------------------------------------------
# INCLUDE DIRECTORIES
# --------------------------------------------------

set(BACUS_INCLUDE_DIRS
    "${BACUS_APP_DIR}"
    "${BACUS_COMMON_CORE_DIR}"
)

# --------------------------------------------------
# TESTS
# --------------------------------------------------

if(BUILD_TESTING)

    add_executable(bacus-config-tests
        tests/config_tests.cpp
        "${BACUS_APP_DIR}/command_line.cpp"
    )

    target_include_directories(bacus-config-tests PRIVATE
        ${BACUS_INCLUDE_DIRS}
    )

    bacus_set_warnings(bacus-config-tests)

    add_test(
        NAME BacusConfigTests
        COMMAND bacus-config-tests
    )

endif()

# --------------------------------------------------
# BACUS EXPLORER
# --------------------------------------------------

add_executable(bacus-explorer
    "${BACUS_APP_DIR}/main.cpp"
    "${BACUS_APP_DIR}/command_line.cpp"
    "${BACUS_APP_DIR}/preferences.cpp"
    "${BACUS_APP_DIR}/browser_window.cpp"
    "${BACUS_APP_DIR}/internal_pages.cpp"
    "${BACUS_APP_DIR}/downloads_window.cpp"
    "${BACUS_APP_DIR}/bacus_location.cpp"
)

target_include_directories(bacus-explorer PRIVATE
    ${BACUS_INCLUDE_DIRS}
)

target_compile_definitions(bacus-explorer PRIVATE
    BACUS_EXPLORER_VERSION="${PROJECT_VERSION}"
    BACUS_PLATFORM_LINUX
    BACUS_BROWSER_WEBKIT
)

# --------------------------------------------------
# LINK LIBRARIES
# --------------------------------------------------

target_link_libraries(bacus-explorer PRIVATE
    PkgConfig::GTK3
    PkgConfig::WEBKITGTK
    PkgConfig::LIBSOUP
    PkgConfig::JSONGLIB
)

bacus_set_warnings(bacus-explorer)

# --------------------------------------------------
# LINUX DESKTOP INTEGRATION
# --------------------------------------------------

install(TARGETS bacus-explorer
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES
    "${BACUS_LINUX_DIR}/resources/bacus-explorer.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications"
)

install(FILES
    "${BACUS_LINUX_DIR}/resources/icons/hicolor/256x256/apps/bacus-explorer.png"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps"
)

# --------------------------------------------------
# BUILD INFORMATION
# --------------------------------------------------

message(STATUS "Bacus Explorer configuration:")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  Platform: ${CMAKE_SYSTEM_NAME}")
message(STATUS "  Architecture: ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Browser backend: ${BACUS_BROWSER_BACKEND}")
message(STATUS "  GTK3: enabled")
message(STATUS "  WebKitGTK: enabled")
message(STATUS "  Tests: ${BUILD_TESTING}")
