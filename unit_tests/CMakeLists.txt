function(add_state_explorer_test source)
  get_filename_component(name ${source} NAME_WE)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE state_explorer::state_explorer Boost::ut state_explorer::warnings)
  set(directory ${CMAKE_CURRENT_BINARY_DIR}/run/${name})
  file(MAKE_DIRECTORY ${directory})
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY ${directory})
endfunction()

add_state_explorer_test(compare_ut.cc)
add_state_explorer_test(concepts_ut.cc)
add_state_explorer_test(errors_ut.cc)
add_state_explorer_test(explore_ut.cc)
add_state_explorer_test(login_race_ut.cc)
add_state_explorer_test(reflect_ut.cc)

# A broken rule must stop the compilation and the message must name the rule and the events. The compiler is called
# directly: a build tool started by a test would work in the build directory of the tests. Without /usr/include, which
# comes with Boost: given once more it stands before the directories of the C++ library and breaks their include_next.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/run/static_check_broken)
add_test(
  NAME static_check_broken
  COMMAND
    ${CMAKE_CXX_COMPILER} -std=c++23 -fsyntax-only
    "-isystem$<JOIN:$<FILTER:$<TARGET_PROPERTY:explore_ut,INCLUDE_DIRECTORIES>,EXCLUDE,^/usr/include$>,;-isystem>"
    ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/static_check_broken.cc
  COMMAND_EXPAND_LISTS)
set_tests_properties(
  static_check_broken
  PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/run/static_check_broken
    PASS_REGULAR_EXPRESSION
    "error: static assertion failed[^\n]*violation: at most one owner. events: take -> take\n")
