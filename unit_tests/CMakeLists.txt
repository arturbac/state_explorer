function(add_state_explorer_test source)
  get_filename_component(name ${source} NAME_WE)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE state_explorer::state_explorer Boost::ut state_explorer::warnings)
  set(directory ${CMAKE_CURRENT_BINARY_DIR}/run/${name})
  file(MAKE_DIRECTORY ${directory})
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY ${directory})
endfunction()

add_state_explorer_test(block_sequence_ut.cc)
add_state_explorer_test(compare_ut.cc)
add_state_explorer_test(concepts_ut.cc)
add_state_explorer_test(errors_ut.cc)
add_state_explorer_test(explore_ut.cc)
add_state_explorer_test(format_ut.cc)
add_state_explorer_test(login_race_ut.cc)
add_state_explorer_test(readme_ut.cc)
add_state_explorer_test(reflect_ut.cc)
add_state_explorer_test(state_search_ut.cc)

# A broken rule must stop the compilation and the message must name the rule and the events. The compiler is called
# directly: a build tool started by a test would work in the build directory of the tests. Without the own directories
# of the compiler, for example /usr/include from Boost: given once more they stand before the C++ library and break its
# include_next.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/run/static_check_broken)
separate_arguments(compiler_flags NATIVE_COMMAND "${CMAKE_CXX_FLAGS}")
list(JOIN CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES "," compiler_directories)
add_test(
  NAME static_check_broken
  COMMAND
    ${CMAKE_CXX_COMPILER} ${compiler_flags} -std=c++23 -fsyntax-only
    "-isystem$<JOIN:$<LIST:REMOVE_ITEM,$<TARGET_PROPERTY:explore_ut,INCLUDE_DIRECTORIES>,${compiler_directories}>,;-isystem>"
    ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/static_check_broken.cc
  COMMAND_EXPAND_LISTS)
set_tests_properties(
  static_check_broken
  PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/run/static_check_broken
    PASS_REGULAR_EXPRESSION
    "error: static assertion failed[^\n]*violation: at most one owner. events: take -> take\n")

# The installed files are enough for another project: installation into a new directory, then a build of a program
# with find_package.
if(STATE_EXPLORER_ENABLE_INSTALL)
  add_test(
    NAME install_consumer
    COMMAND
      ${CMAKE_COMMAND} -DBUILD_DIRECTORY=${PROJECT_BINARY_DIR}
      -DWORK_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/run/install -DVERSION=${PROJECT_VERSION} -DGENERATOR=${CMAKE_GENERATOR} -DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}
      -DCOMPILER=${CMAKE_CXX_COMPILER} -DBUILD_TYPE=${CMAKE_BUILD_TYPE} "-DFLAGS=${CMAKE_CXX_FLAGS}"
      "-DLINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}" -DBOOST_DIRECTORY=${Boost_DIR}
      -DSIMPLE_ENUM_INCLUDE=${simple_enum_SOURCE_DIR}/include -DSMALL_VECTORS_DIRECTORY=${small_vectors_SOURCE_DIR}
      -DGLAZE_INCLUDE=${glaze_SOURCE_DIR}/include -P
      ${CMAKE_CURRENT_SOURCE_DIR}/install/run.cmake)
endif()
