# A project of a user of the installed package; built by the test install_consumer.
cmake_minimum_required(VERSION 3.28)
project(install_consumer LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# The project has its own simple_enum and glaze, as with CPM; the installed package uses these targets.
add_library(simple_enum::simple_enum INTERFACE IMPORTED)
target_include_directories(simple_enum::simple_enum INTERFACE ${SIMPLE_ENUM_INCLUDE})
add_library(glaze::glaze INTERFACE IMPORTED)
target_include_directories(glaze::glaze INTERFACE ${GLAZE_INCLUDE})

find_package(state_explorer ${STATE_EXPLORER_VERSION} EXACT CONFIG REQUIRED)

add_executable(install_consumer install_consumer.cc)
target_link_libraries(install_consumer PRIVATE state_explorer::state_explorer)
