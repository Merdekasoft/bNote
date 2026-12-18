cmake_minimum_required(VERSION 3.16)
project(bnote VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Plain Qt6 only (no KDE Frameworks) so bNote runs on any desktop in B-OS.
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Svg PrintSupport Network)

# Tombol jendela BOS (SVG dekorasi KWin), dipakai di titlebar sebagai pengganti tombol lama.
set(BOS_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
add_subdirectory(qt-integration)

add_library(bnote_core STATIC
  src/theme.cpp
  src/thememanager.cpp
  src/icons.cpp
  src/translator.cpp
  src/fileio.cpp
  src/highlighter.cpp
  src/editor.cpp
  src/titlebar.cpp
  src/findbar.cpp
  src/statusbar.cpp
  src/singleinstance.cpp
  src/mainwindow.cpp
  src/bracketmatcher.cpp
  src/sessionmanager.cpp
  src/commandpalette.cpp
  src/gotoanything.cpp
  src/projectsidebar.cpp
  src/findinfiles.cpp
  src/minimap.cpp
  src/bookmarks.cpp
  src/splitview.cpp
  src/snippets.cpp
  src/macros.cpp
  src/buildsystem.cpp
  src/buildbar.cpp
  src/preferencesdialog.cpp
  resources/resources.qrc
)
target_include_directories(bnote_core PUBLIC src)
target_compile_definitions(bnote_core PUBLIC BNOTE_VERSION="${PROJECT_VERSION}")
target_link_libraries(bnote_core PUBLIC Qt6::Widgets Qt6::Svg Qt6::PrintSupport Qt6::Network bos-window-controls)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(bnote_core PRIVATE -Wall -Wextra)
endif()

add_executable(bnote src/main.cpp)
target_link_libraries(bnote PRIVATE bnote_core)

install(TARGETS bnote RUNTIME DESTINATION bin)
install(FILES packaging/bnote.desktop DESTINATION share/applications)
install(FILES resources/bnote.svg DESTINATION share/icons/hicolor/scalable/apps)

option(BNOTE_BUILD_TESTS "Build unit tests" OFF)
if(BNOTE_BUILD_TESTS)
  enable_testing()
  find_package(Qt6 REQUIRED COMPONENTS Test)
  add_executable(bnote_tests tests/test_bnote.cpp)
  target_link_libraries(bnote_tests PRIVATE bnote_core Qt6::Test)
  add_executable(bnote_screenshot tests/screenshot.cpp)
  target_link_libraries(bnote_screenshot PRIVATE bnote_core Qt6::Test)
  add_test(NAME bnote_tests COMMAND bnote_tests)
  set_tests_properties(bnote_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# --- Paket Debian: cmake --build build && (cd build && cpack -G DEB) ---
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "bnote")
set(CPACK_PACKAGE_VENDOR "bNote")
set(CPACK_PACKAGE_CONTACT "bnote")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "bNote text editor")
set(CPACK_DEBIAN_PACKAGE_SECTION "editors")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_STRIP_FILES TRUE)
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_SOURCE_DIR}/packaging/postinst")
include(CPack)
