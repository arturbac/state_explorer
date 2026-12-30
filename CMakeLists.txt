cmake_minimum_required(VERSION 3.28)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
  message(
    FATAL_ERROR
      "In-source builds not allowed. Please make a new directory (called a build directory) and run CMake from there. "
      "Remove CMakeCache.txt and CMakeFiles left in the source directory.")
endif()

project(
  state_explorer
  VERSION 0.1.0
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(STATE_EXPLORER_ENABLE_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(STATE_EXPLORER_ENABLE_BENCHMARKS "Build the benchmark" ${PROJECT_IS_TOP_LEVEL})
option(STATE_EXPLORER_ENABLE_INSTALL "Installation rules (component state_explorer)" ${PROJECT_IS_TOP_LEVEL})

include(cmake/standard_library.cmake)
if(STATE_EXPLORER_ENABLE_INSTALL)
  # Before the dependencies: glaze sets CMAKE_INSTALL_LIBDIR to lib when it has no value.
  include(GNUInstallDirs)
endif()
include(cmake/dependencies.cmake)
include(cmake/warnings.cmake)

add_library(state_explorer STATIC src/errors.cc src/to_text.cc)
add_library(state_explorer::state_explorer ALIAS state_explorer)
target_include_directories(state_explorer PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(
  state_explorer
  PUBLIC simple_enum::simple_enum small_vectors::small_vectors glaze::glaze Boost::headers
  PRIVATE state_explorer::warnings)

if(STATE_EXPLORER_ENABLE_INSTALL)
  include(cmake/install.cmake)
endif()

if(STATE_EXPLORER_ENABLE_TESTS)
  enable_testing()
  add_subdirectory(unit_tests)
endif()

if(STATE_EXPLORER_ENABLE_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()
