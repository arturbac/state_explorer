# A project of a user of the installed package; built by the test install_consumer.
cmake_minimum_required(VERSION 3.28)
project(install_consumer LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# The project has its own simple_enum, small_vectors and glaze, with the same names of targets as from CPM; the
# installed package uses them.
add_library(simple_enum INTERFACE)
target_include_directories(simple_enum SYSTEM INTERFACE ${SIMPLE_ENUM_INCLUDE})
add_library(small_vectors STATIC ${SMALL_VECTORS_DIRECTORY}/source/safe_buffers.cc)
target_compile_features(small_vectors PUBLIC cxx_std_23)
target_include_directories(small_vectors SYSTEM PUBLIC ${SMALL_VECTORS_DIRECTORY}/include)
add_library(glaze::glaze INTERFACE IMPORTED)
target_include_directories(glaze::glaze INTERFACE ${GLAZE_INCLUDE})

find_package(state_explorer ${STATE_EXPLORER_VERSION} EXACT CONFIG REQUIRED)

add_executable(install_consumer install_consumer.cc)
target_link_libraries(install_consumer PRIVATE state_explorer::state_explorer)
