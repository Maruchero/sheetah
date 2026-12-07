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
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)
pkg_check_modules(LIBADWAITA REQUIRED IMPORTED_TARGET libadwaita-1)
pkg_check_modules(POPPLER REQUIRED IMPORTED_TARGET poppler-glib)

add_library(sheetah_warnings INTERFACE)
target_compile_options(sheetah_warnings INTERFACE
  -Wall
  -Wextra
  -Wpedantic
)

add_executable(sheetah
  src/main.cpp
)
target_link_libraries(sheetah
  PRIVATE
    sheetah_warnings
    PkgConfig::GTKMM
    PkgConfig::LIBADWAITA
    PkgConfig::POPPLER
)
