include(${CMAKE_CURRENT_LIST_DIR}/get_cpm.cmake)

# The form of the arguments selects the directory in CPM_SOURCE_CACHE: a change means a new download.
# DOWNLOAD_ONLY: as a subproject simple_enum would include its own get_cpm.cmake and download another version of CPM, also
# in the build of a package without network. The library is headers only.
cpmaddpackage(
  NAME
  simple_enum
  GITHUB_REPOSITORY
  arturbac/simple_enum
  GIT_TAG
  v0.9.5
  DOWNLOAD_ONLY
  YES)
if(NOT TARGET simple_enum::simple_enum)
  # The CMake files of simple_enum give no name with a namespace.
  if(NOT TARGET simple_enum)
    add_library(simple_enum INTERFACE)
    target_include_directories(
      simple_enum SYSTEM INTERFACE ${simple_enum_SOURCE_DIR}/include ${simple_enum_SOURCE_DIR}/ext_support)
  endif()
  add_library(simple_enum::simple_enum ALIAS simple_enum)
endif()

# DOWNLOAD_ONLY as above; small_vectors also needs a newer CMake than this project. One source file is compiled.
cpmaddpackage(
  NAME
  small_vectors
  GITHUB_REPOSITORY
  arturbac/small_vectors
  GIT_TAG
  v4.0.0
  DOWNLOAD_ONLY
  YES)
if(NOT TARGET small_vectors::small_vectors)
  # The target of small_vectors has no name with a namespace in a build.
  if(NOT TARGET small_vectors)
    add_library(small_vectors STATIC ${small_vectors_SOURCE_DIR}/source/safe_buffers.cc)
    target_compile_features(small_vectors PUBLIC cxx_std_23)
    target_include_directories(small_vectors SYSTEM PUBLIC ${small_vectors_SOURCE_DIR}/include)
  endif()
  add_library(small_vectors::small_vectors ALIAS small_vectors)
endif()

cpmaddpackage(
  NAME
  glaze
  GITHUB_REPOSITORY
  stephenberry/glaze
  GIT_TAG
  v6.0.1)
# A project above can have only the headers of glaze and its own target glaze::glaze.
if(TARGET glaze_glaze)
  set_target_properties(glaze_glaze PROPERTIES SYSTEM ON)
endif()

# Also in the installed package configuration.
set(STATE_EXPLORER_BOOST_VERSION 1.89)
find_package(Boost ${STATE_EXPLORER_BOOST_VERSION} CONFIG REQUIRED COMPONENTS headers)

if(STATE_EXPLORER_ENABLE_TESTS)
  # With CPM use enabled ut-ext would download PackageProject.cmake. Its add_custom_command(TARGET style ...) has no
  # POST_BUILD; the old behaviour of CMP0175 assumes it without a warning.
  set(CMAKE_POLICY_DEFAULT_CMP0175 OLD)
  cpmaddpackage(
    NAME
    ut
    GITHUB_REPOSITORY
    arturbac/ut-ext
    GIT_TAG
    v2.0.1_10
    SYSTEM
    YES
    OPTIONS
    "BOOST_UT_ALLOW_CPM_USE OFF"
    "BOOST_UT_DISABLE_MODULE ON"
    "BOOST_UT_BUILD_TESTS OFF"
    "BOOST_UT_BUILD_EXAMPLES OFF"
    "BOOST_UT_BUILD_BENCHMARKS OFF")
  unset(CMAKE_POLICY_DEFAULT_CMP0175)
  if(NOT TARGET Boost::ut)
    add_library(Boost::ut ALIAS ut)
  endif()
  set_target_properties(ut PROPERTIES SYSTEM ON)
endif()
