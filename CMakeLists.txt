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
# CURRENT IMPLEMENTED PLATFORM: LINUX
# --------------------------------------------------

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR
        "This version currently implements Linux only. "
        "Other platform backends are planned."
    )
endif()

# --------------------------------------------------
# DIRECTORIES
# --------------------------------------------------

set(BACUS_PC_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/pc"
)

set(BACUS_LINUX_DIR
    "${BACUS_PC_DIR}/linux"
)

set(BACUS_APP_DIR
    "${BACUS_LINUX_DIR}/app"
)

set(BACUS_COMMON_CORE_DIR
    "${BACUS_PC_DIR}/common/core"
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

set(BACUS_BROWSER_BACKEND "WebKitGTK")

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

    if(MSVC)
        target_compile_options(bacus-config-tests PRIVATE
            /W4
            /permissive-
        )
    else()
        target_compile_options(bacus-config-tests PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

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
    BACUS_EXPLORER_VERSION="${PROJECT_VERSION} RC1"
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
# COMPILER WARNINGS
# --------------------------------------------------

if(MSVC)
    target_compile_options(bacus-explorer PRIVATE
        /W4
        /permissive-
    )
else()
    target_compile_options(bacus-explorer PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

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
