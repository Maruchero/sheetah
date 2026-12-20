cmake_minimum_required(VERSION 3.25)

project(sheetah
  VERSION 0.1.0
  DESCRIPTION "Lightweight Linux sheet music viewer and annotator"
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)
pkg_check_modules(LIBADWAITA REQUIRED IMPORTED_TARGET libadwaita-1)
pkg_check_modules(POPPLER REQUIRED IMPORTED_TARGET poppler-glib)
pkg_check_modules(YAML_CPP REQUIRED IMPORTED_TARGET yaml-cpp)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/data/default_config.yaml"
)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/data/default_config.yaml"
  SHEETAH_DEFAULT_CONFIG_YAML
)
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/DefaultConfig.hpp.in"
  "${CMAKE_CURRENT_BINARY_DIR}/generated/core/DefaultConfig.hpp"
  @ONLY
)

add_library(sheetah_warnings INTERFACE)
target_compile_options(sheetah_warnings INTERFACE
  -Wall
  -Wextra
  -Wpedantic
)

add_library(sheetah_core STATIC
  src/core/Annotations.cpp
  src/core/AppConfig.cpp
  src/core/DocumentState.cpp
  src/core/ScoreLibrary.cpp
)
target_include_directories(sheetah_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_link_libraries(sheetah_core
  PRIVATE
    sheetah_warnings
    PkgConfig::YAML_CPP
)

add_library(sheetah_pdf STATIC
  src/pdf/PdfRenderer.cpp
)
target_include_directories(sheetah_pdf PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(sheetah_pdf
  PUBLIC
    sheetah_core
    PkgConfig::GTKMM
  PRIVATE
    sheetah_warnings
    PkgConfig::POPPLER
    Threads::Threads
)

add_executable(sheetah
  src/main.cpp
  src/ui/MainWindow.cpp
  src/ui/PdfView.cpp
)
target_link_libraries(sheetah
  PRIVATE
    sheetah_warnings
    sheetah_core
    sheetah_pdf
    PkgConfig::GTKMM
    PkgConfig::LIBADWAITA
)
