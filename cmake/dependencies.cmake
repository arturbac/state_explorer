include(${CMAKE_CURRENT_LIST_DIR}/get_cpm.cmake)

# The form of the arguments selects the directory in CPM_SOURCE_CACHE: a change means a new download.
cpmaddpackage(
  Name
  simple_enum
  GITHUB_REPOSITORY
  arturbac/simple_enum
  GIT_TAG
  v0.9.5
  OPTIONS
  "SIMPLE_ENUM_ENABLE_TESTS OFF")
if(NOT TARGET simple_enum::simple_enum)
  add_library(simple_enum::simple_enum ALIAS simple_enum)
endif()
set_target_properties(simple_enum PROPERTIES SYSTEM ON)

cpmaddpackage(
  glaze
  GITHUB_REPOSITORY
  stephenberry/glaze
  GIT_TAG
  v6.0.1)
set_target_properties(glaze_glaze PROPERTIES SYSTEM ON)

find_package(Boost 1.92 CONFIG REQUIRED COMPONENTS headers)

if(STATE_EXPLORER_ENABLE_TESTS)
  cpmaddpackage(
    ut
    GITHUB_REPOSITORY
    arturbac/ut-ext
    GIT_TAG
    v2.0.1_10)
  if(NOT TARGET Boost::ut)
    add_library(Boost::ut ALIAS ut)
  endif()
  set_target_properties(ut PROPERTIES SYSTEM ON)
endif()
