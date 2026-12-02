cmake_minimum_required(VERSION 3.21)

project(BacusExplorer
    VERSION 1.0.0
    DESCRIPTION "Bacus Explorer"
    LANGUAGES C CXX
)

# ============================================================
# GENERAL CONFIGURATION
# ============================================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)

# ============================================================
# OPERATING SYSTEM DETECTION
# ============================================================

if(WIN32)
    message(STATUS "Bacus Explorer: Windows detected")

    add_compile_definitions(
        BACUS_PLATFORM_WINDOWS
        UNICODE
        _UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        _WIN32_WINNT=0x0A00
        WINVER=0x0A00
    )

elseif(APPLE)
    message(STATUS "Bacus Explorer: macOS detected")

    add_compile_definitions(
        BACUS_PLATFORM_MACOS
    )

elseif(UNIX)
    message(STATUS "Bacus Explorer: Linux/BSD detected")

    add_compile_definitions(
        BACUS_PLATFORM_UNIX
    )

endif()

# ============================================================
# ARCHITECTURE
# ============================================================

if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "Bacus Explorer requires 64-bit Windows."
    )
endif()

# ============================================================
# QT
# ============================================================

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
)

find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS
    Core
    Gui
    Widgets
)

# ============================================================
# WEBKIT
# ============================================================

if(WIN32)
    message(STATUS "Configuring WebKit for Windows")

    find_package(PkgConfig QUIET)

    find_package(WebKit2 QUIET)

    if(NOT WebKit2_FOUND)
        message(WARNING
            "Windows WebKit backend requires a compatible "
            "WebKit WinCairo SDK and integration."
        )
    endif()

elseif(UNIX AND NOT APPLE)
    message(STATUS "Configuring WebKitGTK")

    find_package(PkgConfig REQUIRED)

    pkg_check_modules(WEBKIT2 REQUIRED
        IMPORTED_TARGET
        webkit2gtk-4.1
    )

    pkg_check_modules(JSON_GLIB REQUIRED IMPORTED_TARGET json-glib-1.0)

endif()

# ============================================================
# SOURCE FILES
# ============================================================

file(GLOB_RECURSE BACUS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/pc/linux/app/*.cpp"
)

file(GLOB_RECURSE BACUS_HEADERS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/pc/linux/app/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/pc/linux/app/*.hpp"
)

file(GLOB_RECURSE BACUS_RESOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/pc/linux/app/*.qrc"
)

if(WIN32)
    add_executable(BacusExplorer WIN32
        ${BACUS_SOURCES}
        ${BACUS_HEADERS}
        ${BACUS_RESOURCES}
    )
else()
    add_executable(BacusExplorer
        ${BACUS_SOURCES}
        ${BACUS_HEADERS}
        ${BACUS_RESOURCES}
    )
endif()

if(UNIX AND NOT APPLE)
    target_include_directories(BacusExplorer PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/pc/common/core"
    )

    target_link_libraries(BacusExplorer PRIVATE
        PkgConfig::JSON_GLIB
    )
endif()

# ============================================================
# QT LINKING
# ============================================================

target_link_libraries(BacusExplorer PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
)

# ============================================================
# WEBKIT LINKING
# ============================================================

if(UNIX AND NOT APPLE)
    target_link_libraries(BacusExplorer PRIVATE
        PkgConfig::WEBKIT2
    )
endif()

# ============================================================
# WINDOWS LIBRARIES
# ============================================================

if(WIN32)
    target_link_libraries(BacusExplorer PRIVATE
        user32
        gdi32
        shell32
        ole32
        oleaut32
        uuid
        comctl32
        winhttp
        ws2_32
    )

    set_target_properties(BacusExplorer PROPERTIES
        OUTPUT_NAME "BacusExplorer"
    )
endif()

# ============================================================
# INSTALLATION
# ============================================================

install(TARGETS BacusExplorer
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)

message(STATUS "===================================")
message(STATUS "Bacus Explorer configuration")
message(STATUS "Version: ${PROJECT_VERSION}")
message(STATUS "Platform: ${CMAKE_SYSTEM_NAME}")
message(STATUS "Architecture: ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "===================================")
